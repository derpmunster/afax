# ÄfÄX

One plugin, fourteen effects. Pick an effect from the selector and the sound engine and the whole look switch to it. Every effect is deep under the hood but opens in a simple view.

| Effect | What it is | Look inspired by |
|---|---|---|
| Iikuu | Parametric EQ | HIFK |
| MultiKompro | Multiband compressor | Kärpät |
| Maisteri | Mastering suite | Leijonat |
| PaineKompura | Single-band compressor | Ässät |
| Kaikuu | Delay | TPS |
| Kaivo | Reverb | Lukko |
| Väpättäjä | Retro flanger | Jokerit (90s) |
| Feisseri | Phaser | Pelicans |
| Dissari | Distortion | JYP |
| Bittikrässäri | Bitcrusher | KooKoo |
| Nakkimuki | Fattener | KalPa |
| Limitteri | Hard limiter | SaiPa |
| Diiässäri | De-esser | Vaasan Sport |
| Monistaja | Chorus | Jukurit |

Formats: **VST3** (Windows, macOS), a **native FL Studio plugin** (Windows), plus CLAP, AU (macOS) and Standalone.

> Visual themes are inspired by Finnish hockey culture. ÄfÄX is not affiliated with or endorsed by any club, Liiga or the Finnish Ice Hockey Association.

## Status

All 14 effects have working DSP (first versions) and a Simple and an Advanced view. Presets, A/B snapshots and gain-matched bypass are next. See [PLAN.md](PLAN.md), [PROGRESS.md](PROGRESS.md) and [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

Screenshots of every effect are in [docs/gallery](docs/gallery).

## Building

Requirements: CMake 3.25+, a C++20 compiler (MSVC 2022, Xcode 15+, or GCC 13/Clang 16 on Linux). Dependencies (JUCE 8, Catch2, clap-juce-extensions) are fetched automatically.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Plugins land in `build/AFAX_artefacts/Release/<Format>/`.

For a macOS universal binary add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`.

### Native FL Studio plugin (Windows)

Same engine, window and presets as the VST3, but FL treats it as one of its own effects: right-click a control for FL's automation and link menu, values show in FL's hint bar, and the mixer's sidechain routing feeds the key input directly.

Copy the folder `build/AFAX_artefacts/Release/FL/AfAX` to `C:\Program Files\Image-Line\FL Studio 2026\Plugins\Fruity\Effects\`, then restart FL Studio. Projects made with the VST3 keep using the VST3; the two are separate plugins to FL.

The FL SDK headers belong to Image-Line and are downloaded at configure time, not stored here.

### Installing the VST3 for FL Studio (dev builds)

- **Windows:** copy `AfAX.vst3` to `C:\Program Files\Common Files\VST3\`, then in FL Studio open *Options → Manage plugins → Find plugins*.
- **macOS:** copy `AfAX.vst3` to `~/Library/Audio/Plug-Ins/VST3/`, then rescan in FL Studio's plugin manager. Unsigned builds may need `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/AfAX.vst3`.

## Long-running build prompt

[docs/BUILD_PROMPT.md](docs/BUILD_PROMPT.md) is the full spec an autonomous coding agent works from.

## Licence

ÄfÄX is **freeware**: free to download and use for personal and commercial work, with no royalties. You may share the unmodified release zips. Selling it, or changing and redistributing it, needs written permission. The source is published so you can see how it works and build it yourself, but it is not open source. Full terms are in [LICENSE.txt](LICENSE.txt).

ÄfÄX is built with JUCE under the JUCE 8 Starter licence. Other third-party components and their licences are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
