# Wobbleweave

Wobbleweave is a chaotic random-voltage and audio system. A clock, a sample-and-hold, a two-pole lag, two oscillators, a phase-locked loop and a gate generator all feed each other, so its eight outputs are related rather than independent.

## How it works

```text
Speed knob + Speed CV ──> clock control ──> internal clock ──> Int Clk out
                               │                 │
                               │                 └─> S&H clock (unless Ext Clk is patched)
                               └─> Smooth lag cutoff

Wobble oscillator ──(sampled)──> S&H <── S&H In (or the S&H's own output)
                                  │         Spread sets the mix
                                  ├─> Stepped
                                  └─> lag ──> Smooth ──> Smooth oscillator
                                                          │
                       Wobble oscillator <── phase-locked ┘
                       its loop voltage ──> Wobble CV
```

- **Stepped** is the sample-and-hold output. The S&H samples the Wobble oscillator, so the "random" source is itself chaotic and depends on everything else in the module.
- **Smooth** is Stepped through a two-pole low-pass. Its cutoff follows the same clock control as the internal clock, so fast clocks give fast lag.
- **Wobble CV** is the control voltage of a phase-locked loop that keeps the Wobble oscillator chasing the Smooth oscillator. Every Stepped edge knocks the loop out of lock, so the CV rings and overshoots before settling.
- Each instance has its own random seed, so two copies never play the same sequence. **Reseed randomness** in the context menu picks a new one.

## Controls

- **Spread** sets how far each new sample can jump from the last. Fully clockwise, each sample is taken from the internal source over the whole 0–10 V range. Counterclockwise, the new sample is pulled towards the previous one, so values cluster and drift. With **S&H In** patched, Spread instead crossfades between the external signal (counterclockwise) and the internal source (clockwise).
- **Wobble** sets the loop time of the phase-locked loop, from about 20 ms to 1 s. Counterclockwise is fast, chirpy and ringing. Clockwise is slow and heavily damped, so Wobble CV lags behind Smooth.
- **Speed** sets the internal clock from about one pulse a minute to about 40 Hz. It also sets the lag time of Smooth.
- **Wild** sets how hard Wobble CV pulls on the internal clock that drives it. At the start of each cycle a high Wobble CV shortens the cycle and a low one lengthens it, so time bunches up and hesitates. Fully clockwise, cycles run from about half to twice their set length and sometimes beyond. At zero the clock is perfectly regular. Smooth's lag follows the same bent clock. The knob starts at 25 %. **Wild CV** is added to it: 10 V covers the whole range, and negative CV pulls it down.
- **Speed CV** and **AMT** add to Speed. The input is unipolar (0–8 V) and is normalled to +8 V, so with nothing patched AMT alone can push the clock up to about 200 Hz.
- **Sample** button: press to take a sample at once; keep it held to freeze the S&H and Burst. The internal clock keeps running.

## Inputs

- **S&H In** — external signal for the S&H (±10 V, audio allowed).
- **Steer** — CV or audio (±10 V). It shifts the Smooth oscillator's pitch and nudges Wobble CV up or down. Its zero crossings also enter the phase detector and the ring modulator, so audio at Steer drags the loop around and roughens Ring.
- **Speed CV** and **Wild CV** — see above.
- **Ext Clk** — clocks the S&H only. Rising edges above 1 V count, with hysteresis down to 0.4 V. The internal clock and Burst are unaffected.

## Outputs

| Output | Range | What it is |
|---|---|---|
| Stepped | 0–10 V | Sample-and-hold |
| Smooth | 0–10 V | Lagged Stepped |
| Wobble CV | 0–10 V | Loop voltage of the phase-locked oscillator |
| Burst | 0/10 V | Gate trains synced to the internal clock |
| Int Clk | 0/10 V | Internal clock, 50 % duty |
| Smooth (audio) | ±5 V | Asymmetric ramp from the Smooth oscillator |
| Wobble (audio) | ±5 V | Square from the phase-locked oscillator |
| Ring | ±5 V | XOR of both squares and the Steer comparator |

The audio outputs are band-limited on every hard edge.

## Context menu

- **Wobble loop detector** — *Phase-frequency* (default) always relocks. *XOR* is wilder and can stall at extreme settings; moving a control or pressing Sample wakes it.
- **S&H internal source** — sample the Wobble oscillator (default) or the Smooth oscillator.
- **Burst rule** — *Wobble above Smooth* opens the gate train while Wobble CV is above Smooth. *Random runs* starts and ends runs at random, with longer runs at higher Stepped voltages.
- **Reseed randomness**.

## Notes

- For a steady master clock, set Wild to zero. With **Ext Clk** patched the S&H follows the external clock, while Wild still bends Int Clk, Burst and the lag.
- Slow clocks expose a slight hold leak of a few millivolts per second, including while frozen.
- At fast clock rates every CV output turns into a noisy audio-rate signal.
- The panel LEDs show the S&H clock, the internal clock, Burst and the Stepped level. The display traces Stepped (yellow), Smooth (teal) and Wobble CV (orange).
