#include "qwen.h"

#include "engine.h"
#include "hear.h"
#include "http.h"
#include "updater.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#include <random>
#include <thread>

namespace fs = std::filesystem;
using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

namespace {

// llama.cpp's release with Qwen3-TTS and cloning from a recording's own words.
const char* const kEngineTag = "v1.1.0";
// The model files, converted from Alibaba's own by the release workflow and published with CIMA Box.
const char* const kFilesUrl = "https://github.com/Aye7even/CIMA-Box/releases/latest/download/";

const std::vector<QwenModel> kCatalog = {
    {"0.6b-q4", "Qwen3-TTS 0.6B", "Compact", "cimabox-qwen3-tts-0.6b-q4.gguf", "cimabox-qwen3-tts-0.6b-sound.gguf", 1.1, 3200,
     "The smallest. For cards with 6 GB, or when a game needs the room."},
    {"0.6b-q8", "Qwen3-TTS 0.6B", "Full", "cimabox-qwen3-tts-0.6b-q8.gguf", "cimabox-qwen3-tts-0.6b-sound.gguf", 1.4, 3400,
     "The small model at full precision."},
    {"1.7b-q4", "Qwen3-TTS 1.7B", "Compact", "cimabox-qwen3-tts-1.7b-q4.gguf", "cimabox-qwen3-tts-1.7b-sound.gguf", 1.9, 3800,
     "The larger model: steadier and closer to your voice. For cards with 8 GB or more."},
    {"1.7b-q8", "Qwen3-TTS 1.7B", "Full", "cimabox-qwen3-tts-1.7b-q8.gguf", "cimabox-qwen3-tts-1.7b-sound.gguf", 2.7, 4400,
     "The larger model at full precision. For cards with 12 GB or more."},
};

const char* const kLanguages[] = {"zh", "en", "de", "it", "pt", "es", "ja", "ko", "fr", "ru"};

QwenVoice* gEngine = nullptr;

#include "finetune_py.inl"

const char* const kTrainingReadMe =
    "Fine-tuning Qwen3-TTS on your voice\r\n"
    "\r\n"
    "CIMA Box wrote this folder. Training does not run inside CIMA Box: it runs here, with the Qwen team's own\r\n"
    "training scripts, on a PC with an NVIDIA graphics card.\r\n"
    "\r\n"
    "1. Install Python 3.10 or newer (python.org).\r\n"
    "2. Open a terminal in this folder and install what the training needs:\r\n"
    "       pip install torch --index-url https://download.pytorch.org/whl/cu124\r\n"
    "       pip install qwen-tts accelerate sentencepiece huggingface_hub\r\n"
    "3. Run:  python finetune.py\r\n"
    "   It downloads the model to start from (2.5 GB for 0.6B, 4.5 GB for 1.7B), trains, and writes the result\r\n"
    "   to the folder \"for CIMA Box\". Keep about 15 GB of the disk free for 0.6B, and 30 GB for 1.7B.\r\n"
    "4. In CIMA Box: Local Voice > Qwen3-TTS > Fine-tuning > Add a fine-tuned model, and pick model.gguf there.\r\n"
    "\r\n"
    "In this folder\r\n"
    "   data             your recordings\r\n"
    "   train_raw.jsonl  each recording with the words heard in it. Read it through and correct the words:\r\n"
    "                    the training goes by them.\r\n"
    "   settings.json    the model to start from and the training settings chosen in CIMA Box\r\n"
    "\r\n"
    "More recordings give a better result: a few minutes of speech at least. To add some, put WAV files in\r\n"
    "data and a line for each in train_raw.jsonl.\r\n"
    "\r\n"
    "The Qwen team's training code is run with corrections (finetune.py says which, and why): as published it\r\n"
    "makes a model worse. With them, these steps were run from start to finish on a very small set, and the\r\n"
    "result spoke correctly. How much a full training run improves a voice has not been measured.\r\n";

// A name as a folder can be called.
std::string safeName(std::string name) {
    for (char& ch : name)
        if (std::strchr("\\/:*?\"<>|", ch) || static_cast<unsigned char>(ch) < 32) ch = '_';
    if (name.size() > 40) name.resize(40);
    while (!name.empty() && (name.back() == ' ' || name.back() == '.')) name.pop_back();
    return name.empty() ? std::string("My model") : name;
}

std::vector<int16_t> down16k(const std::vector<int16_t>& at24) {
    std::vector<int16_t> out(at24.size() * 2 / 3);
    for (size_t i = 0; i < out.size(); ++i) {
        const double at = double(i) * 1.5;
        const size_t k = std::min(at24.size() - 1, size_t(at)), k1 = std::min(at24.size() - 1, k + 1);
        out[i] = int16_t(double(at24[k]) + (double(at24[k1]) - double(at24[k])) * (at - double(k)));
    }
    return out;
}

uint64_t sizeOf(const fs::path& p) {
    std::error_code ec;
    const uintmax_t n = fs::file_size(p, ec);
    return ec ? 0 : uint64_t(n);
}

std::string base64(const std::string& in) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((in.size() + 2) / 3 * 4);
    for (size_t i = 0; i < in.size(); i += 3) {
        const uint32_t a = static_cast<unsigned char>(in[i]);
        const uint32_t b = i + 1 < in.size() ? static_cast<unsigned char>(in[i + 1]) : 0;
        const uint32_t c = i + 2 < in.size() ? static_cast<unsigned char>(in[i + 2]) : 0;
        const uint32_t v = (a << 16) | (b << 8) | c;
        out += t[(v >> 18) & 63];
        out += t[(v >> 12) & 63];
        out += i + 1 < in.size() ? t[(v >> 6) & 63] : '=';
        out += i + 2 < in.size() ? t[v & 63] : '=';
    }
    return out;
}

// 16-bit mono sound as a WAV file.
std::string wavOf(const std::vector<int16_t>& pcm, int rate) {
    std::string w(44, '\0');
    auto put32 = [&](size_t at, uint32_t v) { std::memcpy(&w[at], &v, 4); };
    auto put16 = [&](size_t at, uint16_t v) { std::memcpy(&w[at], &v, 2); };
    const uint32_t bytes = uint32_t(pcm.size() * 2);
    std::memcpy(&w[0], "RIFF", 4);
    put32(4, 36 + bytes);
    std::memcpy(&w[8], "WAVEfmt ", 8);
    put32(16, 16);
    put16(20, 1);
    put16(22, 1);
    put32(24, uint32_t(rate));
    put32(28, uint32_t(rate) * 2);
    put16(32, 2);
    put16(34, 16);
    std::memcpy(&w[36], "data", 4);
    put32(40, bytes);
    w.append(reinterpret_cast<const char*>(pcm.data()), bytes);
    return w;
}

std::string trimmed(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// The last thing the engine wrote, for the message when it didn't start.
std::string lastLineOf(const fs::path& logFile) {
    std::ifstream f(logFile, std::ios::binary);
    if (!f) return {};
    f.seekg(0, std::ios::end);
    const std::streamoff size = f.tellg();
    const std::streamoff from = size > 2000 ? size - 2000 : 0;
    f.seekg(from);
    std::string tail(size_t(size - from), '\0');
    f.read(tail.data(), std::streamsize(tail.size()));
    std::string best, line;
    for (char c : tail + "\n") {
        if (c == '\n' || c == '\r') {
            if (line.find_first_not_of(" \t") != std::string::npos) best = line;
            line.clear();
        } else {
            line += c;
        }
    }
    return best.size() > 160 ? best.substr(0, 160) : best;
}

// The part of a recording the model is given: the quiet at both ends off, and no more than ten seconds
// (it follows a voice from that much; more makes every line slower), cut where the talking pauses.
std::vector<int16_t> clipOf(const std::vector<int16_t>& pcm) {
    const size_t rate = size_t(QwenVoice::kRate), win = rate / 100;
    auto quiet = [&](size_t at) {
        int peak = 0;
        for (size_t k = at; k < std::min(pcm.size(), at + win); ++k) peak = std::max(peak, std::abs(int(pcm[k])));
        return peak < 104;  // -50 dB
    };
    size_t from = 0, to = pcm.size();
    while (from + win < to && quiet(from)) from += win;
    while (to > from + win && quiet(to - win)) to -= win;
    from = from > win * 10 ? from - win * 10 : 0;
    to = std::min(pcm.size(), to + win * 20);
    if (to - from > rate * 21 / 2) {
        size_t best = from + rate * 10;
        double least = 1e18;
        for (size_t at = from + rate * 17 / 2; at + win <= from + rate * 21 / 2; at += win) {
            double e = 0;
            for (size_t k = at; k < at + win; ++k) e += double(pcm[k]) * pcm[k];
            if (e < least) { least = e; best = at + win / 2; }
        }
        to = best;
    }
    return std::vector<int16_t>(pcm.begin() + long(from), pcm.begin() + long(to));
}

// Sound at one rate handed on at another, a piece at a time, with the quiet after the last word left off.
// (The smaller model sometimes goes on for seconds after the words: nothing of that should be played.)
class Outlet {
public:
    Outlet(int from, int to, const std::function<void(const char*, size_t)>& sink) : step_(double(from) / double(to)), to_(to), sink_(sink) {}
    void take(const char* bytes, size_t n) {
        odd_.append(bytes, n);
        const size_t count = odd_.size() / 2;
        const size_t had = in_.size();
        in_.resize(had + count);
        std::memcpy(in_.data() + had, odd_.data(), count * 2);
        odd_.erase(0, count * 2);
        std::vector<int16_t> out;
        while (true) {
            const size_t k = size_t(at_);
            if (k + 1 >= in_.size()) break;
            const double f = at_ - double(k);
            out.push_back(int16_t(std::lround(double(in_[k]) * (1.0 - f) + double(in_[k + 1]) * f)));
            at_ += step_;
        }
        const size_t drop = std::min(in_.size() > 0 ? in_.size() - 1 : 0, size_t(at_));
        in_.erase(in_.begin(), in_.begin() + long(drop));
        at_ -= double(drop);
        // Quiet is held back until something louder follows it.
        for (int16_t v : out) {
            held_.push_back(v);
            if (std::abs(int(v)) >= 200) {
                sink_(reinterpret_cast<const char*>(held_.data()), held_.size() * 2);
                made += held_.size();
                held_.clear();
            }
        }
    }
    void end() {
        const size_t keep = std::min(held_.size(), size_t(to_) * 15 / 100);  // 150 ms of it, so the last word isn't clipped
        if (keep) sink_(reinterpret_cast<const char*>(held_.data()), keep * 2);
        made += keep;
        held_.clear();
    }
    size_t made = 0;  // samples handed on

private:
    double step_, at_ = 0;
    int to_;
    const std::function<void(const char*, size_t)>& sink_;
    std::string odd_;
    std::vector<int16_t> in_, held_;
};

}  // namespace

const std::vector<QwenModel>& qwenCatalog() { return kCatalog; }
const QwenModel* findQwenModel(const std::string& id) {
    for (const QwenModel& m : kCatalog)
        if (id == m.id) return &m;
    return nullptr;
}

void setQwenEngine(QwenVoice* q) { gEngine = q; }
QwenVoice* qwenEngine() { return gEngine; }

struct QwenVoice::Impl {
    fs::path dir, voices;
    std::function<void(const std::string&)> log;
    QwenVoice* self = nullptr;

    mutable std::mutex mx;  // everything below, unless it says otherwise
    QwenState st;
    std::string wantId, gpuName;
    bool wantCard = true, closer = true;
    QwenSampling sampling;
    std::deque<std::string> queue;                       // downloads waiting
    std::map<std::string, std::shared_ptr<std::atomic<bool>>> stops;  // one per download waiting or running
    std::condition_variable wake;
    bool quit = false;

    // The engine that is running (the runner thread's; `url` and `key` are read under mx).
    Proc proc;
    std::string url, key, runningId;
    bool runningOnCard = false;
    bool fellBack = false;    // it is on the processor because the card couldn't take it
    int failures = 0;         // starts that failed in a row for wantId
    Clock::time_point cardReadAt{};

    // The recording as the model is given it: read once per recording.
    struct Voice { std::string wavB64, words; fs::file_time_type stamp{}; };
    std::map<std::string, Voice> voiceCache;

    std::mutex sayMx;  // one line at a time
    std::thread downloader, runner, tuner;
    std::atomic<bool> never{false};

    fs::path engineDir() const { return dir / "engine"; }
    fs::path fileOf(const char* name) const { return dir / name; }
    fs::path voiceFile(const std::string& name, const char* ext = ".pcm") const { return voices / fs::u8path(name + ext); }

    bool hasFiles(const QwenModel& m) const {
        std::error_code ec;
        return fs::exists(fileOf(m.file), ec) && fs::exists(fileOf(m.sound), ec) && fs::exists(engineDir() / "ok.txt", ec);
    }
    bool have(const std::string& id) const {  // mx held: as refresh() last found it
        for (const QwenModelState& m : st.models)
            if (m.id == id) return m.stage == kQwenInstalled;
        for (const QwenModelState& m : st.added)
            if (m.id == id) return true;
        return false;
    }
    // A fine-tuned model that was added: "added:<name>" is the folder added/<name>.
    static bool isAdded(const std::string& id) { return id.rfind("added:", 0) == 0; }
    fs::path addedDir(const std::string& id) const { return dir / "added" / fs::u8path(id.substr(6)); }
    // The two files of a model, and what to call it. False when there's no such model.
    bool filesOf(const std::string& id, fs::path& model, fs::path& sound, std::string& label, int& cardMb) const {
        if (isAdded(id)) {
            model = addedDir(id) / "model.gguf";
            sound = addedDir(id) / "sound.gguf";
            label = id.substr(6);
            cardMb = 0;
            return true;
        }
        const QwenModel* m = findQwenModel(id);
        if (!m) return false;
        model = fileOf(m->file);
        sound = fileOf(m->sound);
        label = std::string(m->name) + " (" + m->size + ")";
        cardMb = m->cardMb;
        return true;
    }
    // A step in the background (writing a training folder, adding a model), one at a time.
    void inBackground(std::function<std::string(std::string& note)> work) {
        {
            std::lock_guard<std::mutex> lk(mx);
            if (st.tuneBusy) return;
            st.tuneBusy = true;
            st.tuneFailed = false;
            st.tuneNote.clear();
        }
        if (tuner.joinable()) tuner.join();
        tuner = std::thread([this, work] {
            std::string note;
            const std::string why = work(note);
            std::lock_guard<std::mutex> lk(mx);
            st.tuneBusy = false;
            st.tuneFailed = !why.empty();
            st.tuneNote = why.empty() ? note : why;
            refresh();
        });
    }

    void refresh() {  // mx held
        st.models.resize(kCatalog.size());
        uint64_t disk = 0;
        std::error_code ec;
        for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_regular_file(ec)) disk += uint64_t(it->file_size(ec));
        st.diskBytes = disk;
        for (size_t i = 0; i < kCatalog.size(); ++i) {
            QwenModelState& s = st.models[i];
            s.id = kCatalog[i].id;
            if (s.stage == kQwenDownloading) continue;
            const bool there = hasFiles(kCatalog[i]);
            s.stage = there ? kQwenInstalled : kQwenNone;
            s.bytes = there ? sizeOf(fileOf(kCatalog[i].file)) + sizeOf(fileOf(kCatalog[i].sound)) : 0;
        }
        st.added.clear();
        for (fs::directory_iterator it(dir / "added", ec), end; !ec && it != end; it.increment(ec)) {
            if (!fs::exists(it->path() / "model.gguf", ec) || !fs::exists(it->path() / "sound.gguf", ec)) continue;
            QwenModelState s;
            s.id = "added:" + it->path().filename().u8string();
            s.stage = kQwenInstalled;
            s.bytes = sizeOf(it->path() / "model.gguf") + sizeOf(it->path() / "sound.gguf");
            st.added.push_back(s);
        }
    }
    QwenModelState* model(const std::string& id) {  // mx held
        for (QwenModelState& m : st.models)
            if (m.id == id) return &m;
        return nullptr;
    }

    // ---- downloads

    // One file of the release, saved as `name`. "" when it's there.
    std::string fetch(const char* name, std::atomic<bool>& stop, const std::function<void(uint64_t)>& progress) {
        std::error_code ec;
        if (fs::exists(fileOf(name), ec)) return {};
        const fs::path part = dir / (std::string(name) + ".part");
        fs::remove(part, ec);
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (!out) return "Couldn't save the download.";
        std::atomic<bool> writeFailed{false};
        uint64_t got = 0;
        const ByteSink sink = [&](const char* p, size_t n) {
            out.write(p, std::streamsize(n));
            if (!out) writeFailed = true;
            got += n;
            progress(got);
        };
        Http http;
        http.cancel = &stop;
        http.stop = &writeFailed;
        HttpRequest r;
        r.url = std::string(kFilesUrl) + name;
        r.sink = &sink;
        r.followRedirects = true;
        betaRedirect(r);  // (the beta repository's copy, with beta access)
        r.timeoutSec = 12 * 60 * 60;
        r.stallSec = 60;
        long status = 0;
        std::string body, err;
        const bool ok = http.perform(r, status, body, err);
        out.close();
        std::string why;
        if (stop) why = "cancelled";
        else if (writeFailed) why = "Not enough free space on the disk.";
        else if (!ok) why = "Couldn't download it. Check your connection and try again.";
        else if (status == 404) why = "This model isn't in the newest release yet.";
        else if (status != 200) why = "The download was refused (" + std::to_string(status) + ").";
        if (!why.empty()) { fs::remove(part, ec); return why; }
        fs::rename(part, fileOf(name), ec);
        return ec ? "Couldn't save the download." : std::string();
    }

    void doDownload(const std::string& id, std::atomic<bool>& stop) {
        const QwenModel* m = findQwenModel(id);
        if (!m) return;
        std::error_code ec;
        fs::create_directories(dir, ec);
        const double soundGb = std::string(m->id).rfind("0.6b", 0) == 0 ? 0.76 : 0.84;
        const uint64_t modelBytes = uint64_t((m->gb - soundGb) * 1e9);
        const uint64_t soundBytes = fs::exists(fileOf(m->sound), ec) ? 0 : uint64_t(soundGb * 1e9);
        uint64_t before = 0;
        auto progress = [&](uint64_t got) {
            std::lock_guard<std::mutex> lk(mx);
            if (QwenModelState* s = model(id)) s->got = before + got;
        };
        {
            std::lock_guard<std::mutex> lk(mx);
            if (QwenModelState* s = model(id)) { s->total = modelBytes + soundBytes; s->got = 0; }
        }
        std::string why;
        if (engineServer(engineDir()).empty()) {
            why = installEngine(kEngineTag, dir, engineDir(), false, stop, [](uint64_t, uint64_t) {});
            if (why.empty()) log("Qwen3-TTS: the engine is installed.");
        }
        if (why.empty()) why = fetch(m->sound, stop, progress);
        before = soundBytes;
        if (why.empty()) why = fetch(m->file, stop, progress);
        std::lock_guard<std::mutex> lk(mx);
        if (QwenModelState* s = model(id)) {
            s->stage = kQwenNone;
            s->error = why == "cancelled" ? std::string() : why;
        }
        refresh();
        if (why.empty()) log(std::string("Qwen3-TTS: ") + m->name + " (" + m->size + ") is installed.");
        else if (why != "cancelled") log("Qwen3-TTS: the download failed: " + why);
        wake.notify_all();
    }

    void downloadLoop() {
        while (true) {
            std::string id;
            std::shared_ptr<std::atomic<bool>> stop;
            {
                std::unique_lock<std::mutex> lk(mx);
                wake.wait(lk, [&] { return quit || !queue.empty(); });
                if (quit) return;
                id = queue.front();
                queue.pop_front();
                stop = stops[id];
            }
            if (stop && !*stop) doDownload(id, *stop);
            std::lock_guard<std::mutex> lk(mx);
            stops.erase(id);
            if (QwenModelState* s = model(id); s && s->stage == kQwenDownloading) s->stage = kQwenNone;
            refresh();
            wake.notify_all();
        }
    }

    // ---- the engine

    void stopEngine() {  // runner thread (or with it stopped)
        endProc(proc);
        std::lock_guard<std::mutex> lk(mx);
        url.clear();
        key.clear();
        runningId.clear();
        st.loaded.clear();
        st.loading = false;
        st.device.clear();
        st.cardMb = -1;
        wake.notify_all();
    }

    // Starts the engine with `id`. True once it answers.
    bool startEngine(const std::string& id, bool onCard, std::string& why) {
        fs::path modelFile, soundFile;
        std::string label;
        int needMb = 0;
        if (!filesOf(id, modelFile, soundFile, label, needMb)) { why = "The model isn't installed."; return false; }
        if (engineServer(engineDir()).empty()) {  // (an added model, on a PC where none was downloaded)
            why = installEngine(kEngineTag, dir, engineDir(), false, never, [](uint64_t, uint64_t) {});
            if (!why.empty()) return false;
        }
        const fs::path exe = engineServer(engineDir());
        std::string prefer;
        {
            std::lock_guard<std::mutex> lk(mx);
            prefer = gpuName;
        }
        std::string device, name;
        long totalMb = 0, freeMb = 0;
        if (onCard) device = engineDevice(exe, dir, prefer, name, totalMb, freeMb);
        if (onCard && !name.empty()) {
            const long inUse = cardInUseMb();
            if (inUse >= 0 && totalMb > 0 && inUse <= totalMb) freeMb = std::min(freeMb, totalMb - inUse);
            char line[300];
            std::snprintf(line, sizeof(line), "Qwen3-TTS: graphics card %s, %.1f GB with %.1f GB free.", name.c_str(), totalMb / 1024.0, freeMb / 1024.0);
            log(needMb ? std::string(line) + " This model takes about " + std::to_string(needMb / 1024) + "." + std::to_string(needMb % 1024 * 10 / 1024) + " GB." : std::string(line));
        }
        std::random_device rd;
        static const char* digits = "0123456789abcdef";
        std::string newKey;
        for (int i = 0; i < 32; ++i) newKey += digits[rd() & 15];
        // A port picked at random, and another one when that turns out to be taken (the engine then stops at once,
        // saying its server couldn't start).
        bool up = false;
        std::string base;
        const fs::path logFile = dir / "engine.log";
        const auto t0 = Clock::now();
        for (int attempt = 0; attempt < 4 && !up; ++attempt) {
        const int port = 30000 + int(rd() % 9000);
        // One line at a time, and room for a long line with ten seconds of recording in front of it: a
        // fraction of the engine's default, which would take about 3 GB more of the card.
        std::vector<std::string> args = {"-m", modelFile.u8string(), "-mm", soundFile.u8string(), "--host", "127.0.0.1", "--port",
                                         std::to_string(port), "--api-key", newKey, "-c", "4096", "-np", "1", "-ngl", onCard ? "99" : "0"};
        if (!onCard) args.push_back("--no-mmproj-offload");
        if (!device.empty()) { args.push_back("--device"); args.push_back(device); }
        if (!spawn(exe, args, exe.parent_path(), logFile, proc)) { why = "The engine couldn't be started."; return false; }
        base = "http://127.0.0.1:" + std::to_string(port);
        while (alive(proc) && Clock::now() - t0 < std::chrono::seconds(180)) {
            {
                std::lock_guard<std::mutex> lk(mx);
                if (quit || wantId != id || !self->use) break;
            }
            Http http;
            HttpRequest r;
            r.url = base + "/health";
            r.timeoutSec = 3;
            long status = 0;
            std::string body, err;
            if (http.perform(r, status, body, err) && status == 200) { up = true; break; }
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
        }
        if (up || alive(proc) || lastLineOf(logFile).find("HTTP server error") == std::string::npos) break;
        endProc(proc);
        }
        if (!up) {
            const bool died = !alive(proc);
            endProc(proc);
            why = died ? "The engine stopped while loading the model: " + lastLineOf(logFile) : "The model didn't finish loading.";
            return false;
        }
        {   // A first line, thrown away: the first one takes several seconds longer than the rest.
            const std::string payload = json{{"input", "Hello."}, {"lang", "en"}, {"response_format", "pcm16"}, {"stream", false}, {"n_predict", 30}}.dump();
            Http http;
            HttpRequest r;
            r.url = base + "/tts";
            r.headers = {"Content-Type: application/json", "Authorization: Bearer " + newKey};
            r.body = &payload;
            r.timeoutSec = 120;
            long status = 0;
            std::string body, err;
            http.perform(r, status, body, err);
        }
        std::lock_guard<std::mutex> lk(mx);
        url = base;
        key = newKey;
        runningId = id;
        runningOnCard = onCard;
        st.loaded = id;
        st.onCard = onCard;
        st.device = onCard ? name : std::string();
        char line[200];
        std::snprintf(line, sizeof(line), "Qwen3-TTS: %s is loaded %s, after %.1f s.", label.c_str(), onCard ? "on the graphics card" : "on the processor",
                      std::chrono::duration<double>(Clock::now() - t0).count());
        log(line);
        return true;
    }

    void runLoop() {
        while (true) {
            std::string id;
            bool card = true;
            {
                std::unique_lock<std::mutex> lk(mx);
                wake.wait_for(lk, std::chrono::milliseconds(500));
                if (quit) break;
                if (self->use && have(wantId) && failures < 2) id = wantId;
                card = wantCard;
            }
            const bool running = alive(proc);
            if (!runningId.empty() && !running) {
                log("Qwen3-TTS: the engine stopped by itself: " + lastLineOf(dir / "engine.log"));
                stopEngine();
            }
            if (runningId == id && (id.empty() || runningOnCard == card || (card && fellBack))) {
                // Loaded: how much of the card it has, read now and then.
                if (!id.empty() && Clock::now() - cardReadAt > std::chrono::seconds(5)) {
                    cardReadAt = Clock::now();
                    const long mb = runningOnCard ? engineOnCardMb(proc) : -1;
                    std::lock_guard<std::mutex> lk(mx);
                    st.cardMb = mb;
                }
                continue;
            }
            if (!runningId.empty()) {
                stopEngine();
                log("Qwen3-TTS: unloaded.");
            }
            if (id.empty()) continue;
            {
                std::lock_guard<std::mutex> lk(mx);
                st.loading = true;
                st.error.clear();
            }
            std::string why;
            bool ok = startEngine(id, card, why);
            if (!ok && card) {
                bool still;
                {
                    std::lock_guard<std::mutex> lk(mx);
                    still = !quit && wantId == id && self->use;
                }
                if (still) {
                    log("Qwen3-TTS: it couldn't be loaded on the graphics card (" + why + "). Loading it on the processor, where it is slow.");
                    ok = startEngine(id, false, why);
                    fellBack = ok;
                }
            }
            std::lock_guard<std::mutex> lk(mx);
            st.loading = false;
            if (!ok && wantId == id && self->use && !quit) {
                ++failures;
                st.error = why;
                log("Qwen3-TTS: " + why);
            }
            wake.notify_all();
        }
        stopEngine();
    }

    // ---- the voice

    std::string wordsFile(const std::string& name) const {
        std::ifstream in(voiceFile(name, ".words.txt"), std::ios::binary);
        return trimmed(std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()));
    }

    // The recording `name` as the model takes it. False when there is none (or it is too short).
    bool readVoice(const std::string& name, Voice& v) {
        std::error_code ec;
        const fs::file_time_type stamp = fs::last_write_time(voiceFile(name), ec);
        if (ec) return false;
        {
            std::lock_guard<std::mutex> lk(mx);
            const auto it = voiceCache.find(name);
            if (it != voiceCache.end() && it->second.stamp == stamp) {
                v = it->second;
                v.words = wordsFile(name);  // (typed in since, perhaps)
                return true;
            }
        }
        std::vector<int16_t> pcm;
        {
            std::ifstream in(voiceFile(name), std::ios::binary);
            const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            pcm.resize(bytes.size() / 2);
            std::memcpy(pcm.data(), bytes.data(), pcm.size() * 2);
        }
        const std::vector<int16_t> clip = clipOf(pcm);
        if (clip.size() < size_t(kRate) * 3 / 2) return false;
        v.stamp = stamp;
        v.wavB64 = base64(wavOf(clip, kRate));
        v.words = wordsFile(name);
        if (v.words.empty()) {
            // What is said in it, heard once and kept beside the recording.
            if (Hear* hear = hearEngine()) {
                const std::vector<int16_t> at16 = down16k(clip);
                std::string text, heardAs, hearErr;
                if (hear->transcribe(at16, "", text, heardAs, hearErr) && !trimmed(text).empty()) {
                    v.words = trimmed(text);
                    std::ofstream(voiceFile(name, ".words.txt"), std::ios::binary | std::ios::trunc) << v.words;
                    log("Qwen3-TTS: the recording \"" + name + "\" says: " + v.words);
                }
            }
        }
        std::lock_guard<std::mutex> lk(mx);
        voiceCache[name] = v;
        return true;
    }

    std::string voiceInUse() const {
        std::string name;
        std::getline(std::ifstream(voices / "in-use.txt"), name);
        return trimmed(name);
    }
};

QwenVoice::QwenVoice(const fs::path& dir, const fs::path& voices, std::function<void(const std::string&)> log) : p_(new Impl) {
    p_->dir = dir;
    p_->voices = voices;
    p_->log = std::move(log);
    p_->self = this;
    {
        std::lock_guard<std::mutex> lk(p_->mx);
        p_->refresh();
    }
    p_->downloader = std::thread([this] { p_->downloadLoop(); });
    p_->runner = std::thread([this] { p_->runLoop(); });
}

QwenVoice::~QwenVoice() {
    {
        std::lock_guard<std::mutex> lk(p_->mx);
        p_->quit = true;
        for (auto& s : p_->stops) *s.second = true;
    }
    p_->wake.notify_all();
    if (p_->downloader.joinable()) p_->downloader.join();
    if (p_->runner.joinable()) p_->runner.join();
    if (p_->tuner.joinable()) p_->tuner.join();
}

void QwenVoice::download(const std::string& id) {
    std::lock_guard<std::mutex> lk(p_->mx);
    QwenModelState* s = p_->model(id);
    if (!s || s->stage != kQwenNone) return;
    s->stage = kQwenDownloading;
    s->got = 0;
    s->error.clear();
    p_->stops[id] = std::make_shared<std::atomic<bool>>(false);
    p_->queue.push_back(id);
    p_->wake.notify_all();
}

void QwenVoice::cancel(const std::string& id) {
    std::lock_guard<std::mutex> lk(p_->mx);
    const auto it = p_->stops.find(id);
    if (it != p_->stops.end()) *it->second = true;
}

void QwenVoice::remove(const std::string& id) {
    const QwenModel* m = findQwenModel(id);
    if (!m && !Impl::isAdded(id)) return;
    cancel(id);
    {
        // Stopped first when it is the one that's loaded: its file can't be deleted while it is open.
        std::unique_lock<std::mutex> lk(p_->mx);
        if (p_->wantId == id) p_->wantId.clear();
        p_->wake.notify_all();
        p_->wake.wait_for(lk, std::chrono::seconds(8), [&] { return p_->runningId != id; });
    }
    std::error_code ec;
    if (!m) {
        fs::remove_all(p_->addedDir(id), ec);
        std::lock_guard<std::mutex> lk(p_->mx);
        p_->refresh();
        return;
    }
    fs::remove(p_->fileOf(m->file), ec);
    bool shared = false;
    for (const QwenModel& o : kCatalog)
        if (&o != m && std::string(o.sound) == m->sound && fs::exists(p_->fileOf(o.file), ec)) shared = true;
    if (!shared) fs::remove(p_->fileOf(m->sound), ec);
    std::lock_guard<std::mutex> lk(p_->mx);
    p_->refresh();
}

void QwenVoice::removeAll() {
    {
        std::unique_lock<std::mutex> lk(p_->mx);
        for (auto& s : p_->stops) *s.second = true;
        p_->wantId.clear();
        p_->wake.notify_all();
        p_->wake.wait_for(lk, std::chrono::seconds(8), [&] { return p_->runningId.empty() && p_->stops.empty(); });
    }
    std::error_code ec;
    fs::remove_all(p_->dir, ec);
    std::lock_guard<std::mutex> lk(p_->mx);
    p_->refresh();
}

void QwenVoice::want(const std::string& id, bool onCard) {
    std::lock_guard<std::mutex> lk(p_->mx);
    if (p_->wantId == id && p_->wantCard == onCard) return;
    p_->wantId = id;
    p_->wantCard = onCard;
    p_->fellBack = false;
    p_->failures = 0;
    p_->st.error.clear();
    p_->wake.notify_all();
}

void QwenVoice::preferGpu(const std::string& name) {
    std::lock_guard<std::mutex> lk(p_->mx);
    p_->gpuName = name;
}

void QwenVoice::setSampling(const QwenSampling& s) {
    std::lock_guard<std::mutex> lk(p_->mx);
    p_->sampling = s;
}

void QwenVoice::setCloser(bool on) {
    std::lock_guard<std::mutex> lk(p_->mx);
    p_->closer = on;
}

QwenState QwenVoice::state() const {
    std::lock_guard<std::mutex> lk(p_->mx);
    return p_->st;
}

bool QwenVoice::installed(const std::string& id) const {
    std::lock_guard<std::mutex> lk(p_->mx);
    return p_->have(id);
}

std::string QwenVoice::voiceFamily(const std::string& recording) {
    size_t end = recording.size();
    while (end > 0 && std::isdigit(static_cast<unsigned char>(recording[end - 1]))) --end;
    return end > 1 && end < recording.size() && recording[end - 1] == ' ' ? recording.substr(0, end - 1) : recording;
}

void QwenVoice::writeTraining(const fs::path& into, const QwenTune& t) {
    p_->inBackground([this, into, t](std::string& note) -> std::string {
        const std::string name = p_->voiceInUse();
        if (name.empty()) return "Pick one of your recordings as the voice first: the training is for that voice.";
        Hear* hear = hearEngine();
        if (!hear) return "A hearing model is needed to write down what each recording says.";
        std::error_code ec;
        fs::create_directories(into / "data", ec);
        if (ec) return "Couldn't make the folder " + into.u8string() + ".";
        // Every recording of the voice, and their takes ("My voice", "My voice 2", "My voice~lively").
        const std::string family = voiceFamily(name);
        std::vector<std::string> names;
        for (fs::directory_iterator it(p_->voices, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string stem = it->path().stem().u8string();
            if (it->path().extension() == ".pcm" && voiceFamily(stem.substr(0, stem.find('~'))) == family) names.push_back(stem);
        }
        std::sort(names.begin(), names.end());
        auto readPcm = [&](const std::string& of) {
            std::ifstream in(p_->voiceFile(of), std::ios::binary);
            const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::vector<int16_t> pcm(bytes.size() / 2);
            std::memcpy(pcm.data(), bytes.data(), pcm.size() * 2);
            return pcm;
        };
        std::string rows;
        int count = 0, skipped = 0;
        double seconds = 0;
        for (const std::string& one : names) {
            const std::vector<int16_t> pcm = readPcm(one);
            if (pcm.size() < size_t(kRate) * 2) continue;
            std::string text, heardAs, hearErr;
            if (!hear->transcribe(down16k(pcm), "", text, heardAs, hearErr)) continue;
            // (A recording it caught only a word or two of is left out: the training goes by the words.)
            if (double(trimmed(text).size()) < double(pcm.size()) / double(kRate) * 3.0) { ++skipped; continue; }
            char file[40];
            std::snprintf(file, sizeof(file), "data/utt%04d.wav", ++count);
            std::ofstream(into / file, std::ios::binary | std::ios::trunc) << wavOf(pcm, kRate);
            rows += json{{"audio", file}, {"text", trimmed(text)}, {"ref_audio", "data/ref.wav"}}.dump(-1, ' ', false, json::error_handler_t::replace) + "\n";
            seconds += double(pcm.size()) / double(kRate);
        }
        if (!count) return "None of the recordings could be written down. Check that a hearing model is installed, and that the recordings have talking in them.";
        std::ofstream(into / "data" / "ref.wav", std::ios::binary | std::ios::trunc) << wavOf(clipOf(readPcm(name)), kRate);
        std::ofstream(into / "train_raw.jsonl", std::ios::binary | std::ios::trunc) << rows;
        const json settings = {{"name", family}, {"base", t.large ? "Qwen/Qwen3-TTS-12Hz-1.7B-Base" : "Qwen/Qwen3-TTS-12Hz-0.6B-Base"}, {"speaker", "my_voice"},
                               {"batch_size", std::max(1, std::min(32, t.batch))}, {"lr", std::max(1e-7, std::min(1e-3, t.lr))}, {"epochs", std::max(1, std::min(50, t.epochs))}};
        std::ofstream(into / "settings.json", std::ios::binary | std::ios::trunc) << settings.dump(1, ' ', false, json::error_handler_t::replace);
        std::ofstream(into / "finetune.py", std::ios::binary | std::ios::trunc) << kFinetunePy;
        std::ofstream(into / "Read me first.txt", std::ios::binary | std::ios::trunc) << kTrainingReadMe;
        {
            std::lock_guard<std::mutex> lk(p_->mx);
            p_->st.tuneFolder = into.u8string();
        }
        char line[200];
        std::snprintf(line, sizeof(line), "%d recording%s, %.0f seconds of speech, written to the training folder.", count, count == 1 ? "" : "s", seconds);
        note = line;
        if (skipped) note += " " + std::to_string(skipped) + (skipped == 1 ? " was left out: its words couldn't be heard." : " were left out: their words couldn't be heard.");
        p_->log(std::string("Qwen3-TTS: ") + line);
        return {};
    });
}

void QwenVoice::addModel(const fs::path& folder) {
    p_->inBackground([this, folder](std::string& note) -> std::string {
        std::error_code ec;
        if (!fs::exists(folder / "model.gguf", ec) || !fs::exists(folder / "sound.gguf", ec))
            return "That folder doesn't have a trained model in it. Pick model.gguf in the \"for CIMA Box\" folder the training made.";
        std::string name;
        {
            std::ifstream in(folder / "model.json", std::ios::binary);
            const json j = json::parse(in, nullptr, false);
            if (j.is_object()) name = j.value("name", "");
        }
        name = safeName(name.empty() ? std::string("My model") : name + " (fine-tuned)");
        const fs::path to = p_->dir / "added" / fs::u8path(name);
        {
            // (Replaced when a model of that name is already there: stopped first, if it is the one that's loaded.)
            std::unique_lock<std::mutex> lk(p_->mx);
            if (p_->wantId == "added:" + name) p_->wantId.clear();
            p_->wake.notify_all();
            p_->wake.wait_for(lk, std::chrono::seconds(8), [&] { return p_->runningId != "added:" + name; });
        }
        fs::remove_all(to, ec);
        fs::create_directories(to, ec);
        for (const char* file : {"model.gguf", "sound.gguf", "model.json"}) {
            ec.clear();
            fs::copy_file(folder / file, to / file, fs::copy_options::overwrite_existing, ec);
            if (ec && std::string(file) != "model.json") {
                fs::remove_all(to, ec);
                return "The model couldn't be copied in. Check that the disk has room.";
            }
        }
        note = "\"" + name + "\" was added. Pick it under Models, with the Custom profile.";
        p_->log("Qwen3-TTS: added the fine-tuned model \"" + name + "\".");
        return {};
    });
}

bool QwenVoice::ready() const {
    if (!use) return false;
    std::lock_guard<std::mutex> lk(p_->mx);
    return p_->have(p_->wantId) && p_->failures < 2;
}

bool QwenVoice::speaks(const std::string& languageCode) {
    std::string two = languageCode.substr(0, languageCode.find('-'));
    for (char& c : two) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (two == "cmn" || two == "yue") two = "zh";
    for (const char* l : kLanguages)
        if (two == l) return true;
    return false;
}

std::string QwenVoice::words(const std::string& name) const { return name.empty() ? std::string() : p_->wordsFile(name); }

void QwenVoice::setWords(const std::string& name, const std::string& words) {
    if (name.empty()) return;
    std::error_code ec;
    if (trimmed(words).empty()) fs::remove(p_->voiceFile(name, ".words.txt"), ec);
    else std::ofstream(p_->voiceFile(name, ".words.txt"), std::ios::binary | std::ios::trunc) << trimmed(words);
}

bool QwenVoice::say(const std::string& text, const std::string& languageCode, int rate, const std::function<void(const char*, size_t)>& sink,
                    std::string& err, std::atomic<bool>* cancel) {
    std::lock_guard<std::mutex> one(p_->sayMx);
    // "[mood:lively]" in front of a line: the take of the recording made in that mood, when there is one.
    // Other directions in square brackets ("[laughs]") are left out: this model would read them out loud.
    std::string line = text, mood;
    if (line.rfind("[mood:", 0) == 0) {
        const size_t close = line.find(']');
        if (close != std::string::npos) {
            mood = line.substr(6, close - 6);
            line.erase(0, close + 1);
        }
    }
    for (size_t open = line.find('['); open != std::string::npos; open = line.find('[', open)) {
        const size_t close = line.find(']', open);
        if (close == std::string::npos || close - open > 40) { ++open; continue; }
        line.erase(open, close - open + 1);
    }
    line = trimmed(line);
    if (line.empty()) return true;

    // The engine, loaded: waited for when it is still starting.
    std::string url, key;
    QwenSampling sampling;
    bool closer = true;
    {
        std::unique_lock<std::mutex> lk(p_->mx);
        p_->wake.notify_all();
        const auto until = Clock::now() + std::chrono::seconds(120);
        while (p_->url.empty() && Clock::now() < until && !(cancel && *cancel)) {
            if (!use || !p_->have(p_->wantId) || p_->failures >= 2) break;
            p_->wake.wait_for(lk, std::chrono::milliseconds(200));
        }
        if (p_->url.empty()) {
            err = cancel && *cancel ? "cancelled" : !p_->st.error.empty() ? "Qwen3-TTS couldn't be loaded: " + p_->st.error : "Qwen3-TTS isn't loaded";
            return false;
        }
        url = p_->url;
        key = p_->key;
        sampling = p_->sampling;
        closer = p_->closer;
    }

    // The voice: the recording in use (its take in the line's mood, when there is one).
    const std::string name = p_->voiceInUse();
    Impl::Voice voice;
    bool cloned = false;
    if (!name.empty()) {
        if (!mood.empty()) cloned = p_->readVoice(name + "~" + mood, voice);
        if (!cloned) cloned = p_->readVoice(name, voice);
    }
    {
        std::lock_guard<std::mutex> lk(p_->mx);
        p_->st.voiceWords = cloned ? voice.words : std::string();
    }

    std::string lang = languageCode.substr(0, languageCode.find('-'));
    for (char& c : lang) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (lang == "cmn" || lang == "yue") lang = "zh";
    // No more sound than the words could take (12.5 steps make a second): a line that runs on is cut short.
    const int steps = int((3.0 + double(line.size()) * 0.15) * 12.5);
    json j = {{"input", line},
              {"lang", lang},
              {"response_format", "pcm16"},
              {"stream", true},
              {"n_predict", std::min(steps, 1500)},
              {"temperature", std::max(0.1f, std::min(1.5f, sampling.temperature))},
              {"top_p", std::max(0.1f, std::min(1.0f, sampling.topP))},
              {"top_k", std::max(1, std::min(200, sampling.topK))},
              {"repeat_penalty", std::max(1.0f, std::min(1.5f, sampling.repeatPenalty))}};
    if (cloned) {
        j["speaker_ref_b64"] = voice.wavB64;
        if (closer && !voice.words.empty()) j["speaker_ref_text"] = voice.words;
    }
    const std::string payload = j.dump();

    const auto t0 = Clock::now();
    Outlet outlet(kRate, rate, sink);
    double firstAt = -1;
    const ByteSink take = [&](const char* p, size_t n) {
        outlet.take(p, n);
        if (firstAt < 0 && outlet.made) firstAt = std::chrono::duration<double>(Clock::now() - t0).count();
    };
    Http http;
    http.cancel = cancel;
    HttpRequest r;
    r.url = url + "/tts";
    r.headers = {"Content-Type: application/json", "Authorization: Bearer " + key};
    r.body = &payload;
    r.sink = &take;
    r.timeoutSec = 180;
    long status = 0;
    std::string body;
    if (!http.perform(r, status, body, err)) {
        if (err != "cancelled") err = "Qwen3-TTS didn't answer";
        return false;
    }
    if (status != 200) {
        const json e = json::parse(body, nullptr, false);
        std::string said = e.is_object() && e.contains("error") && e["error"].is_object() ? e["error"].value("message", "") : std::string();
        err = "Qwen3-TTS couldn't speak the line (" + std::to_string(status) + ")" + (said.empty() ? "" : ": " + said.substr(0, 160));
        std::lock_guard<std::mutex> lk(p_->mx);
        p_->st.error = err;
        return false;
    }
    outlet.end();
    const double took = std::chrono::duration<double>(Clock::now() - t0).count();
    char note[220];
    std::snprintf(note, sizeof(note), "Qwen3-TTS: %.1f s of speech in %.2f s (first sound after %.2f s)%s.", double(outlet.made) / double(rate), took,
                  firstAt < 0 ? took : firstAt, !cloned ? ", in its own voice" : closer && !voice.words.empty() ? "" : ", from the voice alone");
    p_->log(note);
    std::lock_guard<std::mutex> lk(p_->mx);
    p_->st.error.clear();
    return true;
}
