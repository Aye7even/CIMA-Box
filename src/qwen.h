// Qwen3-TTS on this PC: a voice cloned from a recording, for Local Voice.
//
// Qwen3-TTS (Alibaba's Qwen team, Apache 2.0) reads a line in the voice of a short recording, in ten
// languages: Chinese, English, German, Italian, Portuguese, Spanish, Japanese, Korean, French and
// Russian. It comes in two sizes, 0.6B and 1.7B, each offered in a smaller and a fuller file. It is
// run by llama.cpp's server (engine.h), started hidden and listening only on this PC behind a key
// made up fresh each time; a line is asked for over HTTP and the sound comes back as it is made.
//
// The voice is the recording in use on the Local Voice page (the same recordings OmniVoice uses,
// chatter.h). With the words of the recording known (heard by the hearing model, or typed in), the
// speech continues from the recording itself, which follows the voice more closely.
//
// Everything is a download on request, kept in the app's data folder: the engine, and each model
// file. removeAll() deletes all of it.
//
// Fine-tuning: cloning copies a voice from one recording, at once. Fine-tuning trains the model itself
// on recordings of the voice, with the Qwen team's own training scripts, which need an NVIDIA graphics
// card and Python. It does not run inside CIMA Box: writeTraining() writes a folder with the recordings,
// their words, the settings and a script (tools/qwen3tts/finetune.py) that runs the training there and
// turns the result into two files; addModel() takes those in, and the model is then picked like the others.
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// One model file on offer.
struct QwenModel {
    const char* id;      // "1.7b-q4"
    const char* name;    // "Qwen3-TTS 1.7B"
    const char* size;    // which file of it: "Compact", "Full"
    const char* file;    // the model, as the download is named
    const char* sound;   // the part that reads a recording and makes the sound; shared by both files of a size
    double gb;           // download and disk size, with the sound part
    int cardMb;          // graphics memory it takes while loaded (measured)
    const char* blurb;   // one line: who it's for
};
const std::vector<QwenModel>& qwenCatalog();
const QwenModel* findQwenModel(const std::string& id);

enum QwenStage { kQwenNone = 0, kQwenDownloading = 1, kQwenInstalled = 2 };

struct QwenModelState {
    std::string id;
    int stage = kQwenNone;
    uint64_t got = 0, total = 0;  // bytes, while downloading (the engine and the sound part included when they're needed)
    uint64_t bytes = 0;           // on disk, when installed
    std::string error;            // why its download failed ("" = fine)
};

struct QwenState {
    std::vector<QwenModelState> models;  // one per catalog entry, same order
    std::string loaded;    // the model that is loaded and answering ("" = none)
    bool loading = false;  // one is being started
    bool onCard = false;   // it runs on the graphics card
    std::string device;    // the card it is on, as the engine names it
    long cardMb = -1;      // graphics memory it is using now (-1 = unknown)
    std::string error;     // why it couldn't be started, or the last line failed ("" = fine)
    uint64_t diskBytes = 0;
    std::string voiceWords;  // the words of the recording in use, when known
    std::vector<QwenModelState> added;  // fine-tuned models that were added: id "added:<name>", always installed
    bool tuneBusy = false;    // a training folder is being written, or a model is being added
    bool tuneFailed = false;  // ...and it couldn't be
    std::string tuneNote;     // how the last of those went ("" = none yet)
    std::string tuneFolder;   // the training folder that was written
};

// How a line is made. Each is passed to the model as it is; the defaults are its makers'.
struct QwenSampling {
    float temperature = 0.9f;  // 0.1 to 1.5: lower is steadier, higher varies more from line to line
    float topP = 1.0f;         // 0.1 to 1
    int topK = 50;             // 1 to 200
    float repeatPenalty = 1.05f;  // 1 to 1.5: higher keeps it from dwelling on a sound
};

// The training settings, as the Qwen team's script takes them. The defaults are its own.
struct QwenTune {
    bool large = false;  // start from the 1.7B model instead of the 0.6B
    int epochs = 3;      // times through the recordings
    int batch = 2;       // recordings per step
    double lr = 2e-5;    // learning rate
};

class QwenVoice {
public:
    static constexpr int kRate = 24000;  // what the model gives

    // `dir`: where the engine and models are kept. `voices`: where the recordings are. `log`: one line at a time.
    QwenVoice(const std::filesystem::path& dir, const std::filesystem::path& voices, std::function<void(const std::string&)> log);
    ~QwenVoice();

    void download(const std::string& id);  // in the background; progress in state()
    void cancel(const std::string& id);
    void remove(const std::string& id);    // deletes that file (and the sound part when no other file needs it)
    void removeAll();                      // the engine too; the recordings stay

    // The file that speaks ("" = none), and whether it goes on the graphics card. Nothing is loaded until
    // `use` is on; then it is started in the background, and stopped (its memory freed) when it is off.
    void want(const std::string& id, bool onCard);
    void preferGpu(const std::string& name);  // the PC's real graphics card, as Windows names it
    void setSampling(const QwenSampling& s);
    void setCloser(bool on);  // continue from the recording's own words when they are known

    QwenState state() const;
    bool installed(const std::string& id) const;

    // Writes a training folder into `into`, in the background: the recording in use and every recording whose
    // name starts with its name, each with the words the hearing model hears in it. How it went: state().tuneNote.
    void writeTraining(const std::filesystem::path& into, const QwenTune& t);
    // Takes in the model a training run made (`folder` holds model.gguf and sound.gguf), in the background.
    void addModel(const std::filesystem::path& folder);

    std::atomic<bool> use{false};  // the setting: Local Voice speaks with this
    bool ready() const;            // `use`, a file is chosen and installed, and it hasn't failed to start
    static bool speaks(const std::string& languageCode);  // one of its ten
    // The name a voice's recordings share: "My voice" for "My voice", "My voice 2", "My voice 3" (CIMA Box numbers a
    // new recording after the ones before it). Fine-tuning takes all of them as one voice.
    static std::string voiceFamily(const std::string& recording);

    // The words of a recording (or a take: "name~mood"), as heard or typed. Setting them replaces what was heard.
    std::string words(const std::string& name) const;
    void setWords(const std::string& name, const std::string& words);

    // `text` read out loud in `languageCode`, in the voice of the recording in use, as 16-bit mono at `rate`,
    // handed to `sink` as it is made. `cancel`: stops it. False with `err` when it couldn't. One line at a time.
    bool say(const std::string& text, const std::string& languageCode, int rate, const std::function<void(const char*, size_t)>& sink,
             std::string& err, std::atomic<bool>* cancel = nullptr);

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

// The one the app uses (set once at start, by main; null in tests that don't need it).
void setQwenEngine(QwenVoice* q);
QwenVoice* qwenEngine();
