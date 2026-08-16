# NeonSun Meier Crossfeed

> A lightweight VST3 plugin that brings Jan Meier's natural crossfeed into your DAW — transparent speaker-like listening on headphones, with no artifacts and no adaptation period.

<!-- UI screenshot placeholder — drop a screenshot of the plugin window here -->
![Plugin UI](https://via.placeholder.com/290x340/1e1e1e/aaaaaa?text=Meier+Crossfeed+UI)
<!-- TODO: replace the placeholder above with a real screenshot, e.g. docs/screenshot.png -->

---

## Why I built this

Over many years of working with audio, I've tried several tools designed to make headphone mixing and mastering feel closer to listening on speakers in a room.

The problem with headphones is that each ear hears only its own channel. On speakers, the sound from the right speaker also reaches the left ear — attenuated and delayed — and the room adds its own reflections. On headphones all of these spatial cues disappear: the soundstage collapses "inside the head", hard-panned instruments feel like unnatural pressure on the ears, and judging stereo width becomes unreliable.

I've tried various solutions, commercial and otherwise. Each had its pros, but also its cons: room simulations that sounded like reverb slapped on top of the song, or processors that introduced comb filtering or phase issues — often requiring an adaptation period just to get used to the artifacts.

I wanted something more transparent: a natural crossfeed with no adaptation period. During my research I came across [meier-audio.de/crossfeed.html](https://www.meier-audio.de/crossfeed.html), which describes a simple, natural-sounding approach with no artifacts. So I decided to implement it as a plugin compatible with most DAWs.

## How it works

A conventional crossfeed mixes a delayed, attenuated copy of each channel into the other — but for centered (mono) content this creates comb filtering. Meier's natural crossfeed instead generates crossfeed only for off-center content: a mono signal passes through unaltered, keeping the frequency response flat, while the more off-center a source is, the stronger its crossfeed. The effect is deliberately subtle: no room simulation, no reverb — just the minimal cues needed for natural, fatigue-free headphone listening.

## Features

- Natural, transparent crossfeed based on Jan Meier's extended filter
- No comb filtering or phase artifacts on centered content
- No adaptation period needed
- Adjustable crossfeed amount, filter frequency, and bass compensation — `depth`, `crossfeedGainDb`, `midFrequencyHz`, `highFrequencyHz`, `bassCompensationDb` (plus `bypass`)
- Low CPU usage — header-only DSP core
- VST3, compatible with most DAWs

| Parameter              | Range (default)        |
| ---------------------- | ---------------------- |
| `depth`                | 0–100% (50%)          |
| `crossfeedGainDb`      | −24 to 0 dB (−6.0)     |
| `midFrequencyHz`       | 300–1500 Hz (700)      |
| `highFrequencyHz`      | 1500–6000 Hz (2900)    |
| `bassCompensationDb`   | 0–6 dB (0.0)           |
| `bypass`               | on/off (off)           |

## Installation

Download the latest plugin from the [Releases](../../releases) page and copy the `Meier Crossfeed.vst3` file into your system VST3 folder: `C:\Program Files\Common Files\VST3\` (Windows) or the per-user `%LOCALAPPDATA%\Programs\Common\VST3\`. Then rescan plugins in your DAW. <!-- TODO: only a Windows 64-bit VST3 is built in this repo (Contents/x86_64-win); no macOS/Linux or AU build is currently produced. -->

## License & Acknowledgements

Released under the [MIT License](LICENSE) — free to use, modify, and distribute.

This plugin is an independent implementation of the natural crossfeed concept described by Jan Meier at [meier-audio.de/crossfeed.html](https://www.meier-audio.de/crossfeed.html). It is not affiliated with or endorsed by Meier-Audio.

Built with [JUCE](https://github.com/juce-framework/JUCE).
