# Wobbleweave calibration notes


## Sources


## Confirmed architecture

- CD4046 PLLs, LF398 sample-and-hold, LMC555 clock, vactrol-based lag/chaos, TL07x op-amps.
- Stepped = S&H of internal noise or Ego input.
- Smooth = Stepped through a lag processor; speed/chaos sets both clock and lag.
- Woggle = damped PLL/demodulator output that chases the Smooth/Stepped state; underdamping produces overshoot and decaying sinusoidal edges.
- External clock changes the S&H clock but not the internal master clock.
- Disturb samples on press and freezes the S&H/burst while the master clock continues.
- Burst is a clock-synced random gate generator.
- Audio outputs are two coupled VCOs plus a digital ring modulator.

## Model choices

- Internal clock: 1/75 Hz to 200 Hz exponential map.
- Speed CV: 0–8 V, normalled, unipolar attenuator.
- S&H: variable-rate hold with a 3.5 s droop time constant.
- Smooth: one-pole lag with 2.2 s to 15 ms time constant.
- Woggle: second-order loop, natural frequency around 1.2–11 Hz and damping 0.07–1.62.
- Ego/Id: external/internal crossfade; without Ego it scales the internal range to zero.
- Audio VCOs: 12 Hz–12 kHz, coupled to the random state; ring mod is sign XOR.
- Burst: clock-quantized random gate probability steered by Stepped/Smooth/Woggle; frozen by Disturb hold.

## Still approximate

- Exact noise spectrum and PLL filter/damping curve.
- Exact S&H droop and vactrol response.
- Exact audio VCO waveforms and frequency ranges.
- Exact burst probability/length distribution.
