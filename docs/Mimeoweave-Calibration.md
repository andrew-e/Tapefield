# Mimeoweave calibration notes


## Sources


## Confirmed behavior

- One long nested delay memory, not eight independent engines.
- Eight Zones with exact ranges from 1.3 ms to 41.796 s, related by powers of two.
- Zone changes and tempo-synced Rate changes are crossfaded, not swept, so they avoid Doppler.
- Repeats is feedback with gain, compression, and saturation.
- Color is a network of morphing filters, not a simple tone control.
- Halo is a diffusion matrix in the feedback path, filtered by Color.
- Skew preserves the L/R offset when switched off.
- Hold is non-destructive and stops audio entering/leaving the buffer.
- Flip reverses playback; Zones 0–1 use 70-sample block reversal.
- microRate is linear in Zones 1–7 and 1 V/oct in Zone 0.
- Rate output is the OR of both channel rate pulses.

## Model choices

- One 42.5 s stereo circular buffer per channel; Zones are read windows into it.
- Two read heads with a short crossfade for Zone/Tempo changes.
- Repeats feedback gain 0–~1.025 with compression and clipping.
- Color: state-variable filter plus highpass/tilt morph, neutral around 0.75.
- Halo: four allpass stages per channel with stereo crossfeed, injected into feedback.
- Hold: frozen write head with a looping read window; Repeats sets start offset.
- Flip: reverse read pointer; 70-sample chunk direction reversal in Zones 0–1.
- Skew: rate offset with stored relation.
- Tempo: quantized delay target from clock period × division × Zone factor.
- microRate: ±3 V linear delay offset; exponential in Zone 0.

## Still approximate

- Exact Color filter topology and coefficient curves.
- Exact Halo allpass delays and diffusion matrix.
- Exact feedback compression/saturation curve.
- Exact crossfade time and read interpolation.
- Exact tempo-to-Zone mapping at extreme clock rates.
