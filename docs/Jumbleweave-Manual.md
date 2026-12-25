# Jumbleweave

Jumbleweave is a six-input, six-output voltage-controlled router. **Rotate**
chooses which input goes to which output, and **Blend** spreads each routed
signal into its neighbouring outputs. Underneath it is a 6×6 matrix of 36 VCAs
driven by these two macro controls instead of 36 separate levels.

It is DC-coupled, so it routes audio, CV, gates and clocks alike.

## Signal flow

```text
In 1-6 ──> Rotate: shift every input by the same number of outputs
          └─> Blend: spread each signal into its circular neighbours
                └─> 6×6 VCA matrix ──> Out 1-6
```

Rotate acts first, then Blend.

## Rotate

- **Noon** — input 1 to output 1, input 2 to output 2, and so on.
- **One step clockwise** — every input moves up one output: input 1 to
  output 2, input 2 to output 3, … input 6 to output 1.
- **Further clockwise** — two, three, four and five steps.
- **Fully clockwise** — input 1 moves past output 6 and every output turns off.
- **Counterclockwise** — the same steps in the other direction (input 1 to
  output 6, then 5, …), and off at the end.

Each step takes one sixth of the knob's travel either side of noon. Between
steps the routing crossfades. With **Rotate at zero Blend: Clean positions**
(the default), each step has a clean region where the routing is an exact
one-to-one permutation, with a short crossfade to the next; the clean regions
shrink as Blend rises, so modulated Rotate gets smoother with some Blend.
**Continuous crossfade** spends the whole step crossfading.

The tooltip shows the position in steps ("1 to 1", "+2.00 steps", "Off").

## Blend

At zero, each signal goes only to its rotated output. As Blend rises, each
signal also reaches the outputs on either side, then the outputs two away, and
so on. Outputs 6 and 1 are neighbours, so the spread wraps around. At a third of
the way, each signal is at full level in its neighbours; at full Blend every
input is in every output at the same level.

Blend is normalised: whatever the setting, each input's levels across the six
outputs add up to one. At full Blend each output therefore carries the average
of the six inputs.

## Wild

After a strong hit on any input, the router may swap two of its outputs, or put
one back where it belongs. The hit itself decides which. The swap waits until
the hit has died away (at most a quarter of a second), so gates and notes are
not cut in two: the next one simply comes out somewhere else.

- **At 25 %** most signals are at home most of the time, with a swap now and then.
- **Fully clockwise** nearly every hit swaps something and the routing rarely
  returns to normal.
- **At zero** the routing is exactly what Rotate and Blend say. If outputs are
  swapped when Wild reaches zero, they return within half a second.

Swaps act after Rotate and Blend. No signal is lost or doubled: the six routed
signals are only dealt out in another order. Steady CV with no hits never causes
a swap. The knob starts at 25 %. **Wild CV** is added to it: 10 V covers the whole range, and negative CV pulls it down.

**For exact routing of clocks, gates or pitch, set Wild to zero.**

## CV

**Rotate CV** and **Blend CV** each have a bipolar **CV amount** trimmer, and
the CV is added to the knob.

- Rotate CV: at full amount, 10 V turns Rotate from noon to the end (1.67 V per
  step), so a sequencer can step through exact routings.
- Blend CV: at full amount, 10 V covers the whole range.

Neither CV is smoothed, so both work at audio rate. The knobs are smoothed over
5 ms.

## Inputs, outputs and lights

- **In 1–6** — any signal. Unpatched inputs are 0 V; there is no normalling.
- **Out 1–6** — the matrix sums. Outputs are not limited.
- **Lights** — each output has a light: **blue** marks the output that input 1
  is mainly routed to (including Wild swaps), **green** shows positive and **red** negative activity.
  The blue light goes out when Rotate is fully off.

Polyphonic cables are routed channel by channel: each output carries as many
channels as the widest input. The CV inputs use their first channel. When the
module is bypassed, each input passes to the output with the same number.

## Context menu

- **Rotate at zero Blend** — Clean positions, short crossfades (default), or
  Continuous crossfade.
- **Reset routing (1 to 1)** — Rotate to noon, Blend and Wild to zero, with a short
  glide; it can be undone.

## Common uses

- **One to six:** one input, Blend high, take any outputs.
- **Six to one:** six inputs, Blend high, one output.
- **Six to six:** all inputs and outputs, with Rotate and Blend modulated.
- **Scanning mixer:** monitor one output and sweep Rotate to step through the
  inputs.
- **Crossfader or panner:** one input, two adjacent outputs, modulate Rotate.
- **Gate and clock shuffling:** route gates or clocks and rotate them between
  destinations.
- **Patch reconfiguration:** pass six related signals through it on their way
  to six destinations, then change the whole patch with Rotate and Blend.

## Tips

- At either Rotate extreme all outputs are off, so Rotate CV can act as a
  scanning VCA.
- Leave inputs unpatched to put silent gaps in the rotation; Blend fills them
  in.
- The blue light follows input 1 even when nothing is patched to it.

## Notes and limitations

- The crossfade shape, the clean-region width and the Blend kernel are
  calibrated choices; see `dev/calibration.md`.
- Patches saved before this version had the opposite Rotate direction. They
  are converted on load so they still route the same way.

## Specifications

- 12 HP.
- 6 inputs, 6 outputs, 3 CV inputs, 5 parameters.
- 36 VCA gains, DC-coupled, polyphonic.
- No allocation or locking on the audio thread.
