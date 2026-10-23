# Changelog

## 2.3.0

- Added Mimeoweave, a stereo multi-zone color repeater.
- Implemented one 42.5 s nested stereo delay memory with eight zones and exact documented ranges.
- Added crossfaded Zone/Tempo changes, free Rate Doppler, and microRate.
- Added Repeats feedback with compression/saturation, morphing Color filters, and Halo diffusion.
- Added non-destructive Hold, Flip (including 70-sample small-zone reversal), Skew, Ping Pong, Swap, Tempo sync, and Rate output.
- Added input-gain options, Zone window, 16 HP original panel, presets, and demo patch.

## 2.2.0

- Added Wobbleweave, an analog-style random voltage, clock, and audio system.
- Implemented independent internal clock, external S&H clock, stepped/smooth/woggle CVs, burst and clock outputs.
- Added Ego/Id, Influence, Speed/Chaos, Speed CV, Woggle, and Disturb controls.
- Added Smooth/Woggle/Ring audio VCOs, S&H droop, PLL-style Woggle overshoot, and random gate bursts.
- Added the ID Field display and 12 HP original panel.

## 2.1.0

- Added Plexweave, an original stereo modeless feedback-network spatial texturizer.
- Implemented an 8x8 Hadamard feedback network with a modeless Plexus morph from dense reverb to multi-tap echo.
- Added Size, Decay, Diffuse, Color, Couple, and adjustable Skew controls.
- Added stereo input/output with mono normalizing, Send gate, CV inputs, and envelope-follower CV output.
- Added the Plexus Field display and 16 HP original panel.

## 2.0.0

- Initial Reelweave module.
- Clock-synchronous time-stretch/compression.
- 32-slot reel bank and Reel Mode browser.
- Complete button-combo set, including 3-second clear actions and input-gain stepping.
- Vari-Speed unity positions corrected to the 2:30/9:30 panel geometry; reverse endpoint now slows to about -26 semitones.
- Splice-aware crossfades and per-voice splice bounds.
- Configurable loop/splice crossfade for calibration.
- Playback position and interpolation now use double precision to eliminate slow-speed quantization at long frame indices.
- Panel layout regrouped to follow the hardware control topology: Gene/SOS/Vari-Speed/Morph across the top, Slide/Organize at the sides, audio I/O in the top corners, and transport/gate jacks at the bottom. Original artwork and the audio visualizer are retained.
- Stereo 2.9-minute reel buffer.
- WAV import/export with cue markers.
- Splice markers and queued splice selection.
- Vari-speed, gene-size, slide, and four-voice morph playback.
- Sound-on-sound recording and time-lag accumulation.
- Record-into-new-splice.
- Play, record, splice, shift, and clock inputs.
- Envelope-follower CV output and end-of-splice/gene gate.
- Embedded or referenced reel persistence.
