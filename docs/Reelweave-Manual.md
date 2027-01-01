# Reelweave

Reelweave is a stereo tape and microsound instrument. It records into a 2.9-minute reel, divides the reel into up to 300 splices with markers, and plays short looping windows called genes from the selected splice. Genes can be stretched, overlapped, pitched, panned and clocked.

## Panel

- **Top row:** audio in, S.O.S. with its CV input, and audio out.
- **Below it:** the display, with the reel, splice markers, playhead and gene window.
- **Left column:** Gene, Slide and Select, with their amount knobs and CV inputs beside them.
- **Centre:** Speed with its amount knob and CV input, the REC, SPLICE and SHIFT buttons with their gate inputs under them, then Clock and Play.
- **Right column:** Overlap and Wild with their CV inputs, then CV Out and END.

## Controls

### S.O.S. (sound on sound)

A linear crossfade between the live input and the reel.

- Fully counterclockwise: live input only.
- Fully clockwise: reel only. While recording at this setting the splice is fed back at unity and stays exactly as it is.
- With a cable in S.O.S. CV (0–8 V), the knob scales the CV.

### Gene

Sets the length of the playback window, measured in time rather than samples.

- Fully counterclockwise: the whole splice.
- Clockwise: shorter genes, down to about half a millisecond.
- Without a clock, one gene loops at the Slide position. With a clock, each pulse steps to the next gene.
- Gene CV is 0–8 V with a bipolar amount knob.

### Slide

Sets where in the splice the gene starts, and where playback restarts after a Play edge. Moving Slide while a whole splice loops scrubs through it in short crossfaded hops, at the same pitch. Slide CV is 0–8 V with a bipolar amount knob.

### Speed

Playback speed and direction. It changes pitch only; recording always runs at normal speed.

- Centre: stopped.
- About 2:30: unity forward (the default). About 9:30: unity reverse.
- Between the centre and unity: slower, down to about 26 semitones below unity next to the stop.
- Beyond unity: faster, up to an octave above at either end, so full counterclockwise is fast reverse.
- To set an exact speed, right-click the knob and type it: `1` is normal speed, `-1` normal speed backwards, `0.5` half speed, `-12 st` an octave down and `stop` a stopped tape.
- Speed CV is ±4 V for the full sweep, with a bipolar amount knob. The **Options** menu offers a 1 V/oct CV response and a forward-only taper.

### Overlap

Spacing and overlap of genes.

| Position | Result |
|---|---|
| Fully counterclockwise | A short gap before each gene |
| About 8:30 (default) | Seamless looping |
| About 11:00 | Two overlapping copies of the gene; clocked time-stretch is available from here up |
| About 1:00 | Three copies, with random panning |
| About 2:30 and above | Four copies; extra copies are randomly pitched by the chord ratios |

Overlap CV is 0–5 V. The chord ratios default to 2, 3 and 4 (octave, octave and a fifth, two octaves) and can be changed in the **Options** menu; negative ratios play that copy in reverse.

### Select

Chooses the next splice. The splices are spread evenly across the knob and the 0–5 V CV. The bipolar amount knob beside the CV input starts at 100 %; turn it down to keep a sequence within a few splices of the knob, or left of centre to turn it upside down. By default the change happens at the end of the current gene; the **Options** menu can make it immediate. Select always takes priority over SHIFT.

### Wild

How far the tape strays from Slide. What was just played decides where it plays from next, so the same patch takes a different path each time.

- Each new gene starts somewhere between the Slide position and a point further on. At 25 % that is up to a quarter of the splice away; fully clockwise it is anywhere.
- With Gene fully counterclockwise the whole splice loops, and some passes start late: about one in four at 25 %, every pass fully clockwise. A late pass runs on through the join and lasts as long as any other, so the loop stays in time.
- A rising edge at Play restarts from a new place as well.
- An overdub keeps its place: a looping splice does not jump while it is being recorded into.
- At zero, playback always starts at Slide.

The knob starts at 25 %. **Wild CV** is added to it: 10 V covers the whole range, and negative CV pulls it down.

## Buttons

Single presses act on release, except stopping a recording, which acts on press.

- **REC** — start or stop recording into the current splice.
- **SPLICE** — add a marker where the playhead is.
- **SHIFT** — step to the next splice.

Combinations (hold the first, press the second):

| Gesture | Action |
|---|---|
| REC + SPLICE | Record into a new splice at the end of the reel |
| SHIFT + SPLICE | Delete the next marker. Hold both for 3 s to remove every marker and keep the audio |
| SHIFT + REC | Delete the current splice's audio. Hold both for 3 s to clear the whole reel |
| REC + SHIFT | Step the input gain: low, modular, medium, high |
| SPLICE + REC | Enter or leave Reel Mode |

Deletes are locked while recording, while a reel is loading or saving, and while a clock is patched into Play.

## Inputs and outputs

| Jack | Notes |
|---|---|
| In L / In R | Stereo input; the right input copies the left when unpatched. |
| Clock | Arms recording to start and stop on the next pulse, steps genes, and drives time-stretch. |
| Play | Normalled high. High loops; low stops at the end of the gene or splice; a rising edge restarts at the Slide point (further on with Wild). |
| Rec, Splice, Shift | Gate versions of the buttons (1.0/2.5 V thresholds). Splice with SHIFT held deletes the next marker. |
| Out L / Out R | Stereo output. |
| CV Out | 0–8 V. The average energy of the output (about 7.5 V for a full-level sine), or a ramp across each gene. |
| END | 10 V gate at the end of every gene or splice. |

## Recording

- Recording into an empty reel records the live input.
- Recording into an existing splice is time-lag accumulation: the record head loops inside the splice and S.O.S. sets how much of the old material survives. The reel does not grow.
- REC + SPLICE appends a new splice. When the reel is full, recording stops and the display flashes.
- The record source can be forced to input only in the **Options** menu.

## Clock and time-stretch

- With Gene below the full splice, each clock pulse launches the next gene immediately.
- With Overlap below about 11:00, the clock steps through genes in order.
- Above about 11:00, the clock drives time-stretch. Each pulse advances the source by one gene, and the clock period sets the time between genes, so faster clocks compress time and slower clocks stretch it. Speed becomes a pure pitch control. The clock must be between about 18 Hz and one pulse every 3.5 seconds.
- The display shows `STRETCH` and the stretch factor while time-stretch is active.

## Reels, banks and folders

Reelweave reads and writes 48 kHz, 32-bit float stereo WAV files. Splice markers are stored as standard WAV cue points, so they can be edited in most audio editors. Other sample rates and bit depths are converted on load.

**Reel bank.** Loading a WAV from the context menu adds it to a bank of up to 32 reels. Hold SPLICE and press REC to enter Reel Mode: Select browses the bank, and the last slot is **NEW REEL**. Release on a slot to keep it; releasing on NEW REEL creates an empty reel. In Reel Mode, SHIFT + REC deletes the selected reel from the bank. The **Reel bank** menu does the same things by name.

**Patch storage.** By default the active reel is embedded in the patch and its markers and selected splice are restored on load. For large reels, turn off **Embed reel in patch** to store only a file reference. Unsaved bank reels are kept in the patch folder rather than lost.

**Reel folder.** **Reel folder → Use reel folder…** turns a folder into the bank. The folder holds up to 32 reels named `mg1.wav` … `mg9.wav`, `mga.wav` … `mgw.wav`, plus an optional `options.txt`. In folder mode reels are saved back to their files automatically, a deleted reel is kept as a `.deleted` backup, and **Write options.txt** saves the current options to the folder.

## Context menu

The menu uses other words for some controls: Vari-Speed is Speed, Organize is Select and Morph is Overlap.

- **Reel** — load, save as WAV, clear, embed in patch, reel folder, reel bank.
- **Input gain** — Low (−3 dB), Modular (0 dB, default), Medium (+6 dB), High (+12 dB).
- **Seam crossfade** — 1, 2, 4 (default), 8 or 16 ms. Used at loop and splice boundaries and whenever playback jumps: a Play trigger, a new splice, Slide, or a gene making room for another. Shorter keeps attacks sharper, longer is smoother.
- **Options** (each also readable from `options.txt` by its code):

| Option | Code | Choices |
|---|---|---|
| Vari-Speed response | `vsop` | classic bidirectional; bidirectional with 1 V/oct CV; forward only with 1 V/oct CV |
| Record source | `inop` | sound-on-sound mix; input only |
| Right input | `pmin` | audio; play-position modulation (with the left input unpatched) |
| Organize timing | `omod` | end of gene; immediate |
| Gene window | `gnsm` | classic; smooth |
| Record buttons | `rsop` | REC = current splice; REC = new splice |
| Play input | `pmod` | gate; momentary; trigger loop |
| Clock function | `ckop` | Morph decides; gene shift only; time-stretch only |
| CV out | `cvop` | envelope; gene ramp |
| Chord ratios | `mcr1`–`mcr3` | ratio for the second to fourth gene copies |

**After a split, keep playing the left part** chooses which half of a splice keeps playing after a new marker splits it.
