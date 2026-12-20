#include "hear.h"

#include "updater.h"
#include "http.h"
#include "third_party/sherpa-onnx/c-api.h"  // types only: the library is opened by hand, below
#include "third_party/whisper/whisper.h"    // the same: whisper.cpp, for Many languages on the graphics card

#include <algorithm>
#include <chrono>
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

// The packs are put together by CIMA Box's own release build and attached to every release.
const char* const kPackUrl[4] = {
    "https://github.com/Aye7even/CIMA-Box/releases/download/v3.2.1/cimabox-hear-fast-win-x64.zip",
    "https://github.com/Aye7even/CIMA-Box/releases/download/v3.2.1/cimabox-hear-many-win-x64.zip",
    "https://github.com/Aye7even/CIMA-Box/releases/download/v3.2.1/cimabox-hear-apart-win-x64.zip",
    "https://github.com/Aye7even/CIMA-Box/releases/download/v3.2.1/cimabox-hear-card-win-x64.zip"};
const char* const kFolder[4] = {"fast", "many", "apart", "card"};
// Many languages on the graphics card: whisper.cpp (MIT) built with Vulkan, and Whisper large-v3 turbo in its
// own file format, compressed (574 MB).
const char* const kCardLibrary = "whisper.dll";
const char* const kCardModel = "ggml-large-v3-turbo-q5_0.bin";
const char* const kLibrary = "sherpa-onnx-c-api.dll";
// Fast has model.onnx; Many languages has encoder.onnx and decoder.onnx. Both have tokens.txt.
const char* const kFastModel = "model.onnx";
const char* const kManyEncoder = "encoder.onnx";

// Whisper stops the whole program when it's handed a language it doesn't know, so only these go in.
const char* const kWhisperLangs =
    " en zh de es ru ko fr ja pt tr pl ca nl ar sv it id hi fi vi he uk el ms cs ro da hu ta no th ur hr bg lt la mi ml cy sk te fa "
    "lv bn sr az sl kn et mk br eu is hy ne mn bs kk sq sw gl mr pa si km sn yo so af oc ka be tg sd gu am yi lo uz fo ht ps tk nn mt "
    "sa lb my bo tl mg as tt haw ln ha ba jw su yue ";
const char* const kFastLangs = " zh en ja ko yue ";

std::atomic<Hear*> gEngine{nullptr};

struct Api {
    decltype(&SherpaOnnxCreateOfflineRecognizer) create = nullptr;
    decltype(&SherpaOnnxDestroyOfflineRecognizer) destroy = nullptr;
    decltype(&SherpaOnnxOfflineRecognizerSetConfig) setConfig = nullptr;
    decltype(&SherpaOnnxCreateOfflineStream) createStream = nullptr;
    decltype(&SherpaOnnxDestroyOfflineStream) destroyStream = nullptr;
    decltype(&SherpaOnnxAcceptWaveformOffline) accept = nullptr;
    decltype(&SherpaOnnxDecodeOfflineStream) decode = nullptr;
    decltype(&SherpaOnnxGetOfflineStreamResult) result = nullptr;
    decltype(&SherpaOnnxDestroyOfflineRecognizerResult) destroyResult = nullptr;
    decltype(&SherpaOnnxReadWave) readWave = nullptr;
    decltype(&SherpaOnnxFreeWave) freeWave = nullptr;
    // telling speakers apart
    decltype(&SherpaOnnxCreateOfflineSpeakerDiarization) createApart = nullptr;
    decltype(&SherpaOnnxDestroyOfflineSpeakerDiarization) destroyApart = nullptr;
    decltype(&SherpaOnnxOfflineSpeakerDiarizationProcess) apart = nullptr;
    decltype(&SherpaOnnxOfflineSpeakerDiarizationResultGetNumSegments) apartCount = nullptr;
    decltype(&SherpaOnnxOfflineSpeakerDiarizationResultSortByStartTime) apartSorted = nullptr;
    decltype(&SherpaOnnxOfflineSpeakerDiarizationDestroySegment) destroySegments = nullptr;
    decltype(&SherpaOnnxOfflineSpeakerDiarizationDestroyResult) destroyApartResult = nullptr;
};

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
    WaitForSingleObject(pi.hProcess, 600000);  // the larger pack is a gigabyte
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

void setHearEngine(Hear* h) { gEngine = h; }
Hear* hearEngine() { return gEngine; }

struct Hear::Impl {
    fs::path dir;
    std::function<void(const std::string&)> log;

    mutable std::mutex mtx;  // the state below
    int stage[4] = {kHearNone, kHearNone, kHearNone, kHearNone};  // by HearModel, then kHearApart, kHearCard
    std::atomic<bool>* cardWanted = nullptr;  // the setting (Hear::onCard)
    // whisper.cpp, when Many languages runs on the graphics card. useMtx.
    HMODULE wlib{};
    whisper_context* wctx = nullptr;
    bool cardFailed = false;  // tried once and couldn't: the processor does it until it's downloaded anew
    decltype(&whisper_full) wFull = nullptr;
    decltype(&whisper_full_default_params) wParams = nullptr;
    decltype(&whisper_full_n_segments) wCount = nullptr;
    decltype(&whisper_full_get_segment_text) wText = nullptr;
    decltype(&whisper_full_lang_id) wLangId = nullptr;
    decltype(&whisper_lang_str) wLangStr = nullptr;
    decltype(&whisper_free) wFree = nullptr;
    const SherpaOnnxOfflineSpeakerDiarization* sd = nullptr;  // useMtx
    int fetching = -1;                       // the one downloading (-1 = none)
    int model = -1;                          // the one that's loaded (-1 = none); useMtx
    std::atomic<int>* wanted = nullptr;      // the setting (Hear::model)
    uint64_t got = 0;
    std::string error;
    bool loadFailed = false;  // tried once and couldn't: not tried again until it's downloaded anew

    std::thread worker;
    std::atomic<bool> stop{false};

    std::mutex useMtx;  // one phrase at a time; also guards loading and unloading
    HMODULE lib{};
    Api api;
    const SherpaOnnxOfflineRecognizer* rec = nullptr;
    SherpaOnnxOfflineRecognizerConfig cfg{};
    std::string fileA, fileB, tokens, lang;  // what cfg points at

    // Each model has a folder of its own, with its files and the library.
    fs::path home(int which) const { return dir / kFolder[which]; }
    bool there(int which) const {
        std::error_code ec;
        const fs::path h = home(which);
        if (which == kHearCard) return fs::exists(h / kCardLibrary, ec) && fs::exists(h / "ggml-vulkan.dll", ec) && fs::exists(h / kCardModel, ec);
        if (which == kHearApart) return fs::exists(h / "segmentation.onnx", ec) && fs::exists(h / "embedding.onnx", ec);  // models only: it runs in the hearing model's library
        if (!fs::exists(h / kLibrary, ec) || !fs::exists(h / "tokens.txt", ec)) return false;
        return which == kHearFast ? fs::exists(h / kFastModel, ec) : fs::exists(h / kManyEncoder, ec) && fs::exists(h / "decoder.onnx", ec);
    }

    void say(const std::string& line) const {
        if (log) log("Hearing on this PC: " + line);
    }

    // One phrase, kept for testing: 16 kHz mono as a WAV file, and a line in heard.txt with what was written for it.
    std::atomic<int> kept{-1};  // how many are in the folder (-1 = not counted yet)
    void save(const std::vector<int16_t>& pcm, const std::string& text) {
        const fs::path folder = dir / "kept";
        std::error_code ec;
        fs::create_directories(folder, ec);
        if (kept < 0) {
            int n = 0;
            for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) n += it->path().extension() == ".wav";
            kept = n;
        }
        if (kept >= 300) return;  // enough to test with, and other people's voices shouldn't pile up
        SYSTEMTIME t;
        GetLocalTime(&t);
        char name[64];
        std::snprintf(name, sizeof(name), "%02d%02d%02d-%03d.wav", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        const uint32_t bytes = uint32_t(pcm.size() * 2), rate = 16000, byteRate = 32000, riff = 36 + bytes, fmt = 16;
        const uint16_t pcmFormat = 1, channels = 1, align = 2, bits = 16;
        std::ofstream f(folder / name, std::ios::binary);
        auto put = [&](const void* p, size_t n) { f.write(static_cast<const char*>(p), std::streamsize(n)); };
        put("RIFF", 4); put(&riff, 4); put("WAVEfmt ", 8); put(&fmt, 4); put(&pcmFormat, 2); put(&channels, 2);
        put(&rate, 4); put(&byteRate, 4); put(&align, 2); put(&bits, 2); put("data", 4); put(&bytes, 4);
        put(pcm.data(), bytes);
        std::ofstream(folder / "heard.txt", std::ios::app) << name << "\t" << (model == kHearMany ? "many" : "fast") << "\t" << text << "\n";
        ++kept;
    }

    void unloadCard() {  // useMtx held
        if (wctx && wFree) wFree(wctx);
        wctx = nullptr;
        if (wlib) FreeLibrary(wlib);
        wlib = HMODULE{};
    }
    // Opens whisper.cpp and puts the model on the graphics card. useMtx held.
    bool loadCard() {
        const fs::path dir = home(kHearCard);
        auto failed = [&](const std::string& why) {
            say("couldn't be put on the graphics card (" + why + "); the processor hears instead.");
            unloadCard();
            cardFailed = true;
            return false;
        };
        const auto t0 = std::chrono::steady_clock::now();
        wlib = LoadLibraryExW((dir / kCardLibrary).wstring().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!wlib) return failed("Windows error " + std::to_string(GetLastError()));
        decltype(&whisper_init_from_file_with_params) init = nullptr;
        decltype(&whisper_context_default_params) defaults = nullptr;
        decltype(&whisper_log_set) logSet = nullptr;
        const bool bound = bind(wlib, "whisper_init_from_file_with_params", init) && bind(wlib, "whisper_context_default_params", defaults) &&
                           bind(wlib, "whisper_full", wFull) && bind(wlib, "whisper_full_default_params", wParams) &&
                           bind(wlib, "whisper_full_n_segments", wCount) && bind(wlib, "whisper_full_get_segment_text", wText) &&
                           bind(wlib, "whisper_full_lang_id", wLangId) && bind(wlib, "whisper_lang_str", wLangStr) && bind(wlib, "whisper_free", wFree) &&
                           bind(wlib, "whisper_log_set", logSet);
        if (!bound) return failed("the library is a different version than expected");
        logSet([](enum ggml_log_level, const char*, void*) {}, nullptr);  // it writes pages to the console otherwise
        whisper_context_params cp = defaults();
        cp.use_gpu = true;
        wctx = init(plainPath(dir / kCardModel).c_str(), cp);
        if (!wctx) return failed("the model didn't open");
        // One second of silence now: the card gets its programs ready the first time (a few seconds), and this
        // way that isn't the first thing someone says.
        const std::vector<float> quiet(16000, 0.f);
        std::string text, detected, err;
        hearCard(quiet.data(), quiet.size(), "en", text, detected, err);
        char b[96];
        std::snprintf(b, sizeof(b), "loaded (Many languages, on the graphics card) in %.1f s.", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        say(b);
        return true;
    }
    bool hearCard(const float* samples, size_t n, const std::string& languageCode, std::string& text, std::string& detected, std::string& err) {
        std::string code = languageCode.substr(0, languageCode.find('-'));
        if (code.empty() || std::string(kWhisperLangs).find(" " + code + " ") == std::string::npos) code = "auto";
        whisper_full_params p = wParams(WHISPER_SAMPLING_GREEDY);
        p.n_threads = 4;
        p.language = code.c_str();
        p.translate = false;
        p.no_context = true;
        p.no_timestamps = true;
        p.single_segment = false;
        p.print_special = p.print_progress = p.print_realtime = p.print_timestamps = false;
        p.suppress_blank = true;
        p.suppress_nst = true;
        // It works on 30 seconds whatever the phrase's length; a second of quiet after a short one keeps its last word whole.
        std::vector<float> padded(samples, samples + n);
        padded.resize(std::max<size_t>(n + 8000, 16000 + 8000), 0.f);
        if (wFull(wctx, p, padded.data(), int(padded.size())) != 0) { err = "Hearing on the graphics card failed"; return false; }
        text.clear();
        for (int i = 0, count = wCount(wctx); i < count; ++i)
            if (const char* part = wText(wctx, i)) text += part;
        const int id = wLangId(wctx);
        const char* name = id >= 0 ? wLangStr(id) : nullptr;
        detected = code != "auto" ? code : name ? name : "";
        while (!text.empty() && text.front() == ' ') text.erase(0, 1);
        while (!text.empty() && text.back() == ' ') text.pop_back();
        return true;
    }

    void unload() {  // useMtx held
        if (sd && api.destroyApart) api.destroyApart(sd);
        sd = nullptr;
        if (rec && api.destroy) api.destroy(rec);
        rec = nullptr;
        if (lib) FreeLibrary(lib);
        lib = HMODULE{};
        api = Api();
        model = -1;
    }

    // The language as this model wants it: its own code, or its word for "work it out".
    std::string langFor(std::string code) const {
        code = code.substr(0, code.find('-'));
        const bool fast = model == kHearFast;
        const bool known = !code.empty() && std::string(fast ? kFastLangs : kWhisperLangs).find(" " + code + " ") != std::string::npos;
        return known ? code : fast ? "auto" : "";
    }

    bool load() {  // useMtx held
        int want = wanted->load() == kHearMany ? kHearMany : kHearFast;
        // Many languages on the graphics card, when that is asked for and its download is there.
        bool card = false;
        {
            std::lock_guard<std::mutex> lk(mtx);
            card = want == kHearMany && cardWanted && cardWanted->load() && stage[kHearCard] == kHearInstalled && !cardFailed;
        }
        if (!card && wctx) unloadCard();
        if (card && !wctx) loadCard();
        if (wctx) {
            // The hearing itself is the card's now. A model on the processor is still opened if one is there, only
            // because telling speakers apart runs in its library: the small one for choice.
            std::lock_guard<std::mutex> lk(mtx);
            want = stage[kHearFast] == kHearInstalled ? kHearFast : kHearMany;
            if (loadFailed || stage[want] != kHearInstalled) return true;
        }
        if (rec && model == want) return true;
        if (rec) unload();  // the other one was picked
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (loadFailed || stage[want] != kHearInstalled) return false;
        }
        const fs::path dir = home(want);  // (hides the packs' folder on purpose: everything below is this model's)
        model = want;
        auto failed = [&](const std::string& why) {
            say("couldn't be loaded (" + why + ").");
            unload();
            std::lock_guard<std::mutex> lk(mtx);
            loadFailed = true;
            if (wctx) return true;  // (the card hears; only telling speakers apart is lost)
            error = "Hearing couldn't be loaded on this PC. Remove it and download it again.";
            return false;
        };
        lib = LoadLibraryExW((dir / kLibrary).wstring().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!lib) return failed("Windows error " + std::to_string(GetLastError()));
        const bool bound = bind(lib, "SherpaOnnxCreateOfflineRecognizer", api.create) &&
                           bind(lib, "SherpaOnnxDestroyOfflineRecognizer", api.destroy) &&
                           bind(lib, "SherpaOnnxOfflineRecognizerSetConfig", api.setConfig) &&
                           bind(lib, "SherpaOnnxCreateOfflineStream", api.createStream) &&
                           bind(lib, "SherpaOnnxDestroyOfflineStream", api.destroyStream) &&
                           bind(lib, "SherpaOnnxAcceptWaveformOffline", api.accept) &&
                           bind(lib, "SherpaOnnxDecodeOfflineStream", api.decode) &&
                           bind(lib, "SherpaOnnxGetOfflineStreamResult", api.result) &&
                           bind(lib, "SherpaOnnxDestroyOfflineRecognizerResult", api.destroyResult) &&
                           bind(lib, "SherpaOnnxReadWave", api.readWave) && bind(lib, "SherpaOnnxFreeWave", api.freeWave);
        if (!bound) return failed("the library is a different version than expected");
        const unsigned cores = std::max(2u, std::thread::hardware_concurrency());
        cfg = SherpaOnnxOfflineRecognizerConfig{};
        tokens = plainPath(dir / "tokens.txt");
        lang = langFor("");
        cfg.model_config.tokens = tokens.c_str();
        cfg.model_config.provider = "cpu";
        cfg.decoding_method = "greedy_search";
        if (model == kHearFast) {
            fileA = plainPath(dir / kFastModel);
            cfg.model_config.sense_voice.model = fileA.c_str();
            cfg.model_config.sense_voice.language = lang.c_str();
            cfg.model_config.sense_voice.use_itn = 1;  // punctuation and numbers as written
            cfg.model_config.num_threads = 2;          // a third of a second as it is; the game keeps the cores
        } else {
            fileA = plainPath(dir / kManyEncoder);
            fileB = plainPath(dir / "decoder.onnx");
            cfg.model_config.whisper.encoder = fileA.c_str();
            cfg.model_config.whisper.decoder = fileB.c_str();
            cfg.model_config.whisper.language = lang.c_str();
            cfg.model_config.whisper.task = "transcribe";
            cfg.model_config.whisper.tail_paddings = -1;
            cfg.model_config.num_threads = int32_t(std::min(4u, cores / 2));  // seconds per phrase even so
        }
        rec = api.create(&cfg);
        if (!rec) return failed("the model didn't open");
        say(std::string("loaded (") + (model == kHearFast ? "Fast" : "Many languages") + ").");
        return true;
    }

    // What tells speakers apart, in the library the hearing model already opened. useMtx held, loaded.
    bool loadApart() {
        if (sd) return true;
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (stage[kHearApart] != kHearInstalled) return false;
        }
        const bool bound = bind(lib, "SherpaOnnxCreateOfflineSpeakerDiarization", api.createApart) &&
                           bind(lib, "SherpaOnnxDestroyOfflineSpeakerDiarization", api.destroyApart) &&
                           bind(lib, "SherpaOnnxOfflineSpeakerDiarizationProcess", api.apart) &&
                           bind(lib, "SherpaOnnxOfflineSpeakerDiarizationResultGetNumSegments", api.apartCount) &&
                           bind(lib, "SherpaOnnxOfflineSpeakerDiarizationResultSortByStartTime", api.apartSorted) &&
                           bind(lib, "SherpaOnnxOfflineSpeakerDiarizationDestroySegment", api.destroySegments) &&
                           bind(lib, "SherpaOnnxOfflineSpeakerDiarizationDestroyResult", api.destroyApartResult);
        if (!bound) return false;
        const std::string seg = plainPath(home(kHearApart) / "segmentation.onnx"), emb = plainPath(home(kHearApart) / "embedding.onnx");
        SherpaOnnxOfflineSpeakerDiarizationConfig c{};
        c.segmentation.pyannote.model = seg.c_str();
        c.segmentation.num_threads = 1;
        c.segmentation.provider = "cpu";
        c.embedding.model = emb.c_str();
        c.embedding.num_threads = 1;
        c.embedding.provider = "cpu";
        c.clustering.num_clusters = -1;   // however many there are
        // How different two voices must be to count as two people. The library's 0.5 took two men for one and,
        // with made voices, a woman and a man for one; 0.2 told three people apart and kept one voice as one.
        c.clustering.threshold = 0.2f;
        if (const char* t = std::getenv("CIMA_TEST_APART")) c.clustering.threshold = float(std::atof(t));  // (for tests: trying other values)
        c.min_duration_on = 0.3f;
        c.min_duration_off = 0.5f;
        sd = api.createApart(&c);
        say(sd ? "telling speakers apart is loaded." : "telling speakers apart didn't open.");
        return sd != nullptr;
    }

    // Where the voice changes in a phrase: who talked from when to when. Empty when it is one voice, or
    // too short to split. useMtx held, loadApart() done.
    std::vector<HearTurn> voiceSpans(const std::vector<float>& samples) {
        const SherpaOnnxOfflineSpeakerDiarizationResult* r = api.apart(sd, samples.data(), int32_t(samples.size()));
        const int n = r ? api.apartCount(r) : 0;
        const SherpaOnnxOfflineSpeakerDiarizationSegment* segs = n > 0 ? api.apartSorted(r) : nullptr;
        // The library's pieces, with one person's pieces in a row joined. Speakers are numbered in the order
        // they first speak, so the first voice is 0.
        std::vector<HearTurn> spans;
        std::vector<int> order;
        for (int i = 0; segs && i < n; ++i) {
            if (std::find(order.begin(), order.end(), segs[i].speaker) == order.end()) order.push_back(segs[i].speaker);
            const int who = int(std::find(order.begin(), order.end(), segs[i].speaker) - order.begin());
            if (!spans.empty() && spans.back().speaker == who) spans.back().end = segs[i].end;
            else spans.push_back({who, segs[i].start, segs[i].end, std::string()});
        }
        if (segs) api.destroySegments(segs);
        if (r) api.destroyApartResult(r);
        // Short pieces are heard badly, and in real rooms one person's quick phrase gets split in two by mistake
        // (a 0.9 second phrase came back as two turns). So a phrase is only split when it's long enough to hold
        // two people and every part is at least a second; otherwise it's one voice.
        bool split = spans.size() > 1 && samples.size() >= size_t(16000 * 2.5);
        for (const HearTurn& sp : spans) split = split && sp.end - sp.start >= 1.0f;
        if (!split) spans.clear();
        return spans;
    }

    // useMtx held, loaded. `samples`: 16 kHz, -1..1.
    bool hear(const float* samples, size_t n, const std::string& languageCode, std::string& text, std::string& detected, std::string& err) {
        if (wctx) return hearCard(samples, n, languageCode, text, detected, err);
        const std::string want = langFor(languageCode);
        if (want != lang) {
            lang = want;
            (model == kHearFast ? cfg.model_config.sense_voice.language : cfg.model_config.whisper.language) = lang.c_str();
            api.setConfig(rec, &cfg);
        }
        const SherpaOnnxOfflineStream* stream = api.createStream(rec);
        if (!stream) { err = "Hearing on this PC didn't start"; return false; }
        // shortcut: Whisper hears 30 seconds at most, so a longer phrase loses its end; cut it into parts if phrases get that long.
        api.accept(stream, 16000, samples, int32_t(n));
        api.decode(rec, stream);
        const SherpaOnnxOfflineRecognizerResult* r = api.result(stream);
        text = r && r->text ? r->text : "";
        detected = r && r->lang ? r->lang : "";
        if (r) api.destroyResult(r);
        api.destroyStream(stream);
        // The Fast model writes the language as <|en|>.
        detected.erase(std::remove_if(detected.begin(), detected.end(), [](char c) { return c == '<' || c == '|' || c == '>'; }), detected.end());
        if (detected.empty()) detected = lang == "auto" ? "" : lang;
        while (!text.empty() && text.front() == ' ') text.erase(0, 1);
        while (!text.empty() && text.back() == ' ') text.pop_back();
        return true;
    }

    void fetch(int which) {
        const fs::path dir = home(which);
        auto fail = [&](const std::string& why) {
            std::error_code ec;
            fs::remove(dir / "pack.zip.part", ec);
            std::lock_guard<std::mutex> lk(mtx);
            stage[which] = there(which) ? kHearInstalled : kHearNone;
            fetching = -1;
            error = why;
        };
        std::error_code ec;
        fs::create_directories(dir, ec);
        const fs::path part = dir / "pack.zip.part";
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (!out) return fail("Couldn't save the download.");
        Http http;
        http.cancel = &stop;
        HttpRequest r;
        r.url = kPackUrl[which];  // (the "apart" pack is two model files, unpacked into its own folder like the others)
        r.followRedirects = true;
        betaRedirect(r);  // (the beta repository's copy, with beta access)
        r.timeoutSec = 7200;
        r.stallSec = 30;
        const ByteSink sink = [&](const char* data, size_t n) {
            out.write(data, std::streamsize(n));
            std::lock_guard<std::mutex> lk(mtx);
            got += n;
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
        if (!unzip(part, dir)) return fail("The download couldn't be unpacked.");
        fs::remove(part, ec);
        if (!there(which)) return fail("The download was incomplete.");
        say("downloaded.");
        std::lock_guard<std::mutex> lk(mtx);
        stage[which] = kHearInstalled;
        fetching = -1;
        loadFailed = false;
        error.clear();
    }
};

Hear::Hear(const fs::path& dir, std::function<void(const std::string&)> log) : p_(new Impl) {
    p_->dir = dir;
    p_->log = std::move(log);
    p_->wanted = &model;
    p_->cardWanted = &onCard;
    for (int which : {0, 1, 2, 3})
        if (p_->there(which)) p_->stage[which] = kHearInstalled;
}

Hear::~Hear() {
    p_->stop = true;
    if (p_->worker.joinable()) p_->worker.join();
    if (gEngine == this) gEngine = nullptr;
    std::lock_guard<std::mutex> lk(p_->useMtx);
    p_->unload();
    p_->unloadCard();
}

void Hear::download(int model) {
    model = std::max(0, std::min(int(kHearCard), model));
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        if (p_->stage[model] != kHearNone || p_->fetching >= 0) return;  // one download at a time
    }
    if (p_->worker.joinable()) p_->worker.join();
    p_->stop = false;
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        p_->stage[model] = kHearDownloading;
        p_->fetching = model;
        p_->got = 0;
        p_->error.clear();
    }
    p_->worker = std::thread([this, model] { p_->fetch(model); });
}

void Hear::cancel() { p_->stop = true; }  // the download notices within a moment and puts the state back

void Hear::remove(int which) {
    which = std::max(0, std::min(int(kHearCard), which));
    p_->stop = true;
    if (p_->worker.joinable()) p_->worker.join();
    std::lock_guard<std::mutex> use(p_->useMtx);
    if (p_->model == which || which == kHearApart) p_->unload();
    if (which == kHearCard) {
        p_->unloadCard();
        p_->cardFailed = false;
    }
    std::error_code ec;
    fs::remove_all(p_->home(which), ec);
    std::lock_guard<std::mutex> lk(p_->mtx);
    p_->stage[which] = kHearNone;
    p_->loadFailed = false;
    p_->error.clear();
}

HearState Hear::state() const {
    HearState s;
    std::lock_guard<std::mutex> lk(p_->mtx);
    s.cardInUse = p_->wctx != nullptr;
    for (int which : {0, 1, 2, 3}) {
        s.stage[which] = p_->stage[which];
        s.diskBytes[which] = p_->stage[which] == kHearInstalled ? folderBytes(p_->home(which)) : 0;
    }
    s.gotBytes = p_->got;
    s.error = p_->error;
    return s;
}

bool Hear::release() {
    std::unique_lock<std::mutex> lk(p_->useMtx, std::try_to_lock);
    if (!lk) return false;
    p_->unload();
    return true;
}

bool Hear::ready() const {
    std::lock_guard<std::mutex> lk(p_->mtx);
    const int want = model.load() == kHearMany ? kHearMany : kHearFast;
    if (want == kHearMany && onCard && p_->stage[kHearCard] == kHearInstalled && !p_->cardFailed) return use;
    return use && p_->stage[want] == kHearInstalled && !p_->loadFailed;
}

bool Hear::transcribe(const std::vector<int16_t>& pcm, const std::string& languageCode, std::string& text,
                      std::string& detected, std::string& err) {
    text.clear();
    detected.clear();
    std::vector<float> samples(pcm.size());
    for (size_t i = 0; i < pcm.size(); ++i) samples[i] = float(pcm[i]) / 32768.f;
    std::lock_guard<std::mutex> use(p_->useMtx);
    if (!p_->load()) { err = "Hearing on this PC couldn't be loaded"; return false; }
    const auto t0 = std::chrono::steady_clock::now();
    if (!p_->hear(samples.data(), samples.size(), languageCode, text, detected, err)) return false;
    if (keep) p_->save(pcm, text);
    char b[96];
    std::snprintf(b, sizeof(b), "%.1f s of speech heard in %.2f s.", double(pcm.size()) / 16000.0,
                  std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    p_->say(b);
    return true;
}

fs::path Hear::keptDir() const { return p_->dir / "kept"; }
int Hear::keptCount() const {
    if (p_->kept < 0) {  // not counted yet in this run
        int n = 0;
        std::error_code ec;
        for (fs::directory_iterator it(keptDir(), ec), end; !ec && it != end; it.increment(ec)) n += it->path().extension() == ".wav";
        p_->kept = n;
    }
    return p_->kept;
}
void Hear::forgetKept() {
    std::lock_guard<std::mutex> use(p_->useMtx);  // not while a phrase is being saved
    std::error_code ec;
    fs::remove_all(keptDir(), ec);
    p_->kept = 0;
}

bool Hear::canSplitVoices() const {
    std::lock_guard<std::mutex> lk(p_->mtx);
    const int want = model.load() == kHearMany ? kHearMany : kHearFast;
    return p_->stage[kHearApart] == kHearInstalled && p_->stage[want] == kHearInstalled && !p_->loadFailed;
}

bool Hear::speakers(const std::vector<int16_t>& pcm, std::vector<HearTurn>& spans) {
    spans.clear();
    std::vector<float> samples(pcm.size());
    for (size_t i = 0; i < pcm.size(); ++i) samples[i] = float(pcm[i]) / 32768.f;
    std::lock_guard<std::mutex> use(p_->useMtx);
    if (!p_->load() || !p_->loadApart()) return false;
    spans = p_->voiceSpans(samples);
    return true;
}

bool Hear::canTellApart() const {
    if (!ready()) return false;
    std::lock_guard<std::mutex> lk(p_->mtx);
    return p_->stage[kHearApart] == kHearInstalled;
}

bool Hear::transcribeTurns(const std::vector<int16_t>& pcm, const std::string& languageCode, std::vector<HearTurn>& turns,
                           std::string& detected, std::string& err) {
    turns.clear();
    detected.clear();
    std::vector<float> samples(pcm.size());
    for (size_t i = 0; i < pcm.size(); ++i) samples[i] = float(pcm[i]) / 32768.f;
    std::lock_guard<std::mutex> use(p_->useMtx);
    if (!p_->load() || !p_->loadApart()) return false;
    const auto t0 = std::chrono::steady_clock::now();
    const std::vector<HearTurn> spans = p_->voiceSpans(samples);
    for (size_t i = 0; i < spans.size(); ++i) {
        // A little of the sound on each side, so a word cut at the boundary is still heard.
        const size_t from = size_t(std::max(0.f, spans[i].start - 0.15f) * 16000.f);
        const size_t to = std::min(samples.size(), size_t((spans[i].end + 0.15f) * 16000.f));
        std::string text, lang;
        if (to <= from || !p_->hear(samples.data() + from, to - from, languageCode, text, lang, err) || text.empty()) continue;
        if (!lang.empty()) detected = lang;
        if (!turns.empty() && turns.back().speaker == spans[i].speaker) turns.back().text += " " + text;  // the same person going on
        else turns.push_back({spans[i].speaker, spans[i].start, spans[i].end, text});
        turns.back().end = spans[i].end;
    }
    if (turns.empty()) {  // no voice found to split: heard as one
        std::string text;
        if (!p_->hear(samples.data(), samples.size(), languageCode, text, detected, err)) return false;
        if (!text.empty()) turns.push_back({0, 0.f, float(samples.size()) / 16000.f, text});
    }
    if (keep) {
        std::string all;
        for (const HearTurn& t : turns) all += "(voice " + std::to_string(t.speaker + 1) + ") " + t.text + " ";
        p_->save(pcm, all);
    }
    char b[96];
    std::snprintf(b, sizeof(b), "%.1f s of speech heard as %d turn(s) in %.2f s.", double(pcm.size()) / 16000.0, int(turns.size()),
                  std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    p_->say(b);
    return true;
}

std::string Hear::transcribeFile(const fs::path& wav, const std::string& languageCode) {
    std::vector<int16_t> pcm;
    {
        std::lock_guard<std::mutex> use(p_->useMtx);
        if (!p_->load()) return "(couldn't be loaded)";
        const SherpaOnnxWave* w = p_->api.readWave(plainPath(wav).c_str());
        if (!w) return "(couldn't read the file)";
        const bool right = w->sample_rate == 16000;
        for (int32_t k = 0; right && k < w->num_samples; ++k) pcm.push_back(int16_t(std::max(-1.f, std::min(1.f, w->samples[k])) * 32767.f));
        p_->api.freeWave(w);
        if (!right) return "(not a 16 kHz file)";
    }
    std::string text, detected, err;
    std::vector<HearTurn> turns;
    const auto t0 = std::chrono::steady_clock::now();
    if (canTellApart() && transcribeTurns(pcm, languageCode, turns, detected, err)) {
        for (const HearTurn& t : turns) text += "(voice " + std::to_string(t.speaker + 1) + ") " + t.text + "  ";
    } else if (!transcribe(pcm, languageCode, text, detected, err)) {
        return "(" + err + ")";
    }
    char b[64];
    std::snprintf(b, sizeof(b), " (%.2f s)", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    return "[" + detected + "] " + text + b;
}
