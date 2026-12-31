# What Poljin is made of

| Component | Used for | License |
|---|---|---|
| Takatalvi, commit 38f3e2b | pedals, amps, cabinets, parts of the window | Eetu's own |
| ÄfÄX | sound technology, FL Studio shell, tests | Eetu's own |
| JUCE 8.0.15 and what comes with it (VST3 SDK, Audio Unit SDK, HarfBuzz, SheenBidi, zlib, libpng, JPEG, FLAC, Ogg Vorbis) | plugin formats, window | as in ÄfÄX's `THIRD_PARTY_NOTICES.md` |
| CLAP and clap-juce-extensions cacbc07 | CLAP | MIT |
| Inter, a subset | text in the window | SIL Open Font License 1.1, `src/ui/fonts/` |
| Neural Amp Modeler Core 0.6.2 | plays the user's own amp captures | MIT, © 2023 Steven Atkinson |
| Eigen 5.0.1 | arithmetic for it | MPL 2.0: its files unchanged, and the notice says where they are |
| JSON for Modern C++ 3.12.0 | reads the captures | MIT |
| fpsdk 1.0.3 | native FL Studio plugin | package MIT; the SDK's files are Image-Line's, fetched at build time and never committed |

Only for building and testing: pluginval (GPLv3, a separate program), ngspice (BSD, references for the circuits).

Recordings: none are in the repository or the plugin. For measuring and for the clips of listening point 1:
[Guitar-TECHS](https://zenodo.org/records/14963133), CC BY 4.0; whoever publishes such a clip names it.
Poljin's own license is `poljin/LICENSE.txt` (Eetu's yes: 2026-12-31). What ships with it: `poljin/THIRD_PARTY_NOTICES.md`.
