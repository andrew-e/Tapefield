#!/usr/bin/env python3
"""Generate deterministic test material for Reelweave calibration."""
import argparse
from pathlib import Path

import numpy as np
import soundfile as sf

SR = 48000


def save(path, left, right=None):
    if right is None:
        right = left
    sf.write(path, np.stack([left, right], axis=1), SR, subtype="FLOAT")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out", nargs="?", default="reference/test-sources")
    args = ap.parse_args()
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)

    t = np.arange(SR * 8) / SR

    # Steady sine; useful for pitch and vari-speed tests.
    sine = 0.35 * np.sin(2 * np.pi * 220.0 * t)
    save(out / "sine_220.wav", sine)

    # Log sweep; useful for aliasing and interpolation tests.
    f0, f1, duration = 40.0, 20000.0, 8.0
    k = np.log(f1 / f0) / duration
    phase = 2 * np.pi * f0 * (np.exp(k * t) - 1.0) / k
    sweep = 0.3 * np.sin(phase)
    save(out / "sweep_40_20k.wav", sweep)

    # Percussive clicks and noise bursts; useful for seam and grain tests.
    rng = np.random.default_rng(12345)
    perc = np.zeros_like(t)
    noise = rng.standard_normal(len(t))
    for start in np.arange(0.15, 7.9, 0.25):
        i = int(start * SR)
        n = int(0.035 * SR)
        env = np.exp(-np.linspace(0, 9, n))
        perc[i:i + n] += 0.45 * env * noise[i:i + n]
    save(out / "percussive.wav", perc, 0.85 * perc + 0.15 * np.roll(perc, 311))

    # Two-second tonal loop: a simple plucked arpeggio.
    loop_len = 2 * SR
    loop = np.zeros(loop_len)
    notes = [220.0, 277.183, 329.628, 440.0, 329.628, 277.183, 246.942, 220.0]
    for j, freq in enumerate(notes):
        start = int(j * loop_len / len(notes))
        n = int(0.45 * SR)
        tt = np.arange(n) / SR
        env = np.exp(-tt * 5.0)
        seg = 0.35 * env * np.sin(2 * np.pi * freq * tt)
        loop[start:start + n] += seg[: max(0, min(n, loop_len - start))]
    # Make an exact 2-second file by repeating the loop four times.
    save(out / "tonal_loop_2s.wav", np.tile(loop, 4))

    # Seamless 2-second sine loop for seam and 1x tests.
    t2 = np.arange(SR * 2) / SR
    sine_loop = 0.35 * np.sin(2 * np.pi * 220.0 * t2)
    save(out / "sine_loop_2s.wav", np.tile(sine_loop, 4))

    # Impulse train for transition and interpolation tests.
    imp = np.zeros_like(t)
    imp[::SR // 2] = 0.8
    save(out / "impulse_train.wav", imp)

    print(f"Wrote test sources to {out}")


if __name__ == "__main__":
    main()
