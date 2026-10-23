# Plexweave

Plexweave is a stereo, modeless spatial texturizer. It is an original feedback-network instrument inspired by the behavior of interconnected delay networks; it is not a clone of, or affiliated with, any hardware manufacturer.

The same eight-path network can behave like a dense reverb, a cluster of echoes, or a simple repeat. There are no modes: Plexus continuously changes how many paths are connected and how entangled they are.

## Signal flow

```text
L/R input
  -> mono normalizing
  -> Level / soft input limiting
  -> Send gate
  -> early reflections
  -> allpass diffusion
  -> 8 delay lines per channel
  -> 8x8 Hadamard feedback matrix
  -> Plexus topology morph
  -> Couple cross-feedback
  -> Color feedback tilt
  -> wet output and early reflections
  -> dry/wet Mix
  -> Color output tilt
  -> compressor / limiter
  -> L/R output
  -> envelope follower -> CV Out
```

## Controls

- **Level** — input gain. Unity is around 2:30. Extra gain is available for low-level signals; the input is softly limited.
- **Mix** — dry/wet balance. The dry path is not gated by Send.
- **Couple** — moves from two independent dual-mono networks to a fully intertwined stereo space. At intermediate settings energy moves back and forth between the sides.
- **Plexus** — the central topology control. Counterclockwise gives a dense, many-path network. Clockwise reduces the path count and entanglement, eventually leaving a simple repeat. The response is intentionally nonlinear.
- **Size** — scales the delay times. With low Plexus it reads as room size; with high Plexus it reads as repeat time.
- **Diffuse** — allpass diffusion, early-reflection level, high-frequency absorption, and low-frequency body. More Diffuse softens transients and darkens the circulating sound.
- **Decay** — feedback within the network. It can be pushed into infinite sustain; a compressor keeps the network under control instead of adding a hard distortion stage.
- **Color** — a feedback and output tilt filter. Counterclockwise darkens the circulating sound; clockwise brightens it. Neutral is around 1:00.
- **Skew** — spreads Plexus, Size, and Color between the two channels. Turn the amount knob to set the depth. Press **Mode** to cycle between off, inverse (yellow), and tandem (green). Right-click to clear or select a mode directly.
- **Send** — gate input. When low, new input is blocked from entering the network, but the dry signal remains. When unpatched, Send is held high.
- **CV Out** — envelope follower derived from the module output.

## CV

The bottom row provides bipolar CV inputs and attenuverters for Mix, Couple, Plexus, Size, Diffuse, Decay, and Color. CV is summed with the panel control and clamped to the valid range.

## Stereo normalizing

- Patch only the left input for mono-to-stereo operation.
- Patch only the right input to normalize it to both sides.
- The outputs can be used as stereo or as two related mono paths.

## Notes

- Plexweave has no pre-delay. Early reflections are generated from the input and scale with Size.
- Short percussive sources make the Plexus behavior easiest to hear.
- High Decay plus high Plexus can sustain for a very long time. Use Send to inject events rhythmically.
- The exact delay times and topology interpolation are original approximations; they are calibrated for musical behavior rather than measured hardware values.

## Suggested starting points

- **Dense space:** Plexus low, Size around noon, Decay 1:00–2:00, Diffuse 10:00, Color 12:00.
- **Clustered echoes:** Plexus around 2:00, Size 1:00, Decay 11:00, Diffuse low.
- **Dub repeat:** Plexus high, Size to taste, Decay 1:00, Send clocked by a gate.
- **Wide motion:** Couple around 2:00, Skew yellow, slow CV into Size or Plexus.
