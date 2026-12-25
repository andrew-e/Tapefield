# Quadfilterweave

Quadfilterweave is a four-core stereo multimode filter. Four 12 dB/oct
state-variable cores form two stereo pairs with a shared Frequency and
Resonance. Each pair's two peaks can be spread apart independently. A
pre-filter VCA, negative resonance and two accent inputs complete it.

## Signal flow

```text
L in ──> Level VCA ──> left pair:  core 0 (lower peak), core 1 (upper peak)
R in ──> Level VCA ──> right pair: core 2 (lower peak), core 3 (upper peak)
(R is normalled to L)

Frequency + CVs  ──> shared centre frequency
Spread L / R     ──> moves each pair's peaks apart around the centre
Resonance + CV   ──> shared resonance, including negative resonance
Accent A / B     ──> lower / upper peak of both pairs

Each core: 12 dB/oct state-variable filter ──> LP, BP, HP, PK
Each output = the average of its pair's two cores
```

## Pairs and stereo

- Cores 0 and 1 are the **left pair**, cores 2 and 3 the **right pair**.
- Each pair's two peaks sit symmetrically around **Frequency**. **Spread L**
  moves the left pair apart and **Spread R** the right pair, up to two octaves
  either side of the centre. Fully counterclockwise, the two peaks coincide.
- The **R input is normalled to L**, so a mono source feeds both pairs.
- If only the **left** LP, BP or HP output is patched, it carries the average of
  all four cores. Patch the right output of the same type to split the pairs.
- The **PK** (peak pass) outputs are always one pair each.

For mono to stereo, patch a mono source into **L**, take the left and right
outputs of one type and set Spread L and Spread R differently. With equal
Spread settings and a mono input, the two outputs are identical.

## Controls

| Control | What it does |
|---|---|
| Level | Pre-filter VCA, exponential. Fully counterclockwise is closed, about 3:00 is unity (0 dB) and fully clockwise is +7 dB, which drives the input stage. With Level CV patched, 0–8 V sets the level and the knob scales it. |
| Frequency | Centre frequency of all four cores, 20 Hz to 20 kHz |
| Resonance | Zero resonance at **9:00**. Clockwise raises and narrows the peaks up to Q 50; they ring but never self-oscillate. Counterclockwise of 9:00 is **negative resonance**: the band around each peak is attenuated instead |
| Spread L / R | Spread of each pair, 0 to ±2 octaves |
| Freq 1 CV + F1 | Frequency CV through a bipolar CV amount; full amount is 1 V/oct |
| Freq 2 CV | Frequency CV at exactly 1 V/oct |
| Res CV + RES | Resonance CV through a bipolar CV amount |
| SL CV + SL, SR CV + SR | Spread CVs through bipolar CV amounts. When the Spread R CV jack is unpatched it receives the Spread L CV, so one source moves both sides with independent depth and polarity |
| Accent A / B | Accent inputs (see below) |
| Wild + CV | Lets the peaks leave the knobs (see below) |

The tooltips show Level in dB, Resonance as Q (or "negative"), and Spread in
octaves.

## Outputs

| Output | What it is |
|---|---|
| LP L / R | 12 dB/oct low pass |
| BP L / R | 12 dB/oct band pass |
| HP L / R | 12 dB/oct high pass |
| PK L / R | Peak pass: the input with the resonant peaks added |

**Peak pass** is the full-range input with each core's band-pass added in
proportion to the resonance. Near each peak the gain equals that peak's Q:
once Resonance is a little past 9:00 the peaks stand out of an otherwise flat response; at zero
resonance there is a gentle dip; at negative resonance there are deep, wide
dips. Because the rest of the spectrum passes, it stays full as Frequency moves,
which suits pads and drones.

The outputs saturate softly above about 6 V and approach 10 V.

## Resonance

Resonance is shared by all four cores. Louder signals ring a little less than
quiet ones, which keeps high-resonance settings usable with hot inputs. For
pings, patch a trigger into an input, raise Resonance to 11:00 or more and tune
Frequency; Spread splits the ping into four pitches.

## Level VCA

The VCA is before the filters, so closing it lets the resonant peaks ring out
rather than cutting them off. This makes the module a low-pass-gate-like voice
or a resonator.

## Accents

**Accent A** acts on the lower peak of each pair (cores 0 and 2) and
**Accent B** on the upper peak (cores 1 and 3). Each input turns on above
1.5 V and off below 1.0 V. In the default model, **Switch, ping and sweep**:

- while the input is high, its peaks jump up half an octave and gain resonance;
- each rising edge pings its peaks with a short impulse; and
- each rising edge starts a sweep that lifts its peaks by up to an octave and
  decays over about 150 ms.

At audio rate the switching produces sidebands and gritty, vocal tones. The menu
offers **Sweep only**, **Switch only** and **Off**.

## Wild

Wild lets the four peaks leave the positions the knobs give them.

- Each rising edge at **Accent A** or **Accent B** throws its two peaks somewhere
  new, chosen by what is ringing at that moment.
- With neither accent patched (or with the accents turned off in the menu),
  strong hits in the audio do the throwing, lower and upper peaks in turn.
- Between throws the peaks drift towards the energy in the sound, push each
  other apart when they get close, and slowly return to the knobs.

A peak can stray up to about three octaves at full Wild and under an octave at
25 %. The display shows where the peaks are. At zero they sit exactly where the
knobs put them, so set Wild to zero for tuned pings and exact 1 V/oct tracking.

The knob starts at 25 %. **Wild CV** is added to it: 10 V covers the whole range, and negative CV pulls it down.

## Context menu

- **Accent inputs** — Switch, ping and sweep (default); Sweep only; Switch only;
  Off.
- **Oversampling** — Off, 2x (default) or 4x. The filters, drive and output
  saturation all run oversampled, with halfband resampling that stays within
  0.5 dB up to 18 kHz.

## Notes and limitations

- The cores are TPT (zero-delay feedback) state-variable filters; the resonance
  law, level law and accent behaviour are calibrated choices listed in
  `dev/calibration.md`.
- Frequency CV tracks exactly 1 V/oct with Wild at zero.
- The display shows the two pairs' low-pass responses and the four peak
  positions.
- Polyphonic cables: the audio inputs sum their channels; CV and accent inputs
  use the first channel.
- When the module is bypassed, L passes to LP L and R to LP R.

## Starting points

- **Mono to stereo:** L input, both LP outputs, Level at unity, Resonance 10:00,
  Spread L 10:00 and Spread R 2:00.
- **Ping resonator:** Resonance 1:00, Level low, a trigger into L, Frequency
  tuned to the note, Wild at zero. Spread both fully counterclockwise for one pitch, or apart
  for a chord.
- **Formant:** Resonance 1:00–2:00, Frequency around 500 Hz, both Spreads high
  and different, BP outputs.
- **Acid:** Resonance 11:00–1:00, Level high, LP output, an envelope into Freq 1
  CV and Level CV.
- **Peak drone:** PK outputs, Resonance high, a slow LFO into SL CV.
- **Stereo crossfade:** LP L and HP R into a mixer; Frequency crossfades between
  the two.
- **Accent percussion:** a trigger or audio into Accent B, Resonance high, LP
  output.

## Specifications

- 20 HP.
- 4 filter cores, 12 dB/oct.
- 10 parameters, 11 inputs, 8 outputs.
- 2x oversampling by default (about 3–4% of one 48 kHz core).
- No allocation, locking or file access on the audio thread.
