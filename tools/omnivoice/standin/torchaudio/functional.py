import librosa, torch


def resample(waveform, orig_freq, new_freq):
    return torch.from_numpy(librosa.resample(waveform.numpy(), orig_sr=orig_freq, target_sr=new_freq))
