#include "voicematch.h"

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
const char* const kPackUrl = "https://github.com/Aye7even/CIMA-Box/releases/download/v3.2.1/cimabox-voicematch-win-x64.zip";
const char* const kLibrary = "onnxruntime.dll";
const char* const kVoiceModel = "voice.onnx";  // sound -> what the voice sounds like (256 numbers)
const char* const kMatchModel = "match.onnx";  // speech + its voice + the wanted voice -> speech in the wanted voice
const char* const kLearned = "my-voice.bin";   // the one learned voice of the first version; moved into "voices" when found
// Learned voices: voices/<name>.bin (256 numbers each). The name of the one in use is in voices/in-use.txt.
const size_t kVoiceSize = 256;

std::atomic<VoiceMatch*> gEngine{nullptr};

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

// To another rate by straight lines between samples, after halving by pairs while the sound has
// more than twice the samples wanted (so what's too high to keep doesn't fold back in as noise).
std::vector<float> resampled(const float* in, size_t n, int from, int to) {
    std::vector<float> a(in, in + n);
    while (from >= to * 2) {
        for (size_t i = 0; i + 1 < a.size(); i += 2) a[i / 2] = (a[i] + a[i + 1]) * 0.5f;
        a.resize(a.size() / 2);
        from /= 2;
    }
    if (from == to || a.empty()) return a;
    const double step = double(from) / double(to);
    std::vector<float> out(size_t(double(a.size()) / step));
    for (size_t i = 0; i < out.size(); ++i) {
        const double at = double(i) * step;
        const size_t k = size_t(at);
        const float x = a[k], y = a[std::min(k + 1, a.size() - 1)];
        out[i] = x + (y - x) * float(at - double(k));
    }
    return out;
}

// A WAV file as mono sound at -1..1 and its rate. Plain (16, 24 or 32 bit) and float files; the first half minute.
bool readWav(const fs::path& file, std::vector<float>& mono, int& rate) {
    std::ifstream in(file, std::ios::binary);
    std::vector<char> d((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (d.size() < 44 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0) return false;
    auto u16 = [&](size_t at) { return uint32_t(uint8_t(d[at])) | uint32_t(uint8_t(d[at + 1])) << 8; };
    auto u32 = [&](size_t at) { return u16(at) | u16(at + 2) << 16; };
    uint32_t format = 0, channels = 0, bits = 0;
    rate = 0;
    for (size_t at = 12; at + 8 <= d.size();) {
        const uint32_t size = u32(at + 4);
        const size_t body = at + 8;
        if (std::memcmp(d.data() + at, "fmt ", 4) == 0 && body + 16 <= d.size()) {
            format = u16(body);
            channels = u16(body + 2);
            rate = int(u32(body + 4));
            bits = u16(body + 14);
            if (format == 0xFFFE && body + 26 <= d.size()) format = u16(body + 24);  // the long form: the real format is further in
        } else if (std::memcmp(d.data() + at, "data", 4) == 0) {
            const size_t bytes = bits / 8;
            if (!channels || rate < 8000 || !(format == 1 && (bits == 16 || bits == 24 || bits == 32)) && !(format == 3 && bits == 32)) return false;
            const size_t frames = std::min<size_t>(std::min<size_t>(size, d.size() - body) / (bytes * channels), size_t(rate) * 30);
            mono.resize(frames);
            for (size_t f = 0; f < frames; ++f) {
                double sum = 0;
                for (uint32_t c = 0; c < channels; ++c) {
                    const size_t p = body + (f * channels + c) * bytes;
                    if (format == 3) { float v; std::memcpy(&v, d.data() + p, 4); sum += v; }
                    else if (bits == 16) sum += double(int16_t(u16(p))) / 32768.0;
                    else if (bits == 24) sum += double(int32_t((u16(p) | uint32_t(uint8_t(d[p + 2])) << 16) << 8) >> 8) / 8388608.0;
                    else sum += double(int32_t(u32(p))) / 2147483648.0;
                }
                mono[f] = float(sum / channels);
            }
            return frames > 0;
        }
        at = body + size + (size & 1);
    }
    return false;
}

}  // namespace

void setVoiceMatchEngine(VoiceMatch* m) { gEngine = m; }
VoiceMatch* voiceMatchEngine() { return gEngine; }

struct VoiceMatch::Impl {
    fs::path dir;
    std::function<void(const std::string&)> log;

    mutable std::mutex mtx;  // the state below
    int stage = kMatchNone;
    uint64_t got = 0;
    std::string error, voiceName;
    bool loadFailed = false;  // tried once and couldn't: not tried again until it's downloaded anew
    bool reading = false;
    bool hasVoice = false;

    std::thread worker;
    std::atomic<bool> stop{false};

    std::mutex useMtx;  // one line at a time; also guards loading and unloading
    HMODULE lib{};
    const OrtApi* ort = nullptr;
    OrtEnv* env = nullptr;
    OrtSession* voiceModel = nullptr;
    OrtSession* matchModel = nullptr;
    OrtMemoryInfo* mem = nullptr;
    std::vector<float> target;                 // the learned voice
    std::map<int, std::vector<float>> source;  // what each of the speaking voices sounds like, by key

    bool filesThere() const {
        std::error_code ec;
        return fs::exists(dir / kLibrary, ec) && fs::exists(dir / kVoiceModel, ec) && fs::exists(dir / kMatchModel, ec);
    }

    void say(const std::string& line) const {
        if (log) log("Voice matching: " + line);
    }

    bool fine(OrtStatus* st, std::string& why) {  // true when a library call went well
        if (!st) return true;
        why = ort->GetErrorMessage(st);
        ort->ReleaseStatus(st);
        return false;
    }

    void unload() {  // useMtx held
        if (ort) {
            if (voiceModel) ort->ReleaseSession(voiceModel);
            if (matchModel) ort->ReleaseSession(matchModel);
            if (mem) ort->ReleaseMemoryInfo(mem);
            if (env) ort->ReleaseEnv(env);
        }
        voiceModel = matchModel = nullptr;
        mem = nullptr;
        env = nullptr;
        ort = nullptr;
        if (lib) FreeLibrary(lib);
        lib = HMODULE{};
        source.clear();
    }

    bool load() {  // useMtx held
        if (matchModel) return true;
        {
            std::lock_guard<std::mutex> lk(mtx);
            if (loadFailed || stage != kMatchInstalled) return false;
        }
        auto failed = [&](const std::string& why) {
            say("couldn't be loaded (" + why + "). The voice speaks as it is.");
            unload();
            std::lock_guard<std::mutex> lk(mtx);
            loadFailed = true;
            error = "Voice matching couldn't be loaded on this PC. Remove it and download it again.";
            return false;
        };
        lib = LoadLibraryExW((dir / kLibrary).wstring().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!lib) return failed("Windows error " + std::to_string(GetLastError()));
        using GetBase = const OrtApiBase*(ORT_API_CALL*)(void);
        const GetBase base = reinterpret_cast<GetBase>(GetProcAddress(lib, "OrtGetApiBase"));
        // Asked for by the oldest version that has all that's used here, so a newer or older library in the pack still fits.
        const OrtApiBase* apiBase = base ? base() : nullptr;
        ort = apiBase ? apiBase->GetApi(12) : nullptr;
        if (!ort) return failed("the library is a different version than expected");
        std::string why;
        OrtSessionOptions* so = nullptr;
        const int threads = int(std::min(4u, std::max(2u, std::thread::hardware_concurrency() / 2)));  // faster with more; the game keeps the rest
        bool ok = fine(ort->CreateEnv(ORT_LOGGING_LEVEL_ERROR, "cimabox", &env), why) && fine(ort->CreateSessionOptions(&so), why) &&
                  fine(ort->SetIntraOpNumThreads(so, threads), why) &&
                  fine(ort->CreateSession(env, (dir / kVoiceModel).wstring().c_str(), so, &voiceModel), why) &&
                  fine(ort->CreateSession(env, (dir / kMatchModel).wstring().c_str(), so, &matchModel), why) &&
                  fine(ort->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &mem), why);
        if (so) ort->ReleaseSessionOptions(so);
        if (!ok) return failed(why);
        say("loaded.");
        return true;
    }

    // Runs one of the two models: `inputs` are (name, numbers, shape); the first output's numbers come back.
    struct In { const char* name; const float* data; std::vector<int64_t> shape; };
    bool run(OrtSession* model, const std::vector<In>& inputs, const char* outName, std::vector<float>& out, std::string& why) {
        std::vector<OrtValue*> values(inputs.size(), nullptr);
        std::vector<const char*> names;
        bool ok = true;
        for (size_t i = 0; ok && i < inputs.size(); ++i) {
            size_t count = 1;
            for (int64_t d : inputs[i].shape) count *= size_t(d);
            names.push_back(inputs[i].name);
            ok = fine(ort->CreateTensorWithDataAsOrtValue(mem, const_cast<float*>(inputs[i].data), count * sizeof(float), inputs[i].shape.data(),
                                                          inputs[i].shape.size(), ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &values[i]), why);
        }
        OrtValue* result = nullptr;
        ok = ok && fine(ort->Run(model, nullptr, names.data(), values.data(), values.size(), &outName, 1, &result), why);
        if (ok) {
            OrtTensorTypeAndShapeInfo* info = nullptr;
            size_t count = 0;
            float* data = nullptr;
            ok = fine(ort->GetTensorTypeAndShape(result, &info), why) && fine(ort->GetTensorShapeElementCount(info, &count), why) &&
                 fine(ort->GetTensorMutableData(result, reinterpret_cast<void**>(&data)), why);
            if (info) ort->ReleaseTensorTypeAndShapeInfo(info);
            if (ok) out.assign(data, data + count);
        }
        if (result) ort->ReleaseValue(result);
        for (OrtValue* v : values) if (v) ort->ReleaseValue(v);
        return ok;
    }

    // What the voice in `audio` (at kRate) sounds like. useMtx held, loaded.
    bool voiceOf(const std::vector<float>& audio, std::vector<float>& voice, std::string& why) {
        if (audio.size() < size_t(kRate)) { why = "under a second of sound"; return false; }
        return run(voiceModel, {{"audio", audio.data(), {1, int64_t(audio.size())}}}, "voice", voice, why) && voice.size() == kVoiceSize;
    }

    fs::path voicesDir() const { return dir / "voices"; }
    fs::path voiceFile(const std::string& name) const { return voicesDir() / fs::u8path(name + ".bin"); }
    std::vector<std::string> saved() const {
        std::vector<std::string> out;
        std::error_code ec;
        for (fs::directory_iterator it(voicesDir(), ec), end; !ec && it != end; it.increment(ec))
            if (it->path().extension() == ".bin") out.push_back(it->path().stem().u8string());
        std::sort(out.begin(), out.end());
        return out;
    }
    // A name that can be a file name and isn't taken: "Recording", then "Recording 2", ...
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

    void loadLearned() {  // at start, after a download, and when the voice in use changes
        std::error_code ec;
        if (fs::exists(dir / kLearned, ec)) {  // from the first version, which kept one
            std::string old;
            std::ifstream(dir / "my-voice.txt") >> std::ws && std::getline(std::ifstream(dir / "my-voice.txt"), old);
            fs::create_directories(voicesDir(), ec);
            const std::string name = freeName(old.empty() ? "My voice" : old);
            fs::rename(dir / kLearned, voiceFile(name), ec);
            fs::remove(dir / "my-voice.txt", ec);
            std::ofstream(voicesDir() / "in-use.txt") << name;
        }
        const std::vector<std::string> have = saved();
        std::string name;
        std::getline(std::ifstream(voicesDir() / "in-use.txt"), name);
        if (std::find(have.begin(), have.end(), name) == have.end()) name = have.empty() ? std::string() : have.front();
        std::vector<float> v(kVoiceSize);
        std::ifstream in(voiceFile(name), std::ios::binary);
        const bool ok = !name.empty() && in && in.read(reinterpret_cast<char*>(v.data()), std::streamsize(kVoiceSize * sizeof(float)));
        std::lock_guard<std::mutex> use(useMtx);
        std::lock_guard<std::mutex> lk(mtx);
        hasVoice = ok;
        target = ok ? v : std::vector<float>();
        voiceName = ok ? name : std::string();
    }

    void learn(const fs::path& wav) {
        std::vector<float> mono;
        int rate = 0;
        if (!readWav(wav, mono, rate)) {
            std::lock_guard<std::mutex> lk(mtx);
            reading = false;
            error = "That recording couldn't be read. Pick a WAV file.";
            return;
        }
        learnSound(std::move(mono), rate, wav.filename().u8string());
    }

    void learnSound(std::vector<float> mono, int rate, const std::string& name) {
        auto done = [&](const std::string& why) {
            std::lock_guard<std::mutex> lk(mtx);
            reading = false;
            error = why;
        };
        std::vector<float> voice;
        mono = resampled(mono.data(), mono.size(), rate, kRate);
        if (mono.size() < size_t(kRate) * 3) return done("That recording is too short. It needs at least 3 seconds of talking.");
        double loud = 0;
        for (float v : mono) loud += double(v) * v;
        if (std::sqrt(loud / double(mono.size())) < 0.003) return done("That recording is silent. Check your microphone and try again.");
        std::string why;
        {
            std::lock_guard<std::mutex> use(useMtx);
            if (!load()) return done("Voice matching couldn't be loaded on this PC.");
            if (!voiceOf(mono, voice, why)) {
                say("the recording couldn't be learned (" + why + ").");
                return done("That recording couldn't be learned from. Try another one.");
            }
            std::error_code ec;
            fs::create_directories(voicesDir(), ec);
            const std::string as = freeName(name);
            std::ofstream(voiceFile(as), std::ios::binary).write(reinterpret_cast<const char*>(voice.data()), std::streamsize(voice.size() * sizeof(float)));
            {   // the recording itself (16-bit, as much as was learned from), so it can be played back
                std::vector<int16_t> pcm(std::min(mono.size(), size_t(kRate) * 30));
                for (size_t k = 0; k < pcm.size(); ++k) pcm[k] = int16_t(std::max(-1.f, std::min(1.f, mono[k])) * 32767.f);
                std::ofstream(voicesDir() / fs::u8path(as + ".pcm"), std::ios::binary).write(reinterpret_cast<const char*>(pcm.data()), std::streamsize(pcm.size() * sizeof(int16_t)));
            }
            std::ofstream(voicesDir() / "in-use.txt") << as;  // the new one is the one in use
        }
        loadLearned();
        say("learned a voice from a recording.");
        done("");
    }

    void fetch() {
        auto fail = [&](const std::string& why) {
            std::error_code ec;
            fs::remove(dir / "pack.zip.part", ec);
            std::lock_guard<std::mutex> lk(mtx);
            stage = filesThere() ? kMatchInstalled : kMatchNone;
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
        r.url = kPackUrl;
        r.followRedirects = true;
        betaRedirect(r);  // (the beta repository's copy, with beta access)
        r.timeoutSec = 3600;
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
        if (!filesThere()) return fail("The download was incomplete.");
        say("downloaded.");
        std::lock_guard<std::mutex> lk(mtx);
        stage = kMatchInstalled;
        loadFailed = false;
        error.clear();
    }
};

VoiceMatch::VoiceMatch(const fs::path& dir, std::function<void(const std::string&)> log) : p_(new Impl) {
    p_->dir = dir;
    p_->log = std::move(log);
    if (p_->filesThere()) {
        p_->stage = kMatchInstalled;
        p_->loadLearned();
    }
}

VoiceMatch::~VoiceMatch() {
    p_->stop = true;
    if (p_->worker.joinable()) p_->worker.join();
    if (gEngine == this) gEngine = nullptr;
    std::lock_guard<std::mutex> lk(p_->useMtx);
    p_->unload();
}

void VoiceMatch::download() {
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        if (p_->stage != kMatchNone || p_->reading) return;
    }
    if (p_->worker.joinable()) p_->worker.join();
    p_->stop = false;
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        p_->stage = kMatchDownloading;
        p_->got = 0;
        p_->error.clear();
    }
    p_->worker = std::thread([this] { p_->fetch(); });
}

void VoiceMatch::cancel() { p_->stop = true; }  // the download notices within a moment and puts the state back

void VoiceMatch::remove() {
    p_->stop = true;
    if (p_->worker.joinable()) p_->worker.join();
    std::lock_guard<std::mutex> use(p_->useMtx);
    p_->unload();
    p_->target.clear();
    std::error_code ec;
    fs::remove_all(p_->dir, ec);
    std::lock_guard<std::mutex> lk(p_->mtx);
    p_->stage = kMatchNone;
    p_->loadFailed = p_->hasVoice = false;
    p_->voiceName.clear();
    p_->error.clear();
}

void VoiceMatch::learnVoice(const fs::path& wav) {
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        if (p_->stage != kMatchInstalled || p_->reading) return;
        p_->reading = true;
        p_->error.clear();
    }
    if (p_->worker.joinable()) p_->worker.join();
    p_->worker = std::thread([this, wav] { p_->learn(wav); });
}

void VoiceMatch::learnRecording(std::vector<float> mono, int rate) {
    {
        std::lock_guard<std::mutex> lk(p_->mtx);
        if (p_->stage != kMatchInstalled || p_->reading) return;
        p_->reading = true;
        p_->error.clear();
    }
    if (p_->worker.joinable()) p_->worker.join();
    p_->worker = std::thread([this, mono = std::move(mono), rate]() mutable { p_->learnSound(std::move(mono), rate, "Recording"); });
}

void VoiceMatch::useVoice(const std::string& name) {
    std::ofstream(p_->voicesDir() / "in-use.txt") << name;
    p_->loadLearned();
}

void VoiceMatch::renameVoice(const std::string& name, const std::string& to) {
    const std::string as = p_->freeName(to);
    std::error_code ec;
    fs::rename(p_->voiceFile(name), p_->voiceFile(as), ec);
    if (ec) return;
    fs::rename(p_->voicesDir() / fs::u8path(name + ".pcm"), p_->voicesDir() / fs::u8path(as + ".pcm"), ec);
    std::string inUse;
    std::getline(std::ifstream(p_->voicesDir() / "in-use.txt"), inUse);
    if (inUse == name) std::ofstream(p_->voicesDir() / "in-use.txt") << as;
    p_->loadLearned();
}

bool VoiceMatch::recordingOf(const std::string& name, std::vector<int16_t>& pcm) const {
    std::ifstream in(p_->voicesDir() / fs::u8path(name + ".pcm"), std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    pcm.resize(bytes.size() / sizeof(int16_t));
    std::memcpy(pcm.data(), bytes.data(), pcm.size() * sizeof(int16_t));
    return !pcm.empty();
}

void VoiceMatch::forgetVoice(const std::string& name) {
    std::error_code ec;
    fs::remove(p_->voicesDir() / fs::u8path(name + ".pcm"), ec);
    fs::remove(p_->voiceFile(name), ec);
    p_->loadLearned();  // the next one, or none
}

MatchState VoiceMatch::state() const {
    MatchState s;
    std::lock_guard<std::mutex> lk(p_->mtx);
    s.stage = p_->stage;
    s.gotBytes = p_->got;
    s.error = p_->error;
    s.diskBytes = p_->stage == kMatchInstalled ? folderBytes(p_->dir) : 0;
    s.reading = p_->reading;
    s.voiceName = p_->hasVoice ? p_->voiceName : std::string();
    if (p_->stage == kMatchInstalled) s.voices = p_->saved();
    return s;
}

bool VoiceMatch::release() {
    std::unique_lock<std::mutex> lk(p_->useMtx, std::try_to_lock);
    if (!lk) return false;
    p_->unload();
    return true;
}

bool VoiceMatch::ready() const {
    std::lock_guard<std::mutex> lk(p_->mtx);
    return use && p_->stage == kMatchInstalled && !p_->loadFailed && p_->hasVoice;
}

bool VoiceMatch::convert(const float* speech, size_t n, int rate, int voiceKey, std::vector<float>& out) {
    if (!ready() || !speech || n == 0 || rate <= 0) return false;
    const std::vector<float> audio = resampled(speech, n, rate, kRate);
    std::lock_guard<std::mutex> use(p_->useMtx);
    if (!p_->load() || p_->target.size() != kVoiceSize) return false;
    std::string why;
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<float>& from = p_->source[voiceKey];
    if (from.empty() && !p_->voiceOf(audio, from, why)) {  // the first line in this voice: learn what it sounds like
        p_->source.erase(voiceKey);
        p_->say("this line stays as it is (" + why + ").");
        return false;
    }
    const bool ok = p_->run(p_->matchModel,
                            {{"audio", audio.data(), {1, int64_t(audio.size())}},
                             {"source", from.data(), {1, int64_t(kVoiceSize), 1}},
                             {"target", p_->target.data(), {1, int64_t(kVoiceSize), 1}}},
                            "speech", out, why);
    if (!ok || out.empty()) {
        p_->say("this line stays as it is (" + why + ").");
        return false;
    }
    char b[96];
    std::snprintf(b, sizeof(b), "%.1f s of speech matched in %.2f s.", double(audio.size()) / kRate,
                  std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    p_->say(b);
    return true;
}
