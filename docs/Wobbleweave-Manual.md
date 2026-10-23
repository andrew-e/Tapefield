# Wobbleweave


The module is a complete system: clock, sample-and-hold, two lag/PLL stages, two audio oscillators, and a random gate burst generator. Everything interacts.

## Sections

### Audio

- **Smooth VCO** — Sharktooth-style audio-rate waveform. Frequency follows Ego/Id, Speed/Chaos, Influence, and the Ego input.
- **Ring Mod** — digital pulse ring-mod product of the Smooth and Woggle VCOs, with Influence audio added.
- **Woggle VCO** — square-wave audio-rate oscillator controlled by the Woggle state and related parameters.

### CV

- **Stepped** — sample-and-hold output. A new value appears on each S&H clock. 0–10 V.
- **Smooth** — Stepped through a lag/slew processor. 0–10 V.
- **Woggle CV** — a damped loop that chases Smooth/Stepped and overshoots at transitions. 0–10 V.

### Clock

- **Burst** — random gate output, clocked by the master clock and steered by the CV state.
- **Clock** — internal master clock. It continues independently of External Clock.

## Controls

- **Ego/Id** — with nothing patched at Ego, sets the range of probable S&H values. With Ego patched, crossfades between the external signal and the internal noise field. Counterclockwise is external/narrow; clockwise is internal/full.
- **Ego input** — external CV or audio injected into the sample-and-hold.
- **Influence** — CV/audio input that modulates the audio VCOs, feeds the ring modulator, and level-shifts the Woggle CV. With Ego external and Ego/Id low, audio at Influence produces a rough pitch-to-CV response.
- **Woggle** — damping/lock time of the Woggle loop. Counterclockwise is fast and chirpy; clockwise is slow and smooth.
- **Speed CV** — unipolar CV for the internal clock and Smooth lag. Normalled to +8 V.
- **Speed CV amount** — unipolar attenuator for the Speed CV input.
- **Speed/Chaos** — sets the internal clock rate and Smooth CV lag time. Counterclockwise is slow and smooth; clockwise is fast and jittery.
- **External Clock** — clocks the S&H independently of the master clock.
- **Disturb** — press to take a sample; hold to freeze the S&H and Burst. The master clock keeps running.

## Ranges

- Internal clock: roughly one pulse per 75 seconds to about 200 Hz with Speed CV.
- CV outputs: 0–10 V.
- Audio outputs: 10 Vpp.
- External clock: rising edges above about 1 V.
- Ego/Influence: 0–10 V, audio allowed.

## Notes

- Stepped is the source; Smooth is lagged Stepped; Woggle is a damped PLL-like chase of Smooth/Stepped. They are correlated, not independent random sources.
- Slow clock rates expose S&H droop. Fast rates turn the CV/gate outputs into noisy audio-rate signals.
- At extreme settings the system can lock up; changing a control or pressing Disturb wakes it.
- The display shows Stepped (yellow), Smooth (teal), and Woggle (orange), plus clock rate, sample/hold state, and burst activity.
