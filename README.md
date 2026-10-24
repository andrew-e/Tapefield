# Tapefield

Release 1.0.0. The Rack manifest is `2.0.0` because Rack 2 requires a 2.x plugin version.

A VCV Rack plugin of seven instruments for tape, microsound, spatial texture, random voltages, spectral synthesis, stereo filtering and signal routing.

## Modules

- **Reelweave** — stereo tape and microsound instrument. A 2.9-minute reel with up to 300 splices, looping genes, vari-speed, morphing overlap, clocked time-stretch and sound-on-sound recording.
- **Plexweave** — stereo feedback-network texturizer. One control, Weave, morphs the same network from a dense reverb through clustered echoes to a single repeat.
- **Wobbleweave** — chaotic random-voltage system. A clock, sample-and-hold, lag, phase-locked oscillator and burst generator that feed each other, with three CV outputs, two gate outputs and three audio outputs.
- **Mimeoweave** — stereo multi-zone repeater. One long delay memory read through eight nested Zones, with a morphing Color filter, Smear diffusion, Hold, Flip, Skew, Ping Pong and tempo sync.
- **Spectraweave** — dual spectral oscillator. Two independent sides analyse live audio or read stored arrays of up to 1024 spectra, with odd/even harmonic outputs, Partials, an FM bus, Follow/Sync and four modes (SAM, SAO, Noise, Chaos).
- **Quadfilterweave** — four-core stereo multimode filter. LP, BP, HP and Smile Pass pairs, shared Frequency and Q with negative resonance, independent Radiate L/R, a pre-filter exponential VCA, two wildcard modulation inputs, and mono/stereo normalising.
- **Jumbleweave** — six-input, six-output signal router. Rotate selects the input-to-output order; Radiate blends neighbouring signals; a 36-VCA matrix handles audio, CV, gates and clocks with no normalising.

Each module has a manual in [`docs/`](docs).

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

- Start with both sides in SAO, Partials at 1, Focus at noon and Slide at noon. Patch Sine A and Odd A to your mixer.
- Patch a sound into **In A**, switch Side A to SAM (press **MODE** until the LED is off), and tune **Slide** near the input's fundamental for vocoder-like resynthesis.
- Hold **SHIFT A** and press **MODE A** to capture an array from the input. Switch back to SAO to play it.
- Hold **SHIFT A** and press **SHIFT B** to select one of the 16 array slots. Hold both Shifts for two seconds to restore the default array.
- Press **FOLLOW** to make Side B track Side A; press again for Sync. Use the **Tuning Beacon** to tune ratios.
- Turn **Partials** down for a timbral VCA/LPG effect; patch an envelope into Partials CV for articulation.
- Try the four modes: SAM (live analysis), SAO (arrays), Noise (sine + filtered noise sidebands) and Chaos (paired sines with feedback).
- Hold **SHIFT** for two seconds in SAO to switch between Linear and Planar array modulation.
- In SAO/Noise/Chaos, hold **SHIFT** and press **MODE** for Low Frequency operation.

### Quadfilterweave

- Patch a mono source into **L**. Take both **LP L** and **LP R** outputs; the mono source becomes stereo because the two Radiate controls spread the pairs differently.
- Start with **Level** around noon, **Frequency** around noon, **Q** at 9:00 (zero resonance), and **Radiate L/R** at different settings.
- Turn **Q** past 9:00 for resonant peaks. Below 9:00 the peaks are negative and the cutoff region is attenuated.
- Patch an envelope into **Freq 1 CV** and **Level CV** for a filter/VCA voice. The Level VCA is before the filter, so high Q rings after the VCA closes.
- Use **BP** for formants, **HP** for thinning, and **SP** for a notch/peak response that stays relatively even as Frequency moves.
- Patch triggers into **!! R** for cutoff accents; **!! L** is subtler and edge-sensitive.
- For mono-to-mono, use only **L** input and **LP L** output; it sums all four peaks.

### Jumbleweave

- Patch up to six signals into **In 1–6** and take any of **Out 1–6**. At **Rotate** 12:00, each input passes to the output with the same number.
- Turn **Rotate** to shift the routing. Each step moves every input to the previous output; at the extremes all outputs turn off.
- Turn **Radiate** up to blend each routed signal into its neighbouring outputs. At full clockwise every input appears in every output.
- For 1:6 distribution, patch one input and turn Radiate up.
- For 6:1 funneling, patch six inputs, turn Radiate up, and take one output.
- For 6:6 jumbling, use all six inputs and outputs, then modulate **Rotate CV** and **Radiate CV**.
- The blue LED marks the output currently receiving input 1; green/red shows activity at the other outputs.
- Use it with gates or clocks as well as audio/CV; it is DC-coupled.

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

## Limitations

- All modules are stereo or dual-mono, not polyphonic. Polyphonic audio and CV inputs are summed; gate inputs read the first channel.
- Reelweave's reel is fixed at 48 kHz; other sample rates are converted on load and on playback.
- Spectraweave's arrays live in `Rack2/Spectraweave/` and are shared by all instances, like one SD card. Its harmonic count and mode curves are original calibrations, documented in [`dev/calibration.md`](dev/calibration.md).
- Many tapers and filter curves are tuned by ear. The constants that set them are collected in [`dev/calibration.md`](dev/calibration.md).

## License

GPL-3.0-or-later. See `LICENSE` and `NOTICE`.
