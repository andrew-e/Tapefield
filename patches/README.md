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

## Quadfilterweave

`Quadfilterweave-Playground.vcv` feeds a VCO into the left input and takes both LP outputs to Audio 2 and the Scope. A slow LFO moves Freq 1; another LFO gates the Level VCA and moves Spread L (with Spread R following it, scaled by its own CV amount). The mono source becomes stereo because Spread L and Spread R are set differently.

Things to try:

- Start with Resonance around 10:00 and sweep Frequency. Spread L/R move the four peaks apart.
- Turn Resonance up to 11:00 or higher and patch a trigger into the input for pings.
- Use the BP or HP outputs instead of LP.
- Patch an envelope into Freq 1 CV and Level CV for acid lines.
- Try the PK (peak pass) outputs: resonant peaks over the full-range signal.
- Patch a trigger or audio into **Acc B** to accent the upper peaks, or **Acc A** for the lower ones.
- Right-click to change the accent behaviour or the oversampling.

## Jumbleweave

`Jumbleweave-Playground.vcv` patches three VCOs and three LFOs into the six inputs, takes Outputs 1 and 2 to Audio 2 and Outputs 1–4 to the Scope, and modulates Rotate and Blend with two more LFOs. Rotate is at 12:00, Blend around 10:00.

Things to try:

- Turn Rotate slowly; each step changes which input reaches each output.
- Turn Blend up to spread each input into its neighbouring outputs.
- Patch one input only and sweep Rotate to move it across the outputs.
- Patch all six inputs, turn Blend up, and take one output to hear them mixed.
- Modulate Rotate from a sequencer to step through exact routings.
- Set Rotate fully clockwise to turn all outputs off, then use Rotate CV as a scanning VCA.
- Use gates or clocks instead of audio or CV to reshuffle trigger patterns.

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

## Example patches

Six finished, self-playing patches. Open one, check the **Audio 2** device, and it starts on its own. Each has a Notes module with a list of controls to try. They need a version of Tapefield with the **Wild** knob.

| Patch | Tapefield modules | Voice | BPM | Idea | What Wild does |
|---|---|---|---|---|---|
| `Skipping-Stones.vcv` | Mimeoweave | Elements | 104 | Coin-tossed plucks with synced echoes that flip, change Zone and hold for the length of a ramp | A slow ramp pushes the echoes off the beat and lets them find it again |
| `Trapdoor-Room.vcv` | Plexweave, Wobbleweave | Elements (string model) | 84 | About one hit in three opens Send, and each one gets a new random room | The voltage that picks the room also sets how much it moves; the ratchets stumble |
| `Torn-Tape.vcv` | Reelweave, Wobbleweave, Plexweave | Elements | 96 | A 16-splice reel is included. Wobbleweave's Spread goes from tape in order to tape in shreds | Beats start late in their splice, further and further as a ramp rises |
| `Marble-Run.vcv` | Jumbleweave, Quadfilterweave, Plexweave, Wobbleweave | Elements and pinged filters | 124 | Six trigger lanes swap drums every two bars | Fills scramble the lanes, which then fall home |
| `Whole-Loom.vcv` | All six | Elements | 108 | Jumbleweave deals the notes out to three effects | One slow ramp pushes four modules at once, so the patch frays and mends |
| `Nobody-Driving.vcv` | All but Jumbleweave | Elements | none | No master clock: an uneven tick, the tape and the echoes push each other. The same 16-splice reel is included | Everything; it takes a different path each time it is opened |

The first five share one method:

- **Clocked** and **ClockDivider** make the timing, **Branches** tosses the coins, and **Links** splits and merges gates and CV.
- **GridSeq** supplies the notes. Triggers move it right or down, so the order keeps changing.
- **Rampage** does most of the modulation: triggered ramps for plucks, holds and dives, cycling ramps for slow drift.

Cable colours: amber = clock, orange = gate, purple = pitch, green = ramp, teal = random, red and blue = audio left and right.

Besides Tapefield they need these plugins, which `AllNew-PhysicalModel-Test` also uses: Fundamental, Audible Instruments, Befaco, Impromptu Modular, Count Modula and JW-Modules.
