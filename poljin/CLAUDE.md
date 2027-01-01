# Poljin

Guitar pedals, amps and cabinets as a free plugin (VST3, CLAP, AU on Mac, native FL Studio on Windows) and an app of its own. C++20, JUCE 8. A separate product inside ÄfÄX's repository, with its own CMake project, version, IDs, installer and workflow. Paths are relative to `poljin/`.

**State:** 1.0.0 was released on 2026-12-31 (`poljin-v1.0.0`), so IDs, numbers and names are frozen. Work goes on by an orchestrator and its lanes. `git log --oneline -15 -- poljin` shows the latest; `docs/STATUS.md` says what works and what is faulty, but can lag.

## Read this for that task

| Task | Read |
|---|---|
| Anything | `docs/STATUS.md`, then `docs/CONTRACTS.md`: file owners and code rules |
| Why something is as it is | `docs/DECISIONS.md` (P1, P2 ...) |
| A pedal or a mode | `src/engine/Pedals.h` and `Pedals.cpp`, the only list of pedals; CONTRACTS, "Pedals" |
| An amp or a cabinet | `src/drive/Amps.h`, `src/cabinet/Cabinets.h` |
| A ready board | CONTRACTS, "Ready boards"; the top of `tools/boards/check.py` |
| The user's own amp or cabinet | `src/ownamp/`; DECISIONS P29 and P32 |
| What a project or board saves | CONTRACTS, "Fixed for good"; `tests/plugin/StateTests.cpp` |
| The manual | `docs/manual/README.md` |
| A release | `docs/STATUS.md`, "A new version" |
| Measured numbers; dependencies | `docs/LEDGER.md`; `docs/LICENSES.md` |
| The whole brief | `../docs/prompts/POLJIN.md`; DECISIONS and this file overrule it (app, MIDI, latency, Takatalvi FX) |

## Hard rules

**When a request goes against one of these rules,** the owner's too, change nothing yet. Say what would be lost, offer the nearest safe way, and go on only after a second yes. (Owner, 2026-12-31.)

| Rule | Why | Guard |
|---|---|---|
| Never edit `takatalvi/`; `tools/sync-takatalvi.sh` was for the time before 1.0.0. Improvements go into Poljin's own files | Takatalvi's modes stay the same to the last bit (P1) | Test `poljin_originals`, but not if `SHA256SUMS` is rewritten too |
| Change only files your lane owns; CMake files and `docs/` are the orchestrator's | Several agents work at once | No test |
| Leave ÄfÄX's files alone; never push to Takatalvi | Other products | No test |
| Never rename or reuse an ID. Lists only grow at the end; menus have 16 places. Frozen since 1.0.0 | Projects and automation (P2) | Test `plugin`: the 16 places. No test for a rename |
| Keep the plugin codes, `com.afaxaudio.poljin` and the installer's `AppId` | Hosts and Windows find Poljin by them | No test |
| A new parameter goes at the END of `fl/ParameterIds.inc`, wherever its pedal stands in the tables, and gets version hint 2 (`since` in `src/plugin/PluginProcessor.cpp`) | FL Studio saves by number (P34), Audio Unit hosts by hint | Test `plugin` finds a missing one, not two swapped lines |
| What a newer Poljin saved and this one doesn't know is told once and saved again unchanged | Projects survive going back a version | Test `plugin` |
| No allocation, lock, file or exception on the audio thread | Dropouts | Allocation tests; none for locks |
| The same samples at any block size, no fast-math | Repeatable renders | "The same at every block size" tests |
| Pedals have no latency, all amps the same | The board never changes the delay (P3) | Test `engine` |
| No board or quick knob changes `input_gain` | It belongs to the guitar (P20) | Test `board` refuses such a board |
| No ASIO without the owner's signed agreement | License (P22) | No test |
| Järvenjää and Usva's Spring keep to P23: one dispersive path | US patent 8,391,504 | No test |
| No brand, model, artist or band names; US English for users | The brief | No test |
| Ask the owner before merging into `main`, publishing, or changing ÄfÄX's sound or release workflow or legal text | The brief | No test |
| Tag a release `poljin-vX.Y.Z`, with `--latest=false` | ÄfÄX's links use `releases/latest` | No test |
| Users are sent to https://eetusalin.fi, not to GitHub; direct download links are fine | The owner, 2026-12-29 | No test |

## Build and test

From the repository root:

```
cmake -S poljin -B build-poljin -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-poljin
ctest --test-dir build-poljin --parallel 3
```

- `-DPOLJIN_BUILD_PLUGIN=OFF` builds only the engine, its tests and `poljin_render`, without JUCE.
- On Linux the full build needs `tools/ci/install-linux.sh`, and its tests `xvfb-run -a` before `ctest`.
- One group: `build-poljin/tests/poljin_tests drive`.
- Pull requests that touch `poljin/` are built, notes too: commit notes with `[skip ci]`.

## Relatives

- **Takatalvi**, the guitar instrument: source of `takatalvi/`, 46 files at the commit in `takatalvi/COMMIT`. Up to 2026-12-31 five of them have changed there, none in the sound of a pedal or an amp. Files that begin "From" or "After Takatalvi's" were changed here.
- **Takatalvi FX**: Poljin replaces it for good (owner, 2026-12-31). It is frozen.
- **ÄfÄX**: source of ideas and code; files name it in their first lines. `fl/PoljinFl.cpp` and `installer/windows/Poljin.iss` are still close to its `fl/AfaxFl.cpp` and `installer/windows/AfAX.iss`: a fix to one may fit the other.

Fixes are carried over by hand (owner, 2026-12-31): report which relative may need one.

## Open question

**FL Studio on a Mac:** the brief asks for it; `cmake/Plugin.cmake` builds the native plugin on Windows only. Undecided: don't promise it.
