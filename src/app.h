// Settings and the data the interface shows. Shared by main.cpp and ui.cpp.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "fish.h"
#include "appaudio.h"
#include "eleven.h"
#include "extras.h"
#include "listen.h"
#include "servicestatus.h"
#include "voiceout.h"
#include "vroverlay.h"
#include "translate.h"
#include "localai.h"
#include "cleansound.h"
#include "soundid.h"
#include "voiceid.h"
#include "hear.h"
#include "speak.h"
#include "voicematch.h"
#include "chatter.h"
#include "qwen.h"

// Local Voice's models that speak in a voice cloned from a recording: 4 OmniVoice (chatter.h), 5 Qwen3-TTS (qwen.h).
inline bool clonesVoice(int localEngine) { return localEngine == 4 || localEngine == 5; }
// The learning rates offered for fine-tuning Qwen3-TTS. The fourth is its makers' default.
inline constexpr double kTuneRates[5] = {2e-6, 5e-6, 1e-5, 2e-5, 5e-5};
#include "pcspecs.h"
#include "updater.h"
#include "usage.h"

enum Engine { kVoiceChanger = 0, kRespeak = 1, kTranslate = 2 };
// Where the voice work is done. The two are kept apart: in ElevenLabs mode nothing installed on this
// PC is used for hearing or speaking, and in Local Voice nothing is sent to ElevenLabs.
enum RunMode { kModeEleven = 0, kModeLocal = 1, kModeFish = 2 };  // who hears and speaks: only ever one of them
// Local Voice's first way of sounding like a recording (OpenVoice's tone converter, voicematch.h) and the
// voice changer built on it. Off: it only shifts the tone of another voice and didn't sound good enough to
// stand for the app. The code stays for the recordings (the next cloning engine needs them too).
constexpr bool kCloneLocally = false;
enum Activation { kVoiceActivity = 0, kPushToTalk = 1 };
enum Page { kPageVoice = 0, kPageListen = 1, kPageVR = 2, kPageSettings = 3, kPageText = 4, kPageFeatures = 5, kPageHome = 6, kPageUsage = 7, kPageLocal = 8 };
// Who you are talking to, as chosen. Auto = the last person who spoke (guessed from their voice).
enum TalkingTo { kTalkAuto = 0, kTalkUnknown = 1, kTalkMan = 2, kTalkWoman = 3, kTalkGroup = 4, kTalkCount = 5 };
// Where cimabox.json is kept (Settings > About).
enum SettingsPlace { kPlaceSettingsFolder = 0, kPlaceDocuments = 1, kPlaceProgram = 2 };
enum ChatboxShow { kShowSaid = 0, kShowSpoken = 1, kShowBoth = 2, kShowCustom = 3 };

// The one-time notice about costs. Raise it when the notice says something new: everyone sees it once more.
const int kUsageNotice = 1;

// How the app looks (Settings > Look). The defaults are the original look; the dog logo can't be changed.
struct LookSettings {
    float textScale = 1.f;          // 0.85 .. 1.3
    int preset = 0;                 // kLookDefault... ; -1 = colors picked by hand
    uint32_t accent = 0xE8B05E, background = 0x14171E, panel = 0x1C212B, text = 0xDDE2EB;
    std::string picture;            // file name of the background picture in the settings folder ("" = none)
    float pictureShow = 0.35f;      // how strongly the picture shows through, 0.1 .. 0.8
    bool pictureAnimate = true;     // an animated GIF plays; off shows its first frame
    float panelSee = -1.f;          // how far the picture shows through the panels, 0 .. 0.6; below 0 = follows pictureShow
    float roundness = 1.f;          // corners, 0 (square) .. 2
};
enum LookPreset { kLookDefault = 0, kLookMidnight = 1, kLookForest = 2, kLookRose = 3, kLookOcean = 4, kLookSunset = 5, kLookGrape = 6, kLookMono = 7, kLookCount = 8 };
void lookPreset(LookSettings& l, int preset);  // sets the four colors of a preset

struct Settings {
    std::string apiKey;
    int page = kPageHome;
    std::vector<std::string> homeTiles;
    std::vector<std::string> usageWatch;  // the services the Usage page shows (empty: the ones set up or used)
    std::vector<std::string> recentTargets;  // languages you had people hear, newest first (SteamVR menu)  // the quick toggles on Home, in order (empty = the usual ones)
    int engine = kVoiceChanger;
    std::string voiceId;
    std::string stsModel = "eleven_multilingual_sts_v2";
    std::string ttsModel = "eleven_v4_turbo";
    VoiceSettings vs;
    bool removeNoise = false;
    std::string spokenLang;            // ISO 639-1, empty = detect automatically
    std::string targetLang = "ja";     // ISO 639-1
    bool emotion = false;              // Re-speak / Translate: carry how you said it (audio tags, punctuation)
    int emotionStrength = kEmotionSubtle;
    VoiceBaseline baseline;            // your usual voice, learned while emotion is on
    int quality = kQualityHigh;        // OutputQuality: what ElevenLabs sends back, and what Changer uploads
    bool matchMic = false;             // give the new voice the tone and level of your actual mic
    float matchAmount = 0.8f;
    bool passthrough = false;          // voice changer off: send your own mic to the output instead
    bool chatbox = false;              // My voice and Text: show what you say in VRChat's chatbox
    bool chatOnly = false;             // ...and only there: what you say isn't spoken by the voice, your own goes out (not in Changer)
    bool textTranslate = true;         // Text page: translate what you type (else read it as typed)
    bool textSpeak = true;
    bool setupDone = false;            // went through (or skipped) the setup walkthrough
    int setupAt = 0, setupUse = 0, setupRoute = -1, setupAi = 1;  // where the walkthrough was (it continues after a restart)
    // Spending limit, per session (from when CIMA Box starts).
    bool spendWarn = true;
    int spendCredits = 20000;          // ElevenLabs credits
    float spendDollars = 1.0f;         // Claude, Gemini and OpenAI together, US$
    float spendFish = 1.0f;            // Fish Audio, US$ at its list prices
    int spendDeepl = 100000;           // DeepL, letters sent
    int spendMicrosoft = 200000;       // Microsoft, letters sent
    int listenCapMinutes = 0;          // Listen switches off after this much sound sent in a session (0 = no limit)
    int stillMinutes = 60;             // Listen switches off after this long with no sign of you (0 = never)
    bool spendStop = false;            // also switch off talking and listening when reached             // Text page: say it with the voice (else only the chatbox and the feed)
    int chatboxShow = 0;               // ChatboxShow
    std::string chatboxFormat = "{spoken}\n({said})";  // kShowCustom: the person's own layout
    int translateService = 0;          // TranslateService: My voice and Text (and Listen, unless it has its own)
    int listenService = -1;            // TranslateService for Listen's captions (and screen translation); -1 = the same
    int captionService() const { return listenService >= 0 ? listenService : translateService; }
    std::string deeplKey;
    std::string claudeKey, geminiKey, openaiKey;  // AI translation (natural, slang-aware)
    std::string msKey, msRegion;  // Microsoft Translator: an optional free backup (2 million characters a month)
    std::string niuKey;           // NiuTrans: an optional free backup that is reached from mainland China
    int proxyMode = 0;            // every request: 0 = straight out, 1 = through Windows' own proxy setting, 2 = through proxyUrl
    std::string proxyUrl;         // "host:port" or "socks5://host:port"
    bool aiBackup = true;         // with keys for two AIs, the other one covers lines the chosen one misses
    std::string claudeModel = "claude-haiku-5-5";
    std::string geminiModel = "gemini-3.5-flash-lite";
    std::string openaiModel = "gpt-6-luna";
    // Translation service kOtherAi (DeepSeek, GLM, Qwen...): which one ("custom" = an address of your own), where it
    // answers, the model to ask, and the key you gave each one.
    std::string otherProvider, otherUrl, otherModel;
    std::map<std::string, std::string> otherKeys;
    const std::string& otherKey() const {
        static const std::string none;
        const auto it = otherKeys.find(otherProvider);
        return it == otherKeys.end() ? none : it->second;
    }
    int speechLevel = kLevelCasual;    // SpeechLevel: how the AI words what you say
    std::string customStyle;           // kLevelCustom: how to sound, in the person's own words
    std::string persona;               // optional: "a guy in his 20s from Seoul"
    int aiTimeoutMs = 2000;            // AI slower than this: that phrase uses DeepL / Free instead
    bool mirror = true;                // match how the people you talk to speak (from the Listen captions)
    std::map<std::string, std::string> variety;        // language code -> Variety id, or "custom"
    std::map<std::string, std::string> customVariety;  // language code -> typed dialect ("ar-KW", "Rioplatense")
    int myGender = kGenderUnknown;     // Gender: words about yourself in gendered languages
    int talkingTo = kTalkAuto;         // TalkingTo
    int talkKey = 0;                   // hotkey: next "talking to" choice
    bool voicePerLanguage = true;      // remember the voice used with each language / dialect
    std::map<std::string, std::string> voiceFor;       // "ar/ar-KW" -> voice id
    float outVolume = 1.f, monVolume = 1.f;            // new voice: to the output, and in your headphones
    std::string uiLanguage = "en";     // the app's own language
    bool checkUpdates = true;          // look for a new version when the app starts
    std::string lastSeenVersion;       // "What's new" shows what changed since this one
    std::string localModel;            // translation service Local: the model to use (LocalModel::id)
    bool localOnDecline = false;       // a line the online AI declines or is too slow for goes to the local model first (keeps it loaded)
    bool aiStream = true;              // read the AI's answer as it arrives: one that has begun by the time limit may finish
    bool aiPriority = false;           // Gemini and OpenAI: their faster service tier (costs more per token)
    bool shortToPlain = false;         // lines of one to three words go straight to DeepL or Microsoft (no dialect, no speech level)
    bool rememberLines = false;        // a short line the AI already translated the same way is answered from memory
    bool speakSentences = false;       // several sentences without a pause: each is said as soon as it's finished
    bool earlyTranslate = false;       // translate during the pause that ends a phrase; used only if it really was the end
    bool showMeaning = false;          // under "They heard": what the translated line says, back in your language
    bool localGpu = true;              // ...on the graphics card (off: the processor only)
    bool localNvidia = false;          // ...with NVIDIA's own engine (an extra download; goes back to the standard one if it can't be used)
    std::string skipUpdate;            // went back from this version: don't offer it again (a newer one, yes)
    int usageNotice = 0;               // which "your keys, your costs" notice was read (kUsageNotice = the current one)
    std::string inDevice, outDevice, monDevice;  // empty = system default
    bool monitor = false;
    bool enabled = true;
    int activation = kVoiceActivity;
    bool pttRealVoice = false;         // push to talk: while the key is up, your own mic goes out (off = silence)
    bool pttTap = false;               // push to talk: tap to start, tap again to stop (instead of holding)
    float thresholdDb = -40.f;
    int holdMs = 350;
    int sentenceWaitMs = 900;          // a pause mid-sentence: wait this long for the rest (0 = off)
    bool showAll = false;              // off = Simple view: help text cut to its first sentence, side extras put away
    // Fish Audio (fish.h): its key, and the voice and model picked while it was the mode. The voice and model
    // in use (voiceId, ttsModel) are always the current mode's; the other one's are kept here meanwhile.
    std::string betaKey;  // beta access (updater.h): a key for the private beta releases, "" = none
    std::string fishKey, fishVoiceId, fishModel = "s3-pro";
    std::vector<std::pair<std::string, std::string>> fishVoices;  // Fish Audio voices added by their ID: the ID, and the name given to it
    std::string elevenVoiceId, elevenTtsModel;
    int runMode = kModeEleven;         // RunMode: ElevenLabs, or everything on this PC (hear.h, speak.h)
    int engineEleven = kTranslate;     // the engine picked in ElevenLabs mode, put back on returning to it (Local Voice is Translate only)
    int localEngine = -1;              // Local Voice speaks with: 4 OmniVoice (chatter.h), 5 Qwen3-TTS (qwen.h); -1 not picked yet
    std::string qwenModel;             // Qwen3-TTS, Custom profile: the model file that speaks (qwen.h's ids)
    bool qwenOnCard = true;            // Qwen3-TTS runs on the graphics card
    bool qwenCloser = true;            // Qwen3-TTS continues from the recording's own words when they are known
    float qwenTemp = 0.9f, qwenTopP = 1.0f, qwenRepeat = 1.05f;  // how Qwen3-TTS picks each sound (QwenSampling)
    int qwenTopK = 50;
    bool tuneLarge = false;            // Qwen3-TTS fine-tuning (QwenTune): start from the 1.7B model
    int tuneEpochs = 3, tuneBatch = 2; // ...times through the recordings, recordings per step
    int tuneLr = 3;                    // ...the learning rate, as a place in kTuneRates
    int omniPasses = 12;               // OmniVoice: how many passes it fills a line in (8 quicker, 12, 16, 32 best); a tenth of a second each
    bool hearOnCard = false;           // Local Voice hears with Many languages on the graphics card (when that download is there)
    int omniProfile = -1;              // Local Voice's performance profile: 0 Gaming, 1 Balanced, 2 Quality, 3 Custom (every setting by hand); -1 not picked yet
    bool omniLong = false;             // OmniVoice goes by ten seconds of the recording instead of five (closer to the voice, slower)
    std::string localTtsUrl = "http://127.0.0.1:8004/v1/audio/speech";  // where that program listens
    std::string localTtsModel, localTtsVoice;                            // what it is asked for
    int hearModel = kHearFast;         // Local Voice: which hearing model to use (HearModel)
    bool localMatch = true;            // Local Voice: make its voice sound like the learned recording (voicematch.h)
    int localVoice = 0;                // Local Voice: which of its ten voices
    bool liveStt = false;              // live transcription: your voice goes to ElevenLabs while you talk
    int maxSeconds = 12;
    int pttKey = 0;
    ListenSettings listen;             // the Listen page: captions for what other people say
    VrSettings vr;                     // the VR page: captions inside the headset
    LookSettings look;
    FeatureSettings fx;                // the Features page
    ScreenSettings screen;             // screen translation (Features page)
};

// The translator settings for one language and dialect (the dialect part only).
void applyVariety(const Settings& s, const std::string& langCode, TranslateSetup& t);

// One line of the conversation on the Text page: yours (spoken or typed) or someone else's (Listen).
struct ChatLine {
    bool me = false, typed = false;
    std::string text;      // translated, or as said
    std::string original;  // as said, when it differs
    std::string language;  // theirs
    int speaker = -1;      // "Voice 1/2"
    int voiceId = -1;      // the same voice across captions (a best guess), -1 = unknown
    uint64_t key = 0;      // stays the same for this line (romanization is kept per line)
    std::string roman;     // learning mode: how to read it (romaji, pinyin...), when fetched
    bool screen = false;   // read from the screen (screen translation)
    std::string code;      // their language's code, for replaying it ("" = unknown)
};

// Screen translation: one line found in the picture, and its translation.
struct ScreenLine {
    std::string text, translated;
};
// What the screen translation preview shows.
struct ScreenShot {
    uint64_t texture = 0;      // the picture
    int width = 0, height = 0;
    bool busy = false;         // reading / translating
    std::string error;
    std::string app;           // the window it came from
    std::vector<ScreenLine> lines;
    int tokens = 0;            // AI reading: about how many tokens the picture costs
    float crop[4] = {0, 0, 1, 1};
    bool show = false;         // the preview window is open
};

// The "how do I get this key?" guides, and their pictures (in this order in guide_data.h).
enum KeyGuide { kGuideEleven = 0, kGuideDeepL, kGuideGemini, kGuideClaude, kGuideOpenAI, kGuideNiu, kGuideCount };
constexpr int kSetupMicrosoft = 102;  // setupBackup: Microsoft Translator (a key and a region, no guide of its own)
constexpr int kSetupOther = 101;  // setupAi: another AI service, by its address (DeepSeek, Qwen...)
constexpr int kSetupLocal = 100;  // setupAi: no key, a model on this PC instead
enum GuidePicture {
    kPicEleven1 = 0, kPicEleven2, kPicEleven3, kPicDeepL, kPicGemini, kPicClaude,
    kPicOpenAI1, kPicOpenAI2, kPicOpenAI3, kPicOpenAI4, kPicOpenAI5,
    kPicAppSwitch, kPicAppLocal,  // pictures of CIMA Box itself, for the setup
    kPicCount
};
// The providers' own logos, built in (provider_logos.h; the order there is this one).
enum ProviderLogo { kLogoEleven = 0, kLogoFish, kLogoClaude, kLogoGemini, kLogoOpenAI, kLogoDeepL, kLogoMicrosoft, kLogoDeepSeek,
                    kLogoGlm, kLogoQwen, kLogoSiliconFlow, kLogoKimi, kProviderLogoCount };
// As textures: [logo][0] for the setup's cards, [1] a small one for lists. 0 = not there. Filled once at start.
extern uint64_t gProviderLogoTex[kProviderLogoCount][2];

struct GuidePic {
    uint64_t texture = 0;
    int width = 0, height = 0;
};
enum KeyCheck { kCheckNone = 0, kChecking, kCheckGood, kCheckBad };

// One entry of the small usage line at the bottom of the window.
enum UsageLevel { kUsageOk = 0, kUsageLow, kUsageOut, kUsageUnknown };
struct UsageItem {
    std::string name;    // "ElevenLabs"
    std::string text;    // "12.4k credits left"
    std::string detail;  // the tooltip
    int level = kUsageOk;
};

// The setup walkthrough. What the person picked, so later steps can follow from it.
enum SetupUse { kUseVoice = 1, kUseText = 2, kUseRead = 4 };
enum SetupRoute { kRouteNone = -1, kRouteMe = 0, kRouteApps = 1, kRouteOwn = 2 };

// One line of "Check my setup". Texts are English (translated when shown), with up to two
// values put in for %s (device names, sample rates).
enum CheckState { kCheckWaiting = 0, kCheckNow = 1, kCheckOk = 2, kCheckProblem = 3, kCheckNote = 4 };
struct CheckItem {
    std::string title, detail, arg1, arg2;
    int state = kCheckWaiting;
    std::string fix, fixJump;   // a button: the setting to go to ("sound" = Windows Sound settings)
};

struct UiModel {
    // A short notice when a hotkey (or the SteamVR menu) changed something, shown for a moment at
    // the bottom of whichever window is up: "Talking to: A girl", "Stopped speaking".
    std::string notice, noticeArg;     // English text (with %s for the argument), argument translated too
    int noticeSerial = 0;              // goes up with every new notice
    // Voice preview: the voice's free sample, in your headphones
    std::string previewWanted;         // set by the UI (a voice id), taken by the app
    std::string previewing;            // the voice playing (or loading) right now
    // Check my setup
    bool checkOpen = false, checkRunning = false;
    std::string checkPrompt;           // what to do right now ("Say something"), English
    std::vector<CheckItem> check;
    Settings cfg;  // edited in place by the interface

    // filled in by main.cpp every frame
    std::vector<Voice> voices;
    std::vector<Model> models;
    std::vector<std::string> inputDevices, outputDevices;
    std::string catalogMsg, lastError, heardText, sentText;
    std::string meaningText;  // what sentText says, back in your language (empty until the check answers)
    std::string meaningProblem;  // why that check gave nothing, when it failed
    std::string delivery;              // how the last phrase sounded, when emotion is on
    std::string qualityNote;
    std::string translateVia;          // which service translated the last phrase           // set when the plan refused a quality and a lower one is used
    float matchProgress = 0;           // 0..1: how much of your mic and the new voice Match my mic has heard
    bool passing = false;              // your own mic is going to the output right now
    bool loading = false, recording = false, busy = false;
    bool holding = false;              // a sentence was cut off by a pause: waiting a moment for the rest
    int queued = 0;
    float levelDb = -100.f;
    int sttMs = 0, translateMs = 0, voiceMs = 0, totalMs = 0;  // last phrase; 0 = stage not used
    bool earlyUsed = false;            // ...and it was translated ahead of time (early translation)
    bool sttLive = false;              // the last phrase's words came from live transcription

    std::vector<AppInfo> apps;        // programs with a window, for the Listen source picker
    std::vector<Caption> captions;    // oldest first
    ListenState listen;
    uint64_t logoTexture = 0;         // the app picture, 0 = not loaded
    float logoSize = 0;               // pixels
    uint64_t pictureTexture = 0;      // Settings > Look: the background picture, 0 = none
    float pictureW = 0, pictureH = 0;
    bool pictureAnimated = false;     // it is a GIF with more than one frame
    std::string pictureMsg;           // why a picture couldn't be used
    std::vector<std::string> pictures;  // the pictures in the "backgrounds" folder, by file name
    bool captionsOnly = false;        // compact always-on-top view
    bool mini = false;                // the mini window: My voice at a glance, always on top
    VrState vr;                       // SteamVR overlay status
    bool vrSupported = false;
    uint64_t previewTexture = 0;      // VR page: the panel as it looks in the headset
    int previewW = 0, previewH = 0;
    bool previewEmpty = true;
    int talkingResolved = kListenerUnknown;  // Addressee the translation uses right now
    bool talkingGuessed = false;             // ...guessed from the last speaker's voice (Auto)
    bool firstRun = false;                   // the voice service in use isn't set up yet: show the getting-started steps
    UpdateState update;                      // GitHub updates
    bool updatesConfigured = false;          // this build knows where updates come from
    bool olderOpen = false;                  // Settings: the list of earlier versions is showing
    PcSpecs pc;                              // this PC's graphics card and memory, to rate the local models
    SoundIdState soundPack;                  // the laugh and cough recogniser: downloaded? downloading?
    CleanSoundState cleanPack;               // voice detection and noise removal for Listen: downloaded? downloading?
    VoiceIdState voicePack;                  // the voice fingerprint pack: downloaded? downloading?
    bool voicePackAsk = false;               // "Delete it?" is showing
    HearState hearPack;                      // hearing on this PC: downloaded? downloading?
    bool keepHeard = false;                  // Local Voice, for testing: save every heard phrase (not remembered between runs)
    int keptHeard = 0;                       // how many are saved
    int hearPackAsk = -1;                    // the hearing model whose "Remove it?" is showing (-1 = none)
    SpeakState speakPack;                    // speaking on this PC: downloaded? downloading?
    bool speakPackAsk = false;               // "Remove it?" is showing
    std::string betaNote;                    // what the last look at the beta releases found
    fish::Status fishLink;                   // Fish Audio's connection, as its last answer found it
    int omniRecommended = 1;                 // the performance profile that suits this PC's graphics card
    std::string fishCredit;                  // what's left on the Fish Audio account, in dollars ("" = not read yet)
    std::string fishProblem;                 // why it couldn't be read
    ChatterState omniPack;                   // OmniVoice on this PC: downloaded? loading? which recordings?
    QwenState qwen;                          // Qwen3-TTS on this PC: which files are there, what is loaded
    std::string qwenUse;                     // the Qwen3-TTS file the profile speaks with
    bool qwenAsk = false;                    // "Remove it?" is showing
    std::string qwenWordsEdit, qwenWordsOf;  // the recording's words while they are being edited, and whose they are
    bool chatterPackAsk = false;             // "Remove it?" is showing
    MatchState matchPack;                    // voice matching: downloaded? downloading? a voice learned?
    bool matchPackAsk = false;               // "Remove it?" is showing
    float voiceRecLeft = 0;                  // seconds recorded so far by "Record my voice" (0 = not recording)
    LocalState local;                        // models on this PC: what's downloaded, downloading, loaded
    std::string localDeletePick;             // the model picked to delete, waiting for the second press
    std::string localView;                   // the local model showing in the Model dropdown
    std::string olderPick;                   // the earlier version picked, waiting for "Go back"
    std::string settingsPath;                // where cimabox.json is saved
    int settingsPlace = kPlaceSettingsFolder;  // SettingsPlace
    std::string settingsError;               // moving the settings didn't work
    int showChanges = 0;                     // 1: open "What's new" (since changesSince), 2: the whole history
    std::string changesSince;                // versions newer than this
    std::vector<ChatLine> chat;              // Text page, oldest first
    std::vector<ServiceStatus> services;     // ElevenLabs, Claude, Gemini, DeepL status pages
    std::vector<Reach> reach;                // Settings > "Check what works from here": each service, asked from this PC
    bool sampleCaptions = false;  // (for tests: the mini window shows its captions with Listen off)
    bool reachBusy = false;
    std::string proxyInUse;                  // the proxy requests go through right now ("" = none)
    std::string listenPace;                  // what an hour of Listen sends at this PC's usual pace ("" = not known, or free)
    std::vector<UsageItem> usage;            // what's left, for the services in use
    Quota elevenQuota, deeplQuota;           // the Usage page: read from those accounts
    std::vector<ElevenDay> elevenDays;       // the Usage page: ElevenLabs credits for the last 7 days
    std::string logPath;                     // cimabox.log
    long long sessionCredits = -1;           // ElevenLabs credits used since start (-1 = can't tell)
    double sessionDollars = 0;               // Claude + Gemini + OpenAI since start
    double sessionFish = 0;                  // Fish Audio since start, US$ at its list prices
    long long sessionDeepl = 0, sessionMicrosoft = 0;  // letters sent to each since start
    std::string spendAlert;                  // the spending limit was reached: what to say
    bool spendStopped = false;               // ... and talking and listening were switched off
    bool scrollToSpend = false;              // Settings: show the spending limit part
    bool showUsageNotice = false;            // Settings > About: read the notice about costs again
    bool findOpen = false;                   // the "Find a setting" window
    bool findKeep = false;                   // keep the last search when it opens (pictures for the README)
    std::string findQuery;
    int setupStep = -1;                      // the walkthrough's screen, -1 = not showing
    int setupUse = 0;                        // SetupUse bits
    int setupRoute = kRouteNone;
    int setupAi = kGuideGemini;              // the AI picked in setup (kGuideGemini, kGuideClaude or kGuideOpenAI)
    int setupBackup = kGuideDeepL;           // the backup translator picked in setup (kGuideDeepL, kGuideNiu or kSetupMicrosoft)
    GuidePic guidePics[kPicCount];
    int bigPicture = -1;                     // a guide picture shown large
    int guideOpen = -1;                      // Settings: a key guide shown in a window (KeyGuide)
    int keyCheck[kGuideCount] = {};          // KeyCheck, for DeepL / Gemini / Claude / OpenAI / NiuTrans ("Check key")
    int msCheck = 0;                         // the same for Microsoft Translator's key
    std::string msCheckMsg;
    std::string keyCheckMsg[kGuideCount];

    // interface-only state
    std::string voiceFilter;
    bool binding = false, bindArmed = false, showKey = false;
    int bindingWhich = 0;              // 0 = push-to-talk key, 1 = "talking to" key
    float meterDb = -100.f, listenMeterDb = -100.f;
    std::string textDraft;             // Text page: what's being typed

    // ---- Features page
    std::string profileName;           // typed name for "Save as profile"
    std::string setupCodeMsg;          // after copying or pasting a setup code
    std::string wordHeard, wordWrite;  // new word list entry
    std::string phraseDraft;           // new quick phrase
    std::string deeplWordDraft;        // new word for "Words for DeepL"
    std::string tryText;               // "Try a line"
    std::string tryResults[4];         // Polite, Casual, Very casual, My own
    bool tryBusy = false;
    std::string historyQuery;
    std::vector<std::string> historyResults;
    std::string historyPath;           // the history folder
    std::vector<std::string> heardLanguages;  // languages others spoke this session, most heard first
    std::string autoTargetNote;        // "Answering in Japanese: they spoke it"
    std::string pendingSay;            // about to be spoken (a moment to cancel)
    float pendingLeft = 0;             // seconds left to cancel
    std::vector<int> mutedVoices;      // voices hidden this session (ChatLine::voiceId)
    ScreenShot shot;                   // screen translation preview
    bool screenNotice = false;         // show the screen translation notice
    bool screenNoticeTicked = false;
    std::string capturing;             // "VRChat.exe" while Watch chat runs
    std::string screenStatus;          // what screen translation is doing, or what went wrong
    std::vector<std::string> readerLanguages;  // what Windows' text reader can read on this PC ("ja", "en-US"...)
    bool readerKnown = false;          // that list has been looked up
    bool overlayClickThrough = false;  // the caption window lets clicks through right now
    std::string reportPath;            // the problem report, once written
};

struct UiActions {
    bool loadCatalog = false, reopenInput = false, reopenOutput = false, reopenMonitor = false;
    bool rescanDevices = false, stopSpeaking = false, save = false;
    bool resetBaseline = false, resetMatch = false, placeVrHere = false;
    bool openVrBindings = false;       // SteamVR's screen for picking the push-to-talk button
    bool startCheck = false, stopCheck = false, openSoundPanel = false;
    bool resetVr = false;              // start the headset captions over (they stopped updating)
    bool refreshApps = false, clearCaptions = false;
    int setCaptionsOnly = -1;  // 0 / 1 when the user switches the compact view
    int setMini = -1;          // 0 / 1 when the user switches the mini window
    bool checkUpdates = false, installUpdate = false, openSettingsFolder = false;
    bool listOlder = false;                  // look up the earlier versions
    int voicePack = 0;  // the voice fingerprint pack: 1 download, 2 stop, 3 delete
    int chatterPack = 0;  // OmniVoice: 21 download, 22 stop, 23 remove
    std::string qwenGet, qwenStop, qwenRemove;  // Qwen3-TTS: a model file to download, stop downloading, or delete
    bool qwenRemoveAll = false;                 // ...all of it, the engine too
    bool qwenTuneWrite = false, qwenTuneOpen = false, qwenTuneAdd = false;  // fine-tuning: write the training folder, open it, add a trained model
    std::string qwenWordsOf, qwenWords;         // a recording, and the words to keep for it
    int matchPack = 0;  // voice matching: 1 download, 2 stop, 3 remove
    bool pickVoiceSample = false;  // choose the recording to sound like
    bool recordVoiceSample = false;  // or record the microphone for it (up to 30 seconds)
    std::string recordMood;          // with it: "" a new recording, or the mood ("lively", "soft") of a take for the recording in use
    bool stopVoiceRecording = false;  // enough: use what was recorded
    std::string useVoiceSample, forgetVoiceSample;  // a learned voice to switch to, or to delete
    std::string playVoiceSample;                    // a recording to play back in the headphones
    std::string renameVoiceFrom, renameVoiceTo;     // a learned voice's new name
    bool openKeptHeard = false, forgetKeptHeard = false;  // the folder of saved phrases: show it, empty it
    int speakPack = 0;  // speaking on this PC: 1 download, 2 stop, 3 remove, 4 add Chinese
    int hearPack = 0;   // hearing on this PC: 1 download Fast, 2 stop, 3 remove Fast, 4 download Many languages, 5 remove Many languages, 6 / 7 download / remove telling speakers apart
    std::string localDownload, localCancel, localRemove;  // a local model to download, stop downloading, delete
    bool localRemoveRetired = false;                      // delete every downloaded model that's no longer offered
    std::string installOlder;                // go back to this version and restart
    std::string chatboxTest;                 // send this to VRChat's chatbox now ("Send a test message")
    bool unloadAndClose = false;             // end every local model and engine, and close the app
    bool pickPicture = false, clearPicture = false;  // Settings > Look
    bool openPictures = false;        // open the "backgrounds" folder
    std::string usePicture;           // use this picture from the "backgrounds" folder
    int setSettingsPlace = -1;  // SettingsPlace picked in Settings > About
    std::string sendText;       // Text page: say this
    std::string testSound;      // setup: say this once, nowhere but the output
    bool openLog = false;
    int checkKey = -1;          // KeyGuide whose key to try (DeepL, Gemini, Claude, OpenAI)
    bool checkMsKey = false;    // try the Microsoft Translator key
    // ---- Features page
    std::string loadProfile, saveProfile, deleteProfile;
    bool copySetupCode = false, pasteSetupCode = false;
    std::string tryLine;        // translate this in every style
    std::string historySearch;  // look through the history files
    bool openHistory = false;
    bool reportProblem = false;
    bool cancelPending = false; // don't say what's about to be spoken
    std::string replayText, replayLang;  // learning mode: say this line again in your headphones
    uint64_t romanize = 0;      // learning mode: fetch how to read this line (ChatLine::key)
    bool screenSnapshot = false;   // take a picture of the chosen window
    bool screenTranslate = false;  // read and translate the preview (with its crop)
    bool screenUseArea = false;    // the preview's crop becomes the Watch chat area, and Watch starts
    bool screenClose = false;
    bool openCaptionWindow = false;
    bool spendOk = false;       // the spending notice was read: count the next limit from now
    bool reachCheck = false;    // ask every service whether it answers from here
    bool miniDrag = false;      // the mini window's top row was grabbed: move the window with the mouse
    float miniGrowX = 0, miniGrowY = 0;  // its corner is being pulled: this much wider and taller
    std::string openUrl;        // a status page
};
