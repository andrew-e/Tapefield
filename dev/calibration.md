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

## Spectraweave

| What | Where | Current value |
|---|---|---|
| Partial count | `SPECTRAL_PARTIALS` in `src/dsp/SpectralEngine.hpp` | 128 |
| Frequency range | `spectralNoteToHz()` | 16.351597 Hz × 2^(9 × knob + fine + V/oct) |
| Fine tune | `Spectraweave::process()` | ±100 cents |
| Slide analysis range | `processSide()` SAM branch | 16.35 Hz–8.37 kHz |
| SAM input gain | `processSide()` SAM branch | 0…2 (full clockwise +6 dB) |
| Partials law | `spectralPartialGain()` | threshold `pow(n/N, 1.2) × 0.88`, width 0.12 |
| Focus Q | `updateAnalyzerCoefficients()` | 30 → 2 over Focus |
| Focus attack/release | `updateAnalyzerCoefficients()` | 0.5–100 ms attack, 5 ms–2 s release |
| Minimum analysis bandwidth | `updateAnalyzerCoefficients()` | 2 Hz |
| FM depth | `kFmCycles` in `SpectralEngine.cpp` | 4 cycles at full index |
| FM band limit | `processSide()` additive loop | highest partial where `n × f0 × (1 + |FM| × 4) < 0.45 fs` |
| Follow offset range | `process()` | ±4 octaves at the B Frequency knob |
| Planar grid | `readArray()` | `ceil(sqrt(count))` square, bilinear |
| Spectral compression | `readArray()` Linear branch | gamma 2^(2 × (0.5 − Focus)) |
| Array normalisation | `finalizeRecording()` | global peak → 0.9 |
| Auto array rate | `processSide()` recording | 1 capture per 1 ms |
| Clocked-array window | `startRecording()` | clock within last 3 s |
| LF divisor | `kLfDivisor` in `SpectralEngine.cpp` | 64 |
| CV LFO range | `process()` / `updateCV()` | 0.125–20 Hz |
| CV output scale | `processSide()` | EF 8 V, random/LFO 10 V, sub 5 V |
| Tuning tolerance | `updateStatus()` | nearest of 1, 3/2, 4/3, 5/4, 6/5, 5/3 within 0.008 |
| Default array | `fillDefaultArray()` | sine → saw → square → 10 % pulse over 1024 spectra |


Measured on macOS arm64 (M4), 48 kHz, 10 s offline render:

- SAO both sides, default array: 0.35 s wall, about 29× realtime (3.5 % of one core).
- SAM both sides, 128-band analyser: 0.34 s wall, about 30× realtime (3.3 % of one core).
- SAM with analysis Slide tuned to a 440 Hz input: fundamental in the Odd output is about 0.29 of full scale, the second harmonic is below 0.02, and the Even output is below 0.02. This confirms the pitch-independent analysis/resynthesis path.

## Quadfilterweave

| What | Where | Current value |
|---|---|---|
| Filter core | `StateVariableFilter.hpp` | TPT/ZDF 2-pole SVF, 12 dB/oct |
| Frequency range | `QuadPeakEngine::process()` | 20 Hz × 2^(10 × knob + CV octaves), clamp 10 Hz–0.45 fs |
| Q mapping | `dampingForQ()` | `k = 1.414 × 2^(-(q-0.25)×11)`, clamp 0.02–12 |
| Q zero | Q knob / `dampingForQ()` | q = 0.25 (9:00), k = 1.414 |
| Negative resonance | q < 0.25 | k > 1.414, peaks attenuated |
| Nonlinear damping | `process()` | `+0.001 × bp²` per core |
| Radiate spread | `process()` | ±2 octaves per pair at full |
| Smile Pass | `process()` | `LP + HP + BP` per core |
| Level VCA unpatched | `process()` | `2 × level²`, 0…2 |
| Level VCA patched | `process()` | `level × max(0, 2^(CV/5) − 1)`, 0…4 |
| Wildcard right | `updateWildcard()` | threshold 1.5 V, 120 ms decay, +2 oct upper peaks |
| Wildcard left | `updateWildcard()` | threshold 1.5 V, 250 ms decay, +0.5 oct lower peaks |
| Wildcard Q | `process()` | +0.08 left, +0.12 right |
| Oversampling | `process()` | 2× linear interpolation + post anti-image LP |
| Post low-pass | `updatePost()` | 0.47 × sample rate, Butterworth |
| Output scale | `process()` | 0.5 per core sum, linear to ±1.2, soft to ±2 (module clamps ±10 V) |
| Display bins | `QUAD_BINS` | 64 log-spaced bins, 20 Hz–20 kHz |
| Tuning? | n/a | no pitch tracking |


Measured on macOS arm64 (M4), 48 kHz:

- 2x oversampled four-core render: 10 s in 0.066 s (≈151× realtime, 0.7 % of one core).
- Mono input, Radiate L 0.3 / R 0.7: LP L/R RMS 0.39/0.45, correlation below 0.95; equal Radiate settings give correlation ≈1.
- Only-LP-L patched: RMS ≈ 2× the two-peak left output, confirming the all-four-peaks normalising.

## Jumbleweave

| What | Where | Current value |
|---|---|---|
| Rotate mapping | `JumblerEngine::updateMatrix()` | `k = rotate × 6`, fractional split between adjacent outputs |
| Rotate extremes | `updateMatrix()` | `fade = clamp(6 − |k|, 0, 1)`, all outputs off at ±6 |
| Radiate kernel | `updateMatrix()` | triangular, radius `3 × radiate`, circular, normalized |
| Per-input gain | `updateMatrix()` | sum = `fade`, so 1:6/6:1/6:6 keep level |
| VCA law | `process()` | linear gains, no saturation |
| Knob smoothing | `process()` | 0.5 ms one-pole; CV added after smoothing |
| CV scaling | `process()` | `att × CV / 10`; Rotate clamp −1…1, Radiate clamp 0…1 |
| LED peak decay | `prepare()` | 80 ms |
| LED blue | `process()` | output receiving input 1 from Rotate; off at extremes |
| Output clamp | `Jumbleweave::process()` | ±10 V |


Measured: identity matrix at Rotate 0/Radiate 0; one-step rotation matches the manual (input 1→6, 2→1…); Radiate 0.25 spreads to immediate neighbours circularly; per-input gain sums to 1 across the documented range. 10 s of 48 kHz routing renders in 0.088 s (≈114× realtime, 0.9 % of one core).

## Tools

- `tools/render_reelweave.cpp` and `tools/render_plexweave.cpp` render WAVs offline with the same engines as the plugin (`make -C tools`).
- `tools/analyze.py` measures level, spectrum, pitch, stereo correlation, modulation and seam clicks.
- `tools/make_test_sources.py` writes deterministic test signals to `reference/test-sources/` (not committed).

See `tools/README.md` for usage.
