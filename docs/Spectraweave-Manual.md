# Spectraweave

Spectraweave is a dual spectral oscillator. Each side builds a bank of 128
harmonics from a live analysis of its input or from a stored array of spectra,
and plays it at its own pitch. The two sides, A and B, have the same controls.
Together they have eight outputs, an FM bus between the sides, Follow and Sync,
and four modes: Live, Array, Noise and Chaos.

## Signal flow

```text
In A ──> 128 analysis bands (Live) ──> spectrum ──┐
                                                  ├─> Partials ─> Odd A / Even A
Array A (16 slots x up to 1024 spectra) ──────────┘        ^
                                                           │ FM (B core > A)
Frequency A + Fine + 1V/oct ──> core ──> Sine A, Sub/CV A ─┼──────────┐
                                                           │          │
Side B: the same, with FM from A's core, and optional Follow/Sync to A
```

FM changes only the Odd and Even outputs. Sine and Sub/CV always stay on the
core frequency, so the two sides can modulate each other without a feedback
loop.

## Panel

The panel is 32 HP. Side A is the top strip and Side B the bottom strip; both
read left to right in the same order. Each strip has, from left to right:

- **Frequency, Slide, Partials, Focus, In** knobs, with **Fine** and three
  **CV amount** trimmers below them and the matching CV jacks below those.
- **Mode** and **Shift** buttons with their lights, and the **Clock** input.
- The four outputs: **Sine, Sub/CV, Odd, Even**.

The middle band has the display, the FM controls, **Follow**, the **Interval**
light and **Wild** with its CV input.

## Modes

Press a side's **Mode** button to cycle Live → Array → Noise → Chaos. The Mode
light is off in Live and on in the other modes; it flashes while a capture is
running. The mode changes with a 3 ms fade, so switching does not click.

### Live

The side analyses its **In** signal against a harmonic series and resynthesises
the result at its own pitch.

- **Slide** sets the fundamental of the analysis (16 Hz to 8.4 kHz), not the
  output pitch. Tune it near the input's fundamental for vocoder-like tracking,
  or away from it for inharmonic resynthesis.
- **Focus** sets how wide each analysis band is and how fast it responds.
  Counterclockwise the bands are narrow (half the harmonic spacing) with a 1 ms
  attack; clockwise they are wider and slower, up to a 32 ms attack and a 1.3 s
  release, so the spectrum rings and holds.
- **In** is the input gain: silent fully counterclockwise, unity at noon and
  +12 dB fully clockwise.

### Array

The side plays a stored array of spectra, like a wavetable oscillator whose
tables are harmonic amplitudes.

- **Slide** moves through the array, from the first spectrum to the last, with
  interpolation between neighbours.
- **Focus** is spectral contrast. Noon plays the spectrum as stored.
  Counterclockwise raises the contrast (loud harmonics stay, quiet ones fall
  away, the sound darkens); clockwise flattens it (quiet harmonics come up, the
  sound brightens). The overall level stays the same.
- With **Array Focus: Fine position** (hold **Shift** for two seconds, or use
  the menu), Focus instead moves finely around the Slide position, over about
  √count spectra (±16 for a full array). Slide picks the region and Focus scans
  within it.
- **In** detunes the Even harmonics down by up to an octave. With the In jack
  patched, the knob scales the CV at 1 V/oct, so the Even bank can be
  sequenced or modulated separately from the Odd bank.

### Noise

Odd and Even become a pair of sines whose frequency is modulated by filtered
noise.

- **Partials** sets the width of the noise sidebands.
- **Slide** is a low-pass and **Focus** a high-pass on the modulating noise
  (20 Hz to 20 kHz each). Partials and Slide fully clockwise with Focus fully
  counterclockwise gives the widest band.
- **In** detunes the Even sine up by up to an octave (or scales its CV at
  1 V/oct when patched).

### Chaos

Each sine is paired with a second sine, and the four oscillators are
cross-coupled.

- **Focus** sets the frequency ratio of each pair (1:1 to 16:1).
- **Partials** sets the cross-modulation between the pairs.
- **Slide** sets the feedback, from stable tones to noisy chaos.
- **In** detunes the Even sine up by up to an octave (or scales its CV).

## Per-side controls

| Control | Range and use |
|---|---|
| Frequency | 16.35 Hz to 8.37 kHz over nine octaves |
| Fine | ±100 cents |
| 1V/oct | Summed with Frequency and Fine; exactly one octave per volt |
| Slide, Partials, Focus | 0–1; each CV jack adds ±10 V × its CV amount (a full sweep) |
| Partials | Opens the harmonics one at a time from the lowest, odd and even alternating. Fully counterclockwise is silent; a quarter of the way up opens the first 8, halfway the first 32, and fully clockwise all 128. Use it as a timbral gate with an envelope. |
| In knob and jack | Live: audio input and gain. Array/Noise/Chaos: Even detune, or CV scaling at 1 V/oct when the jack is patched |
| Clock | Steps the array by one spectrum in Array mode, paces a clocked capture in Live mode, or clocks the Sub/CV source in the CV modes |
| Shift | Short press: a manual clock (tap tempo in the CV modes when nothing is patched to Clock). Combined with other buttons, see the gesture table |
| Mode | Next mode; with Shift, capture (Live) or low frequency (the other modes) |

Gate and clock inputs switch on above 2.5 V and off below 1 V. Polyphonic
cables: the In jack sums its channels in Live mode; every other input uses the
first channel.

## Outputs

| Output | Level | What it is |
|---|---|---|
| Sine | ±5 V | The core sine; never modulated |
| Sub/CV | ±5 V audio, or 0–8 V CV | See below |
| Odd | about ±5 V | Odd harmonics (1, 3, 5 …). Carries Odd + Even when Even is unpatched |
| Even | about ±5 V | Even harmonics (2, 4, 6 …) |

Every harmonic fades out as it approaches the Nyquist frequency, including the
extra width that FM adds, so the outputs stay alias-free at any pitch. The
outputs are delayed by eight samples (0.17 ms at 48 kHz) to make room for the
band-limited sync correction; Sine and Sub/CV are delayed by the same amount,
so all eight outputs stay aligned.

## FM bus, Follow and Sync

- **FM A** — how much Side B's core phase-modulates Side A's harmonics. Its CV
  input adds through the **CV amount** trimmer.
- **FM B** — how much Side A's core phase-modulates Side B's harmonics. With the
  FM B CV jack patched, the knob scales the CV instead.
- **Follow** cycles Off → Follow → Sync. The light is on for Follow and flashes
  for Sync.
  - **Follow**: Side B's Frequency knob and 1V/oct input become an offset from
    Side A's pitch: noon is unison, and the knob spans ±4 octaves.
  - **Sync**: Follow plus hard sync. Side B's Odd and Even banks restart with
    Side A's Odd and Even banks respectively. The sync edges are band-limited.
- **Interval** — lights green when the two cores are within 8 cents of unison,
  octaves, a just fifth (3:2) or a just fourth (4:3), and red near a just major
  third (5:4) or major sixth (5:3). Use it to tune the two sides by ear and eye.

## Wild

One knob makes both sides take decisions of their own, chosen by what each side
is playing at that moment. Sine and Sub/CV are never affected, so they stay in
tune.

- **Array, Live and Noise:** on every new note (a pitch change of about a
  semitone or more) and every clock, the Even harmonics may move to another
  interval: an octave, a fifth, an octave and a fifth, a fourth down or an
  octave down. All of them fuse with the Odd harmonics, so a melody stays in
  tune while its timbre changes. Wild sets how often this happens. In Array and
  Noise mode, Slide is also thrown to a new place, up to half its range either
  way at full Wild. A held note decides again every one to five seconds.
- **Chaos:** the two pairs argue over pitch. At uneven moments, many times a
  second to about once a second, one pair jumps to a new interval. Wild and
  Slide together set how far, and small amounts give small, detuned steps.
- At zero the module only does what its controls say.

The knob starts at 25 %. **Wild CV** is added to it: 10 V covers the whole range, and negative CV pulls it down.

## Arrays

Each side has 16 array slots. An array holds up to 1024 spectra of 128
harmonic amplitudes. Arrays store amplitudes, not audio, so they play at any
pitch and can be scanned, modulated and FM'd without artefacts. Every slot
starts with the default array, which morphs from a sine through saw and square
to a narrow pulse.

### Capturing an array

1. Put the side in **Live** mode, patch a sound into **In**, and choose a slot
   (see below).
2. Keep **Partials** fully clockwise for the most faithful capture: the
   capture records the spectrum after Partials.
3. Hold **Shift** and press **Mode**. The Mode light flashes and the display
   shows the progress.
4. If a clock arrived in the last three seconds, one spectrum is captured on
   each clock. Otherwise the side captures one spectrum per millisecond, so a
   full array takes just over a second.
5. Press **Shift + Mode** again to stop early, or wait for 1024 spectra.
6. Switch to **Array** mode to play it. A short array is spread across the full
   Slide range.

The array is normalised when the capture finishes, and it replaces the slot only
then, so playback never hears a half-written array. Changing mode or slot during
a capture finishes it early.

### Choosing and clearing slots

- Hold one side's **Shift** and tap the other **Shift**: the held side moves to
  its next slot when the tapped Shift is released. The display shows the slot.
- Hold both Shifts for two seconds: the slot of the side whose Shift was pressed
  first goes back to the default array.
- The context menu has the same functions for each side.

### Where arrays are kept

Captured arrays are saved with the patch, in the module's patch storage, so each
patch and each instance keeps its own arrays. They are written about once a
second after a change and again when the patch is saved. The files are
128-channel 32-bit float WAVs, one frame per spectrum, named `specA00.wav` to
`specB15.wav`.

There is also a shared library folder (`Rack2/Spectraweave/`). A newly added
Spectraweave starts from the arrays in the library, and patches saved by
earlier versions load their arrays from there. The **Arrays** menu copies a
module's captured arrays to the library or loads the library into the module,
which is how you move arrays between patches. You can also drop your own
128-channel WAVs with the same names into the library folder.

## Sub/CV output

Hold a side's **Shift** and press **Follow** to cycle that side's Sub/CV
output (or use the menu):

1. **Auto** — the envelope follower of the In signal in Live mode (0–8 V), the
   sub oscillator in the other modes. The menu option **Auto in Live mode: Sub
   oscillator** uses the sub oscillator in Live mode too.
2. **Sub oscillator** — one octave below the core: a band-limited saw on Side A,
   a soft-clipped sine on Side B.
3. **Stepped random** — a new value on each CV clock.
4. **Smooth random** — slewed random values.
5. **Triangle LFO**.
6. **Ramp LFO**.

The random and LFO sources are 0–8 V. In these four modes the Clock input sets
their rate and restarts their cycle, and stops stepping the array. With nothing
patched to Clock, tap **Shift** to set the rate (taps up to 8.5 s apart). After
two clock periods without a clock, the source runs freely at the last rate.
**Reseed random CV** in the menu gives new random sequences.

## Low frequency

In Array, Noise or Chaos mode, hold **Shift** and press **Mode** to divide the
core frequency by 64. The Shift light stays on. The same controls then make slow
modulation and chaotic CV, and Sine and Sub/CV become slow LFOs.

## Gesture summary

| Gesture | Action |
|---|---|
| Mode | Next mode |
| Shift (press) | Manual clock, or tap tempo in the CV modes without a Clock cable |
| Shift + Mode (Live) | Start or stop a capture |
| Shift + Mode (other modes) | Low frequency on or off |
| Shift + Follow | Next Sub/CV output |
| Hold Shift 2 s (Array) | Focus as spectral contrast or fine position |
| Hold one Shift, tap the other | Next slot for the held side |
| Hold both Shifts 2 s | Clear the slot of the side pressed first |
| Follow | Off → Follow → Sync |

The **Panel gestures** menu lists these too.

## Context menu

For each side: Mode, Array slot, Capture / Stop capture, Clear the selected
array, Low frequency, Array Focus (Spectral contrast / Fine position), Sub/CV
output, and Auto in Live mode.

For the module: Follow, Reseed random CV, the **Arrays** submenu (copy to the
library, load from the library, open the library folder, clear all arrays in
this module) and the gesture list.

## Notes and limitations

- Initialize resets the knobs, modes and options but keeps the captured arrays.
  Use **Clear all arrays in this module** to remove them.
- Each side is monophonic.
- The analysis band shapes, the Partials taper, the FM depth (four cycles of
  phase deviation at full), and the Noise and Chaos models are calibrated
  choices; the constants are listed in `dev/calibration.md`.

## Starting points

- **Dual complex oscillator:** both sides in Array mode, Follow on, Side B's
  Frequency a little above noon for a fifth (watch the Interval light), FM A
  around 10:00.
- **Vocoder:** Side A in Live mode, a voice or drum loop into In A, Slide near
  the source's fundamental, Focus around 10:00. Play Side A's pitch from a
  sequencer and use the Sub/CV envelope follower elsewhere.
- **Spectral freeze:** Live mode with Focus high, then lower the input. The
  bands ring on.
- **Array scanner:** capture a sustained chord, switch to Array, clock the array
  from a sequencer and modulate Slide.
- **Noise cloud:** Noise mode, Partials and Slide high, Focus low, a slow LFO
  into Focus CV.
- **Chaos CV:** Chaos mode with low frequency on; Odd and Even into pitch and
  filter CV.

## Specifications

- 32 HP.
- 27 parameters, 15 inputs, 8 outputs, 5 lights, a display and the Interval
  light.
- 2 × 128 harmonics; 16 array slots per side, up to 1024 spectra each.
- About 6% of one 48 kHz core in Array mode and 9% in Live mode (measured on
  the development machine).
- No allocation, locking or file access on the audio thread.
