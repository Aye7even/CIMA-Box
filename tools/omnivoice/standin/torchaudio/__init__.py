# A stand-in for torchaudio, for the conversion scripts in the folder above: OmniVoice's makers' code only uses it
# to change a sound's rate, and there isn't a torchaudio for every version of PyTorch.
from . import functional
