#include "fish.h"

#include "core.h"
#include "usagecount.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <nlohmann/json.hpp>

using nlohmann::json;

namespace {

const char* const kBase = "https://api.fish.audio";

std::atomic<bool> gOn{false};
std::mutex gKeyMtx;
std::string gKey;

std::string key() {
    std::lock_guard<std::mutex> lk(gKeyMtx);
    return gKey;
}

std::atomic<int> gLink{fish::kNoKey};
std::atomic<long> gLinkCode{0};  // the answer's number, for an error that has no name here

// Fish Audio's answer when something went wrong, in words for the user.
std::string explain(long status, const std::string& body, const std::string& transport) {
    if (status == 0) return transport.empty() ? "Fish Audio didn't answer" : "Fish Audio didn't answer (" + transport + ")";
    std::string said;
    const json j = json::parse(body, nullptr, false);
    if (j.is_object() && j.contains("message") && j["message"].is_string()) said = j["message"].get<std::string>();
    if (status == 401) return "Fish Audio didn't accept the key. Check it in Settings > Accounts";
    if (status == 402) return "There's no credit left on your Fish Audio account for this model";
    if (status == 429) return "Fish Audio is busy with your other requests (its limit is a few at a time). Try again in a moment";
    if (status == 404) return "Fish Audio doesn't know that voice. Pick another one";
    return "Fish Audio answered " + std::to_string(status) + (said.empty() ? "" : ": " + said);
}

// One request, with the key on it. False with `err` unless it answered 200 (or 201).
bool call(Http& http, HttpRequest& r, std::string& body, std::string& err) {
    const std::string k = key();
    if (k.empty()) { err = "Add your Fish Audio key in Settings > Accounts"; return false; }
    r.headers.push_back("Authorization: Bearer " + k);
    long status = 0;
    std::string transport;
    const bool ok = http.perform(r, status, body, transport);
    if (http.cancel && *http.cancel && !(ok && (status == 200 || status == 201))) { err = "cancelled"; return false; }
    gLinkCode = status;
    gLink = !ok || status == 0 ? fish::kUnreachable : status == 200 || status == 201 ? fish::kConnected : status == 401 || status == 403 ? fish::kBadKey
            : status == 402 ? fish::kNoCredit : status == 429 ? fish::kBusy : status >= 500 ? fish::kDown : fish::kOtherError;
    if (ok && (status == 200 || status == 201)) return true;
    err = explain(status, body, transport);
    return false;
}

}  // namespace

void setFishOnly(bool on, const std::string& k) {
    {
        std::lock_guard<std::mutex> lk(gKeyMtx);
        if (gKey != k) gLink = k.empty() ? fish::kNoKey : fish::kConnecting;  // a new key: not known yet
        gKey = k;
    }
    gOn = on;
}
bool fishOnly() { return gOn; }

namespace fish {

Status status() {
    Status s;
    s.link = key().empty() ? int(kNoKey) : gLink.load();
    switch (s.link) {
        case kNoKey: s.words = "No key yet"; break;
        case kConnecting: s.words = "Connecting"; break;
        case kConnected: s.words = "Connected"; break;
        case kBadKey: s.words = "Key not accepted"; break;
        case kNoCredit: s.words = "No credit left"; break;
        case kUnreachable: s.words = "Can't be reached"; break;
        case kBusy: s.words = "Too many requests"; break;
        case kDown: s.words = "Service unavailable"; break;
        default: s.words = "Error " + std::to_string(gLinkCode.load()); break;
    }
    return s;
}

void models(std::vector<Model>& out) {
    out.clear();
    for (const auto& m : {std::pair<const char*, const char*>{"s3-pro", "S3 Pro (the newest, 68 languages)"},
                          {"s3-pro-free", "S3 Pro Free (the same model at no charge, within Fish Audio's fair-use limits)"},
                          {"s2.1-pro", "S2.1 Pro (83 languages)"}, {"s2-pro", "S2 Pro"},
                          {"drama-3", "Drama 3 (acted lines; over three times the price)"}}) {
        Model x;
        x.id = m.first;
        x.name = m.second;
        x.textToSpeech = true;
        out.push_back(x);
    }
}

bool voices(Http& http, std::vector<Voice>& out, std::string& err) {
    out.clear();
    // The account's own first (cloned or designed on fish.audio), then Fish Audio's most used public ones.
    for (const char* which : {"self=true&page_size=100", "page_size=40&sort_by=task_count"}) {
        HttpRequest r;
        r.url = std::string(kBase) + "/model?" + which;
        r.timeoutSec = 20;
        std::string body;
        if (!call(http, r, body, err)) return !out.empty();  // (the public list failing doesn't lose the account's own)
        const json j = json::parse(body, nullptr, false);
        if (!j.is_object() || !j.contains("items") || !j["items"].is_array()) continue;
        const bool mine = std::strncmp(which, "self", 4) == 0;
        for (const json& it : j["items"]) {
            if (!it.is_object() || it.value("type", "tts") != "tts" || it.value("state", "trained") != "trained") continue;
            Voice v;
            v.id = it.value("_id", "");
            v.name = it.value("title", "");
            v.category = mine ? "yours" : "Fish Audio";
            if (it.contains("samples") && it["samples"].is_array() && !it["samples"].empty() && it["samples"][0].is_object())
                v.previewUrl = it["samples"][0].value("audio", "");
            if (v.id.empty() || v.name.empty()) continue;
            if (std::any_of(out.begin(), out.end(), [&](const Voice& o) { return o.id == v.id; })) continue;
            out.push_back(v);
        }
    }
    err.clear();
    return true;
}

double speakDollars(const std::string& modelId, size_t textBytes) {
    if (modelId == "s3-pro-free") return 0.0;
    return double(textBytes) * (modelId == "drama-3" ? 50.0 : 15.0) / 1e6;
}
double hearDollars(double seconds) { return seconds * 0.36 / 3600.0; }

bool speak(Http& http, int useFeature, const std::string& voiceId, const std::string& modelId, const VoiceSettings& vs, const std::string& text,
           const std::string& languageCode, const AudioSink& sink, std::string& err, const std::string& outputFormat) {
    // Fish Audio makes 16-bit sound at these rates; anything else asked for is made from 44100 as it arrives.
    const int want = outputFormat.rfind("pcm_", 0) == 0 ? std::max(8000, std::atoi(outputFormat.c_str() + 4)) : 44100;
    const bool made = want == 8000 || want == 16000 || want == 24000 || want == 32000 || want == 44100;
    const int rate = made ? want : 44100;
    std::string model = modelId;
    const bool s3 = model == "s3-pro" || model == "s3-pro-free";
    if (!s3 && model != "s2.1-pro" && model != "s2-pro" && model != "drama-3") model = "s3-pro";
    // (S3 Pro names its usual speed "balanced"; the models before it call theirs "normal".)
    json req = {{"text", text}, {"format", "pcm"}, {"sample_rate", rate}, {"latency", s3 ? "balanced" : "normal"}, {"normalize", true}};
    if (!voiceId.empty()) req["reference_id"] = voiceId;
    if (std::fabs(vs.speed - 1.f) > 0.01f) req["prosody"] = {{"speed", std::max(0.5f, std::min(2.f, vs.speed))}, {"volume", 0}};
    // The language is only for how numbers and dates are read out; a code it has no rules for is skipped by it.
    const std::string lang = languageCode.substr(0, 35);
    if (!lang.empty() && std::all_of(lang.begin(), lang.end(), [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_'; })) req["language"] = lang;
    const std::string payload = req.dump();

    // The sound arrives in pieces of any size: whole samples go on, at the rate that was asked for.
    std::string odd;        // half a sample left over from the last piece
    double at = 0;          // where the next sample to make falls, in samples of what arrives
    int16_t before = 0;     // the last sample of the piece before
    const ByteSink through = [&](const char* data, size_t n) {
        if (made) { sink(data, n); return; }
        odd.append(data, n);
        const size_t count = odd.size() / 2;
        if (!count) return;
        std::vector<int16_t> in(count);
        std::memcpy(in.data(), odd.data(), count * 2);
        odd.erase(0, count * 2);
        std::vector<int16_t> out;
        const double step = double(rate) / double(want);
        // `at` counts from -1 (the sample before this piece) to count-1.
        for (; at < double(count) - 1.0; at += step) {
            const double floorAt = std::floor(at);
            const long k = long(floorAt);
            const double a = k < 0 ? double(before) : double(in[size_t(k)]);
            const double b = double(in[size_t(std::min<long>(long(count) - 1, k + 1))]);
            out.push_back(int16_t(a + (b - a) * (at - floorAt)));
        }
        at -= double(count);
        before = in.back();
        if (!out.empty()) sink(reinterpret_cast<const char*>(out.data()), out.size() * 2);
    };
    HttpRequest r;
    r.url = std::string(kBase) + "/v1/tts";
    r.headers.push_back("Content-Type: application/json");
    r.headers.push_back("model: " + model);
    r.body = &payload;
    r.sink = &through;
    r.timeoutSec = 60;
    std::string body;
    if (!call(http, r, body, err)) return false;
    UseAmount a;  // for the Usage page: billed by the bytes of text
    a.requests = 1;
    a.letters = (long long)utf8Count(text);
    a.dollars = speakDollars(model, text.size());
    countUse(kUseFish, useFeature, a);
    return true;
}

bool hear(Http& http, int useFeature, const std::vector<int16_t>& pcm, const std::string& languageCode, bool apart, bool events, Transcript& out,
          std::vector<HeardToken>* tokens, std::string& err) {
    out = Transcript();
    if (tokens) tokens->clear();
    if (pcm.size() < 16000 / 10) return true;  // under a tenth of a second: nothing to hear (and Fish Audio refuses it)
    const bool times = tokens != nullptr || apart;
    std::vector<HttpPart> parts;
    parts.push_back({"audio", makeWav(pcm, 16000), "audio.wav", "audio/wav"});
    std::string lang = languageCode.substr(0, languageCode.find('-'));
    for (char& c : lang) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (lang.size() == 2) parts.push_back({"language", lang, "", ""});
    parts.push_back({"ignore_timestamps", times ? "false" : "true", "", ""});
    parts.push_back({"tag_audio_events", events || tokens ? "true" : "false", "", ""});
    parts.push_back({"diarize", apart ? "true" : "false", "", ""});
    HttpRequest r;
    r.url = std::string(kBase) + "/v1/asr";
    r.headers.push_back("model: transcribe-1-pro");
    r.parts = &parts;
    r.timeoutSec = 30;
    std::string body;
    if (!call(http, r, body, err)) return false;
    const json j = json::parse(body, nullptr, false);
    if (!j.is_object()) { err = "Fish Audio's answer couldn't be read"; return false; }
    {
        UseAmount a;  // billed by the length of the sound
        a.requests = 1;
        a.audioMs = (long long)(double(pcm.size()) / 16.0);
        a.dollars = hearDollars(std::ceil(double(pcm.size()) / 16000.0));
        countUse(kUseFish, useFeature, a);
    }
    out.language = j.value("language_code", "");
    // The text has "<|speaker:0|>" where the voice changes and sounds in brackets ("[laughter]"): the first come
    // out, the second are taken as sounds (and left out of the words unless they were asked for).
    const std::string raw = j.value("text", "");
    std::string clean;
    for (size_t i = 0; i < raw.size();) {
        if (raw.compare(i, 10, "<|speaker:") == 0) {
            const size_t end = raw.find("|>", i);
            if (end != std::string::npos) { i = end + 2; continue; }
        }
        if (raw[i] == '[') {
            const size_t end = raw.find(']', i);
            if (end != std::string::npos && end - i < 40) {
                out.events.push_back(raw.substr(i + 1, end - i - 1));
                if (events) clean += raw.substr(i, end - i + 1);
                i = end + 1;
                continue;
            }
        }
        clean += raw[i++];
    }
    // one space at a time, none at the ends
    std::string text;
    for (char c : clean) {
        if (c == ' ' && (text.empty() || text.back() == ' ')) continue;
        text += c;
    }
    while (!text.empty() && text.back() == ' ') text.pop_back();
    out.text = text;
    for (size_t i = 0; i < text.size(); ++i)
        if (text[i] != ' ' && (i == 0 || text[i - 1] == ' ')) ++out.words;

    // Each word with its time.
    std::vector<TurnWord> words;
    if (j.contains("segments") && j["segments"].is_array())
        for (const json& s : j["segments"]) {
            if (!s.is_object()) continue;
            TurnWord w;
            w.text = s.value("text", "");
            w.start = s.value("start", -1.f);
            w.end = s.value("end", -1.f);
            if (!w.text.empty()) words.push_back(w);
        }
    if (tokens) {
        if (words.empty()) {
            if (!text.empty()) tokens->push_back({text, kTokWord, -1.f, -1.f});
        } else {
            for (size_t k = 0; k < words.size(); ++k) {
                const bool sound = words[k].text.size() > 2 && words[k].text.front() == '[' && words[k].text.back() == ']';
                tokens->push_back({words[k].text, sound ? kTokSound : kTokWord, words[k].start, words[k].end});
                // Words of languages written with spaces get one between them (Chinese and Japanese come a character at a time, without).
                const unsigned char last = static_cast<unsigned char>(words[k].text.back());
                if (k + 1 < words.size() && last < 0x80 && !sound) tokens->push_back({" ", kTokSpace, words[k].end, words[k + 1].start});
            }
            // Sounds the times didn't carry: at the place they stand in the text, as near as that tells.
            const bool carried = std::any_of(tokens->begin(), tokens->end(), [](const HeardToken& t) { return t.kind == kTokSound; });
            if (!carried)
                for (const std::string& e : out.events) tokens->push_back({"[" + e + "]", kTokSound, words.back().end, words.back().end});
        }
    }
    // Who said what.
    int most = 0;
    if (apart && j.contains("speaker_turns") && j["speaker_turns"].is_array())
        for (const json& t : j["speaker_turns"]) {
            if (!t.is_object()) continue;
            SpeakerTurn st;
            const std::string who = t.value("speaker", "speaker:0");
            st.speaker = std::atoi(who.c_str() + std::min(who.size(), who.find(':') == std::string::npos ? who.size() : who.find(':') + 1));
            st.text = t.value("text", "");
            st.start = t.value("start", -1.f);
            st.end = t.value("end", -1.f);
            for (const TurnWord& w : words)
                if (w.start >= st.start - 0.01f && w.start < st.end + 0.01f) st.words.push_back(w);
            most = std::max(most, st.speaker);
            if (!st.text.empty()) out.turns.push_back(st);
        }
    if (out.turns.empty() && !text.empty()) {
        SpeakerTurn st;
        st.text = text;
        st.words = words;
        out.turns.push_back(st);
    }
    out.speakers = most + 1;
    return true;
}

bool credit(Http& http, std::string& dollars, std::string& err) {
    HttpRequest r;
    r.url = std::string(kBase) + "/wallet/self/api-credit";
    r.timeoutSec = 15;
    std::string body;
    if (!call(http, r, body, err)) return false;
    const json j = json::parse(body, nullptr, false);
    if (!j.is_object() || !j.contains("credit")) { err = "Fish Audio's answer couldn't be read"; return false; }
    dollars = j["credit"].is_string() ? j["credit"].get<std::string>() : j["credit"].dump();
    return true;
}

}  // namespace fish
