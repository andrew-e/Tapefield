# Tapefield

A VCV Rack plugin for tape, microsound, spatial texture, and random-voltage work.

## Modules

- **Reelweave** — original stereo reel processor inspired by classic tape-splicing and granular techniques.
- **Plexweave** — original stereo modeless feedback-network spatial texturizer, morphing from a dense reverb-like network to discrete echoes and a single repeat.
- **Wobbleweave** — analog-style random voltage and audio system with stepped, smooth, and woggle CVs, clock, burst, and three audio outputs.
- **Mimeoweave** — stereo multi-zone color repeater with nested delay zones, morphing color, halo diffusion, hold, flip, and skew.


## Features

- 2.9-minute stereo reel buffer
- WAV import/export with standard cue markers
- Up to 300 splices per reel
- 32-slot reel bank with a Reel Mode browser
- Clock-synchronous time-stretch and compression
- Vari-speed with forward, reverse, and stop
- Gene-size and slide for microsound windows
- Morph for gaps, overlap, and up to four gene voices
- Sound-on-sound recording and time-lag accumulation
- Record into the current splice or a new splice
- Organize and shift splice selection at gene boundaries
- Play, record, splice, shift, and clock gate inputs
- Envelope-follower CV output
- End-of-splice/gene gate output
- Embedded or referenced reel persistence

## Playground patches

Open `patches/Reelweave-Playground.vcv` in VCV Rack for a two-VCO sequenced source with gated noise, a resonant filter, an ADSR/VCA stage, a master clock, a slow Slide modulator, Audio 2, and a Scope.

The Plexweave panel is best explored with the same source material: short percussive notes, noise bursts, or a complex stereo patch. The module is an insert effect, so patch the source into its stereo input and route its stereo output to Audio 2 and a Scope.

`Wobbleweave-Playground.vcv` is a self-playing random patch: Wobbleweave’s Stepped CV drives a VCO, Smooth CV opens a filter, Woggle CV adds FM, and the internal clock gates an ADSR. The three audio outputs are shown on a Scope.

`Mimeoweave-Playground.vcv` is a simple first patch: a VCO feeds the repeater, an LFO modulates Rate CV, and the stereo outputs feed Audio 2 and a Scope.

`AllNew-PhysicalModel-Test.vcv` wires a Cartesian PXY sequencer, an Audible Instruments Elements physical-modelling synth, Wobbleweave modulation, and Reelweave/Plexweave/Mimeoweave in parallel into a four-pair stereo mixer.

## Build

Requirements: VCV Rack 2, the Rack SDK, GNU Make, and a C++11 compiler.

```bash
export RACK_DIR=/path/to/Rack-SDK
make
make install
```

Create a distributable package:

```bash
make dist
```

Run the standalone DSP tests:

```bash
make test
```

## Plexweave quick start

- Patch a source into the left input for mono-to-stereo, or both inputs for stereo.
- Start with Plexus low, Size around noon, Decay around 1:00, and Mix around noon.
- Raise Plexus to remove paths and move toward discrete echoes.
- Press **Mode** to cycle Skew off → inverse (yellow) → tandem (green); turn **Skew** to set the amount.
- Use **Send** for dub-style gated injections and the **CV Out** envelope follower for self-modulation.

See `docs/Plexweave-Manual.md` for the full control map.

## Mimeoweave quick start

- Start in Zone 3 or 4 with Rate around noon, Repeats around 10:00, Mix around noon, and Color at 3:00.
- Raise Repeats for feedback and eventually self-oscillation.
- Raise Halo to smear the repeats into a pseudo-reverb.
- Move Zone while listening: short Zones are comb/flange/Karplus territory; long Zones reveal old material.
- Press Hold to freeze; use Flip to reverse; press Skew and move Rate for stereo offset.
- Patch a clock to Tempo for click-free rhythmic Rate divisions.

See `docs/Mimeoweave-Manual.md` for details.

## Wobbleweave quick start

- Patch **Stepped** to oscillator pitch and **Smooth** to filter cutoff.
- Use **Speed/Chaos** to set the clock and smoothing rate.
- Move **Woggle** counterclockwise for chirps and overshoot, clockwise for slow, damped chasing.
- Use **Ego/Id** to narrow the random range or crossfade an external signal into the S&H.
- Press **Disturb** to sample; hold it to freeze the S&H and Burst while the clock keeps running.
- The **Clock** output is the internal master clock; **External Clock** only changes the S&H rate.

See `docs/Wobbleweave-Manual.md` for details.

## Usage notes

- Hold the **REC** button briefly to start or stop recording into the current splice.
- Hold **REC**, then press **SPLICE**, to record into a new splice.
- Press **SPLICE** to add a marker at the playhead.
- Hold **SHIFT**, then press **SPLICE**, to delete the next marker.
- Hold **SHIFT**, then press **REC**, to delete the current splice's audio.
- **ORGANIZE** queues a splice change. **SHIFT** increments the queued splice. Organize has priority.
- Hold **SPLICE**, then press **REC**, to enter or leave Reel Mode. Organize browses the 32-slot reel bank; the last slot creates a new reel.
- In Reel Mode, hold **SHIFT**, then press **REC**, to delete the selected reel from the bank.
- Hold **REC**, then press **SHIFT**, to step the input gain staging.
- Hold **SHIFT** and **SPLICE** for 3 seconds to remove all splice markers. Hold **SHIFT** and **REC** for 3 seconds to clear the reel.
- The default Vari-Speed position is unity forward. Center stops playback.
- At fully counterclockwise Gene-Size the whole splice plays; turning it up produces shorter genes.
- Morph starts with a small gap, becomes seamless around 8:30, then overlaps up to four genes.
- Use the right-click menu to load/export WAV files, choose input gain, set the loop/splice crossfade, and switch between embedded and referenced reel storage.

## Limitations

- Reelweave is monophonic/stereo, not polyphonic.
- Plexweave is a stereo insert effect, not a polyphonic voice.
- Mimeoweave is a behavioral multi-zone delay model. Its Color/Halo filter coefficients, diffusion delays, and feedback compression are approximations of proprietary firmware.
- The exact hardware control tapers are not public. Reelweave's Vari-Speed/Gene-Size/Morph/time-stretch and Plexweave's Size/Plexus/Color mappings are documented approximations calibrated against public demos.

## License

GPL-3.0-or-later. See `LICENSE` and `NOTICE`.
