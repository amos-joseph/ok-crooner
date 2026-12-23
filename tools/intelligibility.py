"""Transcribe WAV files with an offline speech recognizer, as a rough check on clarity.

    python3 -m venv /tmp/venv && /tmp/venv/bin/pip install faster-whisper
    /tmp/venv/bin/python tools/intelligibility.py out/m1/*.wav

The first run downloads a speech model. Common phrases are easy to guess, so also test odd sentences.
The result varies a little with small changes; it does not replace listening.
"""
import os
import sys
import wave

import numpy as np
from faster_whisper import WhisperModel



def load(path):
    """Mono 16-bit WAV, resampled to the 16 kHz the recognizer expects."""
    with wave.open(path) as w:
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2") / 32768.0
        rate = w.getframerate()
    n = int(len(x) * 16000 / rate)
    spectrum = np.fft.rfft(x)[: n // 2 + 1]
    return (np.fft.irfft(spectrum, n) * n / len(x)).astype("float32")


model = WhisperModel("small.en", device="cpu", compute_type="int8", cpu_threads=8)
for path in sys.argv[1:]:
    segments, _ = model.transcribe(load(path), language="en", beam_size=5, condition_on_previous_text=False)
    print(os.path.basename(path), "|", " ".join(s.text.strip() for s in segments), flush=True)
