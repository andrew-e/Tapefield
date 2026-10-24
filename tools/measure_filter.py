#!/usr/bin/env python3
"""Measure the response of an impulse WAV rendered by render_quadfilterweave.

Usage:
  python3 tools/measure_filter.py impulse.wav [--max-hz 20000] [--peaks 8] [--window none|hann]

Prints the strongest spectral peaks. Impulse responses are measured without a
window (a window centred on the file would erase the decaying response); use
--window hann for steady signals such as noise.
"""

import argparse
import wave

import numpy as np


def load_wav(path):
    with wave.open(path, "rb") as w:
        channels = w.getnchannels()
        rate = w.getframerate()
        frames = w.getnframes()
        raw = w.readframes(frames)
    if w.getsampwidth() != 2:
        raise SystemExit("expected 16-bit WAV")
    data = np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0
    if channels > 1:
        data = data.reshape(-1, channels)
    else:
        data = data.reshape(-1, 1)
    return data, rate


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("wav")
    ap.add_argument("--max-hz", type=float, default=20000.0)
    ap.add_argument("--peaks", type=int, default=8)
    ap.add_argument("--window", choices=["none", "hann"], default="none")
    args = ap.parse_args()

    data, rate = load_wav(args.wav)
    n = min(len(data), 65536)
    freqs = np.fft.rfftfreq(n, 1.0 / rate)
    for ch in range(data.shape[1]):
        x = data[:n, ch] * (np.hanning(n) if args.window == "hann" else 1.0)
        mag = np.abs(np.fft.rfft(x))
        db = 20.0 * np.log10(np.maximum(mag, 1e-12))
        mask = (freqs > 20.0) & (freqs < args.max_hz)
        idx = np.where(mask)[0]
        local = idx[1:-1][
            (mag[idx[1:-1]] > mag[idx[:-2]])
            & (mag[idx[1:-1]] > mag[idx[2:]])
        ]
        peaks = local[np.argsort(mag[local])[-args.peaks:]][::-1]
        print(f"channel {ch}:")
        for i in peaks:
            print(f"  {freqs[i]:8.1f} Hz  {db[i]:7.2f} dB")
        if len(peaks) >= 2:
            f0, f1 = sorted([freqs[peaks[0]], freqs[peaks[1]]])
            if f0 > 0:
                print(f"  peak ratio: {f1 / f0:.3f}")


if __name__ == "__main__":
    main()
