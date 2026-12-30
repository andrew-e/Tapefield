# Plexweave

Plexweave is a stereo spatial texturizer built from a feedback network of eight delay lines per channel. One control, **Weave**, changes how those lines are connected. At one end every line feeds every other and the network sounds like a dense reverb. At the other end the lines form a single chain and the network gives one clean repeat. Every setting in between is a usable sound, so there are no modes to switch.

## Signal flow

```text
In L/R ─> mono normalling ─> Level ─> Send gate (3 ms ramp) ─> input diffusion
   ─> 8 delay lines per channel, each with an allpass diffuser and damping
   ─> Link: rotates each left/right line pair (dual mono -> interlaced)
   ─> Weave: single chain -> butterfly stages opening in turn -> full 8x8 mixing
   ─> level-dependent feedback control and soft saturation -> back into the lines
   ─> wet taps + early reflections (dense side only) ─> Color output tilt
   ─> Mix with the untouched dry signal ─> Out L/R
```

## Controls

- **Level** — input gain, about −36 dB to +12 dB. Unity is around 2:30.
- **Mix** — dry/wet. The dry path is untouched by Send and by the network's level control.
- **Link** — stereo coupling. Fully counterclockwise the two channels are independent networks. As Link rises, energy passes back and forth between the sides. Fully clockwise the channels are one interlaced stereo space.
- **Weave** — the network topology. By default counterclockwise is dense and clockwise is a single repeat. On the way, the network passes through clusters of two and four interacting paths, which sound like groups of echoes. The context menu can reverse the knob direction.
- **Size** — scales every delay line. The shortest line runs from about 2.5 ms to 80 ms, and the whole chain from about 34 ms to just over 1 s. With a dense Weave, Size reads as room size; with a sparse Weave, it reads as repeat time. Size CV is smoothed very lightly, so it can be modulated quickly for pitch effects.
- **Diffuse** — allpass diffusion inside the loop and at the input, early reflections, and high-frequency damping. More Diffuse softens attacks and darkens the tail.
- **Decay** — feedback. By default it sets the gain per trip around the network, so the number of audible repeats stays the same when Size changes. The top of the range passes unity: the network sustains indefinitely and a level-dependent gain control keeps it bounded without hard clipping.
- **Color** — a tilt on every pass through the network and on the output. Counterclockwise darkens, clockwise brightens. Neutral is about 12:30.
- **Skew** and **Mode** — Skew sets the depth; Mode cycles off → inverse (yellow) → tandem (green). Inverse pushes the left channel's Weave, Size and Color up and the right channel's down. Tandem pushes both channels up together, offsetting all three controls at once. Skew changes are smoothed, so the button can be pressed while audio runs.
- **Wild** — each strong hit rearranges the network. The eight path lengths are dealt out in a new order and the whole space stretches or shrinks by up to about an octave, depending on what is still ringing. The change takes about 30 ms, so a ringing tail bends in pitch. Low settings detune and shift the space a little; high settings give nearly every hit its own room. At zero the network only changes when you change it. The knob starts at 25 %. **Wild CV** is added to it: 10 V covers the whole range, and negative CV pulls it down.

## Inputs and outputs

- **In L / In R** — patch only the left for mono-to-stereo, only the right to feed both sides, or both for stereo.
- **CV inputs** — beside their knobs: one bipolar input and attenuverter each for Mix, Link, Weave, Size, Diffuse, Decay and Color. ±10 V at full attenuverter sweeps the whole range. **Wild** CV, at the end of the row, has no attenuverter.
- **Send** — gate, normalled open. When low, no new sound enters the network but the dry signal still passes. The gate ramps over 3 ms, so clocked Send does not click.
- **Out L / Out R** — when only one output is patched it carries a mono sum.
- **CV Out** — envelope follower, 0–8 V, following the wet signal by default.

## Context menu

- **Skew mode** — Off, Inverse or Tandem.
- **Weave knob direction** — dense → echoes (default) or echoes → dense, clockwise.
- **Decay law** — *Feedback per cycle* (default) keeps the repeat count constant across Size. *Fixed decay time* keeps the tail length constant instead.
- **CV Out follows** — the wet signal (default) or the input.

## Display

The network display shows the shortest delay time, the current repeat time, the number of active paths, a wet level meter for each channel, the dense/echo state and whether Send is open.

## Starting points

- **Dense space:** Weave low, Size around noon, Decay 1:00–2:00, Diffuse 10:00, Color 12:30.
- **Clustered echoes:** Weave around 2:00, Size 1:00, Decay 11:00, Diffuse low.
- **Dub repeat:** Weave fully clockwise, Size to taste, Decay 1:00, Send clocked by a gate.
- **Wide motion:** Link around 2:00, Skew inverse, a slow LFO into Size or Weave.
- **A room per hit:** Weave around 11:00, Decay 2:00, Diffuse low, Wild past 2:00, short sounds with gaps between them.

Short percussive sources make the topology changes easiest to hear.
