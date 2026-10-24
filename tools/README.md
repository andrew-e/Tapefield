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

## Spectraweave

```bash
make -C tools render_spectraweave
tools/render_spectraweave out.wav 1 220 0.5 0.5 1 0 3 440
```

Arguments: output WAV, mode (0 Live, 1 Array, 2 Noise, 3 Chaos), output frequency
(Hz), Slide, Focus, Partials, FM index, seconds, input frequency for Live. The
output is stereo: Odd in the left channel, Even in the right. The renderer uses
the same engine as the plugin, including the default array.

For a Live-mode vocoder check, set the Slide argument to
`log2(inputHz / 16.351597) / 9` so the analysis fundamental matches the input:

```bash
tools/render_spectraweave live.wav 0 220 0.5278 0.2 1 0 3 440
```

## Quadfilterweave

```bash
make -C tools render_quadfilterweave
tools/render_quadfilterweave out.wav 1000 0.65 0.4 0.7 0.8 3 2
```

Arguments: output WAV, centre frequency (Hz), Resonance (knob, 0–1), Spread L,
Spread R, Level, seconds, input type (0 sine, 1 noise, 2 impulse), output
(0 LP, 1 BP, 2 HP, 3 peak pass) and oversampling (1, 2 or 4). The output is
stereo L/R. The status line prints the four peak frequencies.

Measure an impulse render:

```bash
python3 tools/measure_filter.py out.wav --peaks 8
```

This prints the strongest spectral peaks per channel and the ratio between the
two largest peaks. The default is no window, which suits impulse
renders; add `--window hann` for sine or noise renders.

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


## Jumbleweave

```bash
make -C tools render_jumbleweave
tools/render_jumbleweave out.wav 0 0.25 2
```

Arguments: output WAV (6 channels), Rotate (−1…1), Blend (0…1), seconds. The
renderer feeds six sine sources and prints the 6×6 gain matrix with rows as
outputs and columns as inputs. Use Rotate 0 / Blend 0 for identity, Rotate
1/6 for one step, and Blend 1/3 for full-level neighbours.
