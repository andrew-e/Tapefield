# Quadfilterweave

Quadfilterweave is a four-core stereo multimode filter. It uses four identical
12 dB/oct state-variable filter cores in two stereo pairs, with shared
Frequency and Q, independent Radiate L/R, an exponential pre-filter VCA, and two
wildcard modulation inputs.

Quadfilterweave is an original implementation inspired by classic analog
multimode and multi-peak filters. It is not affiliated with or endorsed by any
hardware manufacturer.

## Signal flow

```text
L input ──> Level VCA ──> left pair:  core 0 (lower peak)
                                      core 1 (upper peak)
R input ──> Level VCA ──> right pair: core 2 (lower peak)
                                      core 3 (upper peak)

Freq + Freq CVs ──> shared center frequency
Radiate L/R      ──> spreads each pair's two peaks around the center
Q + Q CV         ──> shared resonance / negative resonance
Wildcards        ──> lower/upper peak cutoff and Q offsets

Each core: 12 dB/oct state-variable filter -> LP / BP / HP
Smile Pass = LP + HP + BP (notch/peak morph)
```

## The four cores and stereo

- Cores 0 and 1 form the **left pair**; cores 2 and 3 form the **right pair**.
- Each pair's two peaks are placed symmetrically around **Frequency**:
  at Radiate 0 they sit together; as Radiate rises they spread apart.
- **Radiate L** spreads the left pair; **Radiate R** spreads the right pair.
- The **R input is normalled from L**, so a mono source feeds all four cores.
- When only a **Left output** of LP, BP or HP is patched, it contains all four
  peaks. When both Left and Right outputs are patched, each contains its own
  two-peak pair.
- **Smile Pass** outputs are always just their own pair and are never summed
  into a mono output.

For mono-to-stereo, patch the mono source into **L**, take both outputs of the
filter type you want, and set Radiate L and Radiate R differently. If both
Radiate controls are at the same setting and the input is mono, the two outputs
are identical; the stereo image comes from the difference between the two
Radiate settings (or their modulation).

## Controls

- **Level** — pre-filter exponential VCA. Counterclockwise closes, around 2:00 is
  unity, clockwise drives the filter. With Level CV patched, Level
  becomes the CV attenuator.
- **Frequency** — center cutoff for all four cores, about 20 Hz to 20 kHz.
- **Q** — shared resonance. Zero resonance is around **9:00**. Counterclockwise
  of that is **negative resonance**: the peaks are attenuated instead of
  boosted. High Q rings but does not self-oscillate.
- **Radiate L / R** — spreads the two peaks of each pair around Frequency.
  Fully counterclockwise brings each pair together.
- **Freq 1 CV** and **F1** — bipolar attenuverter for the first frequency CV.
- **Freq 2 CV** — unattenuated frequency CV.
- **Q CV** and **Q** — bipolar resonance modulation.
- **Radiate L CV** and **RL** — bipolar left Radiate modulation.
- **Radiate R CV** and **RR** — bipolar right Radiate modulation. If the
  Radiate R CV jack is unpatched, it uses the Radiate L CV, so one source can
  move both sides with independent depth and polarity.
- **!! L / !! R** — wildcard modulation inputs.

## Outputs

| Output | What it is |
|---|---|
| LP L/R | 12 dB/oct low pass, two peaks per side |
| BP L/R | 12 dB/oct band pass, two peaks per side |
| HP L/R | 12 dB/oct high pass, two peaks per side |
| SP L/R | Smile Pass, two peaks per side, stereo only |

## Q and resonance

The Q control feeds the band-pass output back into each filter core. Around
9:00 there is no peak. Turning clockwise raises and narrows the four peaks;
turning counterclockwise makes the peaks negative, so the cutoff regions are
attenuated. High Q is underdamped and rings when excited, but the filter does
not sustain a self-oscillation without input.

For pings, patch a trigger or impulse into an input, raise Q to about 11:00 or
higher, and tune Frequency. Radiate spreads the ping's four resonant
frequencies.

## Smile Pass

Smile Pass combines the low-pass and high-pass outputs (which cancel at the
cutoff, forming a notch) with the band-pass output. At low Q it is a notch; at
high Q the resonant peaks fill the notch, producing a response that stays
relatively even as Frequency moves. Use it for subtle movement on pads and
drones, or as a stereo-only filter that keeps more of the source's spectrum
than LP/HP.

## Level VCA

The VCA is before the filters, so closing it lets the resonant peaks ring out
instead of muting them. This is useful for pings and for using the filter as a
resonator. The response is exponential; the Level knob can go past unity to
drive the input stage.

## Wildcards

The two wildcard inputs are an inferred behavioural model, because the exact

- **!! R** triggers a short decay envelope on the cutoff of the **upper peaks**
  (the second core of each pair), with a little extra Q.
- **!! L** uses a transient/edge detector on the **lower peaks**, with a smaller
  cutoff shift and a little extra Q. Fast edges produce more depth than slow
  ones.
- At audio rate the envelopes follow the waveform and produce sidebands and
  vocal/bit-crushed textures.

The context menu can change the model to **Cutoff only**, **Q only** or **Off**.
Experiment with all three; the original module is a mystery box here too.

## Context menu

- **2x oversampling** — on by default; off saves CPU.

## Differences from the hardware

- 20 HP original panel and layout; not a copy of the hardware panel.
- Four TPT/ZDF state-variable cores with 2x oversampling, not an analog circuit.
- Q curve, negative resonance, Radiate range, Smile Pass mix and wildcard
  behaviour are inferred and calibrated. They are labelled in the project's development notes.
- Frequency CV tracks exactly 1 V/oct. The hardware is close but not precise.
- The display is a VCV addition: it shows the two LP response curves and the
  four peak positions.
- The wildcard model is a behavioural approximation; the exact original
  destinations are undocumented.
- The module is stereo/dual-mono, not polyphonic. Polyphonic inputs are summed.

## Starting points

- **Mono to stereo:** L input, both LP outputs, Level noon, Q 10:00,
  Radiate L 10:00 and Radiate R 2:00.
- **Ping resonator:** Q 1:00, Level low, a trigger into L, Frequency tuned to
  the note. Radiate both fully counterclockwise for one pitch, or spread for a
  chord.
- **Formant:** Q 1:00–2:00, Frequency around 500 Hz, Radiate L and R high and
  different. Use BP outputs.
- **Acid:** Q 11:00–1:00, Level high, LP output, envelope into Freq 1 CV and
  Level CV.
- **Smile drone:** SP outputs, Q low for a notch or high for peaks, slow LFO
  into Radiate L/R.
- **Stereo crossfade:** LP L and HP R into a mixer; Frequency becomes a
  crossfader between the two sources or spectral regions.
- **Wildcard percussion:** trigger or audio into !! R, Q high, LP output.

## Specifications

- 20 HP.
- 4 filter cores, 12 dB/oct.
- 9 parameters, 10 inputs, 8 outputs.
- 2x oversampling by default.
- No allocation, locking or file I/O on the audio thread.

## Credits

Design and code: Tapefield. Inspired by classic 12 dB/oct state-variable
multimode filters and multi-peak stereo filters. No hardware manufacturer source
code, firmware or panel artwork was used.
