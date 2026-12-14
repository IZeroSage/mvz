"""Identify the original Japanese take in an in-engine HorizonDemo stereo recording."""
import argparse
from pathlib import Path
import wave

import numpy as np


def read(path):
    with wave.open(str(path), "rb") as wav:
        if wav.getsampwidth() != 2 or wav.getnchannels() != 2:
            raise ValueError(f"{path} must be a signed 16-bit stereo WAV")
        samples = np.frombuffer(wav.readframes(wav.getnframes()), dtype="<i2")
        return samples.astype(float).reshape(-1, 2).mean(axis=1) / 32768, wav.getframerate()


def locate(mix, hz, sample, offset, duration):
    # For this test the mixer records at 48 kHz, the source is at 24 kHz.
    cue, rate = read(sample)
    cue = cue[round(offset*rate):round((offset+duration)*rate)]
    x = np.interp(np.arange(round(len(cue)*hz/rate)) * rate/hz, np.arange(len(cue)), cue)
    n = 1 << (len(mix)+len(x)-1).bit_length()
    product = np.fft.rfft(mix, n) * np.fft.rfft(x, n).conj()
    corr = np.fft.irfft(product, n)[:len(mix)-len(x)+1]
    # Normalize at every time offset. Otherwise the much louder impact can outscore
    # the quiet heartbeat at the start of the cast, even when it is a poor match.
    energy = np.cumsum(np.r_[0., mix*mix])
    power = np.maximum(energy[len(x):]-energy[:-len(x)], 1.e-10)
    scores = corr / (np.sqrt(power) * np.linalg.norm(x))
    index = np.argmax(scores)
    return index / hz - offset, scores[index]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mix", type=Path, help="HorizonMix.wav from -MVZHorizonDemo -MVZCheckMix")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    take = root / "Preview/HorizonJapanese.wav"
    mix, hz = read(args.mix)
    if len(mix) < hz*17:
        parser.error("Expected the complete HorizonDemo mix")
    # Measure each distinct cue independently. A common device delay is fine.
    positions = []
    for name, start, duration in [("ryoiki tenkai", 1.45, 1.05), ("swell", 3.2, 1.63),
                                  ("muryo kusho", 6.29, 1.21), ("impact", 8.38, .68),
                                  ("echo", 12.45, .35)]:
        pos, score = locate(mix, hz, take, start, duration)
        print(f"{name} at {pos+start:.4f} s, match {score:.3f}, origin {pos:.4f} s")
        if score < .45:
            raise SystemExit(f"Missing cue: {name}")
        positions.append(pos)
    if np.ptp(positions) > .005 or abs(np.median(positions)-3.65) > .6:
        raise SystemExit("Incorrect start time or drift in the 13 second track")
    print("Japanese voices and effects verified")
