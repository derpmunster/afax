# Add or change a factory preset

Read this before you touch a preset table. Chains of effects: [stacks.md](stacks.md).

Stacks and people's stars find a preset by effect and **name**, and projects show the name of the last one loaded. Nothing goes by its place in the list. So a released name is frozen, and the order in the files is free: the browser sorts by category.

A preset holds only the controls it changes. Loading it sets every other control of the effect to its default, Mix and Amount to 100 % and Motion off, unless it names them. Input, Output, Set Level and Focus stay. In Viritys, Key, Scale, A4, Live, Strict Key and the notes stay too, unless it names them (`keptByFactoryPresets()`).

## Add one

1. A row in the effect's table: `src/<Effect>Presets.cpp` for the newer effects; for the others `src/Presets.cpp`, with starting points in `src/StartHerePresets.cpp`. The table's comment says what the numbers of lists mean.
   ```cpp
   { e, "Lo-Fi: Kitchen Radio", { { "low", -6.0f }, { "lowat", 6.0f }, { "level", 1.0f } }, P::character },
   ```
   Names of controls are the ones after the dot in the ID; `mix` and the `motion...` ones stand for themselves. Lists and switches are numbers.
2. **The name** is `Category: Name`, with a category from `presetCategories()` in `src/Presets.cpp`. That list is frozen: a new category only if nothing fits. US English, no makers, no artists, and not a name this effect already has.
3. **The purpose** (`P::transform`, `character`, `fit`, `fix`) is what the browser filters by. Left out, it is guessed from the name (`src/PresetTags.cpp`).
4. **Its loudness** is part of the sound: as loud as what goes in. Use the effect's own `level` or gain. A preset can't set Output.
5. Pitch: presets that join a song move by octaves, fifths and fourths only (D54). Long reverbs keep their highs (D130). For Motion's target use the control's name, as `src/MovementPresets.cpp` does with `to ("flainsari.feedback")`, never a number.
6. **Raise the counts:** the effect's number in "The big preset lists are distinct..." in `tests/WorkflowTests.cpp` (a minimum, so an old number passes too) and the total in `README.md`. Manual, Quick Start and Preset Reference count for themselves.

Limits that tests hold: 9 to 12 presets named *Start Here* per effect, with at least two each to transform, to give character and to fit; Maisteri and Kuri-Kalle have none of these limits. **Takakontti has 16 presets, 6 of them *Start Here*, and stays there** (the owner's wish, D79).

## Change one that is released

- **Another sound, same name** is allowed if the owner wants it (D19, D57, D89). Songs keep the settings they were saved with. **The stacks do not:** each is built from presets by name, so one that uses the changed preset changes too. Find them with `git grep -n '"<name>"' src/StackPresets.cpp`, and write the old values into those steps.
- **Another name:** add old and new name to `renamedPresets` in `src/Presets.h`, or stars are lost and old projects show a name that isn't there. `tests/SpellingTests.cpp` tests every pair. Change the name in `src/StackPresets.cpp` too: there a test stops on an unknown one.
- **Taking one out:** not done since names were frozen in 0.5.0. A star on it would lead nowhere.

## Check

```sh
build/tests/afax_tests "[presets],[spelling],[browser]"       # All tests passed
cmake --build build --target afax_preset_check
build/afax_preset_check loops <key>                           # seconds; "... checks, 0 broken", and a line for each fault
build/afax_preset_check wide --wide --presets <key>           # many recordings, three levels, wider limits (`checkOn()` has them)
```

What the loops are and how to make them: [measure.md](measure.md#loops). The tool asks for loudness within 1.5 dB, peaks at or below 0 dBFS, at most 3 dB lost in mono, a change that can be heard, and no near-copy of another preset. It returns 1 if anything is broken. **"0 checks, 0 broken" means that nothing was tested,** as after a typing error in the key. A preset that breaks a rule on purpose gets a line with the reason in `tools/PresetExceptions.inc`.

It is not a part of the build on GitHub (D35), so nobody else will notice.

## A complete answer or change also covers

- The stacks that use it, and `renderstacks` before and after ([measure.md](measure.md)).
- Every sample rate: `afax_audit rates <key>`; silence at the start: `[silence]`.
- Key input: a preset that needs one has "(needs key input)" in its name.
- The manual, if it names the preset; the reel, if it plays it (`git grep -n '"<name>"' tools/DemoReel.cpp docs/manual`).
- The owner's ears. The numbers only say that a preset is safe.
