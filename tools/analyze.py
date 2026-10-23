#!/usr/bin/env python3
"""Measure Reelweave renders and reference recordings."""
import argparse
import json
from pathlib import Path

import librosa
import numpy as np
import soundfile as sf
from scipy import signal


def db(x):
    return float(20.0 * np.log10(max(float(x), 1e-12)))


def rms(x):
    return float(np.sqrt(np.mean(np.asarray(x) ** 2)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("wav")
    ap.add_argument("--loop-seconds", type=float, default=0.0)
    ap.add_argument("--plot-dir", default="")
    ap.add_argument("--max-seconds", type=float, default=20.0)
    args = ap.parse_args()

    x, sr = sf.read(args.wav, always_2d=True)
    if args.max_seconds > 0:
        x = x[: int(args.max_seconds * sr)]
    mono = x.mean(axis=1)
    if x.shape[1] == 1:
        x = np.repeat(x, 2, axis=1)
    left, right = x[:, 0], x[:, 1]

    result = {
        "file": str(args.wav),
        "sample_rate": int(sr),
        "duration": float(len(x) / sr),
        "channels": int(x.shape[1]),
        "peak": float(np.max(np.abs(x))),
        "peak_db": db(np.max(np.abs(x))),
        "rms": rms(x),
        "rms_db": db(rms(x)),
        "crest": float(np.max(np.abs(x)) / max(rms(x), 1e-12)),
        "dc": float(np.mean(x)),
    }

    if np.std(left) > 1e-8 and np.std(right) > 1e-8:
        result["stereo_correlation"] = float(np.corrcoef(left, right)[0, 1])
    else:
        result["stereo_correlation"] = 0.0 if np.std(left) < 1e-8 and np.std(right) < 1e-8 else 1.0

    # Spectral descriptors.
    n_fft = 4096
    hop = 512
    S = np.abs(librosa.stft(mono, n_fft=n_fft, hop_length=hop))
    freqs = librosa.fft_frequencies(sr=sr, n_fft=n_fft)
    centroid = librosa.feature.spectral_centroid(S=S, sr=sr)[0]
    flatness = librosa.feature.spectral_flatness(S=S)[0]
    rolloff = librosa.feature.spectral_rolloff(S=S, sr=sr, roll_percent=0.95)[0]
    result["centroid_mean"] = float(np.mean(centroid))
    result["centroid_std"] = float(np.std(centroid))
    result["flatness_mean"] = float(np.mean(flatness))
    result["rolloff_mean"] = float(np.mean(rolloff))
    high = S[freqs >= 18000]
    low = S[freqs < 18000]
    result["high_band_ratio"] = float(np.sum(high ** 2) / max(np.sum(low ** 2), 1e-12))

    # Amplitude modulation spectrum, useful for grain rate.
    env = librosa.feature.rms(y=mono, frame_length=1024, hop_length=256)[0]
    env = env - np.mean(env)
    if np.std(env) > 1e-9:
        es = np.abs(np.fft.rfft(env * np.hanning(len(env))))
        ef = np.fft.rfftfreq(len(env), d=256 / sr)
        band = (ef >= 0.5) & (ef <= 200.0)
        if np.any(band):
            i = np.argmax(es[band])
            result["mod_peak_hz"] = float(ef[band][i])
            result["mod_peak_strength"] = float(es[band][i] / max(np.max(es), 1e-12))
    else:
        result["mod_peak_hz"] = 0.0
        result["mod_peak_strength"] = 0.0

    # Pitch for sustained test tones.
    if np.max(np.abs(mono)) > 1e-4:
        try:
            f0, voiced, _ = librosa.pyin(mono, fmin=50, fmax=4000, sr=sr, frame_length=4096)
            f0 = f0[np.isfinite(f0)]
            if len(f0):
                result["pitch_median_hz"] = float(np.median(f0))
                result["pitch_std_cents"] = float(1200 * np.std(np.log2(f0 / np.median(f0))))
        except Exception:
            pass

    # Seam discontinuity around the expected loop period.
    if args.loop_seconds > 0:
        period = int(round(args.loop_seconds * sr))
        clicks = []
        hf_ratios = []
        for n in range(period, len(mono) - period, period):
            a = max(0, n - int(0.005 * sr))
            b = min(len(mono), n + int(0.005 * sr))
            clicks.append(float(np.max(np.abs(np.diff(mono[a:b])))))
            # Compare 10 ms around the seam to the preceding 10 ms.
            w = int(0.010 * sr)
            before = mono[max(0, n - 2 * w):max(1, n - w)]
            around = mono[max(0, n - w):min(len(mono), n + w)]
            if len(before) > 8 and len(around) > 8:
                nper = min(512, len(before), len(around))
                f, p1 = signal.welch(before, sr, nperseg=nper)
                _, p2 = signal.welch(around, sr, nperseg=nper)
                high = f > 8000
                hf_ratios.append(float(np.sum(p2[high]) / max(np.sum(p1[high]), 1e-15)))
        result["seam_count"] = len(clicks)
        result["seam_click_max"] = float(np.max(clicks)) if clicks else 0.0
        result["seam_click_median"] = float(np.median(clicks)) if clicks else 0.0
        result["seam_hf_ratio_median"] = float(np.median(hf_ratios)) if hf_ratios else 0.0

    print(json.dumps(result, indent=2, sort_keys=True))

    if args.plot_dir:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        outdir = Path(args.plot_dir)
        outdir.mkdir(parents=True, exist_ok=True)
        stem = Path(args.wav).stem
        fig, ax = plt.subplots(3, 1, figsize=(12, 8), sharex=False)
        t = np.arange(len(mono)) / sr
        ax[0].plot(t[: min(len(t), sr * 10)], mono[: min(len(mono), sr * 10)], lw=0.4)
        ax[0].set_title("Waveform (first 10 s)")
        ax[1].specgram(mono, NFFT=1024, Fs=sr, noverlap=768, cmap="magma")
        ax[1].set_ylim(0, 12000)
        ax[1].set_title("Spectrogram (0-12 kHz)")
        ax[2].plot(np.arange(len(env)) * 256 / sr, env, lw=0.6)
        ax[2].set_title("RMS envelope")
        fig.tight_layout()
        fig.savefig(outdir / f"{stem}.png", dpi=140)
        plt.close(fig)


if __name__ == "__main__":
    main()
