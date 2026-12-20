// OmniVoice on this PC: a voice cloned from a recording, for Local Voice.
//
// OmniVoice (k2-fsa; its code Apache 2.0, the model itself for non-commercial use, its sound part under
// Boson AI's Higgs Audio 2 licence) reads a line in the voice of a few seconds of recording, in over 600
// languages. It runs here through ONNX Runtime with DirectML: the part that works out the speech on the
// graphics card (a second or two a line there; far too slow on a processor), the parts that read a
// recording and make the sound on the processor. It needs the hearing model (hear.h) to write down what
// is said in a recording.
//
// A recording can have takes in other moods beside it ("lively", "soft"). A line that starts with
// "[mood:lively]" is cloned from that take when there is one, so the voice changes with how the line
// was said; "[laughs]" and "[sighs]" in a line become OmniVoice's own laugh and sigh.
//
// One download, on request, kept in the app's data folder: remove() deletes all of it (the recordings
// stay; each can be deleted on its own).
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

enum ChatterStage { kChatterNone = 0, kChatterDownloading = 1, kChatterInstalled = 2 };

struct ChatterState {
    int stage = kChatterNone;
    uint64_t gotBytes = 0;   // while downloading
    uint64_t diskBytes = 0;
    std::string error;       // why the last download, load or recording failed ("" = fine)
    bool loading = false;    // the models are being read in (minutes)
    bool loaded = false;
    bool onCard = false;     // the sound part runs on the graphics card
    std::string voiceName;   // the recording in use ("" = the voice that comes with it)
    std::vector<std::string> voices;  // every recording, by name
    std::string voiceText;   // what the hearing model wrote down for the recording in use ("" until it has been read)
    std::vector<std::string> moods;  // the takes in other moods the recording in use has ("lively", "soft")
};

class Chatter {
public:
    static constexpr int kRate = 24000;  // what the model takes and gives

    // The moods a recording can have a take in, besides the plain one.
    static constexpr const char* kMoods[2] = {"lively", "soft"};

    // `dir`: where the model is kept. `voices`: where the recordings are. `log`: one line at a time, for the app log.
    Chatter(const std::filesystem::path& dir, const std::filesystem::path& voices, std::function<void(const std::string&)> log);
    ~Chatter();

    void download();  // in the background; progress in state()
    void cancel();
    void remove();    // unloads it and deletes the files, the recordings too
    void warm();      // read the models in now, in the background, so the first line doesn't wait for it
    // How many passes it fills a line in (4 to 32; a tenth of a second each on a graphics card; its makers use
    // 32, and 16 "for speed"), and whether it goes by ten seconds of the recording instead of five (closer to
    // the voice, and every pass takes longer). A change of the second takes a reload, done at the next line.
    void setQuality(int passes, bool longVoice);
    void setSpeed(float speed);  // how fast it talks next to the recording: 1 = the same, 0.5 to 2

    ChatterState state() const;

    std::atomic<bool> use{false};  // the setting: Local Voice speaks with this
    bool ready() const;            // `use`, and it's installed and hasn't failed to load
    // Switched off: gives its model's memory (the graphics card's too) back now, not when the app
    // closes. False while a line is still being worked on: ask again in a moment.
    bool release();
    // Whether it speaks this language ("ko", "pt-BR"): all of them.
    bool speaks(const std::string& languageCode) const;

    // Recordings: the voices it can clone. Kept as sound (mono 16-bit at kRate), one in use at a time.
    // `mood` "": a new recording, which becomes the one in use. Otherwise a take of the recording `name` in that mood.
    void addRecording(std::vector<float> mono, int rate, const std::string& name, const std::string& mood = "");
    void forgetMood(const std::string& name, const std::string& mood);
    bool addRecordingFile(const std::filesystem::path& wav);  // false: not a WAV file it can read
    void useVoice(const std::string& name);                   // "" = the voice that comes with it
    void renameVoice(const std::string& name, const std::string& to);
    void forgetVoice(const std::string& name);
    bool recordingOf(const std::string& name, std::vector<int16_t>& pcm) const;  // (a take: "name~mood")

    // `text` read out loud in `languageCode`, in the voice in use, as 16-bit mono at `rate`.
    // `cancel`: checked between steps. False with `err` when it couldn't. One line at a time.
    bool say(const std::string& text, const std::string& languageCode, int rate, std::vector<int16_t>& out, std::string& err,
             const std::atomic<bool>* cancel = nullptr);

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

// The one the app uses (set once at start, by main; null in tests that don't need it).
void setChatterEngine(Chatter* c);
Chatter* chatterEngine();
