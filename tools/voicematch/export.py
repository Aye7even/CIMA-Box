# Converts OpenVoice V2's voice-matching model (MIT, github.com/myshell-ai/OpenVoice) into the two
# files CIMA Box runs with ONNX Runtime:
#   voice.onnx   a few seconds of someone's voice (22.05 kHz)  ->  what that voice sounds like (256 numbers)
#   match.onnx   speech (22.05 kHz) + the voice it's in + the voice wanted  ->  the same speech in the wanted voice
# The sound picture (spectrogram) is worked out inside both files, so the app only hands over sound.
#
# export.py <OpenVoice code folder> <converter folder with config.json and checkpoint.pth> <out folder>
# Needs: torch, onnx, onnxscript, librosa.
import os, sys, types

code, conv, out = sys.argv[1:4]
sys.path.insert(0, code)
stub = types.ModuleType("openvoice.text")  # the text side isn't used and needs many extras
stub.text_to_sequence = None
sys.modules["openvoice.text"] = stub

import torch
from openvoice import utils
from openvoice.mel_processing import spectrogram_torch
from openvoice.models import SynthesizerTrn

hps = utils.get_hparams_from_file(os.path.join(conv, "config.json"))
model = SynthesizerTrn(len(getattr(hps, "symbols", [])), hps.data.filter_length // 2 + 1,
                       n_speakers=hps.data.n_speakers, **hps.model)
state = torch.load(os.path.join(conv, "checkpoint.pth"), map_location="cpu", weights_only=True)
missing, unexpected = model.load_state_dict(state["model"], strict=False)
model.eval()
model.dec.remove_weight_norm()
for p in model.parameters(): p.requires_grad_(False)

def picture(audio):  # [1, N] -> [1, 513, frames]
    return spectrogram_torch(audio, hps.data.filter_length, hps.data.sampling_rate, hps.data.hop_length,
                             hps.data.win_length, center=False)

class Voice(torch.nn.Module):
    def __init__(self):
        super().__init__()
        self.m = model
    def forward(self, audio):
        return self.m.ref_enc(picture(audio).transpose(1, 2)).unsqueeze(-1)  # [1, 256, 1]

class Match(torch.nn.Module):
    def __init__(self):
        super().__init__()
        self.m = model
    def forward(self, audio, source, target):
        y = picture(audio)
        length = torch.tensor([y.shape[-1]], dtype=torch.long)
        return self.m.voice_conversion(y, length, sid_src=source, sid_tgt=target, tau=0.3)[0][0, 0]  # [samples]

os.makedirs(out, exist_ok=True)
audio = torch.randn(1, 22050 * 3) * 0.1
g = torch.randn(1, 256, 1)
with torch.no_grad():
    torch.onnx.export(Voice(), (audio,), os.path.join(out, "voice.onnx"), input_names=["audio"], output_names=["voice"],
                      dynamic_axes={"audio": {1: "n"}}, opset_version=17, dynamo=False)
    torch.onnx.export(Match(), (audio, g, g), os.path.join(out, "match.onnx"), input_names=["audio", "source", "target"],
                      output_names=["speech"], dynamic_axes={"audio": {1: "n"}, "speech": {0: "m"}}, opset_version=17, dynamo=False)
print("written:", ", ".join(f"{f} {os.path.getsize(os.path.join(out, f)) / 1e6:.0f} MB" for f in ("voice.onnx", "match.onnx")))
