# AGENTS.md

## Mission

Tapefield is a GPL-3.0-or-later VCV Rack 2 plugin of original instruments. A
module may draw on behaviour that is publicly documented for existing
equipment, studied only as a black box, but each module is designed, named,
laid out and documented as a Tapefield instrument. Tapefield modules are not
clones, ports or replicas, and no public or shipped file describes them that
way.

## The three rules for every module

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

2. **Behavioural completeness.**
   Every control, jack, mode, gesture and normalisation the module offers is
   implemented, tested and documented in Tapefield's own terms. Comparisons
   with any reference behaviour live in untracked notes (`dev/plans/`), never
   in user manuals.

3. **Prefer published techniques.**
   Where a technique is publicly described (manual, talk, paper, patent),
   implement it and cite it in the untracked notes. Where it is not, design
   an equivalent, calibrate it, and label it inferred.

Never copy code or firmware.

## Clean-room workflow

For each new module:

1. **Collect public sources.** Manual, product page, official videos/transcripts,
   designer talks, forum posts, reviews, patents/papers. Keep PDFs and audio in
   `reference/<brand>/` (gitignored, never distributed).
2. **Write a behaviour matrix.** Control/port → mode → range → CV → interaction →
   source. Put it in `dev/plans/research/<module>.md` (untracked).
3. **Design from the matrix.** Do not start from a downloaded implementation.
4. **Implement independently.** Engine first, then Rack wrapper, then UI.
5. **Calibrate.** Measure against reference audio and, if available, hardware.
   Put every tuned constant in `dev/calibration.md`.
6. **Document limitations.** The manual has a "Notes and limitations" section
   that names no other product.

### Research-note format

`dev/plans/research/<module>.md` (untracked, never shipped):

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
- Current release target: manifest `2.0.0`, product release `1.0.0`. After a
  release, each new manifest version must be greater than the last one.
- The slug is `Tapefield` and the C++ namespace is `tapefield`. Never change the
  slug: Rack finds the modules in saved patches and presets by it.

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

- Module names end in `-weave` and are original. Never use a third-party
  product's brand or model name as a module name, slug, preset name, patch
  name, code identifier or file name.
- Do not name third-party products, companies or designers in shipped files
  (`docs/`, `res/`, `presets/`, `plugin.json`, UI strings) or in README,
  CHANGELOG, NOTICE or tracked `dev/` notes.
- Do not reuse a reference's coined control names, mode acronyms or
  symbol-only labels. Generic functional labels are fine: Frequency, Fine Tune,
  Slide, Focus, Partials, Odd, Even, Sine, Sub/CV, FM Index, Follow, Sync.
- Panels are original SVG artwork. Do not trace, recolour or reproduce another
  panel. Choose a panel width different from any reference, and do not mirror
  its grouping or ordering.
- Never use another product's logo, wordmark, proprietary fonts or panel
  graphics.
- `NOTICE` lists third-party code and asset licences only.
- Do not copy manual prose.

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
| `dev/plans/research/<module>.md` | Sources, feature matrix, inferences (untracked) |

### Module skeleton

- `enum ParamIds`, `InputIds`, `OutputIds`, `LightIds`, each ending in `NUM_*`.
- `config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS)`.
- `configParam` ranges: 0..1 for unipolar, -1..1 for attenuverters, with
  `displayBase`/`displayMultiplier` for Hz/ms/dB.
- `configInput`, `configOutput`, `configLight`, `configBypass` where appropriate.
- `getParamQuantity(id)->description` for every non-obvious control.
- A knob that shows anything but its position (a speed, a splice, a time) uses
  `ReadoutQuantity`, so the number it shows can be typed back. Never put words
  in `getDisplayValueString()`: Rack cannot read them back.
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
- Put a CV or gate jack, and its amount trimmer, beside the control it moves,
  not in a separate row or column of jacks.
- Shared top row where a module has the parts for it: In, Level, Mix (amount,
  CV), Out, left to right, jacks centred at 22.5 mm; the screen goes below it.
  See "Panels" in `dev/architecture.md`.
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
- Gates/clocks: 0/10 V, `dsp::SchmittTrigger::process(v, 1.f, 2.5f)` (low below
  1.0 V, high above 2.5 V). Audio-rate accent inputs: 1.0 V / 1.5 V.
- 1 V/oct: exactly 2× frequency per volt.
- Polyphony: sum audio inputs with `getVoltageSum()`; read V/oct, CV, gate and
  hybrid audio/CV inputs from the first channel with `getVoltage()` (VCV
  voltage standards). Routers and utilities are truly polyphonic.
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

- CI downloads Rack SDK 2.6.6 for Windows x64, Linux x64, macOS arm64 and macOS
  x64, runs `make dist` and `make test`, and keeps the four packages.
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
- [ ] Manual with "Notes and limitations".
- [ ] Init preset + at least 4 musical presets.
- [ ] Playground patch.
- [ ] `plugin.json`, `plugin.cpp`, `README.md`, `CHANGELOG.md`, `NOTICE`.
- [ ] `dev/architecture.md`, `dev/calibration.md`, `dev/plans/research/<module>.md`.
- [ ] `make test`, `make -j4`, `make dist` clean on macOS, Linux and Windows.
- [ ] CPU and memory within budget (<10% of one core at 48 kHz typical).
- [ ] No copied brand, panel, code, firmware or manual text; no product names
      in tracked files.

## Definition of done

A module is done when:

1. Every documented feature is implemented and tested.
2. Every undocumented inference is labelled and calibrated.
3. A user can read the manual and use the module without any other manual.
4. The panel is original, readable at 100% zoom, and has no overlapping controls.
5. Patches and presets load, save and migrate.
6. The module is stable at 44.1/48/96/192 kHz and at extreme modulation.
7. CPU is within budget and there are no audio-thread allocations or locks.
8. `make test` and CI pass.
9. `make dist` produces a working `.vcvplugin`.
10. `NOTICE` lists third-party code and asset licences, and the untracked
    notes cite every source.

## Existing modules

| Module | HP | Engine |
|---|---|---|
| Reelweave | 24 | `TapeEngine` |
| Plexweave | 18 | `PlexusEngine` |
| Wobbleweave | 12 | `WobbleEngine` |
| Mimeoweave | 18 | `MimeoEngine` |
| Quadfilterweave | 20 | `QuadPeakEngine` |
| Jumbleweave | 12 | `RouterEngine` |

## Environment notes

- Rack SDK is at `.rack-sdk/Rack-SDK` (gitignored); CI uses Rack SDK 2.6.6.
- The checked-in `.venv` may point at a moved interpreter. If `tools/` Python
  fails, create a fresh venv in a temporary directory.
- `reference/` is gitignored. Keep manuals, demos and measurements there; never
  ship them.
- macOS is the primary development platform; the Windows and Linux builds must stay green.
