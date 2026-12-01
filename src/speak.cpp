#include "speak.h"

#include "updater.h"
#include "http.h"
#include "voicematch.h"
#include "third_party/sherpa-onnx/c-api.h"  // types only: the library is opened by hand, below

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <thread>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace fs = std::filesystem;

namespace {

// The pack is put together by CIMA Box's own release build and attached to every release.
const char* const kPackUrl = "https://github.com/Aye7even/CIMA-Box/releases/latest/download/cimabox-speak-win-x64.zip";
const char* const kLibrary = "sherpa-onnx-c-api.dll";
// The model's files, in the order of the settings they go into.
const char* const kFiles[7] = {"duration_predictor.int8.onnx", "text_encoder.int8.onnx", "vector_estimator.int8.onnx",
                               "vocoder.int8.onnx",            "tts.json",               "unicode_indexer.bin", "voice.bin"};
// The Chinese voice: MeloTTS (Chinese with English words, MIT), unpacked into its own folder inside the
// pack's. Kokoro was tried first and took twice as long as the line lasts on a PC that's running a game.
const char* const kChineseUrl = "https://github.com/Aye7even/CIMA-Box/releases/latest/download/cimabox-speak-zh-win-x64.zip";
const char* const kChineseDir = "zh";
const int kChineseVoice = 0;  // it has one
// The languages Supertonic 3 speaks. Chinese is Kokoro's; anything else stays with ElevenLabs.
const char* const kLangs = " en ko ja ar bg cs da de el es et fi fr hi hr hu id it lt lv nl pl pt ro ru sk sl sv tr uk vi ";

std::atomic<Speak*> gEngine{nullptr};

struct Api {
    decltype(&SherpaOnnxCreateOfflineTts) create = nullptr;
    decltype(&SherpaOnnxDestroyOfflineTts) destroy = nullptr;
    decltype(&SherpaOnnxOfflineTtsGenerateWithConfig) generate = nullptr;
    decltype(&SherpaOnnxDestroyOfflineTtsGeneratedAudio) destroyAudio = nullptr;
};

std::string langOf(const std::string& code) { return code.substr(0, code.find('-')); }

// Sounds written as [laughs] are for ElevenLabs' newest voices; read out loud here they'd be said as words.
std::string withoutTags(const std::string& text) {
    std::string out;
    int depth = 0;
    for (char c : text) {
        if (c == '[') ++depth;
        else if (c == ']' && depth > 0) --depth;
        else if (depth == 0) out += c;
    }
    return out;
}

template <class F>
bool bind(HMODULE h, const char* name, F& fn) {
    fn = reinterpret_cast<F>(GetProcAddress(h, name));
    return fn != nullptr;
}

// The library opens files by a plain (non-Unicode) name, so it gets the short name where Windows has one.
std::string plainPath(const fs::path& file) {
    std::wstring w = file.wstring();
    wchar_t shortName[MAX_PATH];
    const DWORD n = GetShortPathNameW(w.c_str(), shortName, MAX_PATH);
    if (n > 0 && n < MAX_PATH) w.assign(shortName, n);
    const int len = WideCharToMultiByte(CP_ACP, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string out(size_t(len > 0 ? len : 0), '\0');
    if (len > 0) WideCharToMultiByte(CP_ACP, 0, w.c_str(), int(w.size()), &out[0], len, nullptr, nullptr);
    return out;
}

// Unpacks a zip into a folder with Windows' own tar.exe (it reads .zip). True when it finished well.
bool unzip(const fs::path& zip, const fs::path& into) {
    wchar_t sys[MAX_PATH];
    const UINT n = GetSystemDirectoryW(sys, MAX_PATH);
    const fs::path tar = fs::path(std::wstring(sys, n)) / L"tar.exe";
    std::wstring line = L"\"" + tar.wstring() + L"\" -xf \"" + zip.wstring() + L"\" -C \"" + into.wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(tar.wstring().c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    WaitForSingleObject(pi.hProcess, 300000);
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

}  // namespace

void setSpeakEngine(Speak* s) { gEngine = s; }
Speak* speakEngine() { return gEngine; }

bool Speak::speaks(const std::string& languageCode) const {
    const std::string l = langOf(languageCode);
    if (l == "zh") return state().chineseStage == kSpeakInstalled;
    return !l.empty() && std::string(kLangs).find(" " + l + " ") != std::string::npos;
}

struct Speak::Impl {
    fs::path dir;
    std::function<void(const std::string&)> log;

    mutable std::mutex mtx;  // the state below
    int stage = kSpeakNone;
    uint64_t got = 0;
    std::string error;
    bool loadFailed = false;  // tried once and couldn't: not tried again until it's downloaded anew
    int chineseStage = kSpeakNone;
    uint64_t chineseGot = 0;

    std::thread worker;
    std::atomic<bool> stop{false};

    std::mutex useMtx;  // one line at a time; also guards loading and unloading
    HMODULE lib{};
    Api api;
    const SherpaOnnxOfflineTts* tts = nullptr;
    const SherpaOnnxOfflineTts* chinese = nullptr;

    bool chineseThere() const {
        std::error_code ec;
        const fs::path z = dir / kChineseDir;
        return fs::exists(z / "model.onnx", ec) && fs::exists(z / "lexicon.txt", ec) && fs::exists(z / "tokens.txt", ec) && fs::exists(z / "dict", ec);
    }

    bool filesThere() const {
        std::error_code ec;
        if (!fs::exists(dir / kLibrary, ec)) return false;
        for (const char* f : kFiles)
            if (!fs::exists(dir / f, ec)) return false;
        return true;
    }

    void say(const std::string& line) const {
        if (log) log("Speaking on this PC: " + line);
    }

    void unload() {  // useMtx held
        if (tts && api.destroy) api.destroy(tts);
        if (chinese && api.destroy) api.destroy(chinese);
        tts = chinese = nullptr;
        if (lib) FreeLibrary(lib);
        lib = HMODULE{};
        api = Api();
    }

    bool load() {  // useMtx held
        if (tts) return true;
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (loadFailed || stage != kSpeakInstalled) return false;
        }
        auto failed = [&](const std::string& why) {
            say("couldn't be loaded (" + why + ").");
            unload();
            std::lock_guard<std::mutex> lk(mtx);
            loadFailed = true;
            error = "Speaking couldn't be loaded on this PC. Remove it and download it again.";
            return false;
        };
        lib = LoadLibraryExW((dir / kLibrary).wstring().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!lib) return failed("Windows error " + std::to_string(GetLastError()));
        const bool bound = bind(lib, "SherpaOnnxCreateOfflineTts", api.create) && bind(lib, "SherpaOnnxDestroyOfflineTts", api.destroy) &&
                           bind(lib, "SherpaOnnxOfflineTtsGenerateWithConfig", api.generate) &&
                           bind(lib, "SherpaOnnxDestroyOfflineTtsGeneratedAudio", api.destroyAudio);
        if (!bound) return failed("the library is a different version than expected");
        std::string f[7];
        // The folder by its short name, the files by their own: the library checks how a file's name ends (".bin").
        const std::string folder = plainPath(dir);
        for (int i = 0; i < 7; ++i) f[i] = folder + "\\" + kFiles[i];
        SherpaOnnxOfflineTtsConfig c{};
        c.model.num_threads = 2;  // a second per sentence as it is; the game keeps the cores
        c.model.provider = "cpu";
        c.max_num_sentences = 1;
        auto& s = c.model.supertonic;
        s.duration_predictor = f[0].c_str();
        s.text_encoder = f[1].c_str();
        s.vector_estimator = f[2].c_str();
        s.vocoder = f[3].c_str();
        s.tts_json = f[4].c_str();
        s.unicode_indexer = f[5].c_str();
        s.voice_style = f[6].c_str();
        tts = api.create(&c);
        if (!tts) return failed("the model didn't open");
        say("loaded.");
        return true;
    }

    // The Chinese voice, loaded the first time a Chinese line comes. useMtx held, the pack loaded.
    bool loadChinese() {
        if (chinese) return true;
        const std::string z = plainPath(dir / kChineseDir) + "\\";
        const std::string model = z + "model.onnx", lexicon = z + "lexicon.txt", tokens = z + "tokens.txt", dict = z + "dict",
                          rules = z + "date.fst," + z + "number.fst," + z + "phone.fst," + z + "new_heteronym.fst";
        SherpaOnnxOfflineTtsConfig c{};
        c.model.num_threads = int32_t(std::min(4u, std::max(2u, std::thread::hardware_concurrency() / 2)));  // about 0.4 s per second of speech with 4
        c.model.provider = "cpu";
        c.max_num_sentences = 1;
        c.rule_fsts = rules.c_str();  // dates, numbers and phone numbers read the Chinese way
        auto& v = c.model.vits;
        v.model = model.c_str();
        v.lexicon = lexicon.c_str();
        v.tokens = tokens.c_str();
        v.dict_dir = dict.c_str();
        v.noise_scale = 0.667f;
        v.noise_scale_w = 0.8f;
        v.length_scale = 1.f;
        chinese = api.create(&c);
        say(chinese ? "the Chinese voice is loaded." : "the Chinese voice didn't open.");
        if (!chinese) {
            std::lock_guard<std::mutex> lk(mtx);
            chineseStage = kSpeakNone;
        }
        return chinese != nullptr;
    }

    // Downloads and unpacks one zip: the pack itself, or the Chinese voice into its own folder.
    void fetch(bool forChinese = false) {
        const fs::path into = forChinese ? dir / kChineseDir : dir;
        auto fail = [&](const std::string& why) {
            std::error_code ec;
            fs::remove(into / "pack.zip.part", ec);
            std::lock_guard<std::mutex> lk(mtx);
            stage = filesThere() ? kSpeakInstalled : kSpeakNone;
            chineseStage = chineseThere() ? kSpeakInstalled : kSpeakNone;
            error = why;
        };
        std::error_code ec;
        fs::create_directories(into, ec);
        const fs::path part = into / "pack.zip.part";
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (!out) return fail("Couldn't save the download.");
        Http http;
        http.cancel = &stop;
        HttpRequest r;
        r.url = forChinese ? kChineseUrl : kPackUrl;
        r.followRedirects = true;
        betaRedirect(r);  // (the beta repository's copy, with beta access)
        r.timeoutSec = 3600;
        r.stallSec = 30;
        const ByteSink sink = [&](const char* data, size_t n) {
            out.write(data, std::streamsize(n));
            std::lock_guard<std::mutex> lk(mtx);
            (forChinese ? chineseGot : got) += n;
        };
        r.sink = &sink;
        long status = 0;
        std::string body, err;
        const bool ok = http.perform(r, status, body, err);
        out.close();
        if (stop) return fail("");
        if (!ok || status != 200) {
            say("the download failed (" + (err.empty() ? "HTTP " + std::to_string(status) : err) + ").");
            return fail(status == 404 ? "This download isn't published yet. It comes with the next release of CIMA Box." : "The download failed. Check your connection and try again.");
        }
        if (!unzip(part, into)) return fail("The download couldn't be unpacked.");
        fs::remove(part, ec);
        if (!(forChinese ? chineseThere() : filesThere())) return fail("The download was incomplete.");
        say(forChinese ? "the Chinese voice is downloaded." : "downloaded.");
        std::lock_guard<std::mutex> lk(mtx);
        (forChinese ? chineseStage : stage) = kSpeakInstalled;
        if (!forChinese) loadFailed = false;
        error.clear();
    }
};

Speak::Speak(const fs::path& dir, std::function<void(const std::string&)> log) : p_(new Impl) {
    p_->dir = dir;
    p_->log = std::move(log);
    if (p_->filesThere()) p_->stage = kSpeakInstalled;
    if (p_->stage == kSpeakInstalled && p_->chineseThere()) p_->chineseStage = kSpeakInstalled;
}

Speak::~Speak() {
    p_->stop = true;
    if (p_->worker.joinable()) p_->worker.join();
    if (gEngine == this) gEngine = nullptr;
    std::lock_guard<std::mutex> lk(p_->useMtx);
    p_->unload();
}

void Speak::download() {
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        if (p_->stage != kSpeakNone) return;
    }
    if (p_->worker.joinable()) p_->worker.join();
    p_->stop = false;
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        p_->stage = kSpeakDownloading;
        p_->got = 0;
        p_->error.clear();
    }
    p_->worker = std::thread([this] { p_->fetch(); });
}

void Speak::downloadChinese() {
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        if (p_->stage != kSpeakInstalled || p_->chineseStage != kSpeakNone) return;
    }
    if (p_->worker.joinable()) p_->worker.join();
    p_->stop = false;
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        p_->chineseStage = kSpeakDownloading;
        p_->chineseGot = 0;
        p_->error.clear();
    }
    p_->worker = std::thread([this] { p_->fetch(true); });
}

void Speak::cancel() { p_->stop = true; }  // the download notices within a moment and puts the state back

void Speak::remove() {
    p_->stop = true;
    if (p_->worker.joinable()) p_->worker.join();
    std::lock_guard<std::mutex> use(p_->useMtx);
    p_->unload();
    std::error_code ec;
    fs::remove_all(p_->dir, ec);
    std::lock_guard<std::mutex> lk(p_->mtx);
    p_->stage = p_->chineseStage = kSpeakNone;
    p_->loadFailed = false;
    p_->error.clear();
}

SpeakState Speak::state() const {
    SpeakState s;
    std::lock_guard<std::mutex> lk(p_->mtx);
    s.stage = p_->stage;
    s.gotBytes = p_->got;
    s.error = p_->error;
    s.diskBytes = p_->stage == kSpeakInstalled ? folderBytes(p_->dir) + folderBytes(p_->dir / kChineseDir) : 0;
    s.chineseStage = p_->chineseStage;
    s.chineseGotBytes = p_->chineseGot;
    return s;
}

bool Speak::ready() const {
    std::lock_guard<std::mutex> lk(p_->mtx);
    return use && p_->stage == kSpeakInstalled && !p_->loadFailed;
}

bool Speak::say(const std::string& text, const std::string& languageCode, float speed, int rate, std::vector<int16_t>& out,
                std::string& err) {
    out.clear();
    const std::string words = withoutTags(text);
    if (words.find_first_not_of(" \t\r\n") == std::string::npos) return true;  // only a sound: nothing to say
    std::lock_guard<std::mutex> use(p_->useMtx);
    if (!p_->load()) { err = "Speaking on this PC couldn't be loaded"; return false; }
    const bool inChinese = langOf(languageCode) == "zh";
    if (inChinese && !p_->loadChinese()) { err = "The Chinese voice couldn't be loaded"; return false; }
    const std::string extra = "{\"lang\": \"" + langOf(languageCode) + "\"}";
    SherpaOnnxGenerationConfig g{};
    g.speed = std::max(0.5f, std::min(2.f, speed));
    g.silence_scale = 0.2f;
    g.sid = inChinese ? kChineseVoice : std::max(0, std::min(kVoices - 1, voice.load()));
    g.num_steps = 5;
    g.extra = extra.c_str();
    const auto t0 = std::chrono::steady_clock::now();
    const SherpaOnnxGeneratedAudio* a = p_->api.generate(inChinese ? p_->chinese : p_->tts, words.c_str(), &g, nullptr, nullptr);
    if (!a || a->n <= 0 || a->sample_rate <= 0) {
        if (a) p_->api.destroyAudio(a);
        err = "Speaking on this PC gave no sound";
        return false;
    }
    // Made to sound like the learned voice, where voice matching is on (voicematch.h).
    const float* samples = a->samples;
    size_t count = size_t(a->n);
    int from = a->sample_rate;
    std::vector<float> matched;
    if (VoiceMatch* m = voiceMatchEngine(); m && m->convert(samples, count, from, inChinese ? 100 : g.sid, matched)) {
        samples = matched.data();
        count = matched.size();
        from = VoiceMatch::kRate;
    }
    // To the rate asked for, by straight lines between samples (fine for speech).
    const double step = double(from) / double(rate);
    out.resize(size_t(double(count) / step));
    for (size_t i = 0; i < out.size(); ++i) {
        const double at = double(i) * step;
        const size_t k = size_t(at);
        const float x = samples[k], y = samples[std::min<size_t>(k + 1, count - 1)];
        const float v = x + (y - x) * float(at - double(k));
        out[i] = int16_t(std::lround(std::max(-1.f, std::min(1.f, v)) * 32767.f));
    }
    char b[96];
    std::snprintf(b, sizeof(b), "%.1f s of speech made in %.2f s.", double(a->n) / a->sample_rate,
                  std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    p_->api.destroyAudio(a);
    p_->say(b);
    return true;
}
