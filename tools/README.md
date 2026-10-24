# Calibration tools

These tools render and measure the Reelweave DSP outside Rack.

## Setup

```bash
python3 -m venv .venv
.venv/bin/pip install -r tools/requirements.txt
```

For downloading public demos, install `yt-dlp` and `ffmpeg`. `afconvert` is available on macOS for WAV conversion.

## Render

```bash
make -C tools
tools/render_reelweave input.wav output.wav \
  --seconds 8 --sos 1 --gene 0 --vari 0.751004 --morph 0.1486 \
  --splices 2,4,6 --organize 0 --seam-ms 4
```

Useful options:

- `--vari 1.0` — +12 semitones (2x forward)
- `--vari 0.248996` — unity reverse
- `--vari 0` — full counterclockwise (2x reverse)
- `--vari 0.52` — just past the stop: very slow forward (about -26 semitones)
- `--clock-hz 5` — clocked playback/time-stretch
- `--organize-end 1` — ramp Organize for splice-transition tests
- `--live-hz 440 --live-level 0.35` — add a live input for SOS tests

## Analyze

```bash
.venv/bin/python tools/analyze.py output.wav --loop-seconds 2 --plot-dir /tmp/plots
```

The analyzer reports level, crest, DC, stereo correlation, spectral centroid, flatness, modulation peak, pitch, seam click, and high-frequency seam ratio.

## Test sources

```bash
.venv/bin/python tools/make_test_sources.py
```

Generated files go to `reference/test-sources/` and are not distributed.
