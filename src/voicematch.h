// Voice matching: the voice that speaks on this PC (speak.h), made to sound like a recording.
//
// The local voice has ten voices of its own. With this pack and a short recording of someone
// speaking, each line it says is remade in that person's tone, on the processor, in about half
// the time the line lasts. It copies how a voice sounds, not its accent or rhythm, so it is
// "a voice like yours", not a clone as ElevenLabs makes them.
//
// It is an extra download, on request: OpenVoice V2's tone converter (MIT) in two model files and
// ONNX Runtime, kept in the app's data folder with each recording and what it learned from it (256
// numbers). Nothing leaves this PC. remove() deletes all of it.
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

enum MatchStage { kMatchNone = 0, kMatchDownloading = 1, kMatchInstalled = 2 };

struct MatchState {
    int stage = kMatchNone;
    uint64_t gotBytes = 0;   // while downloading
    std::string error;       // why the last download, load or recording failed ("" = fine)
    uint64_t diskBytes = 0;
    bool reading = false;    // a recording is being listened to
    std::string voiceName;   // the learned voice in use ("" = none yet)
    std::vector<std::string> voices;  // every learned voice, by name
};

class VoiceMatch {
public:
    static constexpr int kRate = 22050;  // what the model takes and gives

    // `dir`: where the pack is kept. `log`: one line at a time, for the app log.
    VoiceMatch(const std::filesystem::path& dir, std::function<void(const std::string&)> log);
    ~VoiceMatch();

    void download();  // in the background; progress in state()
    void cancel();
    void remove();    // unloads it and deletes the files, the learned voice too

    // Learns the voice in a WAV file (a few seconds to half a minute of one person talking), in
    // the background; state().reading while it does, state().error if it couldn't.
    void learnVoice(const std::filesystem::path& wav);
    // The same from sound recorded in the app (mono, -1..1, at `rate`).
    void learnRecording(std::vector<float> mono, int rate);
    // Learned voices are kept, each under a name. One is in use at a time.
    void useVoice(const std::string& name);
    void forgetVoice(const std::string& name);
    void renameVoice(const std::string& name, const std::string& to);
    // The sound a voice was learned from (mono 16-bit at kRate), to play it back. False when it wasn't kept.
    bool recordingOf(const std::string& name, std::vector<int16_t>& pcm) const;

    MatchState state() const;

    std::atomic<bool> use{false};  // the setting: match the voice when the pack and a voice are there
    bool ready() const;
    // Switched off: gives its model's memory (the graphics card's too) back now, not when the app
    // closes. False while a line is still being worked on: ask again in a moment.
    bool release();

    // `speech` (mono, -1..1, at `rate`) remade in the learned voice, at kRate. `voiceKey`: which
    // voice the speech is in; what that voice sounds like is worked out once per key. False when
    // it couldn't: the speech is then used as it is.
    bool convert(const float* speech, size_t n, int rate, int voiceKey, std::vector<float>& out);

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

// The one the app uses (set once at start, by main; null in tests that don't need it).
void setVoiceMatchEngine(VoiceMatch* m);
VoiceMatch* voiceMatchEngine();
