// Fish Audio: the voice work done by Fish Audio's service instead of ElevenLabs or this PC.
//
// The app has three ways to hear and speak, and only one is in use at a time (the switch at the top
// left): ElevenLabs, Fish Audio, or Local Voice. While Fish Audio is the one, every request the
// ElevenLabs client (eleven.h) is asked for is answered here instead, with Fish Audio's key, and
// nothing goes to ElevenLabs. What Fish Audio doesn't have (a voice changer, transcription while you
// talk) fails with a message saying so; it is never sent to ElevenLabs instead.
//
//   speaking   POST /v1/tts          the line as text, a voice of yours by its id, sound streamed back
//   hearing    POST /v1/asr          a phrase as a WAV file; words with their times, who spoke, sounds
//   voices     GET  /model?self=true the voices on the account (made on fish.audio, or cloned there)
//   credit     GET  /wallet/self/api-credit
//
// Fish Audio's speaking models take directions written in square brackets ([excited], [whispering],
// [laughing]), so "Carry my emotion" works the way it does with ElevenLabs' v3 and v4 voices.
// Speaking is billed by the bytes of text sent (letters outside the Latin alphabet are 2 to 3 bytes
// each), hearing by the length of the sound: both are counted for the Usage page as they happen.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "eleven.h"

// The switch. `key`: the Fish Audio API key from Settings.
void setFishOnly(bool on, const std::string& key);
bool fishOnly();

namespace fish {

// The connection as the last request found it. It starts as "connecting" once there is a key, and every request
// (a line spoken, a phrase heard, the balance read) moves it.
enum Link { kNoKey = 0, kConnecting, kConnected, kBadKey, kNoCredit, kUnreachable, kBusy, kDown, kOtherError };
struct Status {
    int link = kNoKey;
    std::string words;  // for people: "Connected", "Key not accepted"...
};
Status status();

// The speaking models, for the Model list. (Those that are in Fish Audio's price list.)
void models(std::vector<Model>& out);
// The voices on the account, and Fish Audio's own most used ones after them.
bool voices(Http& http, std::vector<Voice>& out, std::string& err);

// `text` in the voice `voiceId` ("" = the model's own voice), as 16-bit mono sound in `outputFormat`
// ("pcm_44100", "pcm_24000"...; a rate Fish Audio doesn't make is made from 44100).
bool speak(Http& http, int useFeature, const std::string& voiceId, const std::string& modelId, const VoiceSettings& vs, const std::string& text,
           const std::string& languageCode, const AudioSink& sink, std::string& err, const std::string& outputFormat);

// What is said in `pcm` (16 kHz mono). `tokens`: each word and sound with its time, when wanted.
// `apart`: who spoke each part. `events`: the sounds it heard (laughter...) by name.
bool hear(Http& http, int useFeature, const std::vector<int16_t>& pcm, const std::string& languageCode, bool apart, bool events, Transcript& out,
          std::vector<HeardToken>* tokens, std::string& err);

// What is left on the account, in dollars as Fish Audio writes it ("12.34").
bool credit(Http& http, std::string& dollars, std::string& err);

// What a request costs at Fish Audio's list price (2026-11): for the Usage page.
double speakDollars(const std::string& modelId, size_t textBytes);
double hearDollars(double seconds);

}  // namespace fish
