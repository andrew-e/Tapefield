# Calibration constants

Many tapers, filter curves and time constants are tuned by ear and by the unit tests rather than measured. This file lists where each one lives, so a later tuning pass (against recordings, impulse responses or measurements) can change them in one place. The tests in `tests/` pin the behaviour that should not drift while tuning.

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

Open questions: Color filter curves (best fitted to impulse responses at each breakpoint), Smear depth and modulation, and the limiter knee.

## Tools

- `tools/render_reelweave.cpp` and `tools/render_plexweave.cpp` render WAVs offline with the same engines as the plugin (`make -C tools`).
- `tools/analyze.py` measures level, spectrum, pitch, stereo correlation, modulation and seam clicks.
- `tools/make_test_sources.py` writes deterministic test signals to `reference/test-sources/` (not committed).

See `tools/README.md` for usage.
