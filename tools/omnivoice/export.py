# OmniVoice (k2-fsa) from its makers' PyTorch files to the three ONNX parts CIMA Box runs.
#
#   pip install torch torchaudio transformers accelerate pydub onnx onnxruntime omnivoice
#   python export.py <folder with k2-fsa/OmniVoice from Hugging Face> <out folder>
#
#   speech.onnx   two rows of the same line (ids 2 x 8 x S, which places are sound 2 x S), which places each row
#                 may look at (lo, hi), how hard to lean on the difference (guidance)
#                 -> for every place, the likeliest code of each of the 8 layers and how sure it is.
#                 Row 0 sees the whole line; row 1 only the part being filled in. Both passes of the makers'
#                 "classifier-free guidance" are done in this one call, at one size, so a graphics card runs it at
#                 full speed. Checked against the makers' model: the same choice at every place.
#   listen.onnx   a voice recording at 24 kHz (1,1,N; N a multiple of 960) and the same at 16 kHz (1,N*2/3)
#                 -> its codes (1,8,N/960)
#   sound.onnx    codes (1,8,T) -> sound at 24 kHz (1,1,T*960)
#
# Then pack.py puts them in the shape the app downloads.
import sys, os, time
import torch, torch.nn as nn, torch.nn.functional as F
try:
    import torchaudio  # noqa: F401
except Exception:  # not installed, or not the one for this PyTorch: the stand-in next to this script does
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "standin"))
from omnivoice.models.omnivoice import OmniVoice

official, out = sys.argv[1:3]
os.makedirs(out, exist_ok=True)
m = OmniVoice.from_pretrained(official, dtype=torch.float32, device_map="cpu").eval()
tok = m.audio_tokenizer.eval()


class Speech(nn.Module):
    def __init__(self, m):
        super().__init__()
        self.m = m

    def forward(self, input_ids, audio_mask, lo, hi, guidance):
        # Row b sees places lo[b] <= j < hi[b]; every place also sees itself, so padding stays harmless.
        # (Places are told apart by how far apart they are, so the second row can sit where the first row has
        # the same blanks instead of at the start, as the makers lay it out: the answer is the same.)
        x = self.m._prepare_embed_inputs(input_ids, audio_mask)
        s = x.shape[1]
        pos = torch.arange(s)
        inside = (pos[None, :] >= lo[:, None]) & (pos[None, :] < hi[:, None])
        see = inside[:, None, None, :] | (pos[:, None] == pos[None, :])[None, None]
        h = self.m.llm(inputs_embeds=x, attention_mask=see, return_dict=True)[0]
        logits = self.m.audio_heads(h).view(2, -1, 8, 1025).permute(0, 2, 1, 3).float()
        c = F.log_softmax(logits[0], dim=-1)
        u = F.log_softmax(logits[1], dim=-1)
        lp = F.log_softmax(c + guidance * (c - u), dim=-1)[..., :1024]  # (1024 is "not decided yet": never an answer)
        score, pred = lp.max(dim=-1)
        return pred, score


class Listen(nn.Module):
    def __init__(self, t):
        super().__init__()
        self.t = t

    def forward(self, wav24, wav16):
        t = self.t
        x = F.pad(wav16, (160, 160))
        hs = t.semantic_model(x, output_hidden_states=True).hidden_states
        sem = torch.stack(list(hs), dim=1).mean(dim=1)
        if t.config.semantic_downsample_factor > 1:
            sem = sem[:, :: t.config.semantic_downsample_factor, :]
        e_sem = t.encoder_semantic(sem.transpose(1, 2))
        e_ac = t.acoustic_encoder(wav24)  # a whole number of 960-sample steps needs no padding
        e = torch.cat([e_ac, e_sem], dim=1)
        e = t.fc(e.transpose(1, 2)).transpose(1, 2)
        return t.quantizer.encode(e, t.config.target_bandwidths[-1]).transpose(0, 1)


class Sound(nn.Module):
    def __init__(self, t):
        super().__init__()
        self.t = t

    def forward(self, codes):
        return self.t.decode(codes, return_dict=False)


with torch.inference_mode(False), torch.no_grad():
    t = time.time()
    torch.onnx.export(Sound(tok), (torch.randint(0, 1024, (1, 8, 50)),), os.path.join(out, "sound.onnx"), input_names=["codes"], output_names=["wav"],
                      dynamic_axes={"codes": {2: "t"}, "wav": {2: "n"}}, opset_version=17, dynamo=False)
    print(f"sound.onnx in {time.time()-t:.0f}s", flush=True)
    t = time.time()
    n = 960 * 100
    torch.onnx.export(Listen(tok), (torch.randn(1, 1, n) * 0.1, torch.randn(1, n * 2 // 3) * 0.1), os.path.join(out, "listen.onnx"),
                      input_names=["wav24", "wav16"], output_names=["codes"],
                      dynamic_axes={"wav24": {2: "n"}, "wav16": {1: "m"}, "codes": {2: "t"}}, opset_version=17, dynamo=False)
    print(f"listen.onnx in {time.time()-t:.0f}s", flush=True)
    t = time.time()
    s = 128
    ids = torch.randint(0, 1024, (2, 8, s)); am = torch.zeros(2, s, dtype=torch.bool); am[:, 40:] = True
    torch.onnx.export(Speech(m), (ids, am, torch.tensor([0, 60]), torch.tensor([120, 120]), torch.tensor(2.0)), os.path.join(out, "speech.onnx"),
                      input_names=["input_ids", "audio_mask", "lo", "hi", "guidance"], output_names=["pred", "score"],
                      dynamic_axes={"input_ids": {2: "s"}, "audio_mask": {1: "s"}, "pred": {1: "s"}, "score": {1: "s"}}, opset_version=17, dynamo=False)
    print(f"speech.onnx in {time.time()-t:.0f}s", flush=True)
print("EXPORT DONE")
