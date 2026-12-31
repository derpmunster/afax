# The FL Studio wrapper, saved state, libraries, an effect's name

Four changes around the effects. The parts they touch are drawn in [architecture.md](../architecture.md).

## The native FL Studio plugin

All of it is `fl/AfaxFl.cpp`, a thin adapter: engine, window and saved state are the VST3's. A new feature belongs in `src/`, not here. What is special to it:

- FL gets parameters in the order of `fl/FlParamIds.inc`, as whole numbers from 0 to 65,536, and every text through `toAscii()`, which takes the dots off Finnish letters and drops any other sign it doesn't know.
- The key input is the first mixer track that is sidechained to the plugin's track.
- The state is `getStateInformation()` behind its length. **On opening, a state over 16 MB is ignored without a word** (`maxStateBytes`), so never put audio into a project.
- The right-click menu on a control is FL's own, fetched entry by entry (`FlMenu`).

It builds only on Windows. `tests/FlHost.cpp` loads the DLL as FL does, on GitHub, so a pull request is the test. It is a stand-in: only the owner can try FL Studio itself.

## Something new in what a project saves

A control saves itself ([parameters.md](parameters.md)). For anything else:

1. **Of the window** (a view, a size): a property in `EXTRAS`, in `getStateInformation()` and `setStateInformation()`, and in `toEditorTree()` and `fromEditorTree()` if each effect of a chain has its own.
2. **Of the sound** (such as the path of a cabinet file): a property on `state.state` is saved and loaded with the parameters. Added effects, saved stacks and copies need it in `toSound()` and `fromSound()`, users' presets in `load()` and `saveUser()` in `src/Presets.cpp`. Follow `CabinetFile::pathProperty` through the code.
3. **When it is missing, the project is older:** choose what that means. Raising `stateVersion` does nothing ([T8](../TRAPS.md)).
4. No lock that the audio thread may wait for: hosts save from any thread.

Check: `build/tests/afax_tests "[state],[stack],[processor],[presets]"`, and a test that takes the property out of a saved state and opens it, as `tests/V100Tests.cpp` does.

## JUCE and the other libraries

Versions are pinned: JUCE and clap-juce-extensions in `CMakeLists.txt`, Catch2 in `tests/CMakeLists.txt`, the FL SDK in `fl/CMakeLists.txt`. clap-juce-extensions stands on a commit, because its last release doesn't build with this JUCE (D6), so change those two together. One at a time otherwise, with nothing else in the pull request:

1. Compare presets and stacks before and after ([measure.md](measure.md#is-it-still-the-same-sound)): JUCE's filters, oversampling and FFT are in the sound.
2. Look at the pictures of all effects: text is drawn by JUCE.
3. `THIRD_PARTY_NOTICES.md`, and the version in [measure.md](measure.md). A new library needs a license that allows a free, closed plugin, and the owner's yes.
4. All of GitHub's jobs. Ask the owner to open an old song in FL Studio before a release.

## Another name for an effect

Only what is shown changes, never key, class, file or ID (D10): the third value in its row of `src/effects/EffectRegistry.cpp`. Hosts then list its controls under the new name, and automation stays. `git grep -n "<old name>"` finds the rest: tooltips, tests, manual, Quick Start, snippet, README, the tables in [architecture.md](../architecture.md#names-on-screen-and-names-in-the-code) and [themes.md](../themes.md), the reel. Preset and stack names are frozen or go by [presets.md](presets.md). Old release notes and decisions stay as they are.

## A complete answer or change also covers

- All formats: what the FL plugin does by itself, the others get from JUCE.
- Projects from older versions, chains, and what an older ÄfÄX does with the new project.
- `docs/architecture.md`, a decision, the release notes, and the owner's yes for a name.
