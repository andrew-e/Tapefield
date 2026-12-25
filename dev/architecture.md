# Architecture

Every module keeps its DSP in a Rack-independent engine under `src/dsp/`, so the engines can be built and tested without Rack (`make test`). The Rack module classes in `src/*.cpp` read panel controls and jacks, call the engine once per sample, and publish a snapshot for the UI. Widgets in `src/ui/` draw the panels and displays.

No engine allocates, locks or does file I/O in `process()`.

## Wild

`src/dsp/Wild.hpp` holds the parts every engine shares. `WildAmount` turns the knob-plus-CV value into `now` (the raw amount, read when a decision is taken, so a CV pulse that arrives with its trigger counts), `smooth` (the same glided over 10 ms, for depths that apply all the time) and `home()` (true after half a second at zero). `WildFold` picks the next decision: it folds a scaled memory of the engine's own sound into its last value, `x = frac(heard + 7.7 x + 0.29)`. The map is deterministic but stretches differences, so a tiny change in what was heard soon gives different decisions. `WildOnset` finds strong hits.

Rules for every engine:

- At zero, once `home()`, the output is bit-identical to the engine without Wild. Tests compare the state or the output with the plain engine.
- A decision changes something slow or discrete (a position, an interval, an order), not the waveform: audio-rate feedback was tried and made the waveforms differ without making them sound different.
- Decisions are undone smoothly when Wild goes to zero, and depths follow `smooth`, so Wild CV does not click.
- The Rack modules seed the fold from Rack's random source when they are created, so every instance takes its own path.

`configWild()`, `wildAmount()` and `migrateWild()` in `src/plugin.hpp` give the seven modules the same knob, CV scaling and default. `migrateWild()` runs after `Module::paramsFromJson()` and sets Wild to zero when the patch or preset has no value for it.

## UI snapshots

Each module writes a small snapshot struct into one of two buffers and bumps a sequence counter. Widgets read it with `readSnapshot()` (`src/plugin.hpp`), which retries if the audio thread wrote during the copy. Displays therefore never block the audio thread and never see a torn snapshot.

## Reelweave

**Engine.** `TapeEngine` owns the transport, up to six gene voices (four audible plus fading-out voices), the clocked time-stretcher, recording and time-lag accumulation, the button-gesture state machine, the envelope follower and EOSG. The reel itself is a `ReelState`: a `ReelBuffer` (48 kHz stereo float, preallocated for 2.9 minutes) and a `SpliceMap` (up to 300 splices). The reel always runs at 48 kHz; playback and recording at other host rates use interpolated reads and an anti-aliased, decimated write.

**Worker thread.** All file I/O and every edit that touches a whole reel run on a worker thread owned by the module: loading and saving WAVs, applying markers from the patch, clearing a reel, deleting a splice's audio, switching bank or folder slots. The worker builds a complete new `ReelState` and hands it to the audio thread through an atomic `pendingState` pointer.

**State swap.** At the top of `process()` the audio thread adopts a pending state and moves the old one into one of eight retire slots. The worker frees retired states. If every retire slot is full, the audio thread keeps the pending state waiting rather than dropping or freeing anything itself.

**Heavy requests.** Gestures such as SHIFT + REC set an atomic request (type, splice, sequence number). The worker copies the current state, applies the edit and publishes the copy.

**Locks.** `stateMutex` protects the lifetime of the current state for readers outside the audio thread (saving, `dataToJson`, export). `configMutex` protects the bank and folder configuration shared by the UI and the worker. When both are needed, take `stateMutex` first.

**Persistence.** Module JSON holds the options, bank, folder, selected splice and markers, plus a `schema` number used to migrate older patches. The reel audio is saved as a WAV in the patch storage folder (embedded mode) or kept only as a file path (referenced mode). Folder reels are always written back to their files.

## Plexweave

`PlexusEngine` runs eight fractional delay lines per channel. Each line has an allpass diffuser and a one-pole damping filter inside the loop. The feedback mixing is built from three butterfly stages; Weave opens the stages one after another, from a single cyclic chain (one repeat) to the full 8x8 orthogonal matrix (dense). Link rotates each left/right line pair before the matrix. Per-line gains are derived so that one trip around the network has exactly the Decay feedback. A level-dependent gain and a cubic soft saturator keep feedback above unity bounded. Control-rate values are recomputed every 16 samples.

## Wobbleweave

`WobbleEngine` models a small analogue circuit: a vactrol-style clock control shared by the clock and the Smooth lag, a sample-and-hold that samples the Wobble oscillator, a two-pole TPT low-pass for Smooth, two linear oscillators, and a phase detector with a lag-lead loop filter whose voltage is Wobble CV. Hard edges on the audio outputs are corrected with polyBLEP, applied in time order. Each instance seeds its own generator from Rack's random source when it is created, on Initialize and on **Reseed randomness**. A sample-rate change never reseeds.

## Mimeoweave

`MimeoEngine` keeps one stereo circular buffer per channel with a power-of-two capacity and a masked integer write index; read positions are doubles, so precision does not degrade with run time. Zones are windows into that buffer. Two read heads per channel allow crossfaded Zone and tempo jumps; free Rate moves the active head smoothly. The read signal passes through the Color network (filters, saturation, optional grit), then the Smear allpass diffuser, then the feedback limiter and an anti-aliased tanh saturator before it is written back. Hold freezes the write index and loops a window behind it; Flip adds two crossfaded reverse heads.

## Spectraweave

**Engine.** `SpectralEngine` runs two `Side` processors and a shared FM bus. Each side has a core phase (Sine and Sub/CV, never modulated), separate Odd and Even bank phases (so Even can be detuned and synced on its own), a 128-harmonic spectrum `spec[]` interpolated per sample from a control-rate target, and the Live analyser. Control-rate work (Partials gains, analysis envelopes, array reads) runs every 16 samples.

**Synthesis.** Each bank is summed with a Chebyshev recurrence stepping two harmonics at a time. Every harmonic is tapered as its peak instantaneous frequency, including FM deviation and sidebands, approaches Nyquist (full level below 0.42·fs, silent at 0.48·fs). FM is phase modulation of the banks by the other side's core (`FM_CYCLES` cycles of deviation at full index).

**Sync.** Side B's banks restart at the sub-sample instant of Side A's bank wraps. The jump in value, slope and curvature at that instant is computed analytically (`bankSum`/`bankDerivative`) and corrected with windowed-sinc step, ramp and parabola residuals (`SyncCorrector`, Blackman-Harris window, 16 taps). This needs eight samples of look-ahead, so Odd/Even are delayed eight samples and Sine/Sub are delayed by the same amount through `DelayLine`.

**Live analysis.** Each harmonic has a heterodyne (complex demodulation) channel: the input is multiplied by a quadrature oscillator at n·f_slide and low-passed by four one-poles; the magnitude drives an attack/release envelope. Focus sets the low-pass bandwidth (0.5× to 1.23× of f_slide) and the envelope times.

**Arrays.** `SpectralArrayBank` holds a shared, read-only default array and a pool of 19 buffers per side. Slot pointers are atomics read by the audio thread without locks. The audio thread changes them (finished capture, clear) only with `try_lock`; the worker changes them (load) with `lock`. A replaced buffer is retired with the current sample epoch and is not reused until the audio thread has moved past it. A capture writes into a scratch buffer and is committed in one pointer swap, so playback never sees a half-written array. Every slot change bumps a per-slot version.

**Rack module.** UI actions reach the audio thread through a lock-free command ring (`SpectraCommand`); the audio thread applies them at the top of `process()`. A module-owned worker thread does every file access: loading arrays in `onAdd` (from the patch storage folder, or from the library folder for new modules and older patches), and writing changed slots (version ≠ last saved version) about once a second. `onSave` writes synchronously, because Rack archives the patch folder right after it. `dataToJson` stores options only. Arrays are 128-channel 32-bit float WAVs (`WAVE_FORMAT_EXTENSIBLE`), written to a temporary file and renamed.

## Quadfilterweave

`QuadPeakEngine` runs four TPT state-variable cores in two pairs: cores 0/1 for the left input and 2/3 for the right (the Rack module normals R to L). Frequency is shared; Spread L/R place each pair's peaks symmetrically, up to two octaves either side. Resonance maps to the SVF damping through two exponential segments, with zero resonance (Butterworth damping) at 9:00, negative resonance below it, and a level-dependent damping term so loud signals ring less. The input soft clip, the cores and the output soft clip all run inside the oversampled section (1×, 2× or 4×), with polyphase IIR halfband interpolators and decimators (eight allpass coefficients, transition 0.04·fs) between stages; switching the factor primes the new resamplers from the last values to avoid a click. Each output is the average of its pair's two cores; LP/BP/HP left outputs carry the average of both pairs when the matching right output is unpatched. The peak-pass output is `x + (1 − k)·bp` per core. The accent inputs use Schmitt triggers (1.5 V on, 1.0 V off): while high they shift their peaks up and lower the damping, and each rising edge starts a decaying sweep and a short ping into the cores.

## Jumbleweave

`RouterEngine` computes a circulant 6×6 matrix: the gain from input i to output o depends only on (o − i) mod 6, so six coefficients describe it. Rotate (k = rotate × 6) weights each shift s with a window centred on s; with clean steps the window is a trapezoid whose flat top shrinks as Blend rises, otherwise a triangle. Shifts beyond ±5 have zero weight, so the extremes fade to silence. Blend spreads each shift's weight over its circular neighbours with a kernel normalised so each input's gains sum to one (uniform at full Blend). Knobs are smoothed over 5 ms; CV is added after smoothing, so audio-rate CV passes. The coefficients are cached and recomputed only when Rotate or Blend change. The Rack module routes each polyphonic channel through the same matrix.

## Conventions

- **Polyphony.** Audio inputs sum their channels (`getVoltageSum()`). CV, V/oct, gate and hybrid audio/CV inputs use the first channel (`getVoltage()`), following VCV's voltage standards. Routers (Jumbleweave) pass every channel.
- **Gates and clocks.** `SchmittTrigger::process(v, 1.f, 2.5f)`: high above 2.5 V, low below 1.0 V. Audio-rate accent inputs use 1.0 V / 1.5 V.
- **Bypass.** Effects declare `configBypass` pairs; oscillators declare none.
- **Knob smoothing.** Each engine smooths knob values itself (Rack does not smooth Initialize, randomize or preset loads).

## Panels

Panels are original SVGs in `res/`. Labels are drawn with NanoVG in each widget's `PanelLabels`; displays read the UI snapshots described above. Screws are centred on the SVG's screw pads, 10 px from each edge.
