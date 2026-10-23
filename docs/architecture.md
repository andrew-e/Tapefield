# Architecture

Reelweave separates the real-time tape engine from the Rack module wrapper and UI.

## Audio thread

`TapeEngine::process()` performs no allocation, file I/O, or locking. It owns:

- a preallocated `ReelBuffer`
- a fixed-capacity `SpliceMap`
- a four-voice granular scheduler
- a clock-synchronous overlap-add time-stretcher
- a continuous tape transport for full-splice playback
- a 32-slot reel bank selected through Reel Mode
- recording and time-lag accumulation state
- envelope following and EOSG timing

## State swapping

Reel audio is loaded off the audio thread into a fully prepared `ReelState`. The module publishes it through an atomic pointer. The audio thread adopts it at the start of `process()` and retires the old state. The widget deletes retired states on its UI step.

## Persistence

Small metadata, the 32-slot reel bank, and the active slot are stored in module JSON. Reel audio is written to patch storage as a 48 kHz, 32-bit float WAV with cue markers. Referenced mode stores only source paths.

## UI

The panel is an original SVG. Static labels are drawn with NanoVG; the central display reads a double-buffered UI snapshot. The display is intentionally not a copy of any hardware panel.

## Plexweave

Plexweave uses a Rack-independent `PlexusEngine` with 16 preallocated fractional delay lines (eight per channel). The audio thread performs no allocation or locking.

The feedback path is an 8x8 normalized Hadamard transform implemented as three butterfly stages. A modeless Plexus control crossfades the matrix toward a single-cycle permutation and also moves the input injection/output tap from all lines to one line, so the same network collapses from a dense tail to a single repeat.

Additional stages include:

- short allpass input diffusion
- early-reflection memory scaled by Size
- per-line damping and a feedback tilt filter controlled by Diffuse and Color
- cross-channel feedback controlled by Couple
- adjustable per-channel Plexus/Size/Color offsets for Skew
- a compressor and soft limiter for the infinite-decay region
- an envelope follower and a UI snapshot for the Plexus Field display

The panel is an original 16 HP SVG and is not a copy of any hardware panel.


## Wobbleweave

Wobbleweave is a Rack-independent `WobbleEngine` with no allocations in `process()`. The clock is a phase accumulator with an exponential rate map; the S&H is a clocked value with hold-capacitor droop; Smooth is a one-pole lag tied to the internal clock; Woggle is a damped second-order loop that overshoots at step edges. The audio VCOs and burst generator are derived from the same random/clock state. A double-buffered snapshot drives the ID Field trace display.


## Mimeoweave

Mimeoweave uses one long stereo circular delay memory. Zones are nested read windows into that memory, with two read heads used for crossfaded Zone and Tempo changes. Free Rate changes move the read delay smoothly; tempo changes jump the secondary head and crossfade. The feedback path contains the Color filter network, the Halo allpass diffusion matrix, compression, and saturation. Hold freezes the write head and loops a read window; Flip reverses the read pointer. A double-buffered snapshot drives the Zone window.
