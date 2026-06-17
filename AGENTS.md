# AGENTS.md — NeonSunMeierCrossFeed

## Build system

- CMake 3.22+, C++20, 64-bit only
- Generator: Ninja. Configure with: `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release`
- Build all: `cmake --build build`
- Build plugin only: `cmake --build build --target CrossfeedPlugin`
- Build tests only: `cmake --build build --target crossfeed_tests`

## Tests

- Catch2 v3.7.0 (auto-downloaded via FetchContent)
- DSP-layer only (no JUCE plugin tests)
- Run: `ctest --test-dir build` or `.\build\tests\crossfeed_tests.exe`

## Architecture

Three CMake targets:

| Target | Type | Description |
|--------|------|-------------|
| `crossfeed_dsp` | `INTERFACE` (header-only) | Pure C++20 DSP, **no JUCE dependency** |
| `CrossfeedPlugin` | VST3 shared lib | JUCE AudioProcessor + Editor |
| `crossfeed_tests` | Executable | Catch2 tests of `crossfeed_dsp` |

## Project layout

```
src/
  dsp/MeierExtendedCrossfeed.h    — header-only DSP class
  plugin/PluginProcessor.h/.cpp   — JUCE AudioProcessor
  plugin/PluginEditor.h/.cpp      — JUCE AudioProcessorEditor
  ui/LookAndFeel.h/.cpp           — custom JUCE LookAndFeel
tests/
  dsp/MeierExtendedCrossfeedTests.cpp
JUCE/                              — in-repo clone (gitignored)
resources/                         — Logo.png (embedded via juce_add_binary_data → BinaryData::Logo_png)
```

## Critical: DSP is a stub

`src/dsp/MeierExtendedCrossfeed.h` contains a **minimal demo** that passes existing tests but does NOT implement the actual extended Meier algorithm. The comment `Replace everything below this line with your own implementation.` marks where real work begins. The `bassCompensationDb` parameter is exposed in the UI and accepted by `Parameters` but is **never applied** in the DSP.

## JUCE notes

- **JUCE is in-repo** (`./JUCE/`) but listed in `.gitignore`. Not a submodule. Each dev must provide their own copy.
- JUCE is located via `cmake/JUCE.cmake` which checks: `JUCE_ROOT` env var → `JUCE_DIR` env var → `./JUCE/` → `find_package(JUCE CONFIG)`.
- Plugin: VST3 only, stereo in/out, no MIDI, no synth. Bypasses for mono input.
- Manufacturer: `PLUGIN_MANUFACTURER "Neonsun"`, product: `PRODUCT_NAME "Meier Crossfeed"` in CMakeLists.txt.
- Binary resources: use `juce_add_binary_data(PluginResources SOURCES ...)`, include `BinaryData.h`, access via `BinaryData::Filename_ext` / `BinaryData::Filename_extSize`.

## Plugin parameters (APVTS)

| Parameter | Range | Default |
|-----------|-------|---------|
| `depth` | 0–1, step 0.01 | 0.6 |
| `crossfeedGainDb` | −24–0 dB, step 0.1 | −6.0 |
| `midFrequencyHz` | 300–1500, step 1 | 700 |
| `highFrequencyHz` | 1500–6000, step 1 | 2900 |
| `bassCompensationDb` | 0–6 dB, step 0.1 | 0.0 |
| `bypass` | bool (button) | false |

## JUCE version quirks

- `Font::getStringWidth` removed — use `GlyphArrangement::getStringWidth(font, text)` instead.
- `Font(float, int)` ctor deprecated — use `Font(FontOptions(...))` instead.

## Tooling gaps (no config exists)

- No linter/formatter (no `.clang-format`, `.clang-tidy`, `.editorconfig`)
- No CI (no `.github/`)
- No pre-commit hooks
- No `README.md`
- No commits yet (empty repo on `main`)
- VS Code config has `cppStandard: "c++17"` — mismatched with the project's C++20; may cause intelliSense issues
