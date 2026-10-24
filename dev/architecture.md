# Architecture

Every module keeps its DSP in a Rack-independent engine under `src/dsp/`, so the engines can be built and tested without Rack (`make test`). The Rack module classes in `src/*.cpp` read panel controls and jacks, call the engine once per sample, and publish a snapshot for the UI. Widgets in `src/ui/` draw the panels and displays.

No engine allocates, locks or does file I/O in `process()`.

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

`SpectralEngine` runs two independent `Side` processors and a shared FM bus. Each side owns a 128-partial additive oscillator, an optional 128-band TPT state-variable analysis bank, a 16-slot `SpectralArray` bank, a sub oscillator, an envelope follower and a clocked CV generator. The analyser writes harmonic amplitudes into `spec[]`; SAO reads and interpolates a stored array into the same buffer. Odd and even harmonics use separate phase accumulators so the Even output can be detuned by up to an octave and hard-synced independently. FM is phase modulation of the harmonic phase only; Sine and Sub stay clean. Arrays are 1024 spectra × 128 floats. The default array is generated once and copied into empty slots. Array recording captures the post-Partials spectrum at 1 ms intervals or on clock edges, normalises the global peak, and marks the slot dirty. The Rack module saves user arrays as 128-channel float WAVs in `Rack2/Spectraweave/`; the engine itself does no file I/O.

## Quadfilterweave

`QuadPeakEngine` runs four TPT state-variable filter cores in two stereo pairs. Cores 0/1 filter the left input and cores 2/3 the right input; the right input is normalled from the left in the Rack module. Frequency is shared and Radiate L/R spread each pair's two peaks symmetrically. Q maps to the SVF damping with zero resonance at 9:00 and negative resonance below that; a small level-dependent damping term keeps high Q bounded. The four cores run at 2× oversampling with linear interpolation and a fixed anti-image low-pass per pair output. The Level VCA is pre-filter and exponential. Wildcards are a behavioural model: right triggers a cutoff decay envelope on the upper peaks, left uses a transient detector on the lower peaks. LP/BP/HP outputs sum all four peaks when only the left output of that type is patched; Smile Pass is never normalled. The Rack module only reads controls and jacks and calls the engine once per sample; the engine has no Rack dependency.

## Panels

Panels are original SVGs in `res/`. Labels are drawn with NanoVG in each widget's `PanelLabels`; displays read the UI snapshots described above.


## Jumbleweave

`JumblerEngine` maintains a 6x6 gain matrix (36 VCA gains) and recomputes it every sample. Rotate maps to a continuous circular rotation with a fade to zero at the extremes; each input is split between two adjacent outputs during fractional rotations. Radiate applies a normalized triangular circular kernel after rotation, so outputs 1 and 6 are adjacent and each input's total gain stays constant. Knob values are one-pole smoothed; CV is added after smoothing so audio-rate modulation passes. The module only reads the six inputs and two CVs and writes the six matrix outputs; the engine has no Rack dependency.
