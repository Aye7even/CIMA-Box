# The voice OmniVoice starts with in CIMA Box, before anyone records their own: made by OmniVoice itself from a
# description (its "voice design"), then read the way a recording is, and kept as default_voice.read.
# Run once; the result is in this folder.
#
#   python default_voice.py <folder with k2-fsa/OmniVoice from Hugging Face> <out folder>
#
# default_voice.read: "OMV1", how many moments (uint32), how many bytes of text (uint32), the codes (int16,
# 8 layers one after the other), the text.
import sys, os, struct
import numpy as np, torch, soundfile as sf
try:
    import torchaudio  # noqa: F401
except Exception:  # not installed, or not the one for this PyTorch: the stand-in next to this script does
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "standin"))
from omnivoice.models.omnivoice import OmniVoice

official, out = sys.argv[1:3]
os.makedirs(out, exist_ok=True)
m = OmniVoice.from_pretrained(official, dtype=torch.float32, device_map="cpu")
words = "Hello, nice to meet you. I hope you are having a good day."
torch.manual_seed(1)  # (some draws come out mumbled; this one is clear: checked by having the hearing model write it down)
a = m.generate(text=words, language="en", instruct="female, young adult, moderate pitch, american accent", num_step=32)[0]
sf.write(os.path.join(out, "default_voice.wav"), a, m.sampling_rate)
p = m.create_voice_clone_prompt((torch.from_numpy(a)[None, :], m.sampling_rate), words)
codes = p.ref_audio_tokens.cpu().numpy().astype(np.int16)
text = p.ref_text.encode("utf-8")
with open(os.path.join(out, "default_voice.read"), "wb") as f:
    f.write(b"OMV1" + struct.pack("<II", codes.shape[1], len(text)) + codes.tobytes() + text)
print(f"{len(a)/m.sampling_rate:.1f}s of speech, {codes.shape[1]} moments: {p.ref_text}")
