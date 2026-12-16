# NeonSun Meier Crossfeed

> A lightweight audio plugin that brings Meier's natural crossfeed into your DAW — transparent speaker-like listening on headphones, with no artifacts and no adaptation period.

A minimal, low-CPU crossfeed plugin for mixing, mastering, and casual listening on headphones. It applies Jan Meier's extended "natural crossfeed" algorithm to recreate the gentle acoustic crosstalk of speakers in a room — without reverb, comb filtering, or any break-in period.

![Plugin UI](plugin_ui.png?v=2)

---

## Why I built this

Over many years of working with audio, I've tried a lot of tools designed to optimize headphone use for mixing and mastering — tools that aim to make headphone listening closer to listening on speakers in a room.

One problem with working on audio material — or simply listening to music — on headphones is the exaggerated separation between the channels. On speakers, sound from the right speaker reaches not only the right ear but also, attenuated and delayed, the left ear; the room adds reflections on top of that. On headphones, each ear hears only its own channel, so all directional cues vanish. The soundstage gets stuck "inside the head", hard-panned instruments feel like unnatural pressure on the ears, and the brain misses the logical spatial clues it's wired to expect — which, subconsciously, causes mental stress and listening fatigue. It also makes judging stereo width unreliable when mixing: what sounds balanced on headphones can translate poorly to speakers.

I've tried various solutions, commercial and otherwise, and each had its pros but also several cons: room simulations that sounded like reverb slapped on top of the song, or processors that introduced comb filtering or phase issues. Often these tools even require an adaptation period just to get used to the artifacts they introduce.

But I wanted a more transparent tool, one that applies a natural crossfeed and doesn't require any adaptation period. During my research I came across [meier-audio.de/crossfeed.html](https://www.meier-audio.de/crossfeed.html), which describes a simple, natural-sounding approach to simulating speaker listening on headphones — one that introduces no artifacts and needs no adaptation time. So I decided to implement it as a plugin compatible with most DAWs.

## How it works (the Meier natural crossfeed)

A conventional crossfeed mixes a delayed, attenuated copy of each channel into the other; the amount is frequency-dependent and stronger at low frequencies. The catch is that for centered (mono) content, the delayed copy interferes with the original signal and creates comb filtering — the frequency response is no longer flat.

Meier's "natural crossfeed" works differently: it generates crossfeed only for off-center content. A mono signal passes through unaltered, so the response stays flat and the comb-filter effect is eliminated. The more off-center a source, the stronger its crossfeed and the longer its delay.

The extended filter yields natural delay times up to about 3 kHz (the crossfeed signal sits around −6 dB at ~2.9 kHz, with the effective delay decreasing from ~300 to ~250 µs), covering most of the range our directional hearing relies on (~2 kHz). The result is deliberately subtle: no room simulation, no reverb — just the minimal cues needed to make headphone listening natural and fatigue-free.

> **Credit:** This plugin is an independent implementation of the concept described by Meier Audio at [meier-audio.de/crossfeed.html](https://www.meier-audio.de/crossfeed.html). It is not affiliated with or endorsed by Meier-Audio.

## Features

- **Natural, transparent crossfeed** based on Meier Audio's extended filter — speaker-like cues on headphones, without artificial reverb.
- **No comb filtering or phase artifacts** on centered (mono) content — mono stays flat, only off-center sources are crossfed.
- **No adaptation period** needed; the effect is subtle by design and free of the artifacts other tools require you to "get used to".
- **Adjustable** crossfeed depth, crossfeed gain, mid and high filter frequencies, and bass compensation (see the parameters table below).
- **Low CPU usage** from a lightweight header-only DSP core.
- **Click-free bypass** — the crossfeed gain is ramped out over ~20 ms instead of being switched off in a single sample, and the dry path is never scaled, so bypass is a bit-exact passthrough.
- **Live crossfeed activity streaks** around the Depth knob, driven by the signal the DSP is actually injecting (dark in silence, dimmed while bypassed).
- **Multi-format build**, with VST3, CLAP, AU, and LV2 available according to platform.

The parameters exposed to the DAW (verified in the source):

| Parameter                  | Display name      | Range           | Default | Unit |
| -------------------------- | ----------------- | --------------- | ------- | ---- |
| `depth`                    | Depth             | 0 – 1           | 0.5     | %    |
| `crossfeedGainDb`          | Crossfeed Gain    | −24 to 0        | −6.0    | dB   |
| `midFrequencyHz`           | Mid Frequency     | 300 – 1500      | 700     | Hz   |
| `highFrequencyHz`          | High Frequency    | 1500 – 6000     | 2900    | Hz   |
| `bassCompensationDb`       | Bass Compensation | 0 – 6           | 0.0     | dB   |
| `bypass`                   | Bypass            | on / off        | off     | —    |

> **Depth** is shown as a 0–100 % knob; the underlying parameter is a 0.0–1.0 float.

> The UI shows a single **Depth** knob in the main panel, with **Bass Comp**, **Trim** (crossfeed gain), **Mid Freq**, and **High Freq** under an **Advanced** toggle.

## Build and distribution

Windows x64 and Linux x64 are stable distribution targets. All macOS Universal formats are experimental.
See [build and validation](docs/BUILD.md) and [packaging and distribution](docs/PACKAGING.md).
Configure from a supported native compiler shell. Build outputs are kept under the build directory.

## License

NeonSun-owned source is licensed under the [MIT License](LICENSE). The plug-in is free for personal and commercial use. Bundled components have separate [license notices](THIRD_PARTY_NOTICES.txt).

## Acknowledgements

- **Meier Audio / [Meier-Audio](https://www.meier-audio.de/crossfeed.html)** — for the natural crossfeed concept and the extended filter design this plugin implements. The original theory and write-up are his; this is an independent, unaffiliated implementation.
- **[JUCE](https://github.com/juce-framework/JUCE)** — the framework that powers the plugin and audio host interface.
- **[Catch2](https://github.com/catchorg/Catch2)** (v3.7.1, fetched automatically via CMake) — used for the DSP-layer unit tests.

---

<!-- TODO: add links to credits, changelog, and issue tracker once available. -->
