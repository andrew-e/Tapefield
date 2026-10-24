# Changelog

## 2.0.0 — product release 1.0.0

Rack requires the manifest major version to match Rack's major version, so the
manifest is `2.0.0` while the product release is called 1.0.0. The previous
3.0.0 manifest was rejected by Rack 2.6 with "Plugin version does not match Rack
ABI version".

- Added Spectraweave, a dual spectral oscillator: two independent sides, SAM live spectral analysis, SAO arrays (16 slots × 1024 spectra), Noise and Chaos modes, odd/even harmonic outputs, Partials, an FM bus, Follow/Sync, Tuning Beacon and array binary display, Sub/CV modes (Auto, Sub, stepped/smooth random, triangle and ramp LFO), and Low Frequency operation.
- Spectraweave stores arrays in `Rack2/Spectraweave/` as WAV files, like the hardware's SD card. Saving a patch also saves user arrays. The context menu can save, reload, delete and reseed.
- Added Quadfilterweave, a four-core stereo multimode filter: LP, BP, HP and Smile Pass pairs, shared Freq and Q with negative resonance, independent Radiate L/R, exponential pre-filter Level VCA, two wildcard modulation inputs, mono/stereo normalising, and 2× oversampled ZDF state-variable cores.
- Added Jumbleweave, a six-input/six-output voltage-controlled router: 36-VCA matrix, Rotate order, circular Radiate blending, bipolar CV/attenuverters, blue input-1 and green/red activity LEDs, and 1:6/6:1/6:6 routing.
- Approved implementation plans for Spectraweave, Quadfilterweave and Jumbleweave are in `dev/plans/` for audit.

## 3.0.0

> This version number was not accepted by Rack 2 because Rack requires a 2.x plugin version. The code changes below are included in 2.0.0.

A bug-fix and behaviour release for all four modules. Parameter and port IDs are unchanged, so existing patches load. Reelweave's Vari-Speed and Morph knobs and Mimeoweave's Rate knob are moved automatically on load so they keep their old meaning (unity, seamless, and repeat time).

### All modules

- Several controls and ports have new names. Wobbleweave: Spread, Wobble, Steer, Sample, S&H In. Plexweave: Weave, Link. Mimeoweave: Smear, Doppler.
- Plexweave and Mimeoweave are now 18 HP. In older patches, move the module to their right if it overlaps.
- Plexweave, Mimeoweave and Wobbleweave sum polyphonic audio and CV inputs instead of reading only the first channel.
- Gate and clock inputs use Schmitt triggers.
- New context-menu options for behaviour that is a matter of taste (see each manual).
- Documentation rewritten; developer notes moved to `dev/`.

### Reelweave

- Genes now loop at the Slide position instead of scanning through the splice. A clock steps to the next gene.
- Morph rebuilt around fixed landmarks: gap, seamless at 8:30, two, three and four overlapping copies. Copies stay at the original pitch until the top of the range, then take chord ratios (configurable).
- Overlapping genes crossfade with equal power, so there is no dip at gene boundaries. Gene mode plays at unity gain.
- Vari-Speed is monotonic on both sides, with unity at 2:30 and 9:30 and an octave up at either end.
- Play is a level: high loops, low stops at the end of the gene or splice, and a rising edge restarts at Slide.
- Organize and Shift take effect at the end of the gene by default.
- Sound-on-sound is phase-locked to the playhead, so fully clockwise freezes the splice exactly. Time-lag accumulation no longer drifts or overwrites other splices.
- Recording starts and stops on the next clock pulse when a clock is patched. Recording stops when the reel is full.
- Deletes are locked while a clock is patched into Play.
- Splice markers and the selected splice are restored when a patch loads.
- Loading, saving and editing reels run on a background thread; the audio thread never allocates, blocks or drops a reel.
- WAV import accepts 8–64-bit PCM and float at any sample rate, with high-quality resampling.
- Reel folders: a folder of up to 32 reels plus `options.txt` can act as the bank.
- New Options menu: Vari-Speed response, record source, right-input play-position modulation, Organize timing, gene window, record buttons, Play mode, clock function, CV Out source, chord ratios.
- The panel has been rearranged: control columns on the left and right, transport in the centre and all jacks in a bottom row.

### Plexweave

- New delay set and mutually prime allpass lengths, avoiding near-simple ratios, for a smoother dense tail.
- Diffusion inside the feedback loop, plus input diffusion that follows Diffuse.
- Link is an orthogonal rotation of each left/right pair, so coupling no longer changes the level.
- Decay sets the feedback per trip around the network, so sweeping Weave or Size no longer shortens the tail.
- Level-dependent feedback control and soft saturation keep infinite Decay stable at any Color.
- Color is a cut-only tilt per line, matched across lines.
- Send ramps over 3 ms instead of clicking. Skew changes are smoothed.
- The dry signal is no longer compressed. A single patched output carries a mono sum.
- CV Out is a true envelope follower.

### Wobbleweave

- New chaotic core. The S&H samples the phase-locked oscillator, and Stepped, Smooth and Wobble CV now cover 0–10 V.
- Spread sets how much each sample can move from the last, so values cluster at low settings.
- Wobble CV rings and overshoots on every Stepped edge; the Wobble knob sets the loop time.
- Each instance has its own random seed; **Reseed randomness** picks a new one.
- Speed spans about one pulse a minute to 40 Hz, and up to about 200 Hz with Speed CV.
- Burst is a gate train synced to the internal clock.
- The audio outputs are band-limited.
- Visible clock, sample and burst LEDs, plus a Stepped LED.

### Mimeoweave

- The Rate output fires at the repeat rate instead of staying high.
- Zone and tempo changes crossfade between two read heads instead of gliding. Free Rate changes still bend the pitch like tape.
- Rate runs clockwise = shorter, consistent with Tempo.
- Color and Smear are heard on the output, not only in the feedback.
- The delay memory keeps sample-accurate precision no matter how long the patch runs.
- Hold loops a window behind the frozen write head, with Repeats moving its start.
- Flip uses two crossfaded reverse heads.
- Repeats taper with unity near 2:00, a linked limiter and soft saturation above it.
- Skew keeps its offset when turned off; Ping Pong engages after a half-second hold.
- Tempo locks after two clock edges and stays locked when the clock stops.

## 2.3.0

- Added Mimeoweave, a stereo multi-zone repeater: one nested 42.5 s stereo delay memory with eight Zones, Repeats, Color, diffusion, Hold, Flip, Skew, Ping Pong, Swap, tempo sync and a Rate output.
- Input-gain options, a Zone window display, presets and a demo patch.

## 2.2.0

- Added Wobbleweave, a random voltage, clock and audio system: internal clock, external S&H clock, stepped, smooth and lag-loop CVs, burst and clock outputs, two audio oscillators and a ring modulator.
- A trace display and a demo patch.

## 2.1.0

- Added Plexweave, a stereo feedback-network texturizer: an 8x8 feedback network per channel that morphs from dense reverb to multi-tap echo.
- Size, Decay, Diffuse, Color, stereo coupling and adjustable Skew, a Send gate, CV inputs and an envelope-follower output.
- A network display and a demo patch.

## 2.0.0

- Initial Reelweave module: a 2.9-minute stereo reel with WAV import and export (cue markers), splices, genes, Vari-Speed, Slide, four-voice Morph, sound-on-sound and time-lag recording, clocked time-stretch, a 32-slot reel bank with Reel Mode, the full set of button combinations, gate inputs, envelope CV output and an end-of-splice/gene gate.
- Embedded or referenced reel storage in patches.
- Double-precision playback position and a configurable seam crossfade.
