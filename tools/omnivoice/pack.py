# What export.py made, in the shape CIMA Box downloads (everything but ONNX Runtime, which the release build adds).
#
#   python pack.py <folder with k2-fsa/OmniVoice from Hugging Face> <export.py's out folder> <pack folder>
#
# The speech part stays at full precision. Half precision would halve the download, but it gives wrong answers
# through DirectML on the graphics cards it was tried on, and noise instead of speech. The part that reads a
# recording is at half precision: it runs on the processor, where that is exact (same codes as the makers' model).
import sys, os, json, shutil, onnx
from onnxruntime.transformers.float16 import convert_float_to_float16

official, src, out = sys.argv[1:4]
here = os.path.dirname(os.path.abspath(__file__))
os.makedirs(out, exist_ok=True)

m = onnx.load(os.path.join(src, "speech.onnx"))
for f in ("speech.onnx", "speech.onnx.data"):
    if os.path.exists(os.path.join(out, f)): os.remove(os.path.join(out, f))
onnx.save(m, os.path.join(out, "speech.onnx"), save_as_external_data=True, all_tensors_to_one_file=True, location="speech.onnx.data")
del m
onnx.save(convert_float_to_float16(onnx.load(os.path.join(src, "listen.onnx")), keep_io_types=True, disable_shape_infer=True), os.path.join(out, "listen.onnx"))
shutil.copyfile(os.path.join(src, "sound.onnx"), os.path.join(out, "sound.onnx"))

# The word list, as the two plain files the app reads: every piece with its number (the marks such as
# <|text_start|> included), and which pairs of pieces join, the earlier first.
t = json.load(open(os.path.join(official, "tokenizer.json"), encoding="utf-8"))
vocab = dict(t["model"]["vocab"])
for a in t["added_tokens"]: vocab[a["content"]] = a["id"]
json.dump(vocab, open(os.path.join(out, "vocab.json"), "w", encoding="utf-8"), ensure_ascii=False)
with open(os.path.join(out, "merges.txt"), "w", encoding="utf-8", newline="\n") as f:
    f.write("#version: 0.2\n")
    for pair in t["model"]["merges"]:
        f.write((pair if isinstance(pair, str) else " ".join(pair)) + "\n")

# The voice it starts with (made once with default_voice.py), and the licences that have to travel with the model.
shutil.copyfile(os.path.join(here, "default_voice.read"), os.path.join(out, "default_voice.read"))
shutil.copyfile(os.path.join(official, "audio_tokenizer", "LICENSE"), os.path.join(out, "LICENSE-higgs-audio.txt"))
shutil.copyfile(os.path.join(here, "NOTICE.txt"), os.path.join(out, "NOTICE.txt"))
print("PACK DONE", {f: os.path.getsize(os.path.join(out, f)) for f in sorted(os.listdir(out))})
