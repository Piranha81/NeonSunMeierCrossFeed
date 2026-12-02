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

Five CMake targets:

| Target | Type | Description |
|--------|------|-------------|
| `crossfeed_dsp` | `INTERFACE` (header-only) | Pure C++20 DSP, **no JUCE dependency** |
| `CrossfeedPlugin` | Shared code library | JUCE AudioProcessor + Editor, common to both formats |
| `CrossfeedPlugin_VST3` | VST3 bundle | The shipped plugin |
| `CrossfeedPlugin_Standalone` | Executable | Dev wrapper app for UI work without a DAW |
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
resources/                         — NS_logo.svg (embedded via juce_add_binary_data → BinaryData::NS_logo_svg)
```

## DSP

`src/dsp/MeierExtendedCrossfeed.h` is a header-only, JUCE-free implementation of
the Meier-style extended natural crossfeed. It is an independent implementation
of the published principle, not affiliated with or endorsed by Meier-Audio.

- Off-centre extraction `side = 0.5 * (L - R)`, so mono content is bit-exactly
  transparent and cannot comb-filter.
- `midFrequencyHz` sets a gentle −1.5 dB shelf knee; `highFrequencyHz` sets the
  frequency at which the crossfeed path sits at −6 dB, calibrated in closed form
  so the anchor holds at every legal knob setting.
- A fixed integer delay plus a 2094 Hz one-pole shaper gives ~300 µs of effective
  delay at low frequencies, falling to ~250 µs near 2.9 kHz.
- `bassCompensationDb` is a side-only low shelf, so it never touches mono content.
- Zero reported latency: the delay lives only inside the crossfeed branch and the
  dry path stays sample-aligned. `reportTotalLatency` is deliberately not called.

### Bypass

Bypass is handled inside the DSP, not by skipping processing. The crossfeed gain
is ramped to zero over ~20 ms, the filters and delay line keep running (so
leaving bypass never replays stale audio), and the gain snaps to exact zero once
the ramp settles. The dry path is never scaled, so bypass becomes a bit-exact
passthrough.

## Metering (Depth-knob aura)

`MeierExtendedCrossfeed::getCrossfeedActivity()` returns an envelope of the
signal actually injected into the outputs — the post-gain crossfeed path, so it
reflects both input level and how much crossfeed the current settings apply. It
uses an 8 ms attack, a 200 ms release and a −100 dBFS floor, and is exactly zero
for mono input, `depth == 0`, silence and bypass.

`CrossfeedAudioProcessor` copies it once per block into
`std::atomic<float> crossfeedActivity_` and bumps
`std::atomic<juce::uint32> activitySerial_` (both `memory_order_relaxed`). The
editor's `CrossfeedAura` reads only those two atomics from a 30 Hz timer: no
mutex, no shared audio buffer, and no allocation on the audio thread. Its 96
streak descriptors (direction, speed, dash fraction, gate, phase, colour, travel
limit) are rebuilt only when the geometry changes, from a fixed seed. Activity
sets travel extent, density and brightness; elapsed time advances the outward
motion. Drawing reuses 16 preallocated `juce::Path` buckets (colour × alpha).

## JUCE notes

- **JUCE is in-repo** (`./JUCE/`) but listed in `.gitignore`. Not a submodule. Each dev must provide their own copy.
- JUCE is located via `cmake/JUCE.cmake` which checks: `JUCE_ROOT` env var → `JUCE_DIR` env var → `./JUCE/` → `find_package(JUCE CONFIG)`.
- Plugin: VST3 (shipped) plus a Standalone dev wrapper; stereo in/out, no MIDI, no synth. Bypasses for mono input.
- Manufacturer: `PLUGIN_MANUFACTURER "Neonsun"`, product: `PRODUCT_NAME "Meier Crossfeed"` in CMakeLists.txt.
- Binary resources: use `juce_add_binary_data(PluginResources SOURCES ...)`, include `BinaryData.h`, access via `BinaryData::Filename_ext` / `BinaryData::Filename_extSize`.

## Plugin parameters (APVTS)

| Parameter | Range | Default |
|-----------|-------|---------|
| `depth` | 0–1, step 0.01 | 0.5 |
| `crossfeedGainDb` | −24–0 dB, step 0.1 | −6.0 |
| `midFrequencyHz` | 300–1500, step 1 | 700 |
| `highFrequencyHz` | 1500–6000, step 1 | 2900 |
| `bassCompensationDb` | 0–6 dB, step 0.1 | 0.0 |
| `bypass` | bool (button) | false |

## JUCE version quirks

- `Font::getStringWidth` removed — use `GlyphArrangement::getStringWidth(font, text)` instead.
- `Font(float, int)` ctor deprecated — use `Font(FontOptions(...))` instead.

## Tooling gaps

- No linter/formatter (no `.clang-format`, `.clang-tidy`, `.editorconfig`)
- No pre-commit hooks

## Accepted limitations

- Mono (1-channel) layouts bypass `processBlock` entirely, so the DSP delay line
  and filter states freeze while the host is in mono.
- The Depth-knob aura is not shown for mono content: the DSP generates no
  crossfeed, so the meter is exactly zero by construction.
- If the host stops calling `processBlock`, the aura takes ~0.5 s (15 timer
  ticks) to settle to rest instead of following the 200 ms release.
