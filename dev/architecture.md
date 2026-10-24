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

## Panels

Panels are original SVGs in `res/`. Labels are drawn with NanoVG in each widget's `PanelLabels`; displays read the UI snapshots described above.
