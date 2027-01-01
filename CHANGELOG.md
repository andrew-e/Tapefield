# Changelog

## 2.0.0 — first public release

- Reelweave: four controls have plainer names: Vari-Speed is now **Speed**, Morph **Overlap**, Organize **Select** and EOSG **END**. Only the names changed, so saved patches and presets sound the same. The right-click menu keeps its wording.
- Every module has a new **Wild** knob with a CV input (10 V = full range). It lets the module take decisions chosen by what it has just played, so two nearly identical performances go different ways:
  - Reelweave: where the next gene, pass or Play trigger starts.
  - Plexweave: strong hits deal out the path lengths again and stretch the space.
  - Wobbleweave: Wobble CV bends the internal clock.
  - Mimeoweave: a repeat may come back at another multiple of the repeat time.
  - Quadfilterweave: accents or strong hits throw the peaks, which hunt for energy and drift back.
  - Jumbleweave: strong hits swap outputs.
- The Jumbleweave and Quadfilterweave Playground patches can now be opened; they were packed in a way Rack could not read.
- Reelweave: no more clicks when playback moves. Every jump now fades out and in across the **Seam crossfade** time (4 ms): a new splice at the end of a loop, a gene that runs round its splice, a gene that makes room for a new one, Slide, turning round, stopping the tape, and splice markers dropped or removed while it plays.
- Reelweave: a new splice taken at the end of a loop now starts at its beginning. It used to start somewhere inside it.
- Reelweave: Slide moves a looping splice in short crossfaded hops at the same pitch, and also follows slow CV, which it used to ignore.
- Reelweave: many overlapping genes that add up to more than 8 V are rounded off instead of clipped at 10 V.
- New panel layouts for Mimeoweave, Plexweave, Quadfilterweave and Jumbleweave: every CV and gate input now sits beside the control it moves, with its amount knob between them. Cables in saved patches stay connected.
- The modules now share a layout. In is at the top left, Level or Mix with its CV is next to it, and Out is at the top right, all at the same height. The screen comes below that, and then everything else.
  - Mimeoweave: In, Mix and Out are at the top, and the Zone knob is beside the zone display.
  - Plexweave: In, Level, Mix and Out are above the screen. Send and CV Out are together, lower down.
  - Reelweave: In, S.O.S. and Out are above the tape. The Rec, Splice and Shift gate inputs are under their buttons.
  - Quadfilterweave: In and Level are at the top, in line with the LP outputs. The other outputs stay in pairs down the right side.
  - Jumbleweave: each knob comes first, then its amount, then its CV, as on the other modules.
- Typing a value into a knob's right-click field now works on every knob, in the units the knob shows. It used to fail on knobs with words in their readout: Reelweave's Speed, Overlap and Select; Mimeoweave's Zone and Rate; Quadfilterweave's Level, Resonance and Spread; and Jumbleweave's Rotate. On those knobs you can also type a unit (`-12 st`, `0.75 s`, `2k`), `stop`, `reverse`, `seamless` or `off` where they apply, or a percentage of the knob's travel (`50%`).
- Reelweave: Select CV has an amount knob. It starts at 100 %, which is how the input always worked, so older patches sound the same.
- Mimeoweave: Color no longer makes the repeats howl. Around noon and near fully clockwise its filter used to raise high frequencies on every repeat, so they built up into a whistle at 3 to 4 kHz or 9 kHz with Repeats as low as 11:00. Now nothing builds up before Repeats reaches about 2:00, at any Color. **Patches with Color in those areas sound softer and their repeats fade sooner.**
- New modules and **Initialize** start with Wild at 25 %. Patches and presets saved before this version load with Wild at zero and sound the same. The Init presets have Wild at 25 %.
- Reelweave: Clock and Play are in the centre column. The labels above the large knobs are no longer partly covered.
- Jumbleweave: **Reset routing (1 to 1)** also sets Wild to zero.
- Reelweave: fixed clicks with Play while the whole splice is looping: one when it stops, one when it starts again, and one when a restart lands on the join of the loop.
- Plexweave: the network drawing and the level meters no longer run past the bottom of the screen.

## 2.0.0 test build — product release 1.0.0

Rack requires the manifest major version to match Rack's major version, so the
manifest is `2.0.0` while the product release is called 1.0.0. The previous
3.0.0 manifest was rejected by Rack 2.6 with "Plugin version does not match Rack
ABI version".

- Added Quadfilterweave, a four-core stereo multimode filter: LP, BP, HP and peak-pass pairs, shared Frequency and Resonance with negative resonance, independent Spread L/R, an exponential pre-filter Level VCA, two accent inputs, mono/stereo normalling, and ZDF state-variable cores with halfband oversampling (off, 2x or 4x).
- Added Jumbleweave, a six-input/six-output voltage-controlled router: a 36-VCA matrix with Rotate and Blend macros, clean routing positions, polyphonic routing, and blue input-1 and green/red activity lights.
- CV, V/oct, gate and hybrid inputs on every module now use the first channel of a polyphonic cable, following VCV's voltage standards; audio inputs still sum their channels.
- Fixed a Reelweave link error in unoptimised builds.

Patches saved with the first build of these two modules are converted on load where a setting changed meaning: Jumbleweave's Rotate direction (clockwise now moves input 1 to output 2), and Quadfilterweave's Resonance and Level.

## 3.0.0

> This version number was not accepted by Rack 2 because Rack requires a 2.x plugin version. The code changes below are included in 2.0.0.

A bug-fix and behaviour release for all four modules. Parameter and port IDs are unchanged, so existing patches load. Reelweave's Vari-Speed and Morph knobs and Mimeoweave's Rate knob are moved automatically on load so they keep their old meaning (unity, seamless, and repeat time).

### All modules

- Several controls and ports have new names. Wobbleweave: Spread, Wobble, Steer, Sample, S&H In. Plexweave: Weave, Link. Mimeoweave: Smear, Doppler.
- Plexweave and Mimeoweave are now 18 HP. In older patches, move the module to their right if it overlaps.
- Plexweave, Mimeoweave and Wobbleweave sum polyphonic audio inputs instead of reading only the first channel. (In 2.0.0, CV inputs went back to the first channel.)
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
