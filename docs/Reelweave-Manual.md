# Reelweave

Reelweave is a stereo tape and microsound processor for VCV Rack. It records into a fixed reel buffer, divides the reel into splices with cue markers, and plays genes inside the selected splice.

## Controls

### SOS

Crossfades between the live input and the recorded loop.

- Fully counterclockwise: live input only.
- Fully clockwise: loop only.
- With a cable patched to SOS CV, the SOS knob acts as an attenuator for the CV.

### Gene-Size

Sets the playback window inside the current splice.

- Fully counterclockwise: the whole splice.
- Clockwise: shorter windows, down to very short grains.
- The Gene CV input is bipolar and its amount knob is an attenuverter.

### Vari-Speed

Sets playback speed and direction.

- Center: stopped.
- Clockwise: forward, reaching about one octave up.
- Counterclockwise: reverse, reaching about 26 semitones down. Unity reverse is near 9:30; turning further counterclockwise slows the reverse playback further.
- Unity forward is near the 2:30 position; unity reverse is near 9:30.
- The CV input accepts bipolar modulation and has an attenuverter.
- The right-click menu exposes a loop/splice crossfade control (2, 4, 8, or 12 ms) for A/B testing.

### Morph

Controls gene spacing, overlap, and the number of active gene voices.

- Low settings: a gap between genes.
- Around 8:30: seamless single-voice looping.
- Higher settings: two, three, then four overlapping genes, with panning and upward pitch ratios.
- Above the time-stretch threshold, the clock input launches clocked grains.

### Slide

Offsets the gene window and playback start point inside the splice. Moving Slide scrubs the source material.

### Organize

Selects the next splice. The change is applied at the end of the current gene or splice. Organize has priority over Shift.

### Buttons

- **REC**: record into the current splice, or stop recording.
- **SPLICE**: add a splice marker at the playhead.
- **SHIFT**: increment the queued splice.

Combinations:

- **REC + SPLICE**: record into a new splice at the end of the reel.
- **SHIFT + SPLICE**: short press deletes the next splice marker. Hold both for 3 seconds to remove all markers while keeping the audio.
- **SHIFT + REC**: short press deletes the current splice's audio. Hold both for 3 seconds to clear the entire reel.
- **REC + SHIFT**: step through the four input gain stages (low, modular, medium, high).
- **SPLICE + REC**: enter or leave Reel Mode.
- **SHIFT + REC in Reel Mode**: delete the selected reel from the bank.

## Inputs and outputs

- Audio In L/R: stereo input. The right input normals to the left.
- SOS CV, Gene CV, Vari-Speed CV, Morph CV, Slide CV, Organize CV.
- Clock: record quantization and clocked gene playback.
- Play: gate high loops; gate low stops at the end of the gene/splice.
- Rec, Splice, Shift: gate equivalents of the panel buttons.
- Audio Out L/R: stereo output.
- CV Out: envelope follower, 0–8 V.
- EOSG Out: 10 V gate at the end of a gene or splice.

## Recording

- Starting from an empty reel, a normal REC press records live input.
- Recording into a new splice appends a new region and marker.
- Recording into an existing splice performs time-lag accumulation: the record head wraps inside the splice and does not extend the reel.
- The SOS control sets the record source mix. The right-click menu can force input-only recording.

## Reel Mode and the 32-slot bank

Hold **SPLICE**, then press **REC**, to enter Reel Mode. The display switches to a bank browser. **ORGANIZE** and its CV select slots 1-32; the final slot is **NEW REEL**.

- Release the combination on a slot to load it.
- Releasing on **NEW REEL** creates a new empty reel slot.
- Hold **SHIFT**, then press **REC**, to delete the selected reel from the bank.
- The right-click **Reel bank** menu can jump to a slot, create a new slot, or delete the current slot.

Loading a WAV from the context menu adds it to the bank. Bank slots are file references; use **Save reel as WAV** to give a recorded reel a permanent bank entry. The active reel is embedded in the patch according to the **Embed reel in patch** setting.

## Reel files

Reelweave imports and exports 48 kHz, 32-bit float, stereo WAV files. Splice markers are written as standard WAV cue points and can be edited in Reaper or other software.

By default the current reel is embedded in the VCV patch. For large reels, disable **Embed reel in patch** in the context menu to store only a file reference.

## Clock behavior

- With Gene-Size smaller than the whole splice, clock pulses launch a new gene.
- Below the Morph time-stretch threshold, clock pulses step through genes in chronological order.
- Above the threshold, clock pulses drive clock-synchronous time-stretch/compression:
  - the clock period sets the output time between grains;
  - each clock advances the source by one Gene window;
  - Vari-Speed changes pitch independently of the stretch amount;
  - faster clocks compress time, slower clocks stretch it;
  - the clock period is clamped to the hardware range of roughly 18 Hz to one pulse every 3.5 seconds.
- The display shows `STRETCH` and the current stretch factor while this mode is active.

## Design notes

The module is an original interpretation of publicly documented tape and microsound techniques. It does not use manufacturer firmware or panel artwork. Control tapers are approximations because the hardware's exact curves are not public.
