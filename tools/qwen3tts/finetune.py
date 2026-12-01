# Fine-tunes Qwen3-TTS on the recordings in this folder, and turns the result into a model CIMA Box can load.
#
# CIMA Box writes this file into a training folder (Local Voice > Qwen3-TTS > Fine-tuning) next to:
#   data/            the recordings, as WAV files
#   train_raw.jsonl  one line per recording: the file, its words, and the reference recording
#   settings.json    the model to start from and the training settings chosen in CIMA Box
#
# The training itself is the Qwen team's own (github.com/QwenLM/Qwen3-TTS, finetuning/): this script
# fetches their scripts and the model, runs them with the settings, and converts what comes out.
# It needs an NVIDIA graphics card, Python 3.10 or newer, and these packages:
#
#   pip install torch --index-url https://download.pytorch.org/whl/cu124
#   pip install qwen-tts accelerate sentencepiece huggingface_hub
#
#   python finetune.py              everything, start to finish
#   python finetune.py --processor  without a graphics card: only for trying the steps, it is far too slow to train
#
# The result is two files in "for CIMA Box": add that folder in CIMA Box with "Add a fine-tuned model".
import argparse, io, json, os, shutil, subprocess, sys, urllib.request, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPTS = "https://raw.githubusercontent.com/QwenLM/Qwen3-TTS/main/finetuning/"
LLAMA = "b12798"  # the llama.cpp version whose converter CIMA Box's own model files were made with


def say(text):
    print("\n== " + text, flush=True)


def run(args, cwd=None, env=None):
    print("   " + " ".join(args), flush=True)
    if subprocess.call(args, cwd=cwd, env=env) != 0:
        sys.exit("\nThat step failed. What it printed above says why.")


def fetch(url, to):
    if os.path.exists(to):
        return
    os.makedirs(os.path.dirname(to), exist_ok=True)
    with urllib.request.urlopen(url, timeout=120) as r, open(to + ".part", "wb") as f:
        shutil.copyfileobj(r, f)
    os.replace(to + ".part", to)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--processor", action="store_true", help="run without an NVIDIA graphics card (very slow)")
    opt = ap.parse_args()
    s = json.load(io.open(os.path.join(HERE, "settings.json"), encoding="utf-8"))

    try:
        import torch, qwen_tts, accelerate, sentencepiece, huggingface_hub  # noqa: F401
        from safetensors.torch import load_file, save_file
    except ImportError as e:
        sys.exit("A package is missing (%s). The top of this file lists what to install." % e.name)
    if not torch.cuda.is_available() and not opt.processor:
        sys.exit("No NVIDIA graphics card was found by PyTorch. Training needs one.\n"
                 "(If the PC has one, install the CUDA build of PyTorch: the top of this file says how.)")
    device = "cuda:0" if torch.cuda.is_available() else "cpu"

    say("Getting the Qwen team's training scripts")
    official = os.path.join(HERE, "work", "official")
    for name in ("prepare_data.py", "sft_12hz.py", "dataset.py"):
        fetch(SCRIPTS + name, os.path.join(official, name))
    # Their training script is run from a corrected copy, made afresh each time.
    sft = os.path.join(official, "sft_corrected.py")
    text = io.open(os.path.join(official, "sft_12hz.py"), encoding="utf-8").read()
    try:
        import flash_attn  # noqa: F401
    except ImportError:
        # Their script asks for flash-attn, which has no ready-made Windows build. Without it PyTorch's own attention is used.
        text = text.replace('        attn_implementation="flash_attention_2",\n', "")
    # Their script feeds the text in without the step the model's own speaking code always puts it through
    # (text_projection). The 0.6B model can't be trained at all without it, so it is added here, for both sizes.
    plain = "model.talker.model.text_embedding(input_text_ids) * text_embedding_mask"
    # Their script moves the sounds to learn one step along, and the library it hands them to moves them one more,
    # in both of its comparisons: the model would be taught to say each sound a step late, which ruins it. And the
    # finer layers of a sound are worked out from the step before it, not from its own. Both comparisons are made
    # here instead. (Each was checked on the model as it comes, which should already be good at this: its error is
    # 1 to 2 and 2 to 5 this way, against 8 and 14 to 18 as their script has it. 8 is what guessing gives.)
    shifted = "                    labels=codec_0_labels[:, 1:],\n"
    late = "talker_hidden_states = hidden_states[codec_mask[:, :-1]]"
    summed = "loss = outputs.loss + 0.3 * sub_talker_loss"
    if any(part not in text for part in (plain, shifted, late, summed)):
        sys.exit("The Qwen team's training script has changed, and this file no longer knows how to run it. Look for a newer CIMA Box.")
    text = text.replace(plain, "model.talker.text_projection(model.talker.model.text_embedding(input_text_ids)) * text_embedding_mask")
    text = text.replace(shifted, "").replace(late, "talker_hidden_states = hidden_states[:, :-1][codec_mask[:, 1:-1]]")
    text = text.replace(summed, "loss = torch.nn.functional.cross_entropy(outputs.logits.transpose(1, 2).float(), codec_0_labels[:, 1:], ignore_index=-100) "
                                "+ 0.3 * torch.nn.functional.cross_entropy(sub_talker_logits.transpose(1, 2).float(), talker_codec_ids[:, 1:])")
    # (Their script keeps a whole copy of the model after every time through: several GB each. Only the last is kept.)
    text = text.replace("        if accelerator.is_main_process:", "        if accelerator.is_main_process and epoch == num_epochs - 1:")
    # (Their script asks for a training log in a form the current "accelerate" package refuses without a folder for it.)
    text = text.replace(', log_with="tensorboard"', "")
    if device == "cpu":
        text = text.replace("torch_dtype=torch.bfloat16", "torch_dtype=torch.float32").replace('mixed_precision="bf16"', 'mixed_precision="no"')
    io.open(sft, "w", encoding="utf-8").write(text)

    say("Getting the model to start from: " + s["base"])
    base = os.path.join(HERE, "work", "base")
    huggingface_hub.snapshot_download(s["base"], local_dir=base)

    say("Reading the recordings")
    # (The list names the recordings from this folder; the training scripts run from others, so they get full paths.)
    raw = os.path.join(HERE, "work", "train_raw.jsonl")
    with io.open(os.path.join(HERE, "train_raw.jsonl"), encoding="utf-8") as f, io.open(raw, "w", encoding="utf-8") as o:
        for line in f:
            if line.strip():
                row = json.loads(line)
                for key in ("audio", "ref_audio"):
                    row[key] = os.path.join(HERE, row[key])
                o.write(json.dumps(row, ensure_ascii=False) + "\n")
    coded = os.path.join(HERE, "work", "train_with_codes.jsonl")
    run([sys.executable, "prepare_data.py", "--device", device, "--tokenizer_model_path", os.path.join(base, "speech_tokenizer"),
         "--input_jsonl", raw, "--output_jsonl", coded], cwd=official)

    say("Training: %d times through the recordings" % s["epochs"])
    out = os.path.join(HERE, "work", "output")
    shutil.rmtree(out, ignore_errors=True)
    run([sys.executable, sft, "--init_model_path", base, "--output_model_path", out, "--train_jsonl", coded,
         "--batch_size", str(s["batch_size"]), "--lr", str(s["lr"]), "--num_epochs", str(s["epochs"]), "--speaker_name", s["speaker"]],
        cwd=os.path.join(HERE, "work"))
    last = os.path.join(out, "checkpoint-epoch-%d" % (s["epochs"] - 1))
    if not os.path.exists(os.path.join(last, "model.safetensors")):
        sys.exit("Training ended without a result.")

    say("Putting the result in the form CIMA Box loads")
    # Their script saves the result as a model with one built-in speaker, and leaves out the part that reads a
    # recording. CIMA Box speaks from a recording, so that part is put back from the model it started from: the
    # result then works the way the original does, with your recording, and knows your voice better.
    tensors = load_file(os.path.join(last, "model.safetensors"))
    original = load_file(os.path.join(base, "model.safetensors"))
    for key, value in original.items():
        if key.startswith("speaker_encoder."):
            tensors[key] = value
    # The built-in speaker is written over one row of the sound table (3000). Speaking from a recording doesn't
    # use it, and left in place it garbles every line, so the row is put back as it was.
    row = "talker.model.codec_embedding.weight"
    tensors[row][3000] = original[row][3000].to(tensors[row].dtype)
    del original
    save_file(tensors, os.path.join(last, "model.safetensors"), metadata={"format": "pt"})
    del tensors
    shutil.copyfile(os.path.join(base, "config.json"), os.path.join(last, "config.json"))

    src = os.path.join(HERE, "work", "llama.cpp-" + LLAMA)
    if not os.path.exists(src):
        fetch("https://github.com/ggml-org/llama.cpp/archive/refs/tags/%s.zip" % LLAMA, src + ".zip")
        with zipfile.ZipFile(src + ".zip") as z:
            z.extractall(os.path.join(HERE, "work"))
    env = dict(os.environ, PYTHONPATH=os.path.join(src, "gguf-py"))
    result = os.path.join(HERE, "for CIMA Box")
    os.makedirs(result, exist_ok=True)
    convert = os.path.join(src, "convert_hf_to_gguf.py")
    run([sys.executable, convert, last, "--outtype", "q8_0", "--outfile", os.path.join(result, "model.gguf")], env=env)
    # (The sound part has to be bf16: in any other precision the engine makes speech several times slower.)
    run([sys.executable, convert, last, "--mmproj", "--outtype", "bf16", "--outfile", os.path.join(result, "sound.gguf")], env=env)
    json.dump({"name": s["name"], "base": s["base"], "epochs": s["epochs"], "lr": s["lr"], "batch_size": s["batch_size"]},
              io.open(os.path.join(result, "model.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)

    say("Done. In CIMA Box: Local Voice > Qwen3-TTS > Fine-tuning > Add a fine-tuned model, and pick this folder:")
    print("   " + result)


if __name__ == "__main__":
    main()
