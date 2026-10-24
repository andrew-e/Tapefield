# AGENTS.md

## Mission

Tapefield is a GPL-3.0-or-later VCV Rack 2 plugin. Each module is an original,
clean-room implementation of a hardware-inspired instrument: the same user-facing
feature set and musical behaviour, with an original name, panel, code, presets and
documentation.

The plugin is not affiliated with, endorsed by, or sponsored by any hardware
manufacturer.

## The three rules for every clone

1. **No direct copying.**
   Do not copy source code, firmware, data tables, panel artwork, component
   layout, logo, fonts, manual text, preset names, or trade dress. Do not
   decompile or disassemble firmware and do not use extracted firmware data.
   Firmware and hardware may be used only as a black-box behavioural reference.

   VCV's Plugin Ethics Guidelines are the baseline:
   "You may not clone the brand name, model name, logo, panel design, or layout
   of components (knobs, ports, switches, etc) of an existing hardware or
   software product without permission from its owner."
   https://vcvrack.com/manual/PluginLicensing

2. **Feature parity is required.**
   Every documented control, jack, mode, button gesture, normalisation, range,
   interaction and edge case must be implemented or explicitly documented as a
   difference. "Close enough" is not parity.

3. **Use the original algorithm when it is public.**
   If the designer has published the algorithm (manual, talk, paper, forum post,
   patent), implement the same signal flow, parameter laws and multi-parameter
   relationships, not a vaguely similar effect. If it is not public, implement
   the algorithm that is most likely to reproduce the documented behaviour, calibrate it,
   and record that it is inferred.

### What "same implementation" means

- Same signal flow and block diagram.
- Same parameter ranges, tapers and CV relationships.
- Same mode interactions and normalisations.
- Same output ranges, polarities and saturation/limiting behaviour.
- Same edge cases (unpatched jacks, mode changes, clock behaviour, power-up).
- Not necessarily the same source code, filter topology, table values or
  bit-exact output.

Never copy code or firmware. Where the original algorithm is unknown, write a
behaviourally equivalent one and mark it **inferred** in the research note.

## Clean-room workflow

For each new module:

1. **Collect public sources.** Manual, product page, official videos/transcripts,
   designer talks, forum posts, reviews, patents/papers. Keep PDFs and audio in
   `reference/<brand>/` (gitignored, never distributed).
2. **Write a behaviour matrix.** Control/port → mode → range → CV → interaction →
   source. Put it in `dev/research/<module>.md`.
3. **Design from the matrix.** Do not start from a downloaded implementation.
4. **Implement independently.** Engine first, then Rack wrapper, then UI.
5. **Calibrate.** Measure against reference audio and, if available, hardware.
   Put every tuned constant in `dev/calibration.md`.
6. **Document differences.** The manual must have a "Differences from the
   hardware" section. Honesty is part of parity.

### Research-note format

`dev/research/<module>.md`:

- Sources with URL and access date.
- Feature matrix table.
- Documented vs inferred vs measured.
- Known unknowns.
- Calibration plan and results.
- Link to reference recordings (paths under `reference/`, never committed).

Confidence labels: **documented**, **inferred**, **measured**.

Approved implementation plans are kept in `dev/plans/` for audit. Each plan
records scope, documented behaviour, inferred behaviour, files, verification
and deliberate deviations.

## Versioning and Rack ABI

- Rack requires the plugin manifest major version to match Rack's major
  version. For Rack 2, `plugin.json` must be `2.x`; a `1.x` or `3.x` manifest is
  rejected at load time.
- A product release name may differ from the manifest version. Document the
  mapping in `CHANGELOG.md` and `README.md`.
- Do not bump `plugin.json` for every module. Set it once at release and leave
  it alone during development.
- Current release target: manifest `2.0.0`, product release `1.0.0`.

## Analog module policy

For analog-inspired modules:

- Use established virtual-analog topologies (ZDF/TPT state-variable filters,
  ladder filters, etc.) rather than trying to copy component-level circuits.
- Calibrate cutoff, slope, resonance peak height/bandwidth, negative resonance,
  saturation and stability against public demos or hardware measurements.
- Prefer 2× oversampling for nonlinear or audio-rate-modulated paths.
- Test mono/stereo normalising and crosstalk explicitly.
- Focus on the behaviour that makes the module musical (peak shape, ringing,
  drive, stereo motion), not just the sweep.
- Document every inferred curve and its location in `dev/calibration.md`.

## Naming and trade dress

- Module names end in `-weave` and are original. Never use the source product's
  brand or model name as a module name, slug, preset name, patch name, code
  identifier or file name.
- Panels are original SVG artwork. Do not trace, recolour or reproduce the source
  panel. Do not copy component placement. Functional grouping is allowed; visual
  mimicry is not.
- Functional labels are fine: Frequency, Fine Tune, Slide, Focus, Partials,
  Odd, Even, Sine, Sub/CV, FM Index, Follow, Sync.
- Never use the source logo, wordmark, proprietary fonts or panel graphics.
- Mention inspiration only in `NOTICE`/`README`, with a trademark disclaimer:
  "X is a trademark of Y. This project is not affiliated with, endorsed by, or
  sponsored by Y. All module names, panels and code are original."
- Do not copy manual prose. Paraphrase functional facts and cite the source.

## Architecture

Every module keeps its DSP in a Rack-independent engine under `src/dsp/`, so the
engine can be built and tested without Rack (`make test`). The Rack module class
in `src/<Module>.cpp` reads panel controls and jacks, calls the engine once per
sample, and publishes a snapshot for the UI. Widgets in `src/ui/` draw the panel
and displays.

No engine allocates, locks, does file I/O or throws in `process()`.

### File map

| Path | Purpose |
|---|---|
| `src/<Module>.hpp/.cpp` | Rack module, enums, params/ports/lights, JSON, model |
| `src/dsp/<Module>Engine.hpp/.cpp` | Rack-independent DSP |
| `src/dsp/<Module>...` | Optional sub-engines, maps, arrays |
| `src/io/` | WAV/file I/O, workers |
| `src/ui/<Module>Widget.hpp/.cpp` | Panel widgets, labels, display |
| `src/plugin.hpp/.cpp` | Plugin instance, `addModel` |
| `res/<Module>.svg` | Original panel art, 15 px per HP, 380 px tall |
| `docs/<Module>-Manual.md` | User manual |
| `presets/<Module>/*.vcvm` | Init + musical presets |
| `patches/<Module>-Playground.vcv` | Self-playing demo patch |
| `tests/<module>_tests.cpp` | Standalone DSP tests |
| `tools/render_<module>.cpp` | Offline renderer for calibration |
| `dev/architecture.md` | Cross-module architecture notes |
| `dev/calibration.md` | Every ear-tuned constant and open question |
| `dev/research/<module>.md` | Sources, feature matrix, inferences |

### Module skeleton

- `enum ParamIds`, `InputIds`, `OutputIds`, `LightIds`, each ending in `NUM_*`.
- `config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS)`.
- `configParam` ranges: 0..1 for unipolar, -1..1 for attenuverters, with
  `displayBase`/`displayMultiplier` for Hz/ms/dB.
- `configInput`, `configOutput`, `configLight`, `configBypass` where appropriate.
- `getParamQuantity(id)->description` for every non-obvious control.
- `randomizeEnabled = false` for destructive or time-based parameters.
- `createModel<Module, ModuleWidget>("Slug")` at the bottom of the `.cpp`.

### Engine rules

- C++11, `float` for DSP, `double` only for long positions/phases where needed.
- Tabs for indentation, `namespace tapefield`, lower-case member names.
- Preallocate all buffers in `prepare()`/constructor. No `new`, `delete`,
  `std::vector::resize`, `std::string` or file access in `process()`.
- `setSampleRate()` changes coefficients only; state must survive sample-rate
  changes. `prepare()` may reset state. `onSampleRateChange()` must not reseed.
- Reset state in `onReset()`. Never reseed the RNG on sample-rate change.
- Control-rate updates every 8–32 samples; smooth coefficients to avoid zipper.
- Denormal/NaN guards at feedback points; soft saturation at outputs.
- Deterministic seeds; persist any state that affects sound across reload.

### UI rules

- Panel width = HP × 15 px, height = 380 px. Screws in the corners.
- No SVG text; draw labels with NanoVG in a `PanelLabels` widget.
- Use `mm2px(Vec)` and consistent component spacing.
- Publish UI snapshots from the audio thread every ~32 samples; use the
  double-buffer + sequence pattern in `src/plugin.hpp` (`readSnapshot`).
- Widgets never block the audio thread and never read engine internals directly.
- Displays run at screen refresh; no per-sample drawing.
- Provide context-menu equivalents for every hidden button combo.
- Show units in tooltips (Hz, ms, dB, %, V).

### Persistence

- `dataToJson()` stores a `version` integer, options and non-param state.
- `dataFromJson()` clamps values and migrates older versions.
- Rack persists params automatically; do not duplicate them in JSON.
- Large audio data (reels, arrays) goes in patch storage via a worker thread,
  never in the JSON blob.
- The audio thread adopts pending state through an atomic pointer; the worker
  frees retired state. If retire slots are full, the pending state waits.

### Threading

- All file I/O and whole-buffer edits run on a module-owned worker thread.
- `stateMutex` protects state lifetime for readers outside the audio thread.
- `configMutex` protects bank/folder configuration shared by the UI and worker.
- Take `stateMutex` before `configMutex`.
- The audio thread never frees memory, blocks, or performs I/O.

## DSP conventions

- Audio: ±5 V nominal, internally 1.0 = 5 V unless the engine documents otherwise.
- CV: 0–10 V for unipolar modulation, ±5 V or ±10 V for bipolar inputs.
- Gates/clocks: 0/10 V, Schmitt trigger, hysteresis (e.g. 1 V high, 0.4 V low).
- 1 V/oct: exactly 2× frequency per volt.
- Polyphony: modules are stereo/mono, not polyphonic. Sum polyphonic audio/CV
  with `getVoltageSum()`; gate inputs read the first channel.
- Smooth all user-facing parameter changes that would click (≥3 ms unless the
  module is explicitly an audio-rate modulation target).
- Band-limit oscillators and hard edges (polyBLEP or wavetables).
- Document any internal scale (1.0 = 5 V, 0.0–1.0 knob, etc.) in the engine
  header.

## Calibration

- Every taper, curve, time constant, filter Q, gain and threshold lives in one
  named constant or table, never inline in `process()`.
- Record it in `dev/calibration.md` with file/location, current value, and an
  open question if it is still uncertain.
- Pin the intended behaviour with tests. Tests should check invariants
  (monotonicity, range, unity points, silence, stability), not exact samples.
- Render offline with the same engine (`tools/render_<module>.cpp`) and measure
  with `tools/analyze.py`: level, crest, spectrum, centroid, pitch, envelope,
  modulation, stereo correlation, clicks.
- Compare against official demos and, if available, hardware recordings. Record
  the method and the result; "sounds close" is not enough.
- Do not tune by ear only when a measurement is possible.

## Build, test, release

```bash
export RACK_DIR=/path/to/Rack-SDK   # default: .rack-sdk/Rack-SDK
make -j4                            # build plugin
make install                        # install into Rack user dir
make test                           # standalone DSP tests
make -C tools                       # offline renderers
make dist                           # distributable .vcvplugin
```

- CI downloads Rack SDK 2.6.6 for macOS arm64 and Linux x64 and runs
  `make -j2` + `make test`.
- Add new tests to `tests/Makefile` and the `test` target.
- Add new renderers to `tools/Makefile` and `tools/README.md`.
- Update `plugin.json`, `src/plugin.cpp`, `README.md`, `CHANGELOG.md`, `NOTICE`,
  `dev/architecture.md`, `dev/calibration.md` for every new module.
- Version: new module = minor bump; behaviour/param migration = major/minor as
  appropriate. Keep parameter IDs stable across releases.
- Do not commit `build/`, `dist/`, `plugin.dylib`, `reference/` or generated
  test sources.

## New module checklist

- [ ] Behaviour matrix from the manual and public sources.
- [ ] Research note with citations and confidence labels.
- [ ] Original module name, slug, panel art and layout.
- [ ] Engine with no Rack dependency; no allocation in `process()`.
- [ ] Rack module with all params, inputs, outputs, lights and descriptions.
- [ ] All modes, button gestures and normalisations.
- [ ] Context-menu equivalents for hidden gestures.
- [ ] UI snapshot + display/status widgets.
- [ ] Unit tests for DSP invariants.
- [ ] Offline renderer + calibration measurements.
- [ ] Manual with "Differences from the hardware".
- [ ] Init preset + at least 4 musical presets.
- [ ] Playground patch.
- [ ] `plugin.json`, `plugin.cpp`, `README.md`, `CHANGELOG.md`, `NOTICE`.
- [ ] `dev/architecture.md`, `dev/calibration.md`, `dev/research/<module>.md`.
- [ ] `make test`, `make -j4`, `make dist` clean on macOS and Linux.
- [ ] CPU and memory within budget (<10% of one core at 48 kHz typical).
- [ ] No copied brand, panel, code, firmware or manual text.

## Definition of done

A module is done when:

1. Every documented feature is implemented and tested.
2. Every undocumented inference is labelled and calibrated.
3. A user can read the manual and use the module without the hardware manual.
4. The panel is original, readable at 100% zoom, and has no overlapping controls.
5. Patches and presets load, save and migrate.
6. The module is stable at 44.1/48/96/192 kHz and at extreme modulation.
7. CPU is within budget and there are no audio-thread allocations or locks.
8. `make test` and CI pass.
9. `make dist` produces a working `.vcvplugin`.
10. `NOTICE` has the trademark disclaimer and all sources are attributed.

## Existing modules

| Module | Hardware inspiration | HP | Engine |
|---|---|---|---|

These names are internal references. Public docs should say "inspired by classic
tape/spectral/random-voltage instruments", not imply affiliation.

## Environment notes

- Rack SDK is at `.rack-sdk/Rack-SDK` (gitignored); CI uses Rack SDK 2.6.6.
- The checked-in `.venv` may point at a moved interpreter. If `tools/` Python
  fails, create a fresh venv in a temporary directory.
- `reference/` is gitignored. Keep manuals, demos and measurements there; never
  ship them.
- macOS is the primary development platform; Linux CI must stay green.
