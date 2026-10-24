# Spectraweave

Spectraweave is a dual spectral oscillator. Each side analyses an external sound
(or reads a stored array of spectra) and resynthesises it as a bank of harmonics
at its own pitch. It has two nearly identical sides, A and B, eight simultaneous
outputs, an internal FM bus, Follow/Sync, and four oscillator modes.

Spectraweave is an original implementation inspired by classic spectral
processors, additive synthesis and complex oscillators. It is not affiliated with
or endorsed by any hardware manufacturer.

## Signal flow

```text
Side A input ──> analysis band-pass bank ──> spectrum ──┐
                                                        ├─> Partials ─> Odd / Even harmonics
Array A (16 slots × 1024 spectra) ──> spectrum ─────────┘         │
                                                                  ├─> FM bus (opposing side)
Frequency A + Fine + 1V/oct ──> core phase ──> Sine A             │
                                          └──> Sub/CV A           │
Side B <──────────────────────────────────────────────────────────┘

Side B can Follow or Sync to Side A.
```

## Modes

Each side runs in one of four modes. Press the side's **MODE** button to cycle
SAM → SAO → Noise → Chaos → SAM. The mode LED is off in SAM and lit in the other
three modes.

### SAM — Spectral Amplitude Modulation

The input is analysed in real time. **Slide** sets the fundamental used for the
analysis (not the output pitch). **Focus** sets the width and response time of
each analysis band: counterclockwise is narrow and fast, clockwise is wide,
slow and ringing. **In** sets input gain.

The resulting harmonic amplitudes are resynthesised at the side's **Frequency**.
This is the vocoder/resonator behaviour: the output pitch is independent of the
input pitch, and the input's spectral shape drives the timbre.

### SAO — Spectral Array Oscillation

The side reads a stored array of up to 1024 spectra. The oscillator always runs,
like an analogue VCO.

- **Linear** (default): **Slide** scans all spectra from first to last. **Focus**
  is spectral compression/expansion. Counterclockwise expands (loud harmonics
  louder, quiet quieter, darker); clockwise compresses (harmonics closer in level,
  brighter).
- **Planar**: the array is treated as a square grid (32×32 for 1024 spectra).
  **Slide** is the coarse X axis and **Focus** the fine Y axis, with bilinear
  interpolation. Hold **SHIFT** for two seconds in SAO to toggle Planar/Linear.

In SAO, **In** detunes the Even harmonics by up to one octave. With nothing
patched, the knob is the offset. With CV patched, the knob attenuates the CV.
The CV can be bipolar, so the Even output can be sequenced or FM'd separately
from the Odd output.

### Noise

The Odd and Even outputs are a pair of sine waves. **In** detunes them by up to
an octave. **Partials** sets the width of noise sidebands around each sine.
**Slide** is a low-pass and **Focus** a high-pass for the modulating noise.
Broadband noise is Partials and Slide fully clockwise with Focus counterclockwise.

### Chaos

The two sine oscillators are each paired with a second sine. **Focus** sets the
harmonic ratio of the pair. **Partials** adds audio-rate cross-modulation between
the sines. **Slide** adds multiple chaotic feedback paths. **In** detunes the two
sides by up to an octave. Chaos is a behavioural model; it is designed to cover
the same range from stable paired tones to noisy feedback.

The **Sine** output stays at the core frequency in every mode and is unaffected
by FM, Partials or spectral processing.

## Per-side controls

- **Frequency** — core frequency, about 16 Hz to 8.4 kHz over nine octaves.
- **Fine** — ±100 cents.
- **1V/oct** — exact one volt per octave, summed with Frequency and Fine.
- **Slide** — mode-dependent; see above.
- **Slide CV** and **ATT** — bipolar attenuverter, ±10 V sweeps the full range.
- **Partials** — combined amplitude and timbre gate. Fully counterclockwise the
  Odd/Even outputs are silent. As it rises, lower harmonics open first, then
  middle and high harmonics, with odd and even alternating. Fully clockwise all
  harmonics are open at the current spectrum's amplitudes.
- **Partials CV** and **ATT** — bipolar attenuverter.
- **Focus** — mode-dependent; see above.
- **Focus CV** and **ATT** — bipolar attenuverter.
- **In** — input gain in SAM; Even detune in SAO/Noise/Chaos.
- **In CV** — input gain CV in SAM; Even detune CV in the other modes. The knob
  attenuates the CV when patched.
- **Clock** — steps the array in SAO, writes spectra during clocked array
  creation in SAM, or clocks the Sub/CV modulation source.
- **Shift** — short press is a manual clock (or tap tempo for a CV LFO). Hold for
  the shift functions written in gold in the hardware manual. Hold two seconds
  in SAO to toggle Planar/Linear.
- **Mode** — cycles SAM/SAO/Noise/Chaos.

## Outputs

| Output | Range | What it is |
|---|---|---|
| Sine | ±5 V | Clean core sine, unaffected by FM, Partials or array |
| Sub/CV | ±5 V audio or 0–8/10 V CV | Sub oscillator, envelope follower, random or LFO |
| Odd | ±5 V | Odd harmonics (1, 3, 5…) |
| Even | ±5 V | Even harmonics (2, 4, 6…); normalled into Odd when unpatched |

When Even is unpatched, both harmonic outputs are summed at Odd. Patch Even to
split them.

## Centre

- **A FM Index** — depth of internal FM from Side B to Side A.
- **A FM Index CV** and **ATT** — bipolar attenuverter.
- **B FM Index** — depth of internal FM from Side A to Side B. When the B FM CV
  input is patched, this knob becomes the CV attenuator.
- **Follow/Sync** — Off → Follow → Sync. The LED is steady for Follow and flashing
  for Sync.
  - **Follow** turns Side B's Frequency knob and 1V/oct input into an offset from
    Side A's frequency. Zero is at about 12:00.
  - **Sync** keeps Follow and hard-syncs Side B's Odd and Even phases to Side A's
    Odd and Even phases separately.
- **Tuning Beacon** — green for octave (2:1), fifth (3:2) and fourth (4:3); red for
  major third (5:4) and sixth (6:5). These are just ratios, not equal-tempered
  intervals.
- **Array Binary** — four LEDs. Normally they show each side's mode (SAM/SAO both
  off, Noise 01, Chaos 10). While selecting arrays they show the 4-bit slot
  number. During recording they show progress.

FM affects only the Odd/Even harmonic outputs. The Sine and Sub/CV outputs stay
on the core frequency, so tuned FM does not disturb them and bidirectional FM
does not create a feedback loop.

## Arrays

Each side has 16 array slots. An array holds up to 1024 spectra; each spectrum is
128 harmonic amplitudes. Arrays are not audio recordings: they store amplitudes
only, so they can be played at any pitch, FM'd, and scanned without changing
quality.

### Creating an array

1. Put the side in **SAM** and patch a sound into **In**.
2. Turn **Partials** fully clockwise and turn the FM bus off for the most
   predictable capture.
3. Hold **SHIFT** for that side and press **MODE**. The mode LED/array display
   flashes and the array is overwritten.
4. If no clock pulse arrived in the last three seconds, the side captures 1024
   spectra at about 1 ms intervals (just over one second). If a clock was received
   recently, one spectrum is written on each clock pulse.
5. Press **SHIFT+MODE** again to stop early, or wait for 1024 captures.
6. Switch to **SAO** to play the array. If fewer than 1024 spectra were captured,
   the array is spread across the full Slide/Focus range with interpolation.

Arrays are normalised after capture. Capturing with Partials low can produce a
quiet preview and a boosted array; keep Partials high while recording.

### Selecting and deleting arrays

Hold one side's **SHIFT** and press the other side's **SHIFT** to advance the
array slot for the held side. Hold both Shifts for two seconds to delete the
current user array and restore the default array for that slot.

Every context menu also has **Array slot**, **Create array**, **Delete current
array**, **Save arrays now**, **Reload arrays from disk**, and
**Delete all user arrays**.

## Sub/CV output

Select the output with **SHIFT+FOLLOW** for the side:

1. **Auto** — envelope follower in SAM, sub oscillator in SAO/Noise/Chaos.
2. **Sub oscillator** — A is a band-limited saw, B a saturated sine, one octave
   below the core.
3. **Stepped random** — a new random value on each CV clock.
4. **Smooth random** — slewed random values.
5. **Triangle LFO**.
6. **Ramp LFO**.

For modes 3–6 the Clock input and Shift button become the CV clock/tap tempo;
they no longer step the array. Without a clock, tap the Shift button to set the
rate. The minimum period is 8 seconds. The envelope follower is 0–8 V; random and
LFO outputs are 0–10 V.

The context menu has **SAM auto: sub oscillator instead of envelope follower**,
which exposes the sp38 behaviour of using the sub oscillator in SAM.

## Low Frequency

In SAO, Noise or Chaos, hold **SHIFT** and press **MODE** to toggle Low Frequency.
The Shift LED stays lit. The core frequency is divided by 64, so the same controls
produce slow modulation and audio-rate chaotic CV. The Sine and Sub outputs remain
the clean core signals at the divided rate.

## Button summary

| Gesture | Action |
|---|---|
| MODE | Cycle SAM → SAO → Noise → Chaos |
| SHIFT (short) | Manual clock, or tap tempo for a CV LFO |
| SHIFT+MODE (SAM) | Start/stop array recording |
| SHIFT+MODE (SAO/Noise/Chaos) | Toggle Low Frequency |
| SHIFT+FOLLOW | Cycle Sub/CV output mode |
| SHIFT+opposing SHIFT | Advance that side's array slot |
| Hold both SHIFTs 2 s | Delete current user array, restore default |
| Hold SHIFT 2 s (SAO) | Toggle Planar/Linear |
| FOLLOW | Off → Follow → Sync |

## Context menu

Each side has:

- Mode, Array slot, Create/stop array, Delete current array.
- Low frequency, Planar array modulation.
- Sub/CV output mode, SAM auto sub oscillator.

Global:

- Follow / Sync.
- Save arrays now, Reload arrays from disk.
- Reseed random CV.
- Delete all user arrays.
- The array folder path.

## Differences from the hardware

- 34 HP original panel and original component layout; not a copy of the hardware
  panel.
- Arrays are stored in `Rack2/Spectraweave/` as WAV files, not on a microSD card.
  They persist across patches, like the hardware's card. Saving a patch also
  saves user arrays. All Spectraweave instances share this folder, like a single
  SD card, so two instances see the same 16 slots per side.
- Reloading arrays or deleting a large user array from the context menu can
  produce a brief audio glitch; recording and playback themselves do not touch
  the disk.
- There is no firmware update/version display.
- Button combinations are reproduced, but every hidden gesture also has a
  context-menu equivalent.
- The module is monophonic per side; it is not polyphonic.
- The harmonic count, Focus law, Partials taper, FM law, Noise and Chaos models
  are inferred and calibrated, not extracted from firmware. They are labelled in
  the project's development notes.
- The hardware's array WAV layout is not documented publicly. Spectraweave uses
  its own documented layout: 128-channel, 32-bit float WAV, one frame per
  spectrum.
- Low Frequency, Planar/Linear, Noise and Chaos follow the sp67 behaviour; there
  is no pre-sp67 compatibility mode.

## Starting points

- **Dual complex oscillator:** both sides SAO, default array, Partials 1, Focus
  noon, Follow on, B Frequency around 12:00 for unison or up for a fifth.
- **Vocoder:** Side A SAM, a voice or drum loop into In, Slide near the source
  fundamental, Focus around 10:00, Partials to taste. Use the EF to modulate
  Focus.
- **Spectral freeze:** SAM with Focus high, Partials full, then reduce the input.
  The bands ring and hold the spectrum.
- **Array scanner:** create an array from a sustained chord, switch to SAO, clock
  the array from a sequencer, and modulate Slide.
- **Noise cloud:** Noise mode, Partials and Slide high, Focus low, slow CV into
  Focus.
- **Chaos CV:** Chaos mode, Low Frequency on, Odd/Even into pitch and filter CV.

## Specifications

- 34 HP.
- 2 audio/CV inputs, 2 clock inputs, 10 CV inputs, 8 outputs.
- 26 parameters, 14 inputs, 8 outputs, 5 lights plus the display.
- No allocation, locking or file I/O on the audio thread.
- Arrays: 16 slots per side, 1024 spectra × 128 partials.

## Credits

Design and code: Tapefield. Inspired by classic spectral processors, additive
synthesis and complex oscillators. No hardware manufacturer source code, firmware
or panel artwork was used.
