// Hearing on this PC: turning speech into words without sending the sound anywhere.
//
// In ElevenLabs mode a phrase is uploaded to ElevenLabs, which answers with the words. In Local
// Voice a model on this PC does it: nothing is uploaded and nothing is paid per phrase.
//
// There are two models, each its own download, and both can be installed with one of them in use:
//   Fast            SenseVoice. English, Korean, Japanese, Chinese and Cantonese. About a third of
//                   a second per phrase on the processor.
//   Many languages  Whisper. About 99 languages, and several seconds per phrase on the processor.
// Each is one pack with the model and the library that runs it (sherpa-onnx with ONNX Runtime, both
// open source), in a folder of its own inside the app's data folder. remove() deletes that folder.
//
// What it doesn't do: words while you're still talking (Live transcription), telling speakers
// apart, and hearing laughs and sighs. Those are ElevenLabs'.
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

enum HearStage { kHearNone = 0, kHearDownloading = 1, kHearInstalled = 2 };
enum HearModel { kHearFast = 0, kHearMany = 1 };
// A third download beside the two models: what tells speakers apart inside a phrase (Listen).
constexpr int kHearApart = 2;
// A fourth: "Many languages" on the graphics card. The same model (Whisper large-v3 turbo) run by whisper.cpp
// through Vulkan, which NVIDIA, AMD and Intel cards all have: about a fifth of a second a phrase where the
// processor takes seconds, for about 0.6 GB of the card's memory.
constexpr int kHearCard = 3;

struct HearTurn {
    int speaker = 0;             // 0, 1, ... within this phrase
    float start = 0, end = 0;    // seconds into the phrase
    std::string text;
};

struct HearState {
    int stage[4] = {kHearNone, kHearNone, kHearNone, kHearNone};  // by HearModel, then kHearApart, kHearCard
    uint64_t gotBytes = 0;                              // of the one that's downloading
    uint64_t diskBytes[4] = {0, 0, 0, 0};
    std::string error;                       // why the last download or load failed ("" = fine)
    bool cardInUse = false;                  // Many languages is running on the graphics card right now
    bool installed() const { return stage[0] == kHearInstalled || stage[1] == kHearInstalled || stage[3] == kHearInstalled; }
};

class Hear {
public:
    // `dir`: where the packs are kept. `log`: one line at a time, for the app log.
    Hear(const std::filesystem::path& dir, std::function<void(const std::string&)> log);
    ~Hear();

    void download(int model);  // in the background, one at a time; progress in state()
    void cancel();
    void remove(int model);    // unloads it and deletes its files

    HearState state() const;

    std::atomic<bool> use{false};       // Local Voice is on
    std::atomic<int> model{kHearFast};  // the setting: which of the two to hear with
    std::atomic<bool> onCard{false};    // the setting: Many languages runs on the graphics card (when that download is there)
    // For finding out why something was heard wrong: while set, every phrase is saved as a sound file
    // in keptDir(), with what was written for it in heard.txt beside them. Up to 300, then it stops.
    std::atomic<bool> keep{false};
    std::filesystem::path keptDir() const;
    int keptCount() const;
    void forgetKept();
    bool ready() const;                 // `use`, and the chosen model is installed and works
    // Switched off: gives its model's memory (the graphics card's too) back now, not when the app
    // closes. False while a line is still being worked on: ask again in a moment.
    bool release();

    // The words in `pcm` (16 kHz mono). `languageCode`: what's being spoken, "" = work it out.
    // `detected`: the language it heard (2 or 3 letters). False with `err` when it couldn't.
    // One phrase at a time; loads the model the first time (a few seconds).
    bool transcribe(const std::vector<int16_t>& pcm, const std::string& languageCode, std::string& text,
                    std::string& detected, std::string& err);
    // Who said what in `pcm`, when the "apart" pack is installed too: the phrase is cut where the
    // voice changes and each part is heard on its own. False when it can't (then use transcribe()).
    bool canTellApart() const;
    // Only who talked when in `pcm` (no words): for captions whose words come from somewhere else. Needs the
    // "apart" pack and the picked hearing model on disk (its library runs it); empty `spans` = one voice.
    bool canSplitVoices() const;
    bool speakers(const std::vector<int16_t>& pcm, std::vector<HearTurn>& spans);
    bool transcribeTurns(const std::vector<int16_t>& pcm, const std::string& languageCode, std::vector<HearTurn>& turns,
                         std::string& detected, std::string& err);
    // For checking a pack by hand: the words in a 16 kHz WAV file, or why not.
    std::string transcribeFile(const std::filesystem::path& wav, const std::string& languageCode);

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

// The one the app uses (set once at start, by main; null in tests that don't need it).
void setHearEngine(Hear* h);
Hear* hearEngine();
