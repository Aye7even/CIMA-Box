# Changelog

What's new in each version of CIMA Box. This file is built into the app (Settings > Version
history, and the "What's new" window after an update) and becomes each GitHub release's notes.

To release a version, add a section for it at the top: `## 2.7.0`, then one line per change
starting with `- `. Write them for the people using the app: short, and only what they'd notice.

## 3.2.4

- New mini window: no Windows title bar, larger captions with a colour bar for each voice, a text size button, a pin to keep it on top or not, and the mouse wheel goes back through earlier captions. Drag it by its top row, size it by its corner.
- Mini window: click the language pill (for example EN > KO) to change your languages and Listen's, without going back to the full window.
- New: Voice Changer v2, ElevenLabs' newest voice changer. Pick it under My voice > More voice settings > Model. It follows your tone, rhythm and laughs more closely, and takes a little under a second longer per phrase. With it come Expressive (for singing and big performances) with Pitch, and Melody, Cadence, Accent and Accent strength. Audio quality set to Best plays it at 48 kHz.
- Settings > Look: animated GIFs as the background picture (with a switch to pause them), four more colour themes (Ocean, Sunset, Grape, Mono), and sliders for rounded corners and how far the picture shows through the panels.
- For where a service can't be reached directly, such as mainland China: a proxy setting (Settings > Updates and help > Connection), a check of which services answer from your PC, and a setup option that picks from the ones that do.
- Listen with ElevenLabs writing the captions sends less sound: it now waits until it hears a voice before sending anything.
- Listen shows roughly how much sound an hour sends, once it has seen how you use it.
- Two new hotkeys: turn your voice on and off, and next language (Settings > Hotkeys).
- Every key in Settings > Accounts has a "Check key" button, Microsoft Translator included.
- More messages about a refused key or used-up credit come with a button that opens the right place, in Listen too.
- Fixed: a setup code or saved profile could carry the key of "Another AI service" or NiuTrans. No key of any kind is included now.
- Fixed: spending limits stopped watching after a limit message was left unanswered, and the dollar limit missed some AI models.
- Fixed: updates would have stopped installing once the app grew past 8 MB.
- Fixed: a crash from "Find a setting" in Local Voice mode, and a rare one in Listen.
- A settings file that can't be read is kept as a copy instead of being replaced, and one bad value no longer loses the rest.
- Starting CIMA Box while it's already open brings that window forward instead of opening a second one.
- Switching a local feature off frees its memory straight away.

## 3.2.3

- Fixed: a caption could turn into a wall of the same phrase repeated over and over when the speech service got stuck on noise. Those are now left out.
- Fixed: "Find a setting" now closes when you click outside it.
- The VR controller button for push to talk is always shown under My voice > Microphone, and is on the VR tab too.

## 3.2.2

- New: NiuTrans, a free backup translator for where DeepL can't be reached, such as mainland China. One key, with a free allowance every day. In the setup and Settings > Accounts.
- The setup's backup step lets you pick DeepL, Microsoft Translator or NiuTrans, with the steps for each.

## 3.2.1
- New: more AI translation services, for where Claude, Gemini and OpenAI can't be reached, such as mainland China: DeepSeek, Qwen, GLM, Kimi and SiliconFlow. Pick one and paste its key, like the others. GLM has free models. In the translation service list, Settings > Accounts and the setup.
- New: "Chatbox only, no voice". What you say is translated and shown above your avatar in VRChat, while people hear your own voice. Nothing is spent on speaking. A tile on Home, and My voice > Where it goes.
- New: Listen switches itself off when you're away, so it doesn't use credits with nobody there. After an hour with no key, mouse, headset movement or talking from you, a warning shows in the captions, and a minute later Listen is off. Pick another time, or Off, in Settings > Accounts > Spending limit.
- New: a limit for Listen alone, in minutes of sound sent per session (Spending limit).
- New, optional: "Tell them apart on this PC" (Listen > Captions). With "Captions while they talk" on, each phrase is sent to ElevenLabs once instead of twice. Needs a hearing model and "Speaker labels" from the Local Voice page.
- New: a hotkey that turns Listen on and off (Listen > Source, or Settings > Hotkeys).
- New, Fish Audio: S3 Pro, their newest voice model, and S3 Pro Free.
- Usage: a line chart shows each service day by day, and "Choose services" picks which services the page shows.
- My voice, Listen and Settings show one group of settings at a time, picked from tabs at the top. "Find a setting" opens the right tab by itself.
- Mini window: a Listen switch, and the newest caption is at the bottom.
- Home: a tile that can't do anything right now says why, instead of going missing. Tiles that are on stand out more.
- The setup and the Usage page show each provider's own logo.
- Fixed: short replies went missing in Listen with "Skip speech in my language" on.
- Fixed: translations keep the gender of the people you talk about. A girlfriend stays a girlfriend.
- Fixed: "Show what my translated line means" says so when the check couldn't be done, instead of showing nothing.

## 3.2.0
- Cheaper with ElevenLabs and Fish Audio, with nothing taken away: the quiet at the end of each phrase is no longer sent and paid for, a phrase of yours with no voice in it isn't sent, a slow answer no longer sends a second paid copy, and when live captions fall back to the regular way each part of a phrase is heard once, not over and over.
- The spending warning now fits your plan: it comes at half of what the plan had left when the session began, even when your own limit is higher. When ElevenLabs has no credits left, talking and listening switch off with a clear notice.
- Options that cost more now say so where you switch them on: the voice changer, and "Captions while they talk" together with "Tell speakers apart".
- New, Listen: "Captions written by" is at the top of the page: the same service as your voice, ElevenLabs, Fish Audio, or this PC (free).
- New, Settings > Look: a pictures folder. Put pictures in it and pick the background from a list.
- Fixed: the window stopped answering when Listen was set to speakers or an input device with a long name.
- New, Fish Audio: add any voice by its ID or its fish.audio address, under a name of your own. It stays in your voice list.
- New: three voice services, picked at the top left. ElevenLabs as before, Fish Audio with your own key, or Local Voice, which runs on your PC for free. Only one is in use at a time.
- New, Local Voice: hearing on your PC, with a fast model (5 languages) or an accurate one (99 languages) that can run on your graphics card.
- New, Local Voice: Qwen3-TTS clones your own voice from a short recording, in ten languages, in about a second and a half a line. Two sizes, so it fits small graphics cards too. While it is the voice, "Translate to" lists only those ten.
- New, Local Voice: OmniVoice clones your voice in every language CIMA Box translates to, and takes over the languages Qwen3-TTS doesn't speak. It is for personal use only.
- New, Local Voice: fine-tuning for Qwen3-TTS. CIMA Box prepares a training folder from your recordings and loads the model it makes. The training itself needs an NVIDIA graphics card and Python.
- New: the setup starts by asking where the voices should come from, and has its own steps for ElevenLabs, Fish Audio and Local Voice.
- New, Settings: spending limits for Fish Audio, DeepL and Microsoft, next to the ones for ElevenLabs and the AI services.
- New, Local Voice: "Unload everything and close" (also in Settings > About), for when a local model is stuck. It ends every model and engine, saves your settings and closes; everything loads afresh at the next start.
- New, Extra features: a VRChat chatbox card. Typing dots while a line is on its way, VRChat's message sound, text at the start and end of every message, a time to take a message down, long lines in parts or cut short, the OSC port, a preview and a test message.
- New, Local Voice: Gaming, Balanced and Quality profiles, suggested from your graphics card, or every setting by hand.
- New, Local Voice: a voice studio that guides you through recording your everyday, excited and quiet voice. Carry my emotion picks the one that matches how you spoke, and carries your laughs and sighs.
- New: everything for Local Voice is an optional download and can be uninstalled again.
- New, Fish Audio: speaking, hearing, speaker labels in Listen and Carry my emotion, with the voices from your Fish Audio account.
- New, Listen: choose which service writes the captions, separately from your own voice.
- New: a Simple view, on by default, with shorter descriptions. Hover over one to read the rest. Settings > View shows everything.
- New, Home: "Hear my voice" and "Check my setup".
- New, VRChat chatbox: write your own layout. Long messages are sent in parts.
- New, Usage: Fish Audio's cost and balance.
- Better: local translation models fit in less graphics memory.
- Fixed: "Hear them in my ear" could be picked up by your microphone and spoken again.

## 3.1.8
- New: a Usage page with what each service has cost, by feature.
- New, Listen: captions can use a different translation service from My voice.
- Cheaper: captions while they talk, and translations with Claude.
- Fixed, Listen: lines in another language than "They speak" were translated wrongly.

## 3.1.7
- New, Listen: "Only this language" captions one language and skips the rest.
- New, Listen: sounds that aren't a voice are skipped, and noisy phrases can be cleaned first.
- New: "Join our Discord" in the sidebar.
- Better: voices are told apart more reliably in busy rooms.
- Better, AI translation: slang stays natural, questions are translated instead of answered, and your gender setting holds in short replies.
- Better: local translation models are faster, share the graphics card with your game, and recover when the card resets.
- Fixed, Carry my emotion: laughs and coughs were missed with live transcription, or stopped the line.

## 3.1.6
- New, Carry my emotion: each laugh, whisper and change of tone lands where it happened in the translated line.
- New, Carry my emotion: more sounds carry over, including coughs, yawns and sighs, and a laugh on its own.
- Better: Carry my emotion and the faster-translation switches are easier to find on My voice.
- Fixed, Carry my emotion: fast talking was read as excited.
- CIMA Box now has a license: free for anything noncommercial.

## 3.1.5
- New: an NVIDIA engine option for local models.
- Better: local models pick the right graphics card and warn when it is nearly full.
- Fixed: the first line after a local model loaded could take 10 seconds.

## 3.1.4
- Changed: the Gemma local models are now uncensored builds, so swearing is translated as it was said.
- Fixed: "Which means" sometimes came back in the wrong language.

## 3.1.3
- New: the mini window shows what other people say.
- Fixed: Hindi and other Indian scripts showed as boxes on newer Windows 11.
- Better: more Cantonese and Traditional Chinese characters display correctly.

## 3.1.2
- New: captions appear while people are still talking, sentence by sentence.
- New, Listen: "In a crowd, caption" nearby voices, the voice in front of you, or everyone.
- New: voice fingerprints keep the same color for the same voice in busy rooms.
- New: options for faster AI translation, and a large uncensored local model for big graphics cards.
- Better: the AI follows your dialect, speech level and gender settings more firmly.
- Better: "Find a setting" knows every setting, and long labels are no longer cut off.

## 3.1.1
- Fixed: Casual and Very casual no longer add words you didn't say.
- Fixed: a dialect now outranks general slang.
- Better: more languages get their own informal forms.

## 3.1.0
- New: local models. Translate on your own PC: free, private and offline.
- New: "Which means" shows your translated line back in your language.
- New: Microsoft Translator as a translation service.
- Better: fewer wrong words in captions, and replies are translated in context.
- Faster and cheaper translations with Claude.

## 3.0.4
- Better: Listen copes with several people talking at once.
- Fixed: an AI's refusal could be spoken in your voice.

## 3.0.3
- New: more controls in the SteamVR menu, and "Reset VR captions".
- New: a second AI or Microsoft Translator as the backup translator.
- New: go back to an earlier version from Settings.
- Better: Carry my emotion is more accurate, and AI translations fall back less often.
- Fixed: VR captions that stopped updating, and DeepL with Filipino.

## 3.0.2
- New: "Check my setup", a one-minute guided test.
- New: push to talk with a VR controller, and tap to talk.
- New: hear a voice before picking it.
- Fixed: crackling when your real voice passes through a virtual cable.

## 3.0.1
- Home shows which service translated each line.

## 3.0.0
- New: a redesigned window, with a Home page and a Mini window that stays on top of your game.
- New: live transcription, so your words are ready the moment you stop talking.
- Better: sentences stay whole across pauses, and long stories are spoken as you go.

## 2.8.3
- New: "Find a setting", color themes and text size.
- New: "Words for DeepL" for words the AI softens.
- Better: casual styles and Arabic without a dialect sound more natural.
- Fixed: higher voices were measured too low for Carry my emotion.

## 2.8.2
- Push to talk can leave your real voice on between presses.

## 2.8.1
- Tidier captions, a clearer VRChat chatbox, and "Report a problem".

## 2.8.0
- New: OpenAI as a translation service, and a "My own" speaking style.
- New: an Extra features page with screen translation, hear them in my ear, captions while they talk, profiles, quick phrases, learning mode and more.
- New: CIMA Box in Arabic and Indonesian, with right-to-left text everywhere.
- Better: Casual and Very casual sound like real speech.

## 2.7.3
- The setup shows how to get every key, with pictures.

## 2.7.2
- CIMABox.exe is the whole program: no extra files needed.
- New: a spending limit, and devices are picked up again after being unplugged.

## 2.7.1
- New: a first-time setup walkthrough, credits left at the bottom of every page, and a log file.

## 2.7.0
- New: a Text page to type instead of talking, with the whole conversation in one place.
- New: service status, checked every few minutes.

## 2.6.1
- Choose where your settings are saved.

## 2.6.0
- Settings save by themselves, and "What's new" appears after an update.

## 2.5.0
- Updates install themselves.

## 2.4.0
- New: dialects, gender settings, volume sliders and the app in 10 languages.

## 2.3.0
- New: Claude and Gemini translation, and VR captions.

## 2.2.0
- All 91 languages of Eleven v4.

## 2.1.0
- Audio quality: Standard, High or Best.

## 2.0.0
- Carry my emotion follows each word. New name: CIMA Box.
