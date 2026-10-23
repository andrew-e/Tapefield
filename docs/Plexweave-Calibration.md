# Plexweave calibration notes


## Sources used


## Confirmed behavior

- Plexus removes feedback paths progressively rather than switching algorithms. The response is intentionally nonlinear.
- Size scales the path times; at low Plexus it reads as room size, at high Plexus as repeat time.
- Couple cross-connects the two channels; intermediate settings produce back-and-forth motion, and full coupling produces one shared stereo space.
- Skew has an adjustable amount and two modes: inverse (yellow) and tandem/parallel (green).
- Diffuse controls diffusion, early reflections, high-frequency absorption, and low-frequency body.
- Color changes the spectrum over repeated passes through the feedback network; neutral is around 1:00.
- Decay can reach infinite sustain, with compression rather than a hard output distortion stage.
- There is no pre-delay. Early reflections scale with Size.
- Level unity is specified around 2:30.

## Implementation choices

- **Network:** 8 fractional delay lines per channel, 8x8 normalized Hadamard feedback, implemented as three butterfly stages.
- **Plexus:** a continuous blend between the Hadamard matrix and a single-cycle permutation. Input injection and output tap also move from all lines to one line. This makes the topology collapse to a single repeat at full Plexus.
- **Size:** delay ratios `[1.000, 1.137, 1.319, 1.507, 1.733, 1.991, 2.257, 2.593]`, scaled from a 5 ms base over roughly 0.5x–16x. Per-line range is about 2.5–207 ms; the chain is about 20 ms–1.6 s.
- **Decay:** RT60 range approximately 60 ms to 30 s, with per-line feedback derived from delay time. Above the infinite threshold, compression and soft limiting keep the network bounded.
- **Diffuse:** four short allpasses per channel, a Size-scaled early-reflection bank, and feedback high-frequency damping from roughly 18 kHz to 2 kHz.
- **Color:** first-order low/high split at about 620 Hz, with a stronger output tilt and a lighter feedback tilt.
- **Couple:** crossmixes delay outputs before the matrix; output taps remain side-specific.
- **Skew:** amount 0–0.5, applied to Plexus, Size, and Color. Yellow is inverse; green is parallel.

## Still approximate

- Exact delay-time set and modulation depth.
- Exact Plexus path-removal law and its nonlinearities.
- Exact Diffuse/Color filter shapes and early-reflection pattern.
- Exact compression curve and infinite-feedback behavior.
- Exact Size range and activity-window color mapping.

These should be refined by rendering the same percussive and stereo source through Plexweave and the public demo recordings, then comparing echo spacing, density, RT60, spectral tilt, and stereo correlation.
