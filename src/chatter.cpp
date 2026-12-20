#include "chatter.h"

#include "hear.h"
#include "updater.h"
#include "http.h"
#include "third_party/onnxruntime/onnxruntime_c_api.h"  // types only: the library is opened by hand, below

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <random>
#include <thread>
#include <nlohmann/json.hpp>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace fs = std::filesystem;

namespace {

// OmniVoice (k2-fsa): the makers' own model, converted for ONNX Runtime by tools/omnivoice. Three parts: works out
// the speech, reads a voice recording, makes the sound.
const char* const kOmniUrl = "https://github.com/Aye7even/CIMA-Box/releases/download/v3.2.1/cimabox-omnivoice-win-x64.zip";
// The numbers of its speech part are bigger than one file of a release may be (2 GB), so they come in two pieces
// that are put back together here as speech.onnx.data.
const char* const kOmniPieces[2] = {"https://github.com/Aye7even/CIMA-Box/releases/download/v3.2.1/cimabox-omnivoice-speech.part1",
                                    "https://github.com/Aye7even/CIMA-Box/releases/download/v3.2.1/cimabox-omnivoice-speech.part2"};
const char* const kOmniFiles[3] = {"speech.onnx", "listen.onnx", "sound.onnx"};
namespace o {
const int kLayers = 8;        // codes for each moment of sound
const int64_t kBlank = 1024;  // "not decided yet"
const int kMoment = 960;      // samples in a moment: 25 moments a second
// Every line is worked out at one length (the words, the voice recording and the speech to make, padded).
// A graphics card through DirectML only runs the first size it is given fast: 100 ms a step at 384 places, and
// 220 ms at any other size afterwards, shorter ones too. So the size is fixed when the model loads: 384 with
// five seconds of the recording, 640 with ten (more of the voice to go by, and each pass takes longer).
int placesFor(int voiceSeconds) { return voiceSeconds >= 10 ? 640 : 384; }
// The app's language codes that OmniVoice knows under another name. The rest it knows as they are, or not at all
// (then it is told "None", and works the language out from the text).
std::string language(const std::string& l) {
    static const std::map<std::string, std::string> other = {{"ar", "arb"}, {"ne", "npi"}, {"tl", "fil"}, {"cmn", "zh"}, {"iw", "he"}};
    const auto it = other.find(l);
    return it != other.end() ? it->second : l.empty() ? "None" : l;
}
// The sounds it can make in the middle of a line, and the ways the other voices write the same thing.
const char* const kSounds[13] = {"[laughter]", "[sigh]", "[confirmation-en]", "[question-en]", "[question-ah]", "[question-oh]", "[question-ei]",
                                 "[question-yi]", "[surprise-ah]", "[surprise-oh]", "[surprise-wa]", "[surprise-yo]", "[dissatisfaction-hnn]"};
const char* const kAlso[][2] = {{"[laugh]", "[laughter]"}, {"[laughs]", "[laughter]"}, {"[laughing]", "[laughter]"}, {"[chuckle]", "[laughter]"},
                                {"[chuckles]", "[laughter]"}, {"[giggles]", "[laughter]"}, {"[sighs]", "[sigh]"}, {"[gasp]", "[surprise-ah]"},
                                {"[gasps]", "[surprise-ah]"}};
}  // namespace o
// Under a name of its own: the hearing and speaking packs bring a different version of ONNX Runtime as
// "onnxruntime.dll", and Windows hands a library that asks for that name whichever copy is loaded already.
// With both called the same, the hearing model got this one, and the app crashed.
const char* const kLibrary = "onnxruntime-dml.dll";

std::atomic<Chatter*> gEngine{nullptr};

std::string langOf(const std::string& code) { return code.substr(0, code.find('-')); }

bool unzip(const fs::path& zip, const fs::path& into) {
    wchar_t sys[MAX_PATH];
    const UINT n = GetSystemDirectoryW(sys, MAX_PATH);
    const fs::path tar = fs::path(std::wstring(sys, n)) / L"tar.exe";
    std::wstring line = L"\"" + tar.wstring() + L"\" -xf \"" + zip.wstring() + L"\" -C \"" + into.wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(tar.wstring().c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    WaitForSingleObject(pi.hProcess, 900000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0;
}

uint64_t folderBytes(const fs::path& dir) {
    uint64_t total = 0;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec)) total += uint64_t(it->file_size(ec));
    return total;
}

std::vector<float> resampled(const std::vector<float>& in, int from, int to) {
    if (from == to || in.empty()) return in;
    const double step = double(from) / double(to);
    std::vector<float> out(size_t(double(in.size()) / step));
    for (size_t i = 0; i < out.size(); ++i) {
        const double at = double(i) * step;
        const size_t k = std::min(in.size() - 1, size_t(at)), k1 = std::min(in.size() - 1, k + 1);
        out[i] = in[k] + (in[k1] - in[k]) * float(at - double(k));
    }
    return out;
}

// A WAV file as mono sound at -1..1 and its rate. Plain 16-bit and float files; the first half minute.
bool readWav(const fs::path& file, std::vector<float>& mono, int& rate) {
    std::ifstream in(file, std::ios::binary);
    const std::string d((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (d.size() < 44 || d.compare(0, 4, "RIFF") != 0 || d.compare(8, 4, "WAVE") != 0) return false;
    auto u16 = [&](size_t at) { return uint32_t(uint8_t(d[at])) | uint32_t(uint8_t(d[at + 1])) << 8; };
    auto u32 = [&](size_t at) { return u16(at) | u16(at + 2) << 16; };
    uint32_t format = 0, channels = 0, bits = 0;
    rate = 0;
    for (size_t at = 12; at + 8 <= d.size();) {
        const uint32_t size = u32(at + 4);
        const size_t body = at + 8;
        if (d.compare(at, 4, "fmt ") == 0 && body + 16 <= d.size()) {
            format = u16(body);
            channels = u16(body + 2);
            rate = int(u32(body + 4));
            bits = u16(body + 14);
            if (format == 0xFFFE && body + 26 <= d.size()) format = u16(body + 24);
        } else if (d.compare(at, 4, "data") == 0) {
            if (!channels || rate < 8000 || !((format == 1 && bits == 16) || (format == 3 && bits == 32))) return false;
            const size_t frame = size_t(bits / 8) * channels;
            const size_t frames = std::min<size_t>(std::min<size_t>(size, d.size() - body) / frame, size_t(rate) * 30);
            mono.resize(frames);
            for (size_t f = 0; f < frames; ++f) {
                double sum = 0;
                for (uint32_t c = 0; c < channels; ++c) {
                    const size_t p = body + f * frame + c * (bits / 8);
                    if (format == 3) { float v; std::memcpy(&v, d.data() + p, 4); sum += v; }
                    else sum += double(int16_t(u16(p))) / 32768.0;
                }
                mono[f] = float(sum / channels);
            }
            return frames > 0;
        }
        at = body + size + (size & 1);
    }
    return false;
}

// One character of UTF-8 text starting at `at`: its number, and how many bytes it takes.
uint32_t charAt(const std::string& text, size_t at, size_t& len) {
    const unsigned char c = static_cast<unsigned char>(text[at]);
    len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    if (at + len > text.size()) len = 1;
    if (len == 1) return c;
    uint32_t cp = len == 2 ? c & 0x1F : len == 3 ? c & 0x0F : c & 0x07;
    for (size_t k = 1; k < len; ++k) cp = (cp << 6) | (static_cast<unsigned char>(text[at + k]) & 0x3F);
    return cp;
}

// What Unicode says a character is (1 to 5 a letter, 6 to 8 a mark on a letter, 9 to 11 a number, 12 to 14 a
// space, 19 and up punctuation and symbols), from the Unicode library that comes with Windows 10 and 11.
// -1 on a Windows without it; then Windows' older, rougher tables are used below.
int unicodeType(uint32_t cp) {
    using Type = int8_t(__cdecl*)(int32_t);
    static const Type type = [] {
        const HMODULE icu = LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        return icu ? reinterpret_cast<Type>(GetProcAddress(icu, "u_charType")) : nullptr;
    }();
    return type ? type(int32_t(cp)) : -1;
}

// What a character is to Qwen's word list: 0 space, 1 letter (of any writing), 2 number, 3 anything else.
int kindOf(uint32_t cp) {
    if (cp < 0x80) return cp == ' ' || (cp >= 9 && cp <= 13) ? 0 : std::isalpha(int(cp)) ? 1 : std::isdigit(int(cp)) ? 2 : 3;
    if (const int t = unicodeType(cp); t >= 0) return t >= 1 && t <= 5 ? 1 : t >= 9 && t <= 11 ? 2 : (t >= 12 && t <= 14) || cp == 0x85 ? 0 : 3;
    if (cp >= 0x10000) return cp >= 0x20000 && cp < 0x40000 ? 1 : 3;  // the rarer Chinese characters are letters; emoji aren't
    const wchar_t w = wchar_t(cp);
    WORD t1 = 0, t3 = 0;
    GetStringTypeW(CT_CTYPE1, &w, 1, &t1);
    GetStringTypeW(CT_CTYPE3, &w, 1, &t3);
    if (t1 & C1_SPACE) return 0;
    if (t1 & C1_DIGIT) return 2;
    if ((t3 & (C3_NONSPACING | C3_VOWELMARK)) != 0) return 3;  // marks written on or around a letter aren't letters themselves
    return (t1 & C1_ALPHA) ? 1 : 3;
}

// How long a character takes to say, next to a Latin letter (1.0): OmniVoice's makers' own table
// (RuleDurationEstimator), used to work out how much speech a line needs.
double weightOf(uint32_t cp) {
    if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z')) return 1.0;
    if (cp == ' ') return 0.2;
    if (cp == 0x0640) return 0.0;
    if (const int t = unicodeType(cp); t >= 0) {
        if (t >= 6 && t <= 8) return 0.0;
        if (t >= 19) return 0.5;
        if (t >= 12 && t <= 14) return 0.2;
        if (t >= 9 && t <= 11) return 3.5;
    } else if (cp < 0x10000) {
        const wchar_t w = wchar_t(cp);
        WORD t1 = 0, t3 = 0;
        GetStringTypeW(CT_CTYPE1, &w, 1, &t1);
        GetStringTypeW(CT_CTYPE3, &w, 1, &t3);
        if ((t3 & (C3_NONSPACING | C3_VOWELMARK)) != 0) return 0.0;
        if (t1 & C1_SPACE) return 0.2;
        if (t1 & C1_DIGIT) return 3.5;
        if ((t1 & C1_PUNCT) || (t3 & C3_SYMBOL)) return 0.5;
    }
    struct Range { uint32_t end; double weight; };
    static const Range ranges[] = {
        {0x02AF, 1.0}, {0x03FF, 1.0}, {0x052F, 1.0}, {0x058F, 1.0}, {0x05FF, 1.5}, {0x08FF, 1.5}, {0x0DFF, 1.8}, {0x0EFF, 1.5}, {0x0FFF, 1.8}, {0x109F, 1.8},
        {0x10FF, 1.0}, {0x11FF, 2.5}, {0x139F, 3.0}, {0x177F, 1.0}, {0x17FF, 1.8}, {0x18FF, 1.0}, {0x19DF, 1.8}, {0x19FF, 1.8}, {0x1C7F, 1.8}, {0x1CBF, 1.0},
        {0x1CFF, 1.8}, {0x1EFF, 1.0}, {0x309F, 2.2}, {0x30FF, 2.2}, {0x312F, 3.0}, {0x318F, 2.5}, {0x9FFF, 3.0}, {0xA4CF, 3.0}, {0xA7FF, 1.0}, {0xA82F, 1.8},
        {0xA87F, 1.0}, {0xA95F, 1.8}, {0xA97F, 2.5}, {0xA9DF, 1.8}, {0xA9FF, 1.8}, {0xAAFF, 1.8}, {0xAB2F, 3.0}, {0xABBF, 1.0}, {0xABFF, 1.8}, {0xD7AF, 2.5},
        {0xFAFF, 3.0}, {0xFDFF, 1.5}, {0xFE6F, 1.0}, {0xFEFF, 1.5}, {0xFFEF, 1.0}};
    for (const Range& r : ranges)
        if (cp <= r.end) return r.weight;
    return cp > 0x20000 ? 3.0 : 1.0;
}
double weightOf(const std::string& text) {
    double sum = 0;
    for (size_t at = 0, len = 1; at < text.size(); at += len) sum += weightOf(charAt(text, at, len));
    return sum;
}

// A recording at 24 kHz as the same sound at 16 kHz (two samples for every three), without the ringing a plain
// skip would add: each new sample is a weighted sum of the old ones around it.
std::vector<float> downTo16k(const std::vector<float>& in) {
    const int half = 24;
    const double cut = 0.31;  // of the old rate: just under the 8 kHz the new rate can hold
    std::vector<float> out(in.size() * 2 / 3);
    for (size_t m = 0; m < out.size(); ++m) {
        const double t = double(m) * 1.5;
        const long mid = long(t);
        double sum = 0;
        for (long k = mid - half + 1; k <= mid + half; ++k) {
            if (k < 0 || k >= long(in.size())) continue;
            const double x = t - double(k);
            const double sinc = std::fabs(x) < 1e-9 ? 1.0 : std::sin(2 * 3.14159265358979 * cut * x) / (2 * 3.14159265358979 * cut * x);
            sum += double(in[size_t(k)]) * 2 * cut * sinc * (0.5 + 0.5 * std::cos(3.14159265358979 * x / half));
        }
        out[m] = float(sum);
    }
    return out;
}

// ---- text to the model's numbers. OmniVoice's word list is Qwen's: 151,000 pieces of words, and which pairs of
// pieces join into a longer one.
struct Words {
    std::map<std::string, int64_t> id;
    std::map<std::pair<std::string, std::string>, int> rank;  // which pairs join, the earlier first
    int64_t unknown = 1;

    // One run of letters (or of punctuation), joined pair by pair the way the list says.
    void piece(const std::string& run, std::vector<int64_t>& out) const {
        std::vector<std::string> parts;
        for (size_t i = 0; i < run.size();) {  // one character each, whatever its length in bytes
            size_t n = 1;
            const unsigned char c = static_cast<unsigned char>(run[i]);
            if (c >= 0xF0) n = 4; else if (c >= 0xE0) n = 3; else if (c >= 0xC0) n = 2;
            parts.push_back(run.substr(i, n));
            i += n;
        }
        for (;;) {
            int best = INT_MAX;
            size_t at = 0;
            for (size_t i = 0; i + 1 < parts.size(); ++i) {
                const auto it = rank.find({parts[i], parts[i + 1]});
                if (it != rank.end() && it->second < best) { best = it->second; at = i; }
            }
            if (best == INT_MAX) break;
            parts[at] += parts[at + 1];
            parts.erase(parts.begin() + long(at) + 1);
        }
        for (const std::string& p : parts) {
            const auto it = id.find(p);
            out.push_back(it != id.end() ? it->second : unknown);
        }
    }

    // Its two files: every piece with its number (vocab.json), and the pairs that join (merges.txt).
    bool loadPair(const fs::path& vocab, const fs::path& merges) {
        std::ifstream v(vocab);
        const nlohmann::json j = nlohmann::json::parse(v, nullptr, false);
        if (j.is_discarded()) return false;
        for (auto it = j.begin(); it != j.end(); ++it) id[it.key()] = it.value().get<int64_t>();
        std::ifstream m(merges);
        std::string line;
        int n = 0;
        while (std::getline(m, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const size_t sp = line.find(' ');
            if (line.empty() || line.rfind("#version", 0) == 0 || sp == std::string::npos) continue;
            rank[{line.substr(0, sp), line.substr(sp + 1)}] = n++;
        }
        return !id.empty() && n > 0;
    }

    // Qwen's word list (OmniVoice's): the text is cut the way its makers' cutter does, in this order of preference:
    // 's 't 're 've 'm 'll 'd; a run of letters with at most one other character in front of it; one number; a run
    // of anything else with at most one space in front; spaces. Then each piece's bytes are joined pair by pair.
    std::vector<int64_t> encodeQwen(const std::string& text) const {
        std::vector<int64_t> out;
        struct Ch { size_t at, len; int kind; bool newline; };
        std::vector<Ch> cs;
        for (size_t at = 0, len = 1; at < text.size(); at += len) {
            const uint32_t cp = charAt(text, at, len);
            cs.push_back({at, len, kindOf(cp), cp == '\n' || cp == '\r'});
        }
        const size_t n = cs.size();
        auto emit = [&](size_t a, size_t b) {
            std::string shown;
            for (size_t k = cs[a].at; k < cs[b - 1].at + cs[b - 1].len; ++k) {
                const unsigned char c = static_cast<unsigned char>(text[k]);
                const uint32_t cp = (c >= 33 && c <= 126) || (c >= 161 && c != 173) ? c : c <= 32 ? 256u + c : c == 173 ? 323u : 162u + c;
                if (cp < 0x80) shown += char(cp);
                else { shown += char(0xC0 | (cp >> 6)); shown += char(0x80 | (cp & 0x3F)); }
            }
            piece(shown, out);
        };
        for (size_t i = 0; i < n;) {
            size_t j = i;
            if (text[cs[i].at] == '\'') {
                for (const char* tail : {"s", "t", "re", "ve", "m", "ll", "d"}) {
                    const size_t tl = std::strlen(tail);
                    bool same = i + tl < n;
                    for (size_t k = 0; same && k < tl; ++k) same = i + 1 + k < n && cs[i + 1 + k].len == 1 && std::tolower(static_cast<unsigned char>(text[cs[i + 1 + k].at])) == tail[k];
                    if (same) { j = i + 1 + tl; break; }
                }
            }
            if (j == i) {
                if (cs[i].kind == 1 || (!cs[i].newline && cs[i].kind != 2 && i + 1 < n && cs[i + 1].kind == 1)) {
                    j = cs[i].kind == 1 ? i : i + 1;
                    while (j < n && cs[j].kind == 1) ++j;
                } else if (cs[i].kind == 2) {
                    j = i + 1;
                } else {
                    const size_t k = text[cs[i].at] == ' ' ? i + 1 : i;
                    size_t m = k;
                    while (m < n && cs[m].kind == 3) ++m;
                    if (m > k) {
                        while (m < n && cs[m].newline) ++m;
                        j = m;
                    } else {
                        size_t e = i;
                        while (e < n && cs[e].kind == 0) ++e;  // the whole run of spaces
                        size_t afterNewline = e;
                        while (afterNewline > i && !cs[afterNewline - 1].newline) --afterNewline;
                        j = afterNewline > i ? afterNewline : e == n || e - i == 1 ? e : e - 1;  // the last space goes with the word after it
                    }
                }
            }
            if (j == i) j = i + 1;
            emit(i, j);
            i = j;
        }
        return out;
    }
};

// A model's answer (or an input), as numbers and their shape.
struct Block {
    std::vector<float> f;
    std::vector<int64_t> i;
    std::vector<int64_t> shape;
};

}  // namespace

void setChatterEngine(Chatter* c) { gEngine = c; }
Chatter* chatterEngine() { return gEngine; }

struct Chatter::Impl {
    fs::path dir, voices;
    OrtSession* oPart[3] = {};                      // OmniVoice's three parts, in kOmniFiles' order
    std::atomic<int> steps{12};                     // how many passes it fills a line in
    std::atomic<int> voiceSeconds{5};               // how much of a recording it goes by: 5 or 10
    std::atomic<float> speed{1.f};                  // how fast it talks next to the recording (1 = the same)
    int64_t places = 384;                           // the length every line is worked out at; set when it loads
    int loadedSeconds = 0;                          // the voiceSeconds it was loaded for
    std::mt19937 dice{20261126};                    // OmniVoice picks which places to fill next with a little chance in it
    // The voice in use as OmniVoice reads it: its sound as codes (8 layers, one after the other), and its words.
    std::vector<int64_t> vCodes;
    std::string vText;
    std::chrono::steady_clock::time_point voiceReadAt{};  // when in-use.txt was last looked at
    std::function<void(const std::string&)> log;

    mutable std::mutex mtx;  // the state below
    int stage = kChatterNone;
    uint64_t got = 0;
    std::string error, voiceName, voiceText;
    std::vector<std::string> voiceMoods;
    bool loadFailed = false, loading = false, loaded = false, onCard = false;

    std::thread worker, warmer;
    std::atomic<bool> stop{false};

    std::mutex useMtx;  // one line at a time; also guards loading and unloading
    HMODULE lib{};
    const OrtApi* ort = nullptr;
    OrtEnv* env = nullptr;
    OrtMemoryInfo* mem = nullptr;
    Words words;
    std::string readFor;  // the recording vCodes and vText came from

    bool filesThere() const {
        std::error_code ec;
        if (!fs::exists(dir / kLibrary, ec) || !fs::exists(dir / "vocab.json", ec) || !fs::exists(dir / "merges.txt", ec) || !fs::exists(dir / "default_voice.read", ec) ||
            !fs::exists(dir / "speech.onnx.data", ec))
            return false;
        for (const char* f : kOmniFiles)
            if (!fs::exists(dir / f, ec)) return false;
        return true;
    }
    void say(const std::string& line) const {
        if (log) log("OmniVoice: " + line);
    }
    fs::path voicesDir() const { return voices; }
    fs::path voiceFile(const std::string& name, const char* ext = ".pcm") const { return voicesDir() / fs::u8path(name + ext); }
    std::vector<std::string> saved() const {
        std::vector<std::string> out;
        std::error_code ec;
        for (fs::directory_iterator it(voicesDir(), ec), end; !ec && it != end; it.increment(ec))
            if (it->path().extension() == ".pcm" && it->path().stem().u8string().find('~') == std::string::npos) out.push_back(it->path().stem().u8string());
        std::sort(out.begin(), out.end());
        return out;
    }
    std::string freeName(std::string name) const {
        if (name.size() > 4 && name.compare(name.size() - 4, 4, ".wav") == 0) name.resize(name.size() - 4);
        for (char& ch : name)
            if (std::strchr("\\/:*?\"<>|", ch) || static_cast<unsigned char>(ch) < 32) ch = '_';
        if (name.size() > 40) name.resize(40);
        while (!name.empty() && (name.back() == ' ' || name.back() == '.')) name.pop_back();
        if (name.empty()) name = "Recording";
        const std::vector<std::string> have = saved();
        std::string free = name;
        for (int n = 2; std::find(have.begin(), have.end(), free) != have.end(); ++n) free = name + " " + std::to_string(n);
        return free;
    }
    // Every file of a recording: the sound, the takes in other moods, and what was read from each.
    std::vector<fs::path> filesOf(const std::string& name) const {
        std::vector<fs::path> out;
        std::error_code ec;
        for (fs::directory_iterator it(voicesDir(), ec), end; !ec && it != end; it.increment(ec)) {
            const std::string file = it->path().filename().u8string();
            if (file.size() > name.size() && file.compare(0, name.size(), name) == 0 && (file[name.size()] == '.' || file[name.size()] == '~')) out.push_back(it->path());
        }
        return out;
    }
    // What the hearing model wrote down for a recording, once it has been read ("" before that).
    std::string heardIn(const std::string& name) const {
        for (const char* ext : {".omni.read", ".omni10.read"}) {
            std::ifstream in(voiceFile(name, ext), std::ios::binary);
            char magic[4] = {};
            uint32_t count = 0, textLen = 0;
            in.read(magic, 4);
            in.read(reinterpret_cast<char*>(&count), 4);
            in.read(reinterpret_cast<char*>(&textLen), 4);
            if (!in || std::memcmp(magic, "OMV1", 4) != 0 || count > 400 || textLen > 4000) continue;
            in.seekg(std::streamoff(count) * o::kLayers * 2, std::ios::cur);
            std::string text(textLen, ' ');
            if (in.read(text.data(), std::streamsize(textLen))) return text;
        }
        return {};
    }
    void readInUse() {  // which recording is the voice (kept in voices/in-use.txt)
        std::string name;
        std::getline(std::ifstream(voicesDir() / "in-use.txt"), name);
        const std::vector<std::string> have = saved();
        if (std::find(have.begin(), have.end(), name) == have.end()) name.clear();
        std::vector<std::string> has;
        std::error_code ec;
        for (const char* mood : Chatter::kMoods)
            if (!name.empty() && fs::exists(voiceFile(name + "~" + mood), ec)) has.push_back(mood);
        const std::string heard = name.empty() ? std::string() : heardIn(name);
        std::lock_guard<std::mutex> lk(mtx);
        voiceName = name;
        voiceMoods = has;
        voiceText = heard;
    }

    bool fine(OrtStatus* st, std::string& why) {
        if (!st) return true;
        why = ort->GetErrorMessage(st);
        ort->ReleaseStatus(st);
        return false;
    }

    void unload() {  // useMtx held
        if (ort) {
            for (OrtSession*& s : oPart) {
                if (s) ort->ReleaseSession(s);
                s = nullptr;
            }
            if (mem) ort->ReleaseMemoryInfo(mem);
            if (env) ort->ReleaseEnv(env);
        }
        mem = nullptr;
        env = nullptr;
        ort = nullptr;
        if (lib) FreeLibrary(lib);
        lib = HMODULE{};
        readFor.clear();
        vCodes.clear();
        std::lock_guard<std::mutex> lk(mtx);
        loaded = false;
    }

    bool open(const char* file, bool onGraphicsCard, OrtSession*& session, std::string& why, bool* usedCard = nullptr) {
        OrtSessionOptions* so = nullptr;
        if (!fine(ort->CreateSessionOptions(&so), why)) return false;
        const int threads = int(std::min(8u, std::max(2u, std::thread::hardware_concurrency() / 2)));
        fine(ort->SetIntraOpNumThreads(so, threads), why);
        bool card = false;
        if (onGraphicsCard) {
            using AddDml = OrtStatus*(ORT_API_CALL*)(OrtSessionOptions*, int);
            const AddDml add = reinterpret_cast<AddDml>(GetProcAddress(lib, "OrtSessionOptionsAppendExecutionProvider_DML"));
            std::string no;
            // DirectML wants these two settings; without it (a runtime with no DirectML) the part runs on the processor.
            if (add && fine(ort->DisableMemPattern(so), no) && fine(ort->SetSessionExecutionMode(so, ORT_SEQUENTIAL), no) && fine(add(so, 0), no)) card = true;
        }
        const bool ok = fine(ort->CreateSession(env, (dir / file).wstring().c_str(), so, &session), why);
        ort->ReleaseSessionOptions(so);
        if (usedCard) *usedCard = card && ok;
        return ok;
    }

    bool load() {  // useMtx held
        if (oPart[2]) return true;
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (loadFailed || stage != kChatterInstalled) return false;
            loading = true;
        }
        auto failed = [&](const std::string& why) {
            say("couldn't be loaded (" + why + ").");
            unload();
            std::lock_guard<std::mutex> lk(mtx);
            loadFailed = true;
            loading = false;
            error = "OmniVoice couldn't be loaded on this PC. Remove it and download it again.";
            return false;
        };
        const auto t0 = std::chrono::steady_clock::now();
        lib = LoadLibraryExW((dir / kLibrary).wstring().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!lib) return failed("Windows error " + std::to_string(GetLastError()));
        using GetBase = const OrtApiBase*(ORT_API_CALL*)(void);
        const GetBase base = reinterpret_cast<GetBase>(GetProcAddress(lib, "OrtGetApiBase"));
        const OrtApiBase* apiBase = base ? base() : nullptr;
        ort = apiBase ? apiBase->GetApi(12) : nullptr;
        if (!ort) return failed("the library is a different version than expected");
        std::string why;
        if (!words.loadPair(dir / "vocab.json", dir / "merges.txt")) return failed("its word list couldn't be read");
        if (!fine(ort->CreateEnv(ORT_LOGGING_LEVEL_ERROR, "cimabox-omnivoice", &env), why) ||
            !fine(ort->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &mem), why))
            return failed(why);
        bool card = false;
        for (const char* mark : {"<|denoise|>", "<|lang_start|>", "<|lang_end|>", "<|instruct_start|>", "<|instruct_end|>", "<|text_start|>", "<|text_end|>"})
            if (!words.id.count(mark)) return failed("its word list is missing a mark");
        if (std::getenv("CIMA_TEST_IDS")) say("word list: " + std::to_string(words.id.size()) + " pieces, " + std::to_string(words.rank.size()) + " pairs.");
        // The speech part is the work: 28 layers over the whole line, twice, for every pass. It goes on the
        // graphics card (100 ms a pass there, over a second on the processor). The other two stay on the
        // processor: the part that reads a recording runs once for each recording, and the part that makes the
        // sound has a step DirectML doesn't do.
        if (!open(kOmniFiles[0], true, oPart[0], why, &card)) {
            say("the speech part didn't open on the graphics card (" + why + "); trying the processor, which is far slower.");
            if (!open(kOmniFiles[0], false, oPart[0], why)) return failed(why);
        }
        if (!open(kOmniFiles[1], false, oPart[1], why) || !open(kOmniFiles[2], false, oPart[2], why)) return failed(why);
        {
            // One pass over an empty line now: the graphics card gets the speech part ready the first time it
            // runs (a second or more), and this way that isn't the first thing someone says.
            loadedSeconds = voiceSeconds;
            places = o::placesFor(loadedSeconds);
            const int64_t S = places;
            const std::vector<int64_t> ids(size_t(2 * o::kLayers * S), o::kBlank), lo = {0, S / 2}, hi = {S, S};
            const std::vector<uint8_t> isSound(size_t(2 * S), 1);
            const std::vector<float> guidance = {2.0f};
            const char* inNames[5] = {"input_ids", "audio_mask", "lo", "hi", "guidance"};
            const char* outNames[2] = {"pred", "score"};
            OrtValue* in[5] = {ints(ids, {2, o::kLayers, S}, why), flags(isSound, {2, S}, why), ints(lo, {2}, why), ints(hi, {2}, why), floats(guidance, {}, why)};
            OrtValue* outs[2] = {};
            const bool ran = in[0] && in[1] && in[2] && in[3] && in[4] && fine(ort->Run(oPart[0], nullptr, inNames, in, 5, outNames, 2, outs), why);
            for (OrtValue* v : in) if (v) ort->ReleaseValue(v);
            for (OrtValue* v : outs) if (v) ort->ReleaseValue(v);
            if (!ran) return failed(why);
        }
        char b[96];
        std::snprintf(b, sizeof(b), "loaded in %.0f s, the speech part on the %s.", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(),
                      card ? "graphics card" : "processor");
        say(b);
        std::lock_guard<std::mutex> lk(mtx);
        loaded = true;
        loading = false;
        onCard = card;
        error.clear();
        return true;
    }

    OrtValue* floats(const std::vector<float>& data, const std::vector<int64_t>& shape, std::string& why) {
        OrtValue* v = nullptr;
        static float nothing = 0;
        fine(ort->CreateTensorWithDataAsOrtValue(mem, data.empty() ? &nothing : const_cast<float*>(data.data()), data.size() * sizeof(float), shape.data(), shape.size(),
                                                 ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &v), why);
        return v;
    }
    OrtValue* ints(const std::vector<int64_t>& data, const std::vector<int64_t>& shape, std::string& why) {
        OrtValue* v = nullptr;
        fine(ort->CreateTensorWithDataAsOrtValue(mem, const_cast<int64_t*>(data.data()), data.size() * sizeof(int64_t), shape.data(), shape.size(),
                                                 ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64, &v), why);
        return v;
    }
    bool take(OrtValue* v, Block& out, bool asInts, std::string& why) {  // copies an answer out
        OrtTensorTypeAndShapeInfo* info = nullptr;
        size_t count = 0, dims = 0;
        void* data = nullptr;
        bool ok = fine(ort->GetTensorTypeAndShape(v, &info), why) && fine(ort->GetTensorShapeElementCount(info, &count), why) &&
                  fine(ort->GetDimensionsCount(info, &dims), why);
        out.shape.assign(dims, 0);
        ok = ok && fine(ort->GetDimensions(info, out.shape.data(), dims), why) && fine(ort->GetTensorMutableData(v, &data), why);
        if (info) ort->ReleaseTensorTypeAndShapeInfo(info);
        if (!ok) return false;
        if (asInts) out.i.assign(static_cast<int64_t*>(data), static_cast<int64_t*>(data) + count);
        else out.f.assign(static_cast<float*>(data), static_cast<float*>(data) + count);
        return true;
    }

    OrtValue* flags(const std::vector<uint8_t>& data, const std::vector<int64_t>& shape, std::string& why) {
        OrtValue* v = nullptr;
        fine(ort->CreateTensorWithDataAsOrtValue(mem, const_cast<uint8_t*>(data.data()), data.size(), shape.data(), shape.size(), ONNX_TENSOR_ELEMENT_DATA_TYPE_BOOL, &v), why);
        return v;
    }

    // OmniVoice reads a voice as the recording's own sound in codes, and needs to know what is said in it: the
    // hearing model writes that down. Read once for each recording and kept beside it.
    bool readVoiceOmni(const std::string& name, std::string& why) {
        const int seconds = loadedSeconds >= 10 ? 10 : 5;
        const std::string key = name + "|" + std::to_string(seconds);
        if (readFor == key && !vCodes.empty()) return true;
        const fs::path kept = name.empty() ? dir / "default_voice.read" : voiceFile(name, seconds == 10 ? ".omni10.read" : ".omni.read");
        {
            std::ifstream in(kept, std::ios::binary);
            char magic[4] = {};
            uint32_t count = 0, textLen = 0;
            in.read(magic, 4);
            in.read(reinterpret_cast<char*>(&count), 4);
            in.read(reinterpret_cast<char*>(&textLen), 4);
            if (in && std::memcmp(magic, "OMV1", 4) == 0 && count > 0 && count <= 400 && textLen > 0 && textLen < 4000) {
                std::vector<int16_t> codes(size_t(count) * o::kLayers);
                std::string text(textLen, ' ');
                in.read(reinterpret_cast<char*>(codes.data()), std::streamsize(codes.size() * 2));
                in.read(text.data(), std::streamsize(textLen));
                if (in) {
                    vCodes.assign(codes.begin(), codes.end());
                    vText = text;
                    readFor = key;
                    return true;
                }
            }
        }
        if (name.empty()) { why = "the voice that comes with it is missing"; return false; }
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<float> mono;
        {
            std::ifstream in(voiceFile(name), std::ios::binary);
            const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            mono.resize(bytes.size() / 2);
            for (size_t k = 0; k < mono.size(); ++k) { int16_t v; std::memcpy(&v, bytes.data() + k * 2, 2); mono[k] = float(v) / 32768.f; }
        }
        // As loud as its makers feed it, then the quiet at both ends off.
        double loud = 0;
        for (float v : mono) loud += double(v) * v;
        loud = mono.empty() ? 0 : std::sqrt(loud / double(mono.size()));
        if (loud > 0 && loud < 0.1)
            for (float& v : mono) v = float(std::max(-1.0, std::min(1.0, double(v) * 0.1 / loud)));
        const size_t win = size_t(kRate) / 100;  // 10 ms
        auto quiet = [&](size_t at) {
            float peak = 0;
            for (size_t k = at; k < std::min(mono.size(), at + win); ++k) peak = std::max(peak, std::fabs(mono[k]));
            return peak < 0.00316f;  // -50 dB
        };
        size_t from = 0, to = mono.size();
        while (from + win < to && quiet(from)) from += win;
        while (to > from + win && quiet(to - win)) to -= win;
        from = from > win * 10 ? from - win * 10 : 0;
        to = std::min(mono.size(), to + win * 20);
        // A few seconds are all it wants (its makers say 3 to 10; more is slower). Five, or ten at the better
        // setting: cut at the quietest moment between a second and a half before that and half a second after.
        if (to - from > size_t(kRate) * size_t(seconds * 2 + 1) / 2) {
            size_t best = from + size_t(kRate) * size_t(seconds);
            double least = 1e9;
            for (size_t at = from + size_t(kRate) * size_t(seconds * 2 - 3) / 2; at + win <= from + size_t(kRate) * size_t(seconds * 2 + 1) / 2; at += win) {
                double e = 0;
                for (size_t k = at; k < at + win; ++k) e += double(mono[k]) * mono[k];
                if (e < least) { least = e; best = at + win / 2; }
            }
            to = best;
        }
        to = from + (to - from) / size_t(o::kMoment) * size_t(o::kMoment);
        if (to - from < size_t(kRate) * 3 / 2) { why = "the recording has under two seconds of talking in it"; return false; }
        const std::vector<float> part(mono.begin() + long(from), mono.begin() + long(to));
        const std::vector<float> at16 = downTo16k(part);

        // What is said in it.
        Hear* hear = hearEngine();
        std::vector<int16_t> pcm(at16.size());
        for (size_t k = 0; k < pcm.size(); ++k) pcm[k] = int16_t(std::max(-1.f, std::min(1.f, at16[k])) * 32767.f);
        std::string text, heardAs, hearErr;
        if (!hear || !hear->transcribe(pcm, "", text, heardAs, hearErr) || text.find_first_not_of(" \t\r\n") == std::string::npos) {
            why = "OmniVoice has to know what is said in the recording, and the hearing model couldn't tell. Check that hearing is installed on the Local Voice page, and that the recording is of someone talking";
            return false;
        }
        while (!text.empty() && (text.back() == ' ' || text.back() == '\n' || text.back() == '\r')) text.pop_back();
        while (!text.empty() && text.front() == ' ') text.erase(0, 1);
        {
            static const char* const ends[] = {";", ":", ",", ".", "!", "?", "\xE2\x80\xA6", ")", "]", "}", "\"", "'", "\xE2\x80\x9C", "\xE2\x80\x9D", "\xE2\x80\x98", "\xE2\x80\x99",
                                               "\xEF\xBC\x9B", "\xEF\xBC\x9A", "\xEF\xBC\x8C", "\xE3\x80\x82", "\xEF\xBC\x81", "\xEF\xBC\x9F"};
            bool closed = false, chinese = false;
            for (const char* e : ends) closed = closed || (text.size() >= std::strlen(e) && text.compare(text.size() - std::strlen(e), std::strlen(e), e) == 0);
            for (size_t at = 0, len = 1; at < text.size(); at += len) {
                const uint32_t cp = charAt(text, at, len);
                chinese = chinese || (cp >= 0x4E00 && cp <= 0x9FFF);
            }
            if (!closed) text += chinese ? "\xE3\x80\x82" : ".";
        }

        OrtValue* in[2] = {floats(part, {1, 1, int64_t(part.size())}, why), floats(at16, {1, int64_t(at16.size())}, why)};
        const char* inNames[2] = {"wav24", "wav16"};
        const char* outName = "codes";
        OrtValue* out = nullptr;
        Block b;
        const bool ok = in[0] && in[1] && fine(ort->Run(oPart[1], nullptr, inNames, in, 2, &outName, 1, &out), why) && take(out, b, true, why) &&
                        b.shape.size() == 3 && b.shape[1] == o::kLayers && b.shape[2] > 0;
        for (OrtValue* v : in) if (v) ort->ReleaseValue(v);
        if (out) ort->ReleaseValue(out);
        if (!ok) { if (why.empty()) why = "the recording couldn't be read"; return false; }
        vCodes.swap(b.i);
        vText = text;
        {
            std::ofstream w(kept, std::ios::binary);
            const uint32_t count = uint32_t(vCodes.size() / o::kLayers), textLen = uint32_t(vText.size());
            std::vector<int16_t> codes(vCodes.size());
            for (size_t k = 0; k < codes.size(); ++k) codes[k] = int16_t(vCodes[k]);
            w.write("OMV1", 4);
            w.write(reinterpret_cast<const char*>(&count), 4);
            w.write(reinterpret_cast<const char*>(&textLen), 4);
            w.write(reinterpret_cast<const char*>(codes.data()), std::streamsize(codes.size() * 2));
            w.write(vText.data(), std::streamsize(vText.size()));
        }
        char line[160];
        std::snprintf(line, sizeof(line), "read the voice \"%s\" in %.1f s (%.1f s of it, heard as: ", name.c_str(),
                      std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), double(part.size()) / kRate);
        say(std::string(line) + vText + ")");
        readFor = key;
        return true;
    }

    // The text as OmniVoice's makers tidy it: no line breaks, one space at a time, none next to Chinese characters,
    // and the sounds other voices write ([laughs]) as its own ([laughter]); marks it doesn't have are left out.
    static std::string tidyOmni(const std::string& raw) {
        std::string text;
        for (size_t i = 0; i < raw.size();) {
            if (raw[i] == '[') {
                const size_t close = raw.find(']', i);
                if (close != std::string::npos && close - i < 40) {
                    std::string tag = raw.substr(i, close - i + 1);
                    for (char& ch : tag) ch = char(std::tolower(static_cast<unsigned char>(ch)));
                    std::string as;
                    for (const char* own : o::kSounds) if (tag == own) as = own;
                    for (const auto& pair : o::kAlso) if (tag == pair[0]) as = pair[1];
                    text += as;
                    i = close + 1;
                    continue;
                }
            }
            const char c = raw[i++];
            if (c == '\r' || c == '\n') continue;
            if (c == '\t' || c == ' ') { if (!text.empty() && text.back() != ' ') text += ' '; continue; }
            text += c;
        }
        while (!text.empty() && text.back() == ' ') text.pop_back();
        // The wide brackets as plain ones, and no spaces next to Chinese characters.
        std::string out;
        uint32_t before = 0;
        for (size_t at = 0, len = 1; at < text.size(); at += len) {
            const uint32_t cp = charAt(text, at, len);
            if (cp == 0xFF08) { out += '('; before = '('; continue; }
            if (cp == 0xFF09) { out += ')'; before = ')'; continue; }
            if (cp == ' ') {
                size_t nextLen = 1;
                const uint32_t next = at + 1 < text.size() ? charAt(text, at + 1, nextLen) : 0;
                if ((before >= 0x4E00 && before <= 0x9FFF) || (next >= 0x4E00 && next <= 0x9FFF)) continue;
            }
            out.append(text, at, len);
            before = cp;
        }
        return out;
    }

    // Text with OmniVoice's sounds in it as numbers: each sound on its own, the text between them on its own.
    void omniIds(const std::string& text, std::vector<int64_t>& out) const {
        size_t from = 0;
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] != '[') continue;
            for (const char* own : o::kSounds) {
                const size_t n = std::strlen(own);
                if (text.compare(i, n, own) != 0) continue;
                for (const std::string& part : {text.substr(from, i - from), std::string(own)}) {
                    const std::vector<int64_t> ids = words.encodeQwen(part);
                    out.insert(out.end(), ids.begin(), ids.end());
                }
                from = i + n;
                i = from - 1;
                break;
            }
        }
        const std::vector<int64_t> ids = words.encodeQwen(text.substr(from));
        out.insert(out.end(), ids.begin(), ids.end());
    }

    // One piece of a line with OmniVoice, the way its makers' own program does it (OmniVoice.generate): the line is
    // laid out as the language, the words (the recording's, then the new ones), the recording's sound, and as many
    // blank moments as the new words should take. The blanks are filled in over a few passes, the surest first.
    // Each pass asks twice, once with everything and once with the blanks alone, and goes by the difference.
    bool speakOmniPiece(const std::string& part, const std::string& lang, std::vector<float>& wav, std::string& err, const std::atomic<bool>* cancel, double& tSteps,
                        double& tSound, int depth = 0) {
        const int64_t R = int64_t(vCodes.size()) / o::kLayers;
        std::vector<int64_t> head = {words.id.at("<|denoise|>"), words.id.at("<|lang_start|>")};
        auto add = [&](const std::vector<int64_t>& ids) { head.insert(head.end(), ids.begin(), ids.end()); };
        add(words.encodeQwen(o::language(lang)));
        add({words.id.at("<|lang_end|>"), words.id.at("<|instruct_start|>")});
        add(words.encodeQwen("None"));
        add({words.id.at("<|instruct_end|>"), words.id.at("<|text_start|>")});
        omniIds(tidyOmni(vText + " " + part), head);
        head.push_back(words.id.at("<|text_end|>"));
        if (std::getenv("CIMA_TEST_IDS")) {  // (to compare with the makers' own cutter, tools/omnivoice)
            std::string all = "ids";
            for (int64_t v : head) all += " " + std::to_string(v);
            say(all);
        }
        // How much speech: as many moments for each letter as the recording took for its own, by its makers' rule
        // (short lines get a little more than their share).
        double est = weightOf(part) / (std::max(1.0, weightOf(vText)) / double(R));
        if (est < 50) est = 50.0 * std::pow(est / 50.0, 1.0 / 3.0);
        est /= std::max(0.5, std::min(2.0, double(speed.load())));
        const int64_t T = std::max<int64_t>(1, int64_t(est));
        const int64_t H = int64_t(head.size()), C = H + R + T, S = places;
        if (C > S) {
            // Too long to work out in one go: in two halves, cut at the end of a sentence, a comma or a space near the middle.
            size_t cutAt = std::string::npos;
            const size_t mid = part.size() / 2;
            for (const char* marks : {".!?", ",;:", " "}) {
                size_t best = std::string::npos;
                for (size_t k = 1; k + 1 < part.size(); ++k)
                    if (std::strchr(marks, part[k]) && (best == std::string::npos || (k > mid ? k - mid : mid - k) < (best > mid ? best - mid : mid - best))) best = k;
                if (best != std::string::npos && best > part.size() / 5 && best < part.size() * 4 / 5) { cutAt = best + 1; break; }
            }
            if (cutAt == std::string::npos) {  // no spaces to cut at (Chinese, Japanese): at the character nearest the middle
                cutAt = mid;
                while (cutAt < part.size() && (static_cast<unsigned char>(part[cutAt]) & 0xC0) == 0x80) ++cutAt;
            }
            if (depth > 6 || cutAt == 0 || cutAt >= part.size()) { err = "That line is too long to say in one go"; return false; }
            if (!speakOmniPiece(part.substr(0, cutAt), lang, wav, err, cancel, tSteps, tSound, depth + 1)) return false;
            wav.insert(wav.end(), size_t(kRate) / 8, 0.f);
            return speakOmniPiece(part.substr(cutAt), lang, wav, err, cancel, tSteps, tSound, depth + 1);
        }

        const auto a0 = std::chrono::steady_clock::now();
        std::vector<int64_t> ids(size_t(2 * o::kLayers * S), o::kBlank);
        std::vector<uint8_t> isSound(size_t(2 * S), 0);
        for (int row = 0; row < 2; ++row)
            for (int layer = 0; layer < o::kLayers; ++layer) {
                int64_t* line = ids.data() + (size_t(row) * o::kLayers + size_t(layer)) * size_t(S);
                std::copy(head.begin(), head.end(), line);
                std::copy(vCodes.begin() + long(layer * R), vCodes.begin() + long((layer + 1) * R), line + H);
            }
        for (int row = 0; row < 2; ++row) std::fill(isSound.begin() + long(row * S + H), isSound.begin() + long((row + 1) * S), uint8_t(1));
        const std::vector<int64_t> lo = {0, C - T}, hi = {C, C};
        const std::vector<float> guidance = {2.0f};
        std::vector<int64_t> made(size_t(o::kLayers * T), o::kBlank);
        const int passes = std::max(4, std::min(32, steps.load()));
        const int64_t total = o::kLayers * T;
        int64_t left = total;
        auto timeAt = [&](int k) { const double t = double(k) / passes; return 0.1 * t / (1.0 - 0.9 * t); };  // most of the filling comes late
        std::uniform_real_distribution<double> chance(0.0, 1.0);
        const char* inNames[5] = {"input_ids", "audio_mask", "lo", "hi", "guidance"};
        const char* outNames[2] = {"pred", "score"};
        std::vector<std::pair<double, size_t>> blanks;
        for (int pass = 0; pass < passes && left > 0; ++pass) {
            if (cancel && *cancel) { err = "cancelled"; return false; }
            const int64_t fill = pass == passes - 1 ? left : std::min<int64_t>(left, int64_t(std::ceil(double(total) * (timeAt(pass + 1) - timeAt(pass)))));
            if (fill <= 0) continue;
            for (int row = 0; row < 2; ++row)
                for (int layer = 0; layer < o::kLayers; ++layer)
                    std::copy(made.begin() + long(layer * T), made.begin() + long((layer + 1) * T), ids.data() + (size_t(row) * o::kLayers + size_t(layer)) * size_t(S) + (C - T));
            OrtValue* in[5] = {ints(ids, {2, o::kLayers, S}, err), flags(isSound, {2, S}, err), ints(lo, {2}, err), ints(hi, {2}, err), floats(guidance, {}, err)};
            OrtValue* outs[2] = {};
            Block pred, score;
            const bool ok = in[0] && in[1] && in[2] && in[3] && in[4] && fine(ort->Run(oPart[0], nullptr, inNames, in, 5, outNames, 2, outs), err) &&
                            take(outs[0], pred, true, err) && take(outs[1], score, false, err) && pred.i.size() == size_t(o::kLayers * S) && score.f.size() == pred.i.size();
            for (OrtValue* v : in) if (v) ort->ReleaseValue(v);
            for (OrtValue* v : outs) if (v) ort->ReleaseValue(v);
            if (!ok) { if (err.empty()) err = "the speech part gave an answer of the wrong size"; return false; }
            // The surest blanks are filled: the lower layers first (they carry the words), and with a little chance.
            blanks.clear();
            for (int layer = 0; layer < o::kLayers; ++layer)
                for (int64_t t = 0; t < T; ++t) {
                    const size_t k = size_t(layer * T + t);
                    if (made[k] != o::kBlank) continue;
                    const double sure = (double(score.f[size_t(layer) * size_t(S) + size_t(C - T + t)]) - 5.0 * layer) / 5.0;
                    blanks.push_back({sure - std::log(-std::log(chance(dice) + 1e-10) + 1e-10), k});
                }
            const size_t take_ = std::min(blanks.size(), size_t(fill));
            std::partial_sort(blanks.begin(), blanks.begin() + long(take_), blanks.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
            for (size_t k = 0; k < take_; ++k) {
                const size_t at = blanks[k].second;
                made[at] = pred.i[(at / size_t(T)) * size_t(S) + size_t(C - T) + at % size_t(T)];
            }
            left -= int64_t(take_);
        }
        for (int64_t& c : made) if (c == o::kBlank) c = 0;
        tSteps += std::chrono::duration<double>(std::chrono::steady_clock::now() - a0).count();

        const auto d0 = std::chrono::steady_clock::now();
        OrtValue* in = ints(made, {1, o::kLayers, T}, err);
        const char* inName = "codes";
        const char* outName = "wav";
        OrtValue* out = nullptr;
        Block sound;
        const bool ok = in && fine(ort->Run(oPart[2], nullptr, &inName, &in, 1, &outName, 1, &out), err) && take(out, sound, false, err);
        if (in) ort->ReleaseValue(in);
        if (out) ort->ReleaseValue(out);
        if (!ok) return false;
        tSound += std::chrono::duration<double>(std::chrono::steady_clock::now() - d0).count();
        // The quiet at both ends off (a tenth of a second kept), and the edges eased in and out so they don't click.
        const size_t win = size_t(kRate) / 100;
        auto quiet = [&](size_t at) {
            float peak = 0;
            for (size_t k = at; k < std::min(sound.f.size(), at + win); ++k) peak = std::max(peak, std::fabs(sound.f[k]));
            return peak < 0.00316f;
        };
        size_t from = 0, to = sound.f.size();
        while (from + win < to && quiet(from)) from += win;
        while (to > from + win && quiet(to - win)) to -= win;
        from = from > win * 10 ? from - win * 10 : 0;
        to = std::min(sound.f.size(), to + win * 10);
        const size_t ease = std::min<size_t>(size_t(kRate) / 50, (to - from) / 2);
        for (size_t k = 0; k < ease; ++k) {
            sound.f[from + k] *= float(k) / float(ease);
            sound.f[to - 1 - k] *= float(k) / float(ease);
        }
        wav.insert(wav.end(), sound.f.begin() + long(from), sound.f.begin() + long(to));
        return true;
    }

    bool speakOmni(const std::string& text, const std::string& lang, std::vector<float>& wav, std::string& err, const std::atomic<bool>* cancel) {
        const auto t0 = std::chrono::steady_clock::now();
        std::string voice;
        {
            std::lock_guard<std::mutex> lk(mtx);
            voice = voiceName;
        }
        // "[mood:lively]" in front of a line (the app puts it there from how the line was said): the recording made
        // in that mood is the one cloned, when there is one.
        std::string said = text;
        if (said.rfind("[mood:", 0) == 0) {
            const size_t close = said.find(']');
            const std::string mood = close == std::string::npos ? std::string() : said.substr(6, close - 6);
            said.erase(0, close == std::string::npos ? 0 : close + 1);
            std::error_code ec;
            if (!voice.empty() && !mood.empty() && fs::exists(voiceFile(voice + "~" + mood), ec)) voice += "~" + mood;
        }
        if (!readVoiceOmni(voice, err)) return false;
        const std::string line = tidyOmni(said);
        wav.clear();
        if (line.empty()) return true;
        double tSteps = 0, tSound = 0;
        if (!speakOmniPiece(line, lang, wav, err, cancel, tSteps, tSound)) return false;
        char b[200];
        std::snprintf(b, sizeof(b), "%.1f s of speech in %.1f s (%d passes in %.1f s, sound in %.1f s).", double(wav.size()) / kRate,
                      std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), std::max(4, std::min(32, steps.load())), tSteps, tSound);
        say(b);
        return true;
    }

    bool readVoice(const std::string& name, std::string& why) { return readVoiceOmni(name, why); }
    bool speak(const std::string& text, const std::string& lang, std::vector<float>& wav, std::string& err, const std::atomic<bool>* cancel) {
        return speakOmni(text, lang, wav, err, cancel);
    }

    void fetch() {
        auto fail = [&](const std::string& why) {
            std::error_code ec;
            fs::remove(dir / "pack.zip.part", ec);
            std::lock_guard<std::mutex> lk(mtx);
            stage = filesThere() ? kChatterInstalled : kChatterNone;
            error = why;
        };
        std::error_code ec;
        fs::create_directories(dir, ec);
        const fs::path part = dir / "pack.zip.part";
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (!out) return fail("Couldn't save the download.");
        // One file of the download, added to the end of `to`. "" when it came whole; otherwise what to tell the user.
        auto pull = [&](const char* url, std::ofstream& to) -> std::string {
            Http http;
            http.cancel = &stop;
            HttpRequest r;
            r.url = url;
            r.followRedirects = true;
            betaRedirect(r);  // (the beta repository's copy, with beta access)
            r.timeoutSec = 14400;
            r.stallSec = 30;
            const ByteSink sink = [&](const char* data, size_t n) {
                to.write(data, std::streamsize(n));
                std::lock_guard<std::mutex> lk(mtx);
                got += n;
            };
            r.sink = &sink;
            long status = 0;
            std::string body, err;
            const bool ok = http.perform(r, status, body, err);
            if (stop) return " ";
            if (ok && status == 200) return "";
            say("the download failed (" + (err.empty() ? "HTTP " + std::to_string(status) : err) + ").");
            return status == 404 ? "This download isn't published yet. It comes with the next release of CIMA Box." : "The download failed. Check your connection and try again.";
        };
        std::string bad = pull(kOmniUrl, out);
        out.close();
        if (bad == " ") return fail("");
        if (!bad.empty()) return fail(bad);
        if (!unzip(part, dir)) return fail("The download couldn't be unpacked.");
        fs::remove(part, ec);
        {
            const fs::path whole = dir / "speech.onnx.data", coming = dir / "speech.onnx.data.part";
            std::ofstream numbers(coming, std::ios::binary | std::ios::trunc);
            if (!numbers) return fail("Couldn't save the download.");
            for (const char* url : kOmniPieces) {
                bad = pull(url, numbers);
                if (!bad.empty()) break;
            }
            numbers.close();
            if (!bad.empty()) {
                fs::remove(coming, ec);
                return fail(bad == " " ? "" : bad);
            }
            fs::rename(coming, whole, ec);
        }
        if (!filesThere()) return fail("The download was incomplete.");
        say("downloaded.");
        std::lock_guard<std::mutex> lk(mtx);
        stage = kChatterInstalled;
        loadFailed = false;
        error.clear();
    }
};

bool Chatter::speaks(const std::string& languageCode) const {
    const std::string l = langOf(languageCode);
    return !l.empty();  // over 600 languages; one it doesn't know by name it works out from the text
}

Chatter::Chatter(const fs::path& dir, const fs::path& voices, std::function<void(const std::string&)> log) : p_(new Impl) {
    p_->dir = dir;
    p_->voices = voices;
    p_->log = std::move(log);
    if (p_->filesThere()) {
        p_->stage = kChatterInstalled;
        p_->readInUse();
    }
}

Chatter::~Chatter() {
    p_->stop = true;
    if (p_->worker.joinable()) p_->worker.join();
    if (p_->warmer.joinable()) p_->warmer.join();
    if (gEngine == this) gEngine = nullptr;
    std::lock_guard<std::mutex> lk(p_->useMtx);
    p_->unload();
}

void Chatter::download() {
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        if (p_->stage != kChatterNone) return;
    }
    if (p_->worker.joinable()) p_->worker.join();
    p_->stop = false;
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        p_->stage = kChatterDownloading;
        p_->got = 0;
        p_->error.clear();
    }
    p_->worker = std::thread([this] { p_->fetch(); });
}

void Chatter::cancel() { p_->stop = true; }

void Chatter::setQuality(int passes, bool longVoice) {
    p_->steps = passes;
    p_->voiceSeconds = longVoice ? 10 : 5;
}

void Chatter::setSpeed(float speed) { p_->speed = speed; }

void Chatter::remove() {
    p_->stop = true;
    if (p_->worker.joinable()) p_->worker.join();
    if (p_->warmer.joinable()) p_->warmer.join();
    std::lock_guard<std::mutex> use(p_->useMtx);
    p_->unload();
    std::error_code ec;
    fs::remove_all(p_->dir, ec);  // (the recordings are kept: the other model uses them too; each can be deleted from its row)
    std::lock_guard<std::mutex> lk(p_->mtx);
    p_->stage = kChatterNone;
    p_->loadFailed = false;
    p_->error.clear();
}

void Chatter::warm() {
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        if (p_->stage != kChatterInstalled || p_->loaded || p_->loading || p_->loadFailed) return;
        p_->loading = true;
    }
    if (p_->warmer.joinable()) p_->warmer.join();
    p_->warmer = std::thread([this] {
        std::lock_guard<std::mutex> use(p_->useMtx);
        std::string why;
        if (p_->load()) p_->readVoice(p_->voiceName, why);
    });
}

ChatterState Chatter::state() const {
    ChatterState s;
    // The recordings are shared with the other model, which may have changed which one is in use.
    if (std::chrono::steady_clock::now() - p_->voiceReadAt > std::chrono::milliseconds(500)) {
        p_->voiceReadAt = std::chrono::steady_clock::now();
        p_->readInUse();
    }
    std::lock_guard<std::mutex> lk(p_->mtx);
    s.stage = p_->stage;
    s.gotBytes = p_->got;
    s.error = p_->error;
    s.loading = p_->loading;
    s.loaded = p_->loaded;
    s.onCard = p_->onCard;
    s.voiceName = p_->voiceName;
    s.voiceText = p_->voiceText;
    s.moods = p_->voiceMoods;
    if (p_->stage == kChatterInstalled) s.diskBytes = folderBytes(p_->dir);
    s.voices = p_->saved();  // (the recordings are there with or without the model: the other model uses them too)
    return s;
}

bool Chatter::release() {
    std::unique_lock<std::mutex> lk(p_->useMtx, std::try_to_lock);
    if (!lk) return false;
    p_->unload();
    return true;
}

bool Chatter::ready() const {
    std::lock_guard<std::mutex> lk(p_->mtx);
    return use && p_->stage == kChatterInstalled && !p_->loadFailed;
}

void Chatter::addRecording(std::vector<float> mono, int rate, const std::string& name, const std::string& mood) {
    mono = resampled(mono, rate, kRate);
    double loud = 0;
    for (float v : mono) loud += double(v) * v;
    std::string why;
    if (mono.size() < size_t(kRate) * 3) why = "That recording is too short. It needs at least 3 seconds of talking.";
    else if (std::sqrt(loud / double(mono.size())) < 0.003) why = "That recording is silent. Check your microphone and try again.";
    if (why.empty()) {
        std::error_code ec;
        fs::create_directories(p_->voicesDir(), ec);
        // A take in another mood is kept beside its recording, and replaces the one before it.
        const std::string as = mood.empty() ? p_->freeName(name) : name + "~" + mood;
        if (!mood.empty())
            for (const char* ext : {".omni.read", ".omni10.read", ".words.txt"}) fs::remove(p_->voiceFile(as, ext), ec);
        std::vector<int16_t> pcm(std::min(mono.size(), size_t(kRate) * 30));
        for (size_t k = 0; k < pcm.size(); ++k) pcm[k] = int16_t(std::max(-1.f, std::min(1.f, mono[k])) * 32767.f);
        std::ofstream(p_->voiceFile(as), std::ios::binary).write(reinterpret_cast<const char*>(pcm.data()), std::streamsize(pcm.size() * 2));
        if (mood.empty()) std::ofstream(p_->voicesDir() / "in-use.txt") << as;  // the new one is the one in use
        p_->readInUse();
        p_->say("kept a recording as \"" + as + "\".");
    }
    std::lock_guard<std::mutex> lk(p_->mtx);
    p_->error = why;
}

bool Chatter::addRecordingFile(const fs::path& wav) {
    std::vector<float> mono;
    int rate = 0;
    if (!readWav(wav, mono, rate)) {
        std::lock_guard<std::mutex> lk(p_->mtx);
        p_->error = "That recording couldn't be read. Pick a WAV file.";
        return false;
    }
    addRecording(std::move(mono), rate, wav.filename().u8string());
    return true;
}

void Chatter::useVoice(const std::string& name) {
    std::error_code ec;
    fs::create_directories(p_->voicesDir(), ec);
    std::ofstream(p_->voicesDir() / "in-use.txt") << name;
    p_->readInUse();
}

void Chatter::renameVoice(const std::string& name, const std::string& to) {
    const std::string as = p_->freeName(to);
    std::error_code ec;
    if (!fs::exists(p_->voiceFile(name), ec)) return;
    for (const fs::path& file : p_->filesOf(name)) fs::rename(file, file.parent_path() / fs::u8path(as + file.filename().u8string().substr(name.size())), ec);
    std::string inUse;
    std::getline(std::ifstream(p_->voicesDir() / "in-use.txt"), inUse);
    if (inUse == name) std::ofstream(p_->voicesDir() / "in-use.txt") << as;
    p_->readInUse();
}

void Chatter::forgetVoice(const std::string& name) {
    std::error_code ec;
    for (const fs::path& file : p_->filesOf(name)) fs::remove(file, ec);
    p_->readInUse();
}

void Chatter::forgetMood(const std::string& name, const std::string& mood) {
    if (!name.empty() && !mood.empty()) forgetVoice(name + "~" + mood);
}

bool Chatter::recordingOf(const std::string& name, std::vector<int16_t>& pcm) const {
    std::ifstream in(p_->voiceFile(name), std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    pcm.resize(bytes.size() / 2);
    std::memcpy(pcm.data(), bytes.data(), pcm.size() * 2);
    return !pcm.empty();
}

bool Chatter::say(const std::string& text, const std::string& languageCode, int rate, std::vector<int16_t>& out, std::string& err,
                  const std::atomic<bool>* cancel) {
    out.clear();
    if (text.find_first_not_of(" \t\r\n") == std::string::npos) return true;
    std::lock_guard<std::mutex> use(p_->useMtx);
    if (p_->oPart[2] && p_->loadedSeconds != p_->voiceSeconds) p_->unload();
    if (!p_->load()) { err = "The voice model couldn't be loaded"; return false; }
    p_->readInUse();
    std::vector<float> wav;
    if (!p_->speak(text, langOf(languageCode), wav, err, cancel)) return false;
    const std::vector<float> at = resampled(wav, kRate, rate);
    out.resize(at.size());
    for (size_t k = 0; k < at.size(); ++k) out[k] = int16_t(std::max(-1.f, std::min(1.f, at[k])) * 32767.f);
    return true;
}
