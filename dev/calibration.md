# Calibration constants

Many tapers, filter curves and time constants are tuned by ear and by the unit tests rather than measured. This file lists where each one lives, so a later tuning pass (against recordings, impulse responses or measurements) can change them in one place. The tests in `tests/` pin the behaviour that should not drift while tuning.

## Wild (all modules)

| What | Where | Current value |
|---|---|---|
| Default | `WILD_DEFAULT` in `src/dsp/Wild.hpp` | 0.25 |
| Glide of continuous depths | `WILD_SMOOTH_SECONDS` | 10 ms |
| Time at zero before decisions are undone | `WILD_HOME_SECONDS` | 0.5 s |
| Divergence of the decision map | `WILD_FOLD` | × 7.7 per decision |
| Onset envelopes | `WildOnset` | 2 ms and 80 ms, ratio 1.8 |
| CV | `wildAmount()` in `src/plugin.hpp` | knob + CV / 10 V |

Open questions: every amount below was set by measurement (how far apart two nearly identical renders end up, and how far the result is from Wild at zero) and not yet by long listening.

## Reelweave

| What | Where | Current value |
|---|---|---|
| Vari-Speed taper: dead zone, unity angle, ranges | `src/dsp/VariSpeedMap.hpp` | stop ±2°, unity ±75°, −26 semitones next to the stop, +12 at the ends |
| Gene length range | `src/dsp/GeneSizeMap.hpp` | whole splice → 12 s (first 3 % of travel) → 0.5 ms, exponential |
| Morph landmarks and pan/pitch ramps | `src/dsp/MorphMap.hpp` | gap 0.8× at full CCW, seamless −108°…−102°, 2× −30°, 3× +30°, 4× +75° |
| Chord ratios | `TapeOptions::mcr` in `src/dsp/TapeEngine.hpp` | 2, 3, 4 |
| Seam crossfade | `fadeSeconds` in `TapeEngine.hpp`, menu in the widget | 4 ms |
| CV Out envelope | `src/dsp/EnvelopeFollower.hpp` | 5 ms attack, 120 ms release; 0–8 V |
| EOSG pulse | `EOSG_SECONDS` in `src/dsp/TapeEngine.cpp` | 8 ms |
| Input gain steps | `Reelweave::inputGainDb()` | −3, 0, +6, +12 dB |
| Time-stretch clock window | `TapeEngine::process()` | 1/18 s to 3.5 s |
| Wild memory | `WILD_MEMORY_SECONDS`, `WILD_MEMORY_GAIN` in `src/dsp/TapeEngine.cpp` | 50 ms, 37 per 5 V |
| Wild gene start | `wildAnchor()` | up to Wild × splice length after Slide |
| Wild passes (whole splice) | `wildPass()` | chance = Wild; start up to Wild × splice late; length unchanged |

Open questions: the exact shape of the reverse half of Vari-Speed, the gap length at full CCW Morph, and whether pan width should start before three copies.

## Plexweave

| What | Where | Current value |
|---|---|---|
| Delay ratios | `RATIOS` in `src/dsp/PlexusEngine.cpp` | 1.000 … 2.597, sum 13.563 |
| Base delay and Size range | `kBaseDelay`, Size param in `src/Plexweave.cpp` | shortest line 2.5–80 ms |
| In-loop and input allpass lengths | `LOOP_AP`, `INPUT_AP` | prime lengths at 48 kHz, scaled with the sample rate |
| Decay curve | `PlexusEngine::feedbackForDecay()` | 0.98·d^0.7 up to 0.9, unity at 0.95, up to 1.03 |
| Fixed-decay-time law | `updateControl()` | RT60 60 ms × 500^Decay |
| Damping | `updateControl()` | 18 kHz → 2 kHz with Diffuse |
| Color tilt | `kColorCut`, `outTilt` | neutral at 0.55, ±25 % per pass |
| Feedback control threshold | `kAgcThreshold` | 0.35 |
| Weave stage breakpoints | `updateControl()` | taps 0–0.15, stages 0.15/0.42/0.70/1.0 |
| Early reflections | `EARLY_RATIOS`, `EARLY_GAINS` | four taps, 2.1 ms base |
| Wild stretch and glide | `kWildStretchOct`, `kWildGlideSeconds` | ±1.2 octaves × Wild, 30 ms |
| Wild hit detection | `kWildHitLevel`, `kWildHitGap` | 0.08, 90 ms |

Open questions: the stage breakpoints along Weave, early-reflection timing, and the feedback-control release time.

## Wobbleweave

| What | Where | Current value |
|---|---|---|
| Clock range | `kKnobCurrentRange`, `kCvCurrent` in `src/dsp/WobbleEngine.cpp` | 1/60–40 Hz on the knob; +160 Hz from +8 V at full amount |
| Clock-control rise/fall | `kVactrolOn`, `kVactrolOff` | 2.5 ms / 35 ms |
| Smooth cutoff and Q | `kSmoothRatio`, `kSmoothQ` | 0.3 × clock rate, Q 0.55 |
| Oscillator ranges | `kVcoMinHz`, `kVcoHzPerVolt`, `kRangeBase`, `kRangePerVolt` | 30 Hz + 200 Hz/V; Wobble range 0.6 + 0.08/V |
| Steer amounts | `kSteerToOsc`, `kSteerToCv` | 0.5, 0.1 |
| Hold leak and sampling noise | `kDroopVoltsPerSecond`, `kAnalogNoise` | 2 mV/s, 20 mV RMS |
| Smooth-oscillator wave shape | `kSharkPeak`, `kSharkCurve` | 75 % rise, curve 3 |
| Wobble loop time | `updateCoefficients()` | 20 ms × 50^Wobble |
| Burst rule | process step 9 | Wobble CV > Smooth + 0.05 V, or random runs |
| Wild clock pull | `kWildClockOct` | 0.5 octave per volt of Wobble CV from 5 V, × Wild |

Open questions: loop damping across the Wobble range, the Smooth cutoff ratio, and burst-run lengths.

## Mimeoweave

| What | Where | Current value |
|---|---|---|
| Zone edges | `ZONE_LO_POW`, `ZONE_HI_POW`, `kZoneRef` in `src/dsp/MimeoEngine.cpp` | powers of two at 50,176 Hz |
| Tempo divisions | `TEMPO_DIV` | x2 … /2, 13 steps |
| Color breakpoints | `C_POS` and the `C_*` tables | six points, neutral at 0.8 |
| Smear allpass lengths | `HALO_LEN` | 113–797 samples at 48 kHz |
| Repeats taper | `MimeoEngine::repeatsGain()` | 0.985 at 0.70, up to 1.435 |
| Feedback limiter | process, "Feedback gain" section | knee at 0.5 (2.5 V) |
| Crossfade time | `crossfadeSeconds`, menu | 20 ms |
| Noise floor | `noiseFloor`, menu | −96 dB |
| Fast-reversal block | process, "Read" section | 70 samples at 50,176 Hz |
| Doppler depth | delay targets section | ±3.3 % per volt (linear Zones) |
| Wild multiples | `MISHEAR` | 1, ½, 1½, ⅔, 1, ¾, 1¼, ¼ |
| Wild chances per repeat | `kWildChance`, `kWildReturn` | new multiple 0.75 × Wild; back in time 0.75 × (1 − Wild) |
| Wild shortest repeat | `kWildMinSeconds` | 20 ms |

Open questions: Color filter curves (best fitted to impulse responses at each breakpoint), Smear depth and modulation, and the limiter knee.

## Spectraweave

Constants live in `src/dsp/SpectralEngine.hpp` (class constants) and at the top of `src/dsp/SpectralEngine.cpp`.

| What | Where | Current value |
|---|---|---|
| Harmonic count | `SPECTRAL_PARTIALS` | 128 per side (64 odd, 64 even) |
| Frequency range | `spectralNoteToHz()` | 16.351597 Hz × 2^(9 × knob + fine + V/oct) |
| Fine tune | `Spectraweave::process()` | ±100 cents |
| Partials law | `spectralPartialGain()` | `clamp(128 p² − n, 0, 1)`: harmonics open one at a time |
| Band-limit taper | `bankSum()` | full level below 0.42 fs, silent at 0.48 fs, using peak instantaneous frequency incl. FM |
| FM depth | `FM_CYCLES` | 4 cycles of phase deviation at full index; index smoothed over 4 ms |
| Live input gain | `liveGain()` | `4 k²`: unity at noon, +12 dB at full |
| Live analysis | `controlBlock()`, `analyze()` | heterodyne per harmonic, 4 one-pole stages, bandwidth `f_slide × ANALYSIS_BW_MIN × 2^(ANALYSIS_BW_OCT × Focus)` = 0.5–1.23 × f_slide |
| Live envelopes | `controlBlock()` | attack 1 ms × 2^(5 Focus), release 5 ms × 2^(8 Focus) |
| Live level | `kLiveScale` | 0.8 |
| Spectral contrast | `readArray()` | gamma 2^(2 × (0.5 − Focus)) relative to the frame peak, RMS restored |
| Fine position | `readArray()` | Slide + (Focus − 0.5) × √count spectra |
| Even detune | `evenDetune()` | Array −knob oct, Noise/Chaos +knob oct; patched: knob × CV at 1 V/oct, clamp ±4 oct |
| Array normalisation | `finalizeRecording()` | loudest captured spectrum's L2 norm → 0.9 |
| Capture rate | `kCaptureSeconds` | one spectrum per 1 ms |
| Clocked-capture window | `kAutoClockWindow` | a clock within the last 3 s |
| Noise filters | `processSide()` Noise branch | LP 20 Hz × 2^(10 Slide), HP 20 Hz × 2^(10 Focus) |
| Noise deviation | `NOISE_DEV_REL`, `NOISE_DEV_HZ` | p² × (2 f0 + 2000 Hz) × band noise (unit RMS for a 20 kHz band); AM 1 + 0.5 p × band |
| Chaos | `processSide()` Chaos branch, `CHAOS_LEAK_PER_S` | pair ratio 1 + 15 Focus², feedback = Slide, leak 240/s |
| Follow range | `process()` | B knob ±4 octaves from A, zero at noon |
| Sync correction | `SyncCorrector`, `SyncTables` | 16-tap Blackman-Harris windowed sinc, cutoff 0.92 × Nyquist, 8-sample latency |
| Mode change fade | `kModeFadeSeconds` | 3 ms out, state reset, 3 ms in |
| LF divisor | `LF_DIVISOR` | 64 |
| CV rate | `setCvRate()`, module tap tempo | 0.125–1000 Hz; taps up to 8.5 s apart; free-runs after 2 missed periods |
| Sub/CV scale | `EF_SCALE`, `kCvScale` | envelope 0–8 V, random/LFO 0–8 V, sub ±5 V |
| Sub oscillator | `processSide()` | A: polyBLEP saw; B: tanh(2 sin)/tanh 2; one octave down |
| Odd/Even saturation | `softClip()` | linear to 1.2 (6 V), shoulder to 1.6 (8 V); Odd + Even normal soft-limits above 8 V |
| Interval light | `tuningFor()`, `TUNING_CENTS` | ±8 cents of 0/701.955/498.045 cents (green), 386.314/884.359 cents (red), octave-folded |
| Default array | `fillDefaultArray()` | sine → saw → square → pulse (duty 50 % → 10 %) over 1024 spectra |
| Wild intervals | `kWildEven`, `kWildChaos` in `src/dsp/SpectralEngine.cpp` | Even: ±12, +7, −5, +19 semitones; Chaos: 0, 7, −5, 12, 3, −12, 10, −2 × Wild × Slide (at least 0.25) |
| Wild decisions | `WILD_NOTE_RATIO`, `WILD_NOTE_GAP`, `WILD_DWELL_*`, `wildSide()` | on a 0.8-semitone change or a clock, 50 ms apart at least; otherwise every 1–5 s; Slide ±0.5 × Wild |

Open questions: the Focus laws and the Noise and Chaos models are calibrated by ear and against the tests, not against reference recordings.

Measured (Linux x86-64 container, 48 kHz, `tests/spectraweave_tests.cpp`):

- Array/Array at 55 Hz: 1.17 µs per sample, 5.6 % of one core. Live/Live: 1.92 µs, 9.2 %.
- Default patch: 99.9 % of the energy on harmonic bins. FM at full index: aliasing below −50 dB.
- Sync aliasing: −46.8 dB at 210 Hz, −40.2 dB at 1010 Hz (test limits −45 and −35 dB).
- Live mode: pitch tracking within ±0.5 cent, rise under 25 ms, ripple under 2 %, neighbouring harmonics under 10 % at Focus 0.

## Quadfilterweave

Constants live in `src/dsp/QuadPeakEngine.hpp` and `src/dsp/Halfband.hpp`.

| What | Where | Current value |
|---|---|---|
| Filter core | `StateVariableFilter.hpp` | TPT/ZDF 2-pole SVF, 12 dB/oct |
| Frequency range | `process()` | 20 Hz × 2^(10 × knob + CV octaves), clamp 10 Hz–0.45 fs |
| Resonance law | `dampingForQ()` | q < 0.2: k = √2 × (12/√2)^((0.2 − q)/0.2); q ≥ 0.2: k = √2 × (0.02/√2)^((q − 0.2)/0.8) |
| Zero resonance | `Q_ZERO`, `K_ZERO` | q = 0.2 (9:00), k = √2 |
| Resonance limits | `K_MIN`, `K_MAX` | k 0.02 (Q 50, rings, no self-oscillation) to 12 |
| Level-dependent damping | `K_LEVEL` | k + 0.12 × bp² |
| Spread | `MAX_SPREAD_OCT` | ±2 octaves per pair at full |
| Peak pass | `process()` | `x + (1 − k) × bp` per core |
| Level law | `levelGainFor()` | (2^(6x) − 1)/(2^4.8 − 1): unity at 0.8 (3:00), +7.4 dB at full; patched: knob × law(CV/8) |
| Drive and output | `DRIVE_KNEE/CEIL`, `OUT_KNEE/CEIL` | linear to 1.2 (6 V), soft to 2 (10 V) |
| Pair output | `process()` | average of the pair; left = average of both pairs when the right output is unpatched |
| Accent thresholds | `ACCENT_HIGH`, `ACCENT_LOW` | 1.5 V on, 1.0 V off |
| Accent switch | `ACCENT_SWITCH_OCT/DAMP` | +0.5 oct, damping × 0.6 while high |
| Accent sweep | `ACCENT_SWEEP_OCT/DAMP`, `ACCENT_DECAY_SECONDS` | +1 oct and damping × 0.5 at the edge, 150 ms decay |
| Accent ping | `ACCENT_PING`, `kPingSeconds` | 0.5 (2.5 V) for 0.25 ms |
| Oversampling | `Upsampler2x`, `Decimator2x` | polyphase IIR halfband, 8 coefficients, transition 0.04 fs; 1×, 2× (default) or 4× |
| Wild throw and reach | `WILD_THROW_OCT`, `WILD_REACH_OCT` | 5 octaves wide × Wild, at most ±3 octaves × Wild from the knobs |
| Wild drift and return | `WILD_HUNT_OCT_PER_S`, `WILD_RETURN_PER_S`, `WILD_REIN_PER_S` | 2.5 octaves/s × Wild towards the energy, 0.5/s back, 10/s when out of reach |
| Wild spacing | `WILD_ELBOW_OCT`, `WILD_ELBOW_PER_S` | peaks closer than 0.45 octave push apart |
| Wild hit detection | `WILD_HIT_LEVEL`, `WILD_HIT_GAP`, `WILD_THROW_GAP` | 0.08, 90 ms; accents at least 20 ms apart |

Measured (Linux x86-64 container, `tests/quadfilterweave_tests.cpp`):

- High-pass at its lowest cutoff: within ±0.5 dB at 1, 15 and 18 kHz at 44.1, 48 and 96 kHz, at every oversampling factor.
- Aliasing of a driven 7 kHz sine: below −50 dB at 2× and −60 dB at 4×.
- 2.6–3.9 % of one 48 kHz core, depending on oversampling.

## Jumbleweave

Constants live in `src/dsp/RouterEngine.hpp`.

| What | Where | Current value |
|---|---|---|
| Rotate mapping | `computeCoefficients()` | k = rotate × 6; input i → output i + s; shifts beyond ±5 have zero weight |
| Step window | `PLATEAU`, `PLATEAU_BLEND` | trapezoid, flat for half a step at Blend 0, shrinking to a triangle at Blend 1/3 (Clean positions); triangle always (Continuous) |
| Blend kernel | `computeCoefficients()` | weight(d) = clamp(3 × blend + 1 − d, 0, 1) for circular distance d, normalised so each input's gains sum to 1; uniform 1/6 at full |
| Knob smoothing | `KNOB_SMOOTH_SECONDS` | 5 ms one-pole; CV added after smoothing |
| CV scaling | `Jumbleweave::process()` | att × CV / 10 (Rotate 1.67 V per step at full amount) |
| LED decay | `LED_DECAY_SECONDS` | 80 ms |
| Blue LED | `computeCoefficients()` | output with the larger weight for input 1; off when everything is off |
| Output | `Jumbleweave::process()` | linear, not limited |
| Wild swaps | `decide()`, `WILD_RETURN` | swap with chance Wild; otherwise one signal goes home with chance 0.75 × (1 − Wild) |
| Wild timing | `WILD_HIT_LEVEL`, `WILD_HIT_GAP`, `WILD_WAIT_SECONDS`, `WILD_FADE_SECONDS` | hit 0.05, 60 ms apart; waits for −6 dB or 250 ms; 5 ms crossfade |

Pinned by `tests/jumbleweave_tests.cpp`: identity at Rotate 0 / Blend 0; one step clockwise sends input 1 to output 2; past ±5 steps no input returns to its own output and the level falls to zero at the end; per-input gain sum 1 within ±5 steps; cached and freshly computed matrices agree; a one-step knob jump glides over several milliseconds; audio-rate CV passes unsmoothed.

## Tools

- `tools/render_reelweave.cpp` and `tools/render_plexweave.cpp` render WAVs offline with the same engines as the plugin (`make -C tools`).
- `tools/analyze.py` measures level, spectrum, pitch, stereo correlation, modulation and seam clicks.
- `tools/make_test_sources.py` writes deterministic test signals to `reference/test-sources/` (not committed).

See `tools/README.md` for usage.
