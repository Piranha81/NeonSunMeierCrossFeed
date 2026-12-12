# AGENTS.md — NeonSunMeierCrossFeed

## Build and distribution

- Use CMake 3.22+, C++20 and the debug/release presets or the native generator commands in [docs/BUILD.md](docs/BUILD.md).
- Preserve JUCE 8.0.13. Use SHA-256-verified upstream archives or documented local copies of pinned sources. Keep machine-specific paths in ignored local settings.
- Build VST3 and CLAP on Windows x64, VST3/AU/CLAP on macOS Universal (12.0+), and VST3/CLAP/LV2 on Linux x64 (Ubuntu 22.04 userspace, glibc 2.35, GCC 11).
- Standalone is disabled by default and exclusively for explicit local GUI work. It never ships or runs in CI.
- Preserve names and the existing wrapper/parameter identities. Use CLAP ID `com.neonsun.meiercrossfeed` and LV2 URI `urn:neonsun:plugin:meiercrossfeed`.
- Edit the authoritative `VERSION` via `python scripts/version.py`. Validate with CTest (Catch2 3.7.1 DSP tests), pluginval at strictness 5, clap-validator, and LV2 discovery on Linux. Package validated native artifacts with the stable filenames and checksums in [docs/PACKAGING.md](docs/PACKAGING.md).
- The GitHub workflow builds, tests, validates and packages. Release publication needs a separate authorized operation.

## Architecture

Core CMake targets:

| Target | Type | Description |
|--------|------|-------------|
| `crossfeed_dsp` | `INTERFACE` (header-only) | Pure C++20 DSP, **no JUCE dependency** |
| `CrossfeedPlugin` | Shared code library | JUCE AudioProcessor + Editor, common to all wrappers |
| `CrossfeedPlugin_VST3` | VST3 bundle | VST3 on all three platforms |
| `CrossfeedPlugin_CLAP`, `CrossfeedPlugin_AU`, `CrossfeedPlugin_LV2` | Plug-in wrapper | Platform-dependent distribution matrix |
| `CrossfeedPlugin_Standalone` | Executable | Opt-in local app for GUI work |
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
JUCE/                              — optional local source copy (gitignored)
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

- The plug-in preserves stereo input/output, no MIDI, and the existing mono bypass.
- Preserve manufacturer `NeonSun`, product `Meier Crossfeed`, manufacturer code `NsMC`, and plug-in code `CrFd`.
- Binary resources use `juce_add_binary_data(PluginResources SOURCES ...)` and `BinaryData.h`.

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

## Authorization

Ask before Git state changes or remote Git/GitHub operations, including dependency acquisition via Git. Each operation requires separate approval. Inspect the working tree without optional locks. Preserve DSP, GUI, parameter semantics, and existing work. Consult the user on architecture, JUCE upgrades, licensing, compatibility baselines, visible IDs and material installer changes. Use English throughout.
