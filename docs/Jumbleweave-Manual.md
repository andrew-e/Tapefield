# Jumbleweave

Jumbleweave is a six-input, six-output voltage-controlled signal router. One
control, **Rotate**, selects the basic input-to-output order. A second,
**Radiate**, blends each routed signal into its neighbouring outputs. It is a
compact 6×6 VCA matrix with macro controls instead of 36 individual level
controls.

It passes audio, CV, gates and clocks. It is an original implementation inspired
by classic patch-routing utilities. It is not affiliated with or endorsed by any
hardware manufacturer.

## Signal flow

```text
Inputs 1-6 ──> Rotate: choose the output order
              └─> Radiate: blend each signal into adjacent outputs
                    └─> 6×6 VCA matrix ──> Outputs 1-6
```

Rotate happens before Radiate.

## Rotate

- **12:00** — input 1→output 1, input 2→output 2, … input 6→output 6.
- **Slightly clockwise** — input 1→output 6, input 2→output 1, input 3→output 2,
  … input 6→output 5.
- **Slightly further** — input 1→output 5, input 2→output 6, input 3→output 1,
  … input 6→output 4.
- **Full clockwise** — input 1 goes beyond output 6; all outputs go off.
- **Counterclockwise** — the same rotation in the opposite direction; full
  counterclockwise also turns all outputs off.
- In between the numbered positions the routing crossfades continuously, so
  there are no clicks.

The **blue LED** marks the output currently receiving input 1.

## Radiate

At full counterclockwise, each input stays in its own output. As Radiate rises,
each signal is blended into the next and previous outputs. Outputs 1 and 6 are
adjacent, so the spread is circular.

- Low Radiate: a narrow blend around the rotated output.
- High Radiate: the signal reaches more outputs.
- Full clockwise: every input is present in every output.

Radiate is normalized, so changing it does not make the overall level jump. The
spread is applied after Rotate, so a signal rotated to output 3 with some
Radiate appears at outputs 2, 3 and 4.

## Inputs and outputs

- **In 1–6** — audio, CV, gates or clocks. Unpatched inputs are 0 V. There is no
  input normalising.
- **Out 1–6** — the matrix sum for each output. There is no output normalising;
  patch only the outputs you need.
- **Rotate CV** and **RADIATE CV** — one CV input each, with a bipolar
  attenuverter. The panel knob sets the base value; CV is added. Both accept
  audio-rate modulation.

## LEDs

- **Blue** — the output currently receiving input 1 according to Rotate.
- **Green** — positive activity at that output.
- **Red** — negative activity at that output.
- Dim — no significant activity.

## Common uses

- **1:6 distribution:** one input, Radiate high, take any/all outputs.
- **6:1 funnel:** six inputs, Radiate high, take one output.
- **6:6 jumble:** six inputs and six outputs, Rotate and Radiate set to taste.
- **Scanning mixer:** patch one output to the monitor and modulate Rotate to scan
  through the inputs.
- **Voltage-controlled crossfader/panner:** one input, two outputs, modulate
  Rotate.
- **Gate/clock recombination:** patch gates or clocks and rotate them between
  destinations.
- **Universal insert:** patch a type of signal in series through the six
  channels, then modulate Rotate/Radiate to reconfigure the whole patch.

## Tips

- Rotate and Radiate CV can be sequenced to step through exact routings.
- At the Rotate extremes all outputs are off; use Rotate CV as a scanning VCA.
- Leave some inputs unpatched to create silence gaps in the rotation.
- Radiate bridges gaps between non-consecutive inputs.
- The blue LED follows input 1, even when input 1 is unpatched.

## Differences from the hardware

- 12 HP original panel instead of 10 HP; the extra width is for readable jack
  and LED spacing.
- Continuous normalized VCA matrix. The exact original VCA curves and Radiate
  kernel are not public; the documented step tables, circular adjacency,
  1:6/6:1/6:6 endpoints and all-off extremes are matched.
- The plugin is mono per jack, not polyphonic. Polyphonic input cables are
  summed.
- Outputs are clamped at ±10 V.

## Specifications

- 12 HP.
- 6 inputs, 6 outputs, 4 parameters, 2 CV inputs.
- 36 VCA gains.
- DC-coupled.
- No allocation or locking on the audio thread.

## Credits

Design and code: Tapefield. Inspired by classic patch-routing matrices and
voltage-controlled switches. No hardware manufacturer source code, firmware or
panel artwork was used.
