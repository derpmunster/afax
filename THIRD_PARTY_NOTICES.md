# Third-party notices

ÄfÄX itself is freeware (see [LICENSE.txt](LICENSE.txt)). It is built with the
components below, each under its own licence. Only the typeface is stored in
this repository (`assets/fonts`, with its licence): CMake downloads the rest at
pinned versions when you configure the build.

## Shipped inside the plugins and the app

| Component | Used for | Licence |
|---|---|---|
| [JUCE](https://github.com/juce-framework/JUCE) 8.0.15 | Audio engine, plugin formats, user interface | [JUCE 8 End User Licence Agreement](https://juce.com/legal/juce-8-licence/), Starter tier (JUCE is also offered under AGPLv3, which ÄfÄX does not use) |
| VST 3 SDK, bundled with JUCE | VST3 plugin format | MIT, © Steinberg Media Technologies GmbH |
| Audio Unit SDK, bundled with JUCE (macOS) | AU plugin format | Apache 2.0, © Apple Inc. |
| HarfBuzz, bundled with JUCE | Text shaping | "Old MIT" licence |
| SheenBidi, bundled with JUCE | Text direction | Apache 2.0 |
| zlib, libpng and the IJG JPEG library, bundled with JUCE | Compression and images | zlib licence, zlib/libpng licence, Independent JPEG Group licence |
| FLAC and Ogg Vorbis, bundled with JUCE | Audio file reading in the standalone app | BSD-style licences |
| [IBM Plex Sans Condensed](https://github.com/IBM/plex) | All text in the window | SIL Open Font License 1.1, © 2017 IBM Corp. with Reserved Font Name "Plex". Included unmodified. |
| [CLAP](https://github.com/free-audio/clap) and [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) | CLAP plugin format | MIT |
| FL Studio plugin SDK, from the [fpsdk](https://crates.io/crates/fpsdk) 1.0.3 package | Native FL Studio plugin (Windows) | Package: MIT, © Tonika. The SDK's C++ files are © Image-Line Software and are used as published for FL Studio plugin developers. |

The full licence texts for the components bundled with JUCE are listed in
JUCE's [LICENSE.md](https://github.com/juce-framework/JUCE/blob/master/LICENSE.md)
and sit next to each component in the JUCE source.

## Used only to build and test, not shipped

| Component | Used for | Licence |
|---|---|---|
| [Catch2](https://github.com/catchorg/Catch2) | Unit tests | Boost Software Licence 1.0 |
| [pluginval](https://github.com/Tracktion/pluginval) | Plugin checks in CI | GPLv3 (run as a separate program) |
