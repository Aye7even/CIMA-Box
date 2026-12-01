# Short openings for the longer help texts, for the Simple view.
#
# A help text's first sentence is what the Simple view shows, with the whole text on hover. Where that sentence
# runs long, a shorter line written for it here is shown instead (English only: other languages keep their own
# first sentence). This writes src/briefs.inl from the list below; a text that no longer exists in the pages is
# reported and left out.
#
#   python tools/i18n/briefs.py      (from the project folder, after changing the list or the texts)
import io, re

BRIEFS = [
    ("Captions can have a service of their own:", "Captions can use a service of their own."),
    ("Under \\\"They heard\\\", the line is put back into your language", "Shows your translated line back in your language."),
    ("Only for lines this AI says no to or fails on,", "Only for lines this AI refuses or fails on."),
    ("An answer that has begun by the time limit gets a moment more", "Gives a late answer a moment more before falling back."),
    ("Gemini and OpenAI answer sooner on their priority tier,", "Quicker answers from Gemini and OpenAI, at up to double the price."),
    ("A short line this AI already translated, with the same settings,", "Repeated short lines are answered at once, for free."),
    ("Lines of one to three words go straight to DeepL or Microsoft:", "One to three words go straight to DeepL or Microsoft: faster, but plainer."),
    ("Opens SteamVR's controller bindings for CIMA Box:", "Pick the push-to-talk button in SteamVR's controller settings."),
    ("When you pause mid-sentence (after a comma,", "How long to wait for the rest of a sentence when you pause."),
    ("Translate and Re-speak: your voice goes to ElevenLabs while you talk,", "On: your words are ready the moment you stop talking."),
    ("Translate and Re-speak: send your voice to ElevenLabs while you talk,", "Makes your words ready the moment you stop talking."),
    ("Follows the words you stress, words you draw out, your pauses, laughs,", "Carries your tone, stress, pauses and laughs into the new voice."),
    ("This model would read tags out loud and spell out capitals,", "This model takes no directions, so only pauses and questions carry over."),
    ("Laughs and coughs aren't picked up while live transcription is on:", "Laughs and coughs aren't picked up right now."),
    ("Higher follows your training recordings more closely;", "Higher stays closer to your recordings; lower sounds smoother."),
    ("For Discord or a game, pick a virtual cable here", "Pick a virtual cable here, and the same cable as the microphone in your game."),
    ("Changer mode doesn't write anything down,", "Also writes down each phrase in Changer mode. It is billed."),
    ("With the voice changer switched off, your own voice goes to the output instead,", "When off, your real voice goes to the output instead."),
    ("Gives the new voice your mic's tone and loudness,", "Makes the new voice sound like it came through your mic."),
    ("Busy rooms: download voice fingerprints (45 MB)", "Voice fingerprints (45 MB) tell up to 12 voices apart."),
    ("Saves each phrase it hears, yours and other people's, on this PC:", "Saves each phrase it hears on this PC, so mistakes can be checked."),
    ("Needs a graphics card from the last few years (NVIDIA, AMD or Intel)", "Needs a recent graphics card with about 3 GB free, and a hearing model."),
    ("Installed: a voice on this PC speaks your translation,", "Installed. About a second a line, in 31 languages."),
    ("A voice on this PC reads your translation out loud:", "Ten ready-made voices in 31 languages, about a second a line."),
    ("Voice detection couldn't be downloaded or loaded on this PC,", "Voice detection isn't available, so every loud sound is sent."),
    ("Open the SteamVR menu (the system button) and pick the CIMA Box tab", "Switch who you're talking to from the CIMA Box tab in the SteamVR menu."),
    ("Opens a new report on CIMA Box's GitHub page with the basics filled in,", "Opens a report on GitHub and puts a file on your Desktop to attach."),
    ("Say what happened on the page that opened,", "Describe what happened, attach the file from your Desktop, and submit."),
    ("The key, and Translate screen in the SteamVR menu, translate right away:", "The key and the SteamVR menu translate right away, without a preview."),
    ("Their voice is streamed to ElevenLabs while they talk,", "Uses more ElevenLabs credits: their voice is streamed while they talk."),
    ("If you use AI reading, the picture is sent to that AI service", "With AI reading, the picture is sent to that AI service."),
    ("Some settings use a lot more: Listen left running,", "Some settings use far more: Listen left on, live captions, AI screen reading."),
    ("\\\"Captions while they talk\\\" with \\\"Tell speakers apart\\\" sends what others say twice:", "With speaker labels on, what others say is sent twice."),
    ("Everything playing there is captioned, including the new voice", "Everything playing there is captioned."),
    ("Only the voice you're facing: sound from the sides is turned down", "Only the voice you're facing."),
    ("Already possible: on My voice or Listen, set the translation service to Local", "Set the translation service to Local on My voice or Listen."),
]

LIT = re.compile(r'"((?:[^"\\]|\\.)*)"')
texts = []
for f in ('src/ui.cpp', 'src/ui3.inl'):
    s = io.open(f, encoding='utf-8').read()
    for m in re.finditer(r'(?:"(?:[^"\\]|\\.)*"\s*){1,}', s):
        texts.append(''.join(LIT.findall(m.group(0))))

rows = []
for start, brief in BRIEFS:
    found = sorted({t for t in texts if t.startswith(start)})
    if not found: print('not in the pages any more:', start)
    for t in found: rows.append((t, brief))
with io.open('src/briefs.inl', 'w', encoding='utf-8', newline='\n') as f:
    f.write('// Generated by tools/i18n/briefs.py: a help text, and the short line the Simple view shows for it.\n')
    for t, b in rows: f.write('{"%s",\n "%s"},\n' % (t, b.replace('"', '\\"')))
print(len(rows), 'short openings written to src/briefs.inl')
