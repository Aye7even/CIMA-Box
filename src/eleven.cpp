#include "eleven.h"

#include "fish.h"
#include <chrono>
#include <future>
#include "core.h"

#include "applog.h"
#include "usagecount.h"
#include "hear.h"
#include "speak.h"
#include "voicematch.h"
#include "chatter.h"
#include "qwen.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstring>
#include <mutex>
#include <cmath>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace {

const char* kBase = "https://api.elevenlabs.io";

std::string apiError(long code, const std::string& body) {
    std::string msg;
    json j = json::parse(body, nullptr, false);
    if (j.is_object() && j.contains("detail")) {
        const json& d = j["detail"];
        if (d.is_string()) msg = d.get<std::string>();
        else if (d.is_object() && d.contains("message") && d["message"].is_string()) msg = d["message"].get<std::string>();
        else msg = d.dump();
    } else {
        msg = body.substr(0, 300);
    }
    return "ElevenLabs " + std::to_string(code) + ": " + msg;
}

bool contains(const std::string& s, const char* needle) { return s.find(needle) != std::string::npos; }

// Runs one request; true only for HTTP 200.
std::string trimmed(const std::string& s);

bool call(Eleven& api, HttpRequest& r, std::string& body, std::string& err, long* statusOut = nullptr) {
    const std::string key = trimmed(api.apiKey);  // a pasted key often brings a space or line break along
    if (key.empty()) { err = "Add your ElevenLabs API key first"; return false; }
    r.headers.push_back("xi-api-key: " + key);
    long status = 0;
    if (statusOut) *statusOut = 0;
    if (!api.http.perform(r, status, body, err)) return false;
    if (statusOut) *statusOut = status;
    if (status != 200) { err = apiError(status, body); return false; }
    return true;
}

// Speech to text: Scribe v3 (fewer wrong words and better at telling speakers apart than v2, same
// request). An account or plan that doesn't have it yet is noticed once, and v2 is used from then on.
std::atomic<bool> gScribe3{true};
// After a refused request: changes what the service objected to and says whether to try again.
bool sttStepDown(long status, const std::string& body, bool usedV3, bool& rawPcm) {
    if (status != 400 && status != 404 && status != 422) return false;
    std::string low;
    for (char c : body) low += char(std::tolower((unsigned char)c));
    const bool aboutModel = low.find("model") != std::string::npos;
    if (usedV3 && (aboutModel || !rawPcm)) {
        if (gScribe3.exchange(false)) logLine("Speech to text: Scribe v3 was refused for this account, using Scribe v2.");
        return true;
    }
    if (rawPcm) {
        rawPcm = false;  // not accepted for this account or model: a WAV file from now on
        return true;
    }
    return false;
}

std::string str(const json& j, const char* key) {
    return j.is_object() && j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : std::string();
}

std::string trimmed(const std::string& s) {
    const char* ws = " \t\r\n";
    const size_t a = s.find_first_not_of(ws), b = s.find_last_not_of(ws);
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

}  // namespace

void Eleven::warm() {
    if (fishOnly()) return;  // (Fish Audio's connection opens with the first request)
    if (apiKey.empty()) return;
    // Both connections at once. One that doesn't answer in 3 s is dropped, and the real request
    // opens a new one instead of waiting on it.
    auto one = [this](Http& h) {
        if (h.idleSeconds() < 15.0) return;  // connection is still fresh
        HttpRequest r;
        r.url = std::string(kBase) + "/v1/models";
        r.headers.push_back("xi-api-key: " + apiKey);
        r.headOnly = true;
        r.timeoutSec = 3;
        long status = 0;
        std::string body, err;
        h.perform(r, status, body, err);  // the result doesn't matter, only the open connection
    };
    auto spare = std::async(std::launch::async, [&] { one(spare_); });
    one(http);
    spare.get();
}

bool Eleven::listVoices(std::vector<Voice>& out, std::string& err) {
    if (fishOnly()) return fish::voices(http, out, err);
    HttpRequest r;
    r.url = std::string(kBase) + "/v1/voices";
    r.timeoutSec = 20;
    std::string body;
    if (!call(*this, r, body, err)) return false;
    json j = json::parse(body, nullptr, false);
    if (!j.is_object() || !j.contains("voices") || !j["voices"].is_array()) { err = "Unexpected /v1/voices response"; return false; }
    out.clear();
    for (const json& v : j["voices"]) {  // read leniently: one odd voice mustn't stop the whole list
        Voice x;
        x.id = str(v, "voice_id");
        x.name = str(v, "name");
        if (x.name.empty()) x.name = x.id;
        x.category = str(v, "category");
        x.previewUrl = str(v, "preview_url");
        if (!x.id.empty()) out.push_back(std::move(x));
    }
    return true;
}

bool Eleven::listModels(std::vector<Model>& out, std::string& err) {
    if (fishOnly()) {
        fish::models(out);
        return true;
    }
    HttpRequest r;
    r.url = std::string(kBase) + "/v1/models";
    r.timeoutSec = 20;
    std::string body;
    if (!call(*this, r, body, err)) return false;
    json j = json::parse(body, nullptr, false);
    if (!j.is_array()) { err = "Unexpected /v1/models response"; return false; }
    out.clear();
    auto flag = [](const json& m, const char* k) { return m.contains(k) && m[k].is_boolean() && m[k].get<bool>(); };
    for (const json& m : j) {
        Model x;
        x.id = str(m, "model_id");
        x.name = str(m, "name");
        if (x.name.empty()) x.name = x.id;
        x.voiceConversion = flag(m, "can_do_voice_conversion");
        x.textToSpeech = flag(m, "can_do_text_to_speech");
        if (!x.id.empty()) out.push_back(std::move(x));
    }
    return true;
}

namespace {
std::atomic<bool> gLocalOnly{false};
const char* const kNoHearing = "Local Voice: hearing isn't set up. Open \"Local Voice\" and download it, or switch to ElevenLabs.";
}  // namespace
void setLocalOnly(bool on) { gLocalOnly = on; }
bool localOnly() { return gLocalOnly; }

namespace {
std::mutex gServerMtx;
std::string gServerUrl, gServerModel, gServerVoice;

// The sound in a WAV file as 16-bit mono at `rate`. Plain 16-bit and float files, any number of channels.
bool wavTo(const std::string& wav, int rate, std::vector<int16_t>& out) {
    if (wav.size() < 44 || wav.compare(0, 4, "RIFF") != 0 || wav.compare(8, 4, "WAVE") != 0) return false;
    auto u16 = [&](size_t at) { return uint32_t(uint8_t(wav[at])) | uint32_t(uint8_t(wav[at + 1])) << 8; };
    auto u32 = [&](size_t at) { return u16(at) | u16(at + 2) << 16; };
    uint32_t format = 0, channels = 0, bits = 0, inRate = 0;
    for (size_t at = 12; at + 8 <= wav.size();) {
        uint32_t size = u32(at + 4);
        const size_t body = at + 8;
        if (wav.compare(at, 4, "fmt ") == 0 && body + 16 <= wav.size()) {
            format = u16(body);
            channels = u16(body + 2);
            inRate = u32(body + 4);
            bits = u16(body + 14);
            if (format == 0xFFFE && body + 26 <= wav.size()) format = u16(body + 24);
        } else if (wav.compare(at, 4, "data") == 0) {
            if (!channels || inRate < 8000 || !((format == 1 && bits == 16) || (format == 3 && bits == 32))) return false;
            size = std::min<uint32_t>(size, uint32_t(wav.size() - body));  // a server that streams writes the size as "unknown"
            const size_t frame = size_t(bits / 8) * channels, frames = size / frame;
            std::vector<float> mono(frames);
            for (size_t f = 0; f < frames; ++f) {
                double sum = 0;
                for (uint32_t ch = 0; ch < channels; ++ch) {
                    const size_t p = body + f * frame + ch * (bits / 8);
                    if (format == 3) { float v; std::memcpy(&v, wav.data() + p, 4); sum += v; }
                    else sum += double(int16_t(u16(p))) / 32768.0;
                }
                mono[f] = float(sum / channels);
            }
            out.resize(size_t(double(frames) * rate / inRate));
            for (size_t k = 0; k < out.size(); ++k) {
                const double pos = double(k) * inRate / rate;
                const size_t i0 = std::min(frames - 1, size_t(pos)), i1 = std::min(frames - 1, i0 + 1);
                const float v = mono[i0] + (mono[i1] - mono[i0]) * float(pos - double(i0));
                out[k] = int16_t(std::max(-1.f, std::min(1.f, v)) * 32767.f);
            }
            return frames > 0;
        }
        at = body + size + (size & 1);
    }
    return false;
}
}  // namespace

void setLocalVoiceServer(const std::string& url, const std::string& model, const std::string& voice) {
    std::lock_guard<std::mutex> lk(gServerMtx);
    gServerUrl = url;
    gServerModel = model;
    gServerVoice = voice;
}
bool localVoiceServer() {
    std::lock_guard<std::mutex> lk(gServerMtx);
    return !gServerUrl.empty();
}

bool Eleven::speechToSpeech(const std::string& voiceId, const std::string& modelId, const VoiceSettings& vs,
                            bool removeNoise, const std::vector<int16_t>& pcm, const AudioSink& sink, std::string& err,
                            const std::string& outputFormat, const std::vector<int16_t>* fullPcm, int fullRate) {
    if (fishOnly()) {  // Fish Audio has no voice changer, and nothing goes to ElevenLabs instead
        err = "Fish Audio has no voice changer. Use Translate or Re-speak, or switch to ElevenLabs for Changer";
        return false;
    }
    if (gLocalOnly) {
        // Local Voice: your phrase, remade in the voice of the recording that's picked (voicematch.h). Nothing is uploaded.
        VoiceMatch* vm = voiceMatchEngine();
        if (!vm || !vm->ready()) { err = "Local Voice: the voice changer needs a recording to change your voice into. Pick one of your recordings as the voice."; return false; }
        const std::vector<int16_t>& in = fullPcm && fullRate > 0 && !fullPcm->empty() ? *fullPcm : pcm;
        const int inRate = &in == &pcm ? 16000 : fullRate;
        std::vector<float> mine(in.size()), changed;
        for (size_t k = 0; k < in.size(); ++k) mine[k] = float(in[k]) / 32768.f;
        if (!vm->convert(mine.data(), mine.size(), inRate, 200, changed)) { err = "Local Voice couldn't change that phrase (it may be too short)"; return false; }  // 200: "my own voice", learned from the first phrase
        const int rate = outputFormat.rfind("pcm_", 0) == 0 ? std::max(8000, std::atoi(outputFormat.c_str() + 4)) : 0;
        if (!rate) { err = "Local Voice: the sound format isn't one it makes"; return false; }
        std::vector<int16_t> out(size_t(double(changed.size()) * rate / VoiceMatch::kRate));
        for (size_t k = 0; k < out.size(); ++k) {
            const double at = double(k) * VoiceMatch::kRate / rate;
            const size_t i0 = std::min(changed.size() - 1, size_t(at)), i1 = std::min(changed.size() - 1, i0 + 1);
            const float v = changed[i0] + (changed[i1] - changed[i0]) * float(at - double(i0));
            out[k] = int16_t(std::max(-1.f, std::min(1.f, v)) * 32767.f);
        }
        if (!out.empty()) sink(reinterpret_cast<const char*>(out.data()), out.size() * sizeof(int16_t));
        return true;
    }
    json settings = {{"stability", vs.stability}, {"similarity_boost", vs.similarity},
                     {"style", vs.style}, {"use_speaker_boost", vs.speakerBoost}};
    std::vector<HttpPart> parts;
    if (fullPcm && fullRate > 0 && !fullPcm->empty()) {
        // Full-quality WAV: three times the upload of 16 kHz, but nothing of your voice is cut off.
        parts.push_back({"audio", makeWav(*fullPcm, fullRate), "audio.wav", "audio/wav"});
    } else {
        std::string raw(reinterpret_cast<const char*>(pcm.data()), pcm.size() * sizeof(int16_t));  // little-endian hosts
        parts.push_back({"audio", std::move(raw), "audio.pcm", "application/octet-stream"});
        parts.push_back({"file_format", "pcm_s16le_16", "", ""});  // raw 16 kHz mono input = smallest upload
    }
    parts.push_back({"model_id", modelId, "", ""});
    if (changerV2(modelId)) {  // the older models refuse these, and each one is refused in the wrong mode
        auto amount = [](float v) { return json(std::lround(v * 100.f) / 100.0).dump(); };
        if (vs.changerExpressive) {
            parts.push_back({"voice_changer_mode", "singing", "", ""});
            if (std::lround(vs.changerPitch) != 0) parts.push_back({"pitch_shift_semitones", std::to_string(std::lround(vs.changerPitch)), "", ""});
        } else {
            if (vs.changerMelody > 0.f) parts.push_back({"melody_strength", amount(vs.changerMelody), "", ""});
            if (vs.changerCadence > 0.f) parts.push_back({"cadence_strength", amount(vs.changerCadence), "", ""});
            if (!vs.changerAccent.empty()) parts.push_back({"target_accent", vs.changerAccent, "", ""});
            if (vs.changerAccentStrength > 0.f) parts.push_back({"accent_strength", amount(vs.changerAccentStrength), "", ""});
        }
    }
    parts.push_back({"voice_settings", settings.dump(), "", ""});
    parts.push_back({"remove_background_noise", removeNoise ? "true" : "false", "", ""});
    HttpRequest r;
    r.url = std::string(kBase) + "/v1/speech-to-speech/" + voiceId + "/stream?output_format=" + outputFormat;
    r.parts = &parts;
    r.sink = &sink;
    std::string body;
    if (!call(*this, r, body, err)) return false;
    UseAmount a;  // for the Usage page
    a.requests = 1;
    a.audioMs = (long long)pcm.size() / 16;
    countUse(kUseEleven, kUseChanger, a);
    return true;
}

// What is uploaded to be written down. The speech services charge by the second, the quiet at the end included:
// a phrase arrives with up to 0.4 s of it, and a clip needs a little quiet after its last word or that word tends
// to be lost. So the quiet is cut back to where the sound stops, and 0.3 s is left in all.
static std::vector<int16_t> forUpload(const std::vector<int16_t>& pcm) {
    int peak = 0;
    for (const int16_t v : pcm) peak = std::max(peak, std::abs(int(v)));
    const int quiet = std::max(120, peak / 50);  // 34 dB under the loudest moment: soft word endings stay
    size_t end = pcm.size();
    while (end > 0 && std::abs(int(pcm[end - 1])) < quiet) --end;
    if (end == 0) end = pcm.size();  // nothing stands out: left as it is
    std::vector<int16_t> out(pcm.begin(), pcm.begin() + long(std::min(pcm.size(), end + size_t(16000) * 12 / 100)));
    out.resize(out.size() + size_t(16000) * 18 / 100, 0);
    return out;
}

bool Eleven::transcribe(const std::vector<int16_t>& pcm, const std::string& languageCode, std::string& text,
                        std::string& detectedLanguage, std::string& err, std::vector<HeardToken>* tokens) {
    const bool viaFish = service < 0 ? fishOnly() : service == 2, viaLocal = service < 0 ? gLocalOnly.load() : service == 1;
    if (viaFish) {
        Transcript t;
        if (!fish::hear(http, useFeature, forUpload(pcm), languageCode, false, false, t, tokens, err)) return false;
        text = t.text;
        detectedLanguage = t.language;
        return true;
    }
    if (viaLocal) {  // Local Voice: words only, no laughs or sighs, and nothing uploaded
        if (tokens) tokens->clear();
        Hear* h = hearEngine();
        if (!h || !h->ready()) { err = kNoHearing; return false; }
        return h->transcribe(pcm, languageCode, text, detectedLanguage, err);
    }
    const std::vector<int16_t> padded = forUpload(pcm);
    const std::string key = trimmed(apiKey);
    if (key.empty()) { err = "Add your ElevenLabs API key first"; return false; }
    std::string body;
    for (int attempt = 0;; ++attempt) {
        std::vector<HttpPart> parts;
        if (rawPcmUpload_) {
            // Raw 16 kHz mono PCM: ElevenLabs answers sooner than for a WAV file (no decoding step).
            std::string raw(reinterpret_cast<const char*>(padded.data()), padded.size() * sizeof(int16_t));
            parts.push_back({"file", std::move(raw), "audio.pcm", "application/octet-stream"});
            parts.push_back({"file_format", "pcm_s16le_16", "", ""});
        } else {
            parts.push_back({"file", makeWav(padded, 16000), "audio.wav", "audio/wav"});
        }
        const bool usedV3 = gScribe3;
        parts.push_back({"model_id", usedV3 ? "scribe_v3" : "scribe_v2", "", ""});
        parts.push_back({"tag_audio_events", tokens ? "true" : "false", "", ""});
        if (!languageCode.empty()) parts.push_back({"language_code", languageCode, "", ""});
        HttpRequest r;
        r.url = std::string(kBase) + "/v1/speech-to-text";
        r.parts = &parts;
        r.headers.push_back("xi-api-key: " + key);
        r.timeoutSec = 20;  // a phrase is a few seconds of audio: anything near this is stuck, not working
        // If no answer has come four seconds after the audio was sent, the connection is taken to be stuck and a
        // second copy goes out on the other one. (Not sooner: an answer that is merely slow still comes, and
        // two copies that both arrive are both paid for.)
        const int wait = std::max(4000, sttWaitMs_ * 3);
        std::string bodies[2], errs[2];
        long statuses[2] = {0, 0};
        int answered[2] = {0, 0};
        const int winner = sendWithSpare(
            http, spare_, wait,
            [&](Http& h, int i) {
                const bool ok = h.perform(r, statuses[i], bodies[i], errs[i]) && statuses[i] == 200;
                const long long sent = h.sentAtMs.load();
                if (ok && sent > 0)
                    answered[i] = int(std::chrono::duration_cast<std::chrono::milliseconds>(
                                          std::chrono::steady_clock::now().time_since_epoch()).count() - sent);
                return ok;
            },
            // A refusal (bad key, no credits, a setting it doesn't take) would be refused again.
            [&] { return !(statuses[0] >= 400 && statuses[0] < 500 && statuses[0] != 429); });
        if (winner >= 0) {
            body.swap(bodies[winner]);
            if (answered[winner] > 0) {
                const int took = std::min(answered[winner], 4000);
                sttWaitMs_ = sttWaitMs_ > 0 ? (sttWaitMs_ * 3 + took) / 4 : took;
            }
            break;
        }
        if (attempt < 3 && sttStepDown(statuses[0], bodies[0], usedV3, rawPcmUpload_)) continue;
        err = statuses[0] != 0 && statuses[0] != 200 ? apiError(statuses[0], bodies[0]) : errs[0];
        return false;
    }
    {   // for the Usage page (billed by the length of the sound, the padding included)
        UseAmount a;
        a.requests = 1;
        a.audioMs = (long long)padded.size() / 16;
        countUse(kUseEleven, useFeature, a);
    }
    json j = json::parse(body, nullptr, false);
    if (!j.is_object() || !j.contains("text") || !j["text"].is_string()) { err = "Unexpected speech-to-text response"; return false; }
    text = j["text"].get<std::string>();
    detectedLanguage = str(j, "language_code");
    if (tokens) {
        tokens->clear();
        if (j.contains("words") && j["words"].is_array()) {
            std::string words;
            for (const json& w : j["words"]) {
                const std::string type = str(w, "type"), t = str(w, "text");
                if (t.empty()) continue;
                HeardToken tk;
                tk.text = t;
                tk.kind = type == "audio_event" ? kTokSound : type == "spacing" ? kTokSpace : kTokWord;
                if (w.contains("start") && w["start"].is_number()) tk.start = w["start"].get<float>();
                if (w.contains("end") && w["end"].is_number()) tk.end = w["end"].get<float>();
                if (tk.kind != kTokSound) words += t;
                tokens->push_back(std::move(tk));
            }
            std::string single;  // a removed sound leaves two spaces behind
            for (char c : words)
                if (!(c == ' ' && !single.empty() && single.back() == ' ')) single += c;
            text = trimmed(single);  // the plain "text" field has the sounds written into it
        } else {
            tokens->push_back({text, kTokWord, -1.f, -1.f});
        }
    }
    return true;
}

bool Eleven::transcribeTurns(const std::vector<int16_t>& pcm, const std::string& languageCode, bool tellSpeakersApart,
                             Transcript& out, std::string& err, bool events, bool labels) {
    const bool viaFish = service < 0 ? fishOnly() : service == 2, viaLocal = service < 0 ? gLocalOnly.load() : service == 1;
    if (viaFish) return fish::hear(http, useFeature, forUpload(pcm), languageCode, tellSpeakersApart, events || labels, out, nullptr, err);
    out = Transcript();
    if (viaLocal) {  // Local Voice: everything as one voice, and nothing uploaded
        Hear* h = hearEngine();
        if (!h || !h->ready()) { err = kNoHearing; return false; }
        std::vector<HearTurn> turns;
        if (tellSpeakersApart && h->canTellApart() && h->transcribeTurns(pcm, languageCode, turns, out.language, err)) {
            int most = 0;
            for (const HearTurn& t : turns) {
                SpeakerTurn st;
                st.speaker = t.speaker;
                st.text = t.text;
                st.start = t.start;
                st.end = t.end;
                out.turns.push_back(st);
                out.text += (out.text.empty() ? "" : " ") + t.text;
                most = std::max(most, t.speaker);
            }
            out.speakers = most + 1;
            return true;
        }
        err.clear();
        if (!h->transcribe(pcm, languageCode, out.text, out.language, err)) return false;
        if (!out.text.empty()) out.turns.push_back({0, out.text});
        return true;
    }
    const std::vector<int16_t> padded = forUpload(pcm);

    std::string body;
    for (int attempt = 0;; ++attempt) {
        std::vector<HttpPart> parts;
        if (rawPcmUpload_) {
            // Raw 16 kHz mono PCM skips the decoding step on their side.
            std::string raw(reinterpret_cast<const char*>(padded.data()), padded.size() * sizeof(int16_t));
            parts.push_back({"file", std::move(raw), "audio.pcm", "application/octet-stream"});
            parts.push_back({"file_format", "pcm_s16le_16", "", ""});
        } else {
            parts.push_back({"file", makeWav(padded, 16000), "audio.wav", "audio/wav"});
        }
        const bool usedV3 = gScribe3;
        parts.push_back({"model_id", usedV3 ? "scribe_v3" : "scribe_v2", "", ""});
        parts.push_back({"tag_audio_events", events ? "true" : "false", "", ""});
        parts.push_back({"diarize", tellSpeakersApart ? "true" : "false", "", ""});
        if (!languageCode.empty()) parts.push_back({"language_code", languageCode, "", ""});
        HttpRequest r;
        r.url = std::string(kBase) + "/v1/speech-to-text";
        r.parts = &parts;
        r.timeoutSec = 30;
        long status = 0;
        if (call(*this, r, body, err, &status)) break;
        if (attempt < 3 && sttStepDown(status, body, usedV3, rawPcmUpload_)) continue;
        return false;
    }
    {   // for the Usage page
        UseAmount a;
        a.requests = 1;
        a.audioMs = (long long)padded.size() / 16;
        countUse(kUseEleven, useFeature, a);
    }

    json j = json::parse(body, nullptr, false);
    if (!j.is_object() || !j.contains("text") || !j["text"].is_string()) { err = "Unexpected speech-to-text response"; return false; }
    out.text = trimmed(j["text"].get<std::string>());
    out.language = str(j, "language_code");
    if (j.contains("language_probability") && j["language_probability"].is_number())
        out.languageSure = j["language_probability"].get<float>();
    // Sounds: "(laughter)" -> "laughter". Without labels they're taken out of the text again.
    auto eventName = [](std::string t) {
        while (!t.empty() && (t.front() == '(' || t.front() == '[' || t.front() == ' ')) t.erase(t.begin());
        while (!t.empty() && (t.back() == ')' || t.back() == ']' || t.back() == ' ')) t.pop_back();
        return t;
    };
    if (j.contains("words") && j["words"].is_array()) {
        std::string clean;
        for (const json& w : j["words"]) {
            const std::string type = str(w, "type"), text = str(w, "text");
            if (type == "audio_event") {
                out.events.push_back(eventName(text));
                if (labels) clean += "[" + eventName(text) + "]";
                continue;
            }
            if (type == "word") ++out.words;
            clean += text;
        }
        if (events) out.text = trimmed(clean);
    }

    if (tellSpeakersApart && j.contains("words") && j["words"].is_array()) {
        std::vector<std::string> ids;  // speaker ids in the order they first speak
        for (const json& w : j["words"]) {
            const std::string type = str(w, "type");
            std::string text = str(w, "text");
            if (type == "audio_event") {
                if (!labels || out.turns.empty()) continue;
                out.turns.back().text += " [" + eventName(text) + "] ";
                continue;
            }
            if (text.empty()) continue;
            if (type == "spacing") {
                if (!out.turns.empty()) {
                    out.turns.back().text += text;
                    if (!out.turns.back().words.empty()) out.turns.back().words.back().text += text;
                }
                continue;
            }
            const std::string id = str(w, "speaker_id");
            int speaker = 0;
            while (speaker < int(ids.size()) && ids[size_t(speaker)] != id) ++speaker;
            if (speaker == int(ids.size())) ids.push_back(id);
            if (out.turns.empty() || out.turns.back().speaker != speaker) out.turns.push_back({speaker, std::string()});
            SpeakerTurn& turn = out.turns.back();
            turn.text += text;
            const float ws = w.contains("start") && w["start"].is_number() ? w["start"].get<float>() : -1.f;
            const float we = w.contains("end") && w["end"].is_number() ? w["end"].get<float>() : -1.f;
            if (ws >= 0 && (turn.start < 0 || ws < turn.start)) turn.start = ws;
            if (we > turn.end) turn.end = we;
            turn.words.push_back({text, ws, we});
        }
        for (SpeakerTurn& t : out.turns) t.text = trimmed(t.text);
        for (size_t i = out.turns.size(); i-- > 0;)
            if (out.turns[i].text.empty()) out.turns.erase(out.turns.begin() + long(i));
        out.speakers = std::max<int>(1, int(ids.size()));
    }
    if (out.turns.empty() && !out.text.empty()) {
        out.turns.push_back({0, out.text});
        out.speakers = 1;
    }
    return true;
}

bool localCloneReady() {
    return (chatterEngine() && chatterEngine()->ready()) || (qwenEngine() && qwenEngine()->ready());
}

bool Eleven::textToSpeech(const std::string& voiceId, const std::string& modelId, const VoiceSettings& vs,
                          const std::string& text, const std::string& languageCode, const AudioSink& sink,
                          std::string& err, const std::string& outputFormat) {
    if (fishOnly()) return fish::speak(http, useFeature, voiceId, modelId, vs, text, languageCode, sink, err, outputFormat);
    // Local Voice, with its own voice: `voiceId` and the voice settings other than speed don't apply.
    // shortcut: only where the language is given (Translate); Re-speak sends none, so Local Voice is Translate only until it passes one.
    if (QwenVoice* q = gLocalOnly ? qwenEngine() : nullptr; q && q->ready()) {
        // Local Voice with Qwen3-TTS: the line in the voice of the recording that's picked, handed on as it is made.
        // A language it doesn't speak goes on to OmniVoice when that is installed.
        if (q->speaks(languageCode)) {
            const int rate = outputFormat.rfind("pcm_", 0) == 0 ? std::max(8000, std::atoi(outputFormat.c_str() + 4)) : 0;
            if (!rate) { err = "Local Voice: the sound format isn't one it makes"; return false; }
            return q->say(text, languageCode, rate, sink, err, http.cancel);
        }
        if (Chatter* other = chatterEngine(); !other || !other->ready()) {
            err = "Qwen3-TTS doesn't speak this language. It speaks Chinese, English, French, German, Italian, Japanese, Korean, Portuguese, Russian and Spanish; "
                  "install OmniVoice on the Local Voice page for the others";
            return false;
        }
    }
    if (Chatter* ch = gLocalOnly ? chatterEngine() : nullptr; ch && ch->ready() && ch->speaks(languageCode)) {
        // Local Voice with OmniVoice: the line in the voice of the recording that's picked. (A language it doesn't read here goes on to the built-in voice.)
        const int rate = outputFormat.rfind("pcm_", 0) == 0 ? std::max(8000, std::atoi(outputFormat.c_str() + 4)) : 0;
        if (!rate) { err = "Local Voice: the sound format isn't one it makes"; return false; }
        std::vector<int16_t> pcm;
        ch->setSpeed(vs.speed);
        if (!ch->say(text, languageCode, rate, pcm, err, http.cancel)) return false;
        if (!pcm.empty()) sink(reinterpret_cast<const char*>(pcm.data()), pcm.size() * sizeof(int16_t));
        return true;
    }
    if (gLocalOnly && localVoiceServer()) {
        std::string url, model, voice;
        {
            std::lock_guard<std::mutex> lk(gServerMtx);
            url = gServerUrl;
            model = gServerModel;
            voice = gServerVoice;
        }
        const int rate = outputFormat.rfind("pcm_", 0) == 0 ? std::max(8000, std::atoi(outputFormat.c_str() + 4)) : 0;
        if (!rate) { err = "Local Voice: the sound format isn't one it makes"; return false; }
        std::string answer;
        long status = 0;
        // With the language first, for the programs that speak several. One that refuses a field it doesn't know gets the line again without it.
        for (int attempt = 0; attempt < 2; ++attempt) {
            json j = {{"model", model.empty() ? std::string("tts-1") : model}, {"input", text}, {"voice", voice}, {"response_format", "wav"}, {"speed", vs.speed}};
            if (attempt == 0 && !languageCode.empty()) j["language"] = languageCode.substr(0, languageCode.find('-'));
            const std::string payload = j.dump();
            HttpRequest r;
            r.url = url;
            r.headers.push_back("Content-Type: application/json");
            r.body = &payload;
            r.timeoutSec = 60;
            answer.clear();
            status = 0;
            if (!http.perform(r, status, answer, err)) {
                if (err != "cancelled") err = "Local Voice couldn't reach your voice program at " + url + ". Is it running?";
                return false;
            }
            if (status == 200 || languageCode.empty() || (status != 400 && status != 422)) break;
        }
        std::vector<int16_t> pcm;
        if (status != 200) { err = "Your voice program answered with an error (" + std::to_string(status) + "): " + answer.substr(0, 160); return false; }
        if (!wavTo(answer, rate, pcm)) { err = "Your voice program didn't send back sound CIMA Box can play (it has to be a WAV file)"; return false; }
        if (!pcm.empty()) sink(reinterpret_cast<const char*>(pcm.data()), pcm.size() * sizeof(int16_t));
        return true;
    }
    if (gLocalOnly) {
        Speak* sp = speakEngine();
        if (!sp || !sp->ready()) { err = "Local Voice: speaking isn't set up. Open \"Local Voice\" and download it, or switch to ElevenLabs."; return false; }
        if (languageCode.empty()) { err = "Local Voice needs to know the language. Set the language you speak or type in, instead of detecting it."; return false; }
        if (!sp->speaks(languageCode)) { err = "Local Voice can't speak this language yet. Pick another one, or switch to ElevenLabs."; return false; }
        std::vector<int16_t> pcm;
        const int rate = outputFormat.rfind("pcm_", 0) == 0 ? std::max(8000, std::atoi(outputFormat.c_str() + 4)) : 0;
        if (!rate) { err = "Local Voice: the sound format isn't one it makes"; return false; }
        if (!sp->say(text, languageCode, vs.speed, rate, pcm, err)) return false;
        if (!pcm.empty()) sink(reinterpret_cast<const char*>(pcm.data()), pcm.size() * sizeof(int16_t));
        return true;
    }
    json settings;
    if (contains(modelId, "v4")) {
        // v4 / v4 Turbo expose only stability and similarity.
        settings = {{"stability", vs.stability}, {"similarity_boost", vs.similarity}};
        // Only v4 takes clone strength (others refuse the request), and only professional clones use it.
        if (vs.setCloneStrength) settings["clone_strength"] = std::max(0.f, std::min(1.f, vs.cloneStrength));
    } else {
        float stability = vs.stability;
        if (contains(modelId, "v3")) stability = std::round(stability * 2.f) / 2.f;  // v3 takes 0 / 0.5 / 1 only
        settings = {{"stability", stability}, {"similarity_boost", vs.similarity}, {"style", vs.style},
                    {"use_speaker_boost", vs.speakerBoost}, {"speed", vs.speed}};
    }
    json req = {{"text", text}, {"model_id", modelId}, {"voice_settings", settings}};
    // Forcing the language helps the v2.5 models pronounce translated text; other models infer it.
    // Tells the model which language the text is in (better pronunciation). Flash/Turbo v2.5 and the
    // v4 family take it; other models reject it.
    if (!languageCode.empty() &&
        (contains(modelId, "flash_v2_5") || contains(modelId, "turbo_v2_5") || contains(modelId, "eleven_v4")))
        req["language_code"] = languageCode;
    const std::string payload = req.dump();
    HttpRequest r;
    r.url = std::string(kBase) + "/v1/text-to-speech/" + voiceId + "/stream?output_format=" + outputFormat;
    r.headers.push_back("Content-Type: application/json");
    r.body = &payload;
    r.sink = &sink;
    std::string body;
    if (!call(*this, r, body, err)) return false;
    UseAmount a;  // for the Usage page: billed by the characters spoken
    a.requests = 1;
    a.letters = (long long)utf8Count(text);
    countUse(kUseEleven, useFeature, a);
    return true;
}
