"""Measure the WAVs written by PVLSE_QA_SAMPLE_SYNC=1 and --qa-headless DIR."""
from pathlib import Path
import sys
import warnings

import numpy as np
from scipy.io import wavfile
from scipy.ndimage import uniform_filter1d

warnings.filterwarnings("ignore", category=wavfile.WavFileWarning)


def check_render(directory, name, bpm, limit_ms, delayed=False):
    rate, audio = wavfile.read(directory / (name + ".wav"))
    channel = audio[:, 0].astype(float)
    if np.issubdtype(audio.dtype, np.integer):
        channel /= float(np.iinfo(audio.dtype).max)
    energy = uniform_filter1d(channel ** 2, round(.004 * rate))
    beat_times = np.arange(8) * 60 / bpm
    targets = beat_times + (np.arange(8) % 2) * (.030 if delayed else 0)
    errors, frequencies = [], []
    for beat, expected in zip(beat_times, targets):
        start = max(0, round((beat - .090) * rate))
        stop = round((beat + .100) * rate)
        peak = start + np.argmax(energy[start:stop])
        assert energy[peak] > .01, f"{name}: missing attack at {expected:.3f}s"
        errors.append(abs(1000 * (peak / rate - expected)))
        tone = channel[peak + round(.005 * rate):peak + round(.060 * rate)]
        crossings = np.where((tone[:-1] < 0) & (tone[1:] >= 0))[0]
        assert len(crossings) > 5, f"{name}: missing 440 Hz reference"
        frequencies.append((len(crossings)-1) * rate / (crossings[-1]-crossings[0]))
    assert max(errors) < limit_ms, f"{name}: peak error {max(errors):.2f} ms"
    assert abs(np.median(frequencies) - 440) < 6, f"{name}: pitch changed"
    if name.startswith("Sampler"):
        assert np.max(np.abs(channel[round(rate * (8 * 60 / bpm + .10)):])) < .01
    print(f"{name}: 8 attacks, max {max(errors):.2f} ms")


if __name__ == "__main__":
    folder = Path(sys.argv[1])
    check_render(folder, "Original", 128.5, 8, delayed=True)
    check_render(folder, "Quantized", 128.5, 10)
    for tempo in (95, 140, 155):
        check_render(folder, f"Arrangement_{tempo}", tempo, 10)
    for tempo in (100, 150):
        check_render(folder, f"Sampler_{tempo}", tempo, 14)
