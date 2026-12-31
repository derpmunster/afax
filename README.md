# ÄfÄX

One plugin, twenty-four effects, up to eight of them in a chain. Pick an effect from the selector and the sound engine and the whole look switch to it. Add more with one click, move them into order, or load one of 429 ready-made stacks. Every effect is deep under the hood but opens in a simple view.

| Effect | What it is | Faceplate |
|---|---|---|
| Iikuu | Parametric EQ | IQ test |
| MultiKompro | Multiband compressor | Recycling center |
| Maisteri | Mastering suite | University |
| PaineKompura | Single-band compressor | Tire compressor |
| Kaikuu | Delay | Submarine |
| Kaivo | Reverb | A well |
| Väpättäjä | Retro flanger | Propeller cap |
| Piu-Pau | Phaser | Retro laser gun |
| Räyhääjä | Distortion with amp and cabinet models | Suomirock |
| Murskaaja | Bitcrusher with Sampler, Console and Broken Digital models | Construction site |
| Nakkimuki | Fattener with Lard punch | The nakkimuki itself |
| Kuri-Kalle | Hard limiter | Accountant |
| Shhh! | De-esser | Isolation room |
| Monistaja | Chorus with vintage poly-synth and pedal models | Office |
| Löyly | Analog warmth and grain: Tube, Tape, Console, Transformer and Vinyl | Smoke sauna |
| Suodatin | Filter: 21 types including ring modulation and frequency shift, two filters with five routings, envelope follower, LFO and step sequencer | Car garage |
| Peikko | Pitch and formant, each without the other, for voices, drums and chords; grains and freeze | A troll in the forest |
| Takakontti | Bass booster: lift, overtones for small speakers, even notes | A subwoofer in the boot of a green saloon |
| Viritys | Pitch correction in the key of the song, from unheard to hard steps; Mumble, harmonies and Find Key | A tuned moped |
| Tuiske | Vocal air: lifts breath and shine in quiet sounds and leaves loud ones alone; tells an S from a breath; Crush | A windsock in a blizzard |
| Portsari | Gate that listens for a kick, a snare or a voice; Duck, Expand, Soft Tail and Find Threshold | A disco door and its bouncer |
| Hanuri | Detune & Pitch Echo: two voices a few cents apart, or echoes that climb and fall; Age goes from clean to the first digital box of 1975 | A summer dance pavilion and its accordion |
| Majakka | Tremolo in four kinds (lows against highs, lamp, tube, side to side), in time or as fast as you play; Shape, Lean and rhythms | A lighthouse at night |
| Hella | Vintage EQ: Low and Low Cut that work together, broad Mid and High on fixed rings, tube or console Drive | A kitchen stove and a pot |

Formats: **VST3** and **CLAP** (Windows, macOS), a **native FL Studio plugin** (Windows) and **AU** (macOS).

The controls sit in the same places on every effect; the faceplate and its working instrument change. How the look is built: [docs/themes.md](docs/themes.md).

## Status

All 24 effects have a Simple and an Advanced view and 1,835 factory presets sorted by purpose and source, plus Amount (one knob for the whole setting), Motion (one control that moves by itself), user presets, four versions to compare, Level Match and undo/redo. Limits and faults that are known: [KNOWN_ISSUES.md](KNOWN_ISSUES.md). What is released and what is being worked on: [docs/STATUS.md](docs/STATUS.md).

Screenshots of every effect are in [docs/gallery](docs/gallery). The demo reel (nearly seven minutes, attached to every numbered release; its brief is [docs/prompts/DEMO_REEL.md](docs/prompts/DEMO_REEL.md)) is rendered by `tools/DemoReel.cpp`: build the `afax_demo_reel` target and run `xvfb-run -a build/afax_demo_reel <folder> --loops <folder of dry loops>` on Linux (needs ffmpeg). `tools/reel/make_standin_loops.py`, `tools/reel/make_recorded_loops.py` and `tools/reel/make_kit_loops.py` (which needs a checkout of NiilBongo) fill the folder of loops. It also writes the chapter timings for a website: `timings.json` (when each scene starts, when its effect comes on and when it ends), `chapters.vtt` (WebVTT chapters for an HTML5 video) and `timings.txt` (a plain list that also works as YouTube chapters); the MP4 carries the same chapters.

## Downloads

Ready-made builds, the install steps and the demo reel are on [eetusalin.fi/projects/afax](https://eetusalin.fi/projects/afax/). Each version has an installer for either system:

- **Windows:** [AfAX-Windows-x64-Setup.exe](https://github.com/derpmunster/afax/releases/latest/download/AfAX-Windows-x64-Setup.exe) puts in the VST3, the CLAP and the native plugin for every FL Studio it finds.
- **Mac:** [AfAX-macOS-Universal.pkg](https://github.com/derpmunster/afax/releases/latest/download/AfAX-macOS-Universal.pkg) puts in the VST3, the AU and the CLAP, for Apple and Intel processors.

Run a newer installer to update. A new yearly FL Studio gets a folder of its own, so run the installer again after you install one. Your own presets, in `Documents/AfAX`, are never touched. What to do when Windows or macOS warns about the file, and how to remove ÄfÄX, is in the [manual](docs/manual/AFAX_Manual.md#installation).

There is also a zip for each system for copying the files into place by hand, and `SHA256SUMS.txt` to check a download. How releases are made: [docs/RELEASING.md](docs/RELEASING.md).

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

### Trying out the VST3 you built

- **Windows:** copy `AfAX.vst3` to `C:\Program Files\Common Files\VST3\`, then in FL Studio open *Options → Manage plugins → Find installed plugins*.
- **macOS:** copy `AfAX.vst3` to `/Library/Audio/Plug-Ins/VST3/`, where the installer puts it too, then rescan in FL Studio's plugin manager.

## Working on the code

[CLAUDE.md](CLAUDE.md) is where to start, for people and coding agents alike: the rules that must hold, how to build and test, and what to read for which task. How the parts fit together is in [docs/architecture.md](docs/architecture.md). The first specification, [docs/BUILD_PROMPT.md](docs/BUILD_PROMPT.md), is history: ÄfÄX has moved on from it.

## License

ÄfÄX is **freeware**: free to download and use for personal and commercial work, with no royalties. You may share the unmodified installers and zips. Selling it, or changing and redistributing it, needs written permission. The source is published so you can see how it works and build it yourself, but it is not open source. Full terms are in [LICENSE.txt](LICENSE.txt).

ÄfÄX is built with JUCE under the JUCE 8 Starter license. Other third-party components and their licenses are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
