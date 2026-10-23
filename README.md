# Tapefield

A VCV Rack plugin of four instruments for tape, microsound, spatial texture and random voltages.

## Modules

- **Reelweave** — stereo tape and microsound instrument. A 2.9-minute reel with up to 300 splices, looping genes, vari-speed, morphing overlap, clocked time-stretch and sound-on-sound recording.
- **Plexweave** — stereo feedback-network texturizer. One control, Weave, morphs the same network from a dense reverb through clustered echoes to a single repeat.
- **Wobbleweave** — chaotic random-voltage system. A clock, sample-and-hold, lag, phase-locked oscillator and burst generator that feed each other, with three CV outputs, two gate outputs and three audio outputs.
- **Mimeoweave** — stereo multi-zone repeater. One long delay memory read through eight nested Zones, with a morphing Color filter, Smear diffusion, Hold, Flip, Skew, Ping Pong and tempo sync.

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

## Playground patches

The [`patches/`](patches) folder has a self-playing patch for each module and an integration patch that runs all four together. See [`patches/README.md`](patches/README.md).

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

- All four modules are stereo, not polyphonic. Polyphonic audio and CV inputs are summed; gate inputs read the first channel.
- Reelweave's reel is fixed at 48 kHz; other sample rates are converted on load and on playback.
- Many tapers and filter curves are tuned by ear. The constants that set them are collected in [`dev/calibration.md`](dev/calibration.md).

## License

GPL-3.0-or-later. See `LICENSE` and `NOTICE`.
