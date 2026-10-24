# Tapefield playground patches

## Reelweave

Open `Reelweave-Playground.vcv` in VCV Rack 2.

## First steps

1. Select your audio device in the **Audio 2** module.
2. Press **REC** on Reelweave and let the sequenced texture record for a few seconds.
3. Press **REC** again to stop.
4. Turn **SOS** clockwise to hear the recorded loop.
5. Try **VARI-SPEED**, **GENE**, **SLIDE**, **MORPH** and **ORGANIZE**.

## What is patched

The source is deliberately more complex than a single oscillator:

- `SEQ3` drives two VCOs with a melody and a shifting harmony line.
- One VCO is a sine, the other is a saw.
- `Noise` adds a third, gated texture layer.
- The VCO mix goes through a resonant `VCF`.
- `ADSR` gates both the filter cutoff and the two VCA channels.
- The filtered VCO layer and the gated noise layer are mixed and fed into Reelweave.
- `LFO 1` is the master 2 Hz clock for `SEQ3` and Reelweave.
- `LFO 2` slowly moves Reelweave's **SLIDE** CV.
- Reelweave stereo outputs feed **Audio 2** and **Scope**.

## Things to try

- **Classic loop:** Gene full counterclockwise, Morph around 8:30, Vari-Speed at 2:30, SOS fully clockwise.
- **Reverse tape:** move Vari-Speed to 9:30 for unity reverse; further counterclockwise plays faster in reverse.
- **Grain cloud:** raise Gene and Morph.
- **Clocked time-stretch:** raise Gene, set Morph above 11:00, and let LFO 1 clock Reelweave. The display should show `STRETCH`.
- **Splices:** press SPLICE a few times while the loop plays, then turn ORGANIZE.
- **Reel Mode:** hold SPLICE and press REC. Turn ORGANIZE to browse the bank. Load WAVs from the right-click menu to fill it.
- **Different source:** turn the VCF cutoff and resonance, change the ADSR decay/release, or adjust the two mixer levels.

## Notes

- Reelweave starts empty; the synth/filter/noise chain is the live source.
- The clock is also patched to Reelweave, so it will quantize recording and drive gene-shift/time-stretch when Gene-Size is below full.
- The bank is a set of WAV file references. Save a recorded reel as WAV to give it a permanent bank slot.


## Plexweave

`Plexweave-Playground.vcv` uses the same two-VCO/noise/filter/ADSR source chain, but feeds it into Plexweave instead of Reelweave. The slow LFO is patched to Plexweave's Size CV.

Suggested starting points:

- **Dense space:** Weave low, Size around noon, Decay 1:00–2:00, Diffuse 10:00.
- **Clustered echo:** raise Weave toward 2:00 and lower Diffuse.
- **Dub repeat:** Weave fully clockwise, Decay around 1:00, and clock the Send gate from a rhythmic source.
- **Stereo motion:** raise Link, set Skew to inverse (yellow), and modulate Size or Weave.


## Wobbleweave

`Wobbleweave-Playground.vcv` is a self-playing patch with Wobbleweave, a VCO, VCF, ADSR, VCA, Audio 2, and Scope. Stepped drives pitch, Smooth opens the filter, Wobble CV adds FM, and the internal clock gates the ADSR. The three audio outputs are displayed on the Scope.


## Mimeoweave

`Mimeoweave-Playground.vcv` feeds a VCO through Mimeoweave, modulates Rate CV with an LFO, and monitors the stereo outputs on Audio 2 and a Scope. Start with Zone 3–4, Repeats around 10:00, Smear low and Color at 3:00.

## Spectraweave

`Spectraweave-Playground.vcv` runs both sides in SAO with Follow on. Two LFOs move Side A's Slide and Focus, and one clocks the array. Side A's Odd/Even outputs go to Audio 2; both sides' harmonic outputs are on the Scope. Start with Partials at 1 and Focus at noon, then sweep Slide and try the array slots.

Things to try:

- Hold **SHIFT A** and press **MODE A** in SAM to capture a new array from a patched source.
- Hold **SHIFT A** and press **SHIFT B** to change Side A's array slot.
- Press **FOLLOW** again for Sync, or turn it off and tune Side B independently.
- Turn Partials down and patch an envelope into Partials CV for a timbral VCA.
- Switch a side to Noise or Chaos and try Low Frequency (Shift + Mode).
- Hold **SHIFT** for two seconds in SAO to switch between Linear and Planar array modulation.

## Quadfilterweave

`Quadfilterweave-Playground.vcv` feeds a VCO into the left input and takes both LP outputs to Audio 2 and the Scope. A slow LFO moves Freq 1; another LFO gates the Level VCA and moves Radiate L (with Radiate R following it, scaled by its own attenuverter). The mono source becomes stereo because Radiate L and Radiate R are set differently.

Things to try:

- Start with Q around 10:00 and sweep Frequency. Radiate L/R spread the four peaks.
- Turn Q up to 11:00 or higher and patch a trigger into the input for pings.
- Use the BP or HP outputs instead of LP.
- Patch an envelope into Freq 1 CV and Level CV for acid lines.
- Try the Smile Pass outputs; they are stereo-only and are not summed into a mono output.
- Patch a trigger or audio into **!! R** for cutoff accents; try **!! L** for subtler transients.
- Right-click to switch the wildcard model or turn off 2x oversampling.

## Jumbleweave

`Jumbleweave-Playground.vcv` patches three VCOs and three LFOs into the six inputs, takes Outputs 1 and 2 to Audio 2 and Outputs 1–4 to the Scope, and modulates Rotate and Radiate with two more LFOs. Rotate is at 12:00, Radiate around 10:00.

Things to try:

- Turn Rotate slowly; each step changes which input reaches each output.
- Turn Radiate up to blend neighbouring inputs into each output.
- Patch one input only and scan Rotate to hear 1:6 distribution.
- Patch all six inputs, turn Radiate up, and take one output for 6:1 funneling.
- Modulate Rotate from a sequencer to step through exact routings.
- Set Rotate fully clockwise to turn all outputs off, then use Rotate CV as a scanning VCA.
- Use gates or clocks instead of audio/CV to recombine trigger patterns.

## AllNew-PhysicalModel-Test

`AllNew-PhysicalModel-Test.vcv` runs the four tape/texture modules together.

Signal setup:

- **dbRackSequencer PXY** is the Cartesian note/grid sequencer.
- **LFO 1** advances X and gates the physical-model synth.
- **LFO 2** advances Y at a slower rate.
- **PXY CV → Quantizer → Audible Instruments Elements pitch**.
- **Elements** is the physical-modelling source. Its stereo outputs feed the dry path and all three effects in parallel.

Mixer channel map — **Befaco STMix**, four stereo pairs (eight audio channels):

1. Elements dry
2. Reelweave
3. Plexweave
4. Mimeoweave

Use the STMix gain knobs to blend or isolate each pair. The stereo mix feeds **Audio 2** and a **Scope**.

Modulation:

- Wobbleweave **Stepped** → Reelweave Gene CV
- Wobbleweave **Smooth** → Plexweave Size CV
- Wobbleweave **Wobble CV** → Mimeoweave Rate CV
- Wobbleweave **Clock** → Reelweave Clock

Reelweave starts empty. Press **REC** to capture the Elements phrase, then adjust SOS, Gene, Vari-Speed, and Morph. Plexweave and Mimeoweave are immediately active.
