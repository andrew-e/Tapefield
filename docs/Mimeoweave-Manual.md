# Mimeoweave

Mimeoweave is a stereo repeater built on one long delay memory. Eight nested Zones set the range of repeat times, and the Rate control moves within the selected Zone. The feedback path carries a morphing Color filter and a stereo Smear diffuser. Hold, Flip, Skew and Ping Pong reshape the stereo repeats, and a Tempo input locks Rate to musical divisions of a clock.

## Controls

- **Mix** — equal-power dry/wet balance. When Mix CV is patched, the Mix knob becomes the attenuator for that CV.
- **Repeats** — feedback. Low settings give a single repeat. Unity feedback is around 2:00; beyond that the repeats grow into self-oscillation, held in check by a linked limiter and soft saturation. Below that point they always die away, whatever Color and Smear are doing; a strong Color may move the point a little further up.
- **Smear** — stereo allpass diffusion after the Color filter. Low settings soften the repeats; high settings blur them into a reverb-like wash. Smear reaches the output at any Repeats setting and is fed back into the loop as it approaches maximum.
- **Zone** — one of eight repeat-time ranges, each an equal eighth of the knob travel. Zone changes crossfade between two read heads, so they never glide in pitch.
- **Color** — morphing filter and saturation in the feedback path. Fully counterclockwise is dark, saturated and slightly wobbly. The middle has a slightly resonant low-pass and a warm bump. Around 3:00 the loop is clean and neutral. Fully clockwise is bright and gritty. Every pass goes through the filter again, so the colour deepens as the repeats fade, and with Repeats past 2:00 it decides which pitch the self-oscillation settles on.
- **Rate** — repeat time within the Zone. Clockwise is shorter. Turning Rate by hand moves the read head with a little inertia, so it produces Doppler pitch bends like a tape delay.
- **Hold** — freezes the memory. No new audio is written and the repeats stop decaying. While holding, Rate sets the loop length and Repeats moves the loop's start further back in time. Zone, Color and Smear stay playable.
- **Flip** — reverses playback. In Zones 2–7, two crossfaded reverse heads play backwards at the current repeat time. In Zones 0 and 1, playback flips in very short blocks for a fast-reversal grain effect.
- **Skew** — short press toggles Skew. While Skew is on, turning Rate moves the left and right repeat times apart from the point where Skew was engaged. Turning Skew off keeps the offset until Rate is reset by engaging Skew again. Hold Skew for half a second to toggle Ping Pong; the Skew light flashes while Ping Pong is on.
- **Wild** — how often a repeat is misheard. At the end of a repeat the echo may come back at another multiple of the repeat time (¼, ½, ⅔, ¾, 1¼ or 1½), with the same crossfade as a Zone change. What the repeat sounds like decides whether it happens and which multiple it takes, separately for left and right. At 25 % most repeats stay in time and a stray one soon returns; fully clockwise the pattern rarely settles. Repeats shorter than 20 ms are heard as a pitch and are left alone, and so is whatever Hold is holding. At zero the repeats are always in time. The knob starts at 25 %. **Wild CV** is added to it: 10 V covers the whole range, and negative CV pulls it down.
- **Zone, Color and Rate CV amount** — attenuverters for the CV inputs beside them. Every CV and gate input sits next to the control it moves.

## Zones

| Zone | Repeat time |
|---|---|
| 0 | 1.3–20.4 ms |
| 1 | 20.4–81.6 ms |
| 2 | 81.6–326.5 ms |
| 3 | 163.3–653.1 ms |
| 4 | 326.5 ms–1.306 s |
| 5 | 653.1 ms–2.612 s |
| 6 | 1.306–5.225 s |
| 7 | 2.612–41.8 s |

Every Zone reads the same memory, so material heard in a short Zone can come back later in a longer one. Zone 0 is comb-filter and Karplus–Strong territory; Zones 3–5 are the usual echo range; Zone 7 recalls sound from tens of seconds ago.

## Inputs and outputs

| Jack | Range | Notes |
|---|---|---|
| In L / In R | audio | Either input alone is copied to both sides. |
| Mix CV | 0–8 V | Scaled by the Mix knob. |
| Repeats CV, Smear CV | 0–5 V | Added to the knob. |
| Zone CV, Color CV, Rate CV | 0–5 V | Scaled by their attenuverters and added to the knob. |
| Doppler | ±3 V | Direct pitch-bend of the read heads; not attenuated. |
| Wild CV | 0–10 V | Added to the knob. |
| Hold, Flip | gate | A rising edge toggles the function. |
| Tempo | clock | Rising edges above 2.5 V. |
| Out L / Out R | audio | Soft-clipped above about ±8 V. |
| Rate Out | 0/8 V | A 12 ms trigger at the repeat rate. With Skew on, it carries both channels' rates. |

## Tempo

A clock at Tempo with a period between 20 ms and 4.1 s locks Rate to divisions of the clock:

`x2, x1¾, x1⅔, x1½, x1⅓, x1¼, 1/1, /1¼, /1⅓, /1½, /1⅔, /1¾, /2`

1/1 sits at about 12:30 on the Rate knob. The Zone picks the octave, so a slow Zone plays long multiples of the clock and a short Zone plays fast subdivisions. Tempo changes crossfade rather than glide. If the clock stops, the last tempo stays locked until Rate is moved by a step. With Skew on, the left and right channels move to different divisions.

## Doppler

The Doppler input bends the read heads directly. In Zones 1–7 it changes the repeat time linearly, by up to about ±10 %. In Zone 0 it tracks 1 V/oct, so a sequencer can play the comb-filter pitch; a context-menu option extends this to Zone 1. With Skew on, the right channel bends the opposite way outside the 1 V/oct Zones. Doppler is not affected by Tempo.

## Context menu

- **Input gain** — −3 dB, Unity (default), +3 dB or +6 dB.
- **Ping Pong** — the same as holding Skew. A mono sum of the input enters the left channel and the feedback crosses sides.
- **Swap feedback L/R** — crosses the feedback without the mono input sum.
- **Doppler CV 1 V/oct in Zone 1 too**.
- **Noise floor** — Quiet (−96 dB, default), Vintage (−84 dB) or Off. A small noise floor gives long Holds and high Repeats something to grow from.
- **Zone/tempo crossfade** — 5 ms, 20 ms (default) or 50 ms.

## Notes

- Repeats, Color and Smear interact: Color shapes the sound on every pass, so a dark Color with high Repeats keeps getting darker.
- In the shortest Zones the Rate output is effectively an audio-rate pulse.
- The display shows the current Zone, the left channel's repeat time and the Hold state. Its frame flashes while Ping Pong is on.
