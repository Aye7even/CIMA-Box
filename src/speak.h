// Speaking on this PC: reading a line out loud without ElevenLabs.
//
// Normally the words go to ElevenLabs, which answers with the voice. With the speaking pack, a
// model on this PC does it: Supertonic 3, about a second per sentence on the processor alone (no
// graphics memory), in 31 languages, with ten voices to choose from. Nothing is uploaded and
// nothing is paid per line.
//
// It is an extra download, on request: one pack with the model and the library that runs it
// (sherpa-onnx with ONNX Runtime, both open source), kept in the app's data folder. remove()
// deletes all of it. Without the pack, if it can't be loaded, or for a language it doesn't speak,
// the line goes to ElevenLabs as before.
//
// Chinese is a second download, on top: Supertonic doesn't speak it, so MeloTTS (MIT, also on the
// processor) does, with one voice. It lives in the same folder and is removed with the rest.
//
// What it doesn't do: your ElevenLabs voices and clones, the voice changer, and voice settings
// other than speed.
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

enum SpeakStage { kSpeakNone = 0, kSpeakDownloading = 1, kSpeakInstalled = 2 };

struct SpeakState {
    int stage = kSpeakNone;
    uint64_t gotBytes = 0;  // while downloading
    std::string error;      // why the last download or load failed ("" = fine)
    uint64_t diskBytes = 0;
    int chineseStage = kSpeakNone;  // the Chinese voice, on top of the pack
    uint64_t chineseGotBytes = 0;
};

class Speak {
public:
    static constexpr int kVoices = 10;

    // `dir`: where the pack is kept. `log`: one line at a time, for the app log.
    Speak(const std::filesystem::path& dir, std::function<void(const std::string&)> log);
    ~Speak();

    void download();         // in the background; progress in state()
    void downloadChinese();  // the Chinese voice, once the pack is there
    void cancel();
    void remove();    // unloads it and deletes the files

    SpeakState state() const;

    std::atomic<bool> use{false};  // the setting: speak on this PC when the pack is there
    std::atomic<int> voice{0};     // the setting: which of the ten voices
    bool ready() const;            // `use`, and a pack that works is installed
    // Whether it speaks this language ("ko", "pt-BR": the part before the dash counts) with what's installed.
    bool speaks(const std::string& languageCode) const;

    // `text` read out loud in `languageCode`, as 16-bit mono at `rate`. `speed`: 1 = normal.
    // False with `err` when it couldn't. One line at a time; loads the model the first time.
    bool say(const std::string& text, const std::string& languageCode, float speed, int rate,
             std::vector<int16_t>& out, std::string& err);

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

// The one the app uses (set once at start, by main; null in tests that don't need it).
void setSpeakEngine(Speak* s);
Speak* speakEngine();
// Whether a line in this language is spoken on this PC right now.
inline bool speaksHere(const std::string& languageCode) {
    Speak* s = speakEngine();
    return s && s->ready() && s->speaks(languageCode);
}
