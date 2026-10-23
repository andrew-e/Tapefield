# Reelweave calibration notes

This file records the public reference material and the measured assumptions used by the DSP.

## Reference material


Public demos are used for perceptual comparison and relative behavior, not as sample-accurate null references. The exact knob positions in the videos are often not visible or not documented.

## Vari-Speed geometry

The panel arc spans 270 degrees, from about 7:30 (full counterclockwise) to 4:30 (full clockwise). Center is 12:00.

- Unity forward is at about 2:30, or 75 degrees clockwise from center: normalized knob value `0.5 + 75/270 = 0.7778`.
- Unity reverse is at about 9:30, or 75 degrees counterclockwise from center: normalized knob value `0.5 - 75/270 = 0.2222`.
- Center is stop.
- Full clockwise is about +12 semitones.
- Full counterclockwise is about -26 semitones: the reverse side reaches unity at 9:30 and then slows further toward 7:30.

The previous implementation placed unity at `0.625` / `0.375`, which made the knob reach unity too early. This was corrected.

The reverse half also now behaves as the manual describes: it reaches unity reverse at 9:30 and then slows further toward 7:30, ending about 26 semitones below unity rather than accelerating to a higher reverse pitch.

During calibration, a separate precision bug was found: the playback position was stored as `float`, which quantized slow playback steps at long frame indices. At full reverse this produced about 48 Hz instead of 49 Hz for a 220 Hz source. The playback position is now `double`, and the read interpolation uses a double position.

Measured with a 220 Hz source:

| Setting | Measured |
|---|---:|
| Unity forward | 220.0 Hz |
| +12 semitones | 440.0 Hz |
| Unity reverse | 220.0 Hz |
| Full counterclockwise | 49.0 Hz |

A 1x loop of a clean 2-second sine is sample-identical to the source between loop seams (`corr = 1.0`, `max diff = 0`). The seam uses a 4 ms equal-gain crossfade by default; the context menu exposes 2/4/8/12 ms for A/B.

SOS is a linear balance in the current engine. With a 220 Hz loop and a 440 Hz live sine at SOS 0.5, both components measured the same level. This matches the manual's “balance” wording, but still needs a hardware reference for confirmation.

## Phase 2 status

Completed:

- Offline renderer and analysis tools.
- Public demo corpus and official chapter extraction.
- Corrected Vari-Speed geometry and reverse endpoint.
- Fixed float-position quantization at long frame indices.
- Per-voice splice bounds so old grains finish cleanly in their original splice.
- Pre-boundary splice crossfade in continuous playback.
- Configurable loop/splice crossfade.
- Baseline tests for 1x transparency, Vari-Speed pitch, SOS law, and long-frame precision.

Still pending before the next approval point:

- A/B listening of the updated loop/splice/Vari-Speed behavior.
- Decision on the default seam length (currently 4 ms).
- Confirmation that the new Vari-Speed unity positions feel correct on the panel.

## Baseline observations

The current engine is a behavioral approximation. Known gaps still under calibration:

- default Gene window is implemented with a smoothstep fade that is longer than the manual’s “just enough to suppress clicks” description;
- Morph is a linear density ramp rather than a staged overlap/scatter scheduler;
- loop/splice transitions use a fixed short crossfade;
- clocked time-stretch uses one grain per clock with a fixed Hann window;
- SOS is a linear crossfade;
- no codec/anti-alias model.

## Measurement tools

- `tools/render_reelweave.cpp`: offline renderer using the same `TapeEngine` as the plugin.
- `tools/analyze.py`: level, spectrum, pitch, modulation, stereo, and seam measurements.
- `tools/make_test_sources.py`: deterministic sine, sweep, percussive, impulse, and loop material.

Generated audio and public demo extracts live under `reference/` and are not distributed.
