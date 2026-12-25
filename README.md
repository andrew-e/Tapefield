# Tapefield

Release 1.0.0. The Rack manifest is `2.0.0` because Rack 2 requires a 2.x plugin version.

A VCV Rack plugin of seven instruments for tape, microsound, spatial texture, random voltages, spectral synthesis, stereo filtering and signal routing.

## Modules

- **Reelweave** — stereo tape and microsound instrument. A 2.9-minute reel with up to 300 splices, looping genes, vari-speed, morphing overlap, clocked time-stretch and sound-on-sound recording.
- **Plexweave** — stereo feedback-network texturizer. One control, Weave, morphs the same network from a dense reverb through clustered echoes to a single repeat.
- **Wobbleweave** — chaotic random-voltage system. A clock, sample-and-hold, lag, phase-locked oscillator and burst generator that feed each other, with three CV outputs, two gate outputs and three audio outputs.
- **Mimeoweave** — stereo multi-zone repeater. One long delay memory read through eight nested Zones, with a morphing Color filter, Smear diffusion, Hold, Flip, Skew, Ping Pong and tempo sync.
- **Spectraweave** — dual spectral oscillator. Two sides resynthesise live audio or play stored arrays of up to 1024 spectra as 128 harmonics, with odd/even outputs, Partials, an FM bus, Follow/Sync and four modes (Live, Array, Noise, Chaos).
- **Quadfilterweave** — four-core stereo multimode filter. LP, BP, HP and peak-pass pairs, shared Frequency and Resonance with negative resonance, independent Spread L/R, a pre-filter exponential VCA, two accent inputs, and mono/stereo normalling.
- **Jumbleweave** — six-input, six-output router. Rotate shifts every input along the outputs; Blend spreads each signal into its neighbours; a 36-VCA matrix routes audio, CV, gates and clocks, polyphonically.

Each module has a manual in [`docs/`](docs).

### Wild

Every module has a **Wild** knob with a CV input. It lets the module take decisions of its own, chosen by what it has just played: where the tape goes next, how the network is wired, how long a clock cycle lasts, which output a signal takes. New modules start at 25 %. At zero each module does exactly what its other controls say, which is what you want for tuned pings, a steady master clock or exact routing.

## Quick starts

### Reelweave

1. Patch a source into **In L** (and **In R** for stereo) and the outputs to your mixer.
2. Press **REC**, let it record a few seconds, and press **REC** again.
3. Turn **S.O.S.** fully clockwise to hear only the reel.
4. Turn **Gene** up to loop a short window, then move **Slide** to choose where it plays.
5. Turn **Morph** past 11:00 for overlapping copies, and patch a clock into **Clock** for gene stepping or time-stretch.
6. Press **SPLICE** a few times while it plays, then turn **Organize** to move between splices.

### Plexweave

- Patch a source into the left input for mono-to-stereo, or both inputs for stereo.
- Start with Weave low, Size around noon, Decay around 1:00 and Mix around noon.
- Turn Weave clockwise to thin the network out into clustered echoes and finally one repeat.
- Press **Mode** to cycle Skew off → inverse (yellow) → tandem (green), and set the depth with **Skew**.
- Gate **Send** for dub-style injections, and use **CV Out** for self-modulation.

### Wobbleweave

- Patch **Stepped** to an oscillator's pitch and **Smooth** to a filter's cutoff.
- **Speed** sets the clock and the lag. **Spread** sets how far each new value may jump; low settings make values cluster and drift.
- Turn **Wobble** counterclockwise for chirps and overshoot on **Wobble CV**, clockwise for slow, damped chasing.
- Press **Sample** to take a value; hold it to freeze the S&H and Burst while the clock runs on.
- **Ext Clk** clocks only the S&H. **Int Clk** is always the internal clock.

### Mimeoweave

- Start in Zone 3 or 4 with Rate around noon, Repeats around 10:00, Mix around noon and Color at 3:00.
- Raise Repeats for more feedback; past 2:00 it builds into self-oscillation.
- Raise Smear to blur the repeats into a wash.
- Move Zone while listening: short Zones are comb, flanger and plucked-string territory; long Zones bring back old material.
- Press Hold to freeze, Flip to reverse, and Skew while turning Rate to split the stereo repeat times. Hold Skew for Ping Pong.
- Patch a clock into Tempo for crossfaded, rhythmic Rate divisions.

### Spectraweave

- Both sides start in Array mode with Partials, Focus and Slide at their defaults. Patch **Sine A** and **Odd A** to your mixer and sweep **Slide**.
- Patch a sound into **In A**, press **Mode A** until its light goes off (Live mode), and tune **Slide** near the input's fundamental for vocoder-like resynthesis.
- Hold **Shift A** and press **Mode A** to capture an array from the input. Switch back to Array mode to play it.
- Hold **Shift A** and tap **Shift B** to move Side A to its next array slot. Hold both Shifts for two seconds to clear the slot.
- Press **Follow** to make Side B track Side A; press again for Sync. The **Interval** light shows consonant ratios.
- Turn **Partials** down for a timbral gate; patch an envelope into Partials CV for articulation.
- Try the four modes: Live (resynthesis), Array (stored spectra), Noise (sines with noise sidebands) and Chaos (coupled sine pairs).
- In Array mode, hold **Shift** for two seconds to use Focus as a fine position instead of spectral contrast.
- In Array, Noise or Chaos mode, hold **Shift** and press **Mode** for low-frequency operation.

### Quadfilterweave

- Patch a mono source into **L**. Take both **LP L** and **LP R**; the mono source becomes stereo because the two Spread controls place the pairs' peaks differently.
- Start with **Level** at its default (unity), **Frequency** around noon, **Resonance** at 9:00 (zero resonance), and **Spread L/R** at different settings.
- Turn **Resonance** past 9:00 for resonant peaks. Below 9:00 the resonance is negative and the bands around the peaks are attenuated.
- Patch an envelope into **Freq 1 CV** and **Level CV** for a filter/VCA voice. The Level VCA is before the filter, so high resonance rings after the VCA closes.
- Use **BP** for formants, **HP** for thinning, and **PK** (peak pass) for resonant peaks over the full-range signal.
- Patch triggers into **Acc A** or **Acc B** to accent the lower or upper peaks.
- For mono to mono, use only the **L** input and the **LP L** output; it averages all four cores.

### Jumbleweave

- Patch up to six signals into **In 1–6** and take any of **Out 1–6**. At **Rotate** 12:00, each input passes to the output with the same number.
- Turn **Rotate** clockwise to move every input up one output per step (input 1 to output 2, and so on); counterclockwise moves them down. At either end all outputs turn off.
- Turn **Blend** up to spread each routed signal into its neighbouring outputs. At full, every input is in every output at equal level.
- To distribute one signal to six outputs, patch one input and turn Blend up. To mix six signals into one, patch six inputs, turn Blend up and take one output.
- For constantly changing routings, use all six inputs and outputs and modulate **Rotate CV** and **Blend CV**.
- The blue light marks the output that input 1 is routed to; green/red show activity at each output.
- It is DC-coupled and polyphonic, so it routes gates, clocks and poly cables as well as audio and CV.

## Playground patches

The [`patches/`](patches) folder has a self-playing patch for each module and an integration patch that runs the tape, spatial and repeater modules together. See [`patches/README.md`](patches/README.md).

## Build

Requirements: VCV Rack 2, the Rack SDK, GNU Make and a C++11 compiler.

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

Developer notes on the architecture and on the calibration constants are in [`dev/`](dev). They are not included in the distributed package.

## Notes

- Polyphony: Jumbleweave routes polyphonic cables channel by channel. The other modules are stereo or dual-mono: polyphonic audio inputs are summed, and CV, V/oct and gate inputs use the first channel.
- Reelweave's reel is fixed at 48 kHz; other sample rates are converted on load and on playback.
- Spectraweave's captured arrays are saved with the patch. A shared library folder, `Rack2/Spectraweave/`, seeds new instances and lets you move arrays between patches.
- Many tapers and filter curves are calibrated by ear and by measurement. The constants that set them are collected in [`dev/calibration.md`](dev/calibration.md).

## License

GPL-3.0-or-later. See `LICENSE` and `NOTICE`.
