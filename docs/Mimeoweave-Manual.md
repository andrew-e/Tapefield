# Mimeoweave


It combines a long nested delay memory, eight time zones, a morphing feedback filter, stereo diffusion, reverse playback, non-destructive hold, skew, and tempo-synced rate changes.

## Controls

- **Mix** — dry/wet. When Mix CV is patched, the panel control acts as a CV attenuator.
- **Repeats** — feedback from a single repeat to self-oscillation.
- **Halo** — diffusion and stereo smear in the feedback path.
- **Zone** — selects one of eight nested delay ranges.
- **Color** — morphing feedback-filter network. Neutral is around 3:00.
- **Rate** — repeat time inside the selected Zone. Free Rate produces Doppler; tempo-synced Rate changes are crossfaded without pitch sliding.
- **Hold** — freezes the buffer non-destructively. Repeats scans the start point of the held region.
- **Flip** — reverses playback. In Zones 0–1 it uses 70-sample block reversal for “total protonic reversal.”
- **Skew** — short press toggles L/R rate offset. Hold for Ping Pong (unskewed) or Swap (skewed). The context menu also exposes Ping Pong and Swap.

## Zones

| Zone | Delay range |
|---|---|
| 0 | 1.3–20.4 ms |
| 1 | 20.4–81.6 ms |
| 2 | 81.6–326.5 ms |
| 3 | 163.3–653.1 ms |
| 4 | 326.5 ms–1.306 s |
| 5 | 653.1 ms–2.612 s |
| 6 | 1.306–5.225 s |
| 7 | 2.612–41.796 s |

Zones are nested into one long memory. Material played in a short Zone can reappear later in a longer Zone.

## Inputs and outputs

Inputs: L/Mono, R, Mix CV, Repeats CV, Halo CV, Zone CV, Color CV, Rate CV, microRate, Hold gate, Flip gate, Tempo clock.

Outputs: L, R, Rate pulse (OR of both channel rates).

## Tempo

Tempo quantizes Rate to musical divisions/multiples. The available values are:

`x2, x1¾, x1⅔, x1½, x1⅓, x1¼, 1/1, /1¼, /1⅓, /1½, /1⅔, /1¾, /2`

Zones transpose these by powers of two. Tempo changes use a crossfade, not a delay-time sweep.

## microRate

microRate is a dedicated Doppler input. It is linear in Zones 1–7 and 1 V/oct in Zone 0. It is not affected by Tempo. With Skew on, the right channel is inverted outside Zone 0.

## Input gain

Right-click and choose **Input gain** for −3 dB, Unity, +3 dB, or +6 dB. Unity is the default.

## Notes

- Repeats, Color, and Halo interact; Color filters the Halo and the feedback path, and Halo is injected back into the delay.
- Hold is non-destructive: no audio enters or leaves the buffer while held, but Zone, Rate, Color, and Halo remain playable.
- Rate output can stay high in the shortest Zones, like the hardware.
- The model is behavioral. Exact filter coefficients, diffusion delays, and feedback compression are original approximations.
