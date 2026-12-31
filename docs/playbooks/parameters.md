# Add or change a control

Read this before you add or change a parameter, its range or its default. A new entry in a list: [choice-lists.md](choice-lists.md). A new sound for an old setting: [sound-fix.md](sound-fix.md).

FL Studio stores automation by a parameter's place in `fl/FlParamIds.inc`, and so does `motion_target`. The other formats know it by its ID, and Audio Unit hosts list it by version hint. Automation is a position from 0 to 1, projects store real values. That is where the rules come from.

## Add one

1. **The effect's header in `src/effects/`.** Append to `enum P` in front of `numParams`, and register it in `addParameters()` after all others, in the same order: `p(i)` finds a control by its place, and no test compares the two orders. The ID is `"<key>.<name>"` and stays for good.
2. **Version hint:** `setVersionHint (9);` in front of it, if no such line stands there yet. 8 was the last one released, with 1.4.0. Give all parameters of one release the same number, higher than any released one. JUCE sorts an Audio Unit's list by hint and then by a hash of the ID, so a lower hint would push it in between released ones. No test.
3. **Its place on screen** has nothing to do with the order: `setGroup ("...")` before it, `showBehind ("new", "other")`, `orderUiGroups()`. The `simple` flag puts it in Simple, which has 5 to 12 controls now: only what most people need. A test checks that they fit.
4. **The default must be neutral.** Projects from before it, and every factory preset that doesn't name it, get the default. If neutral isn't what a new instance should have, the old value goes into `legacyDefaults` in `src/Presets.h`. That works for projects, users' presets and versions 1 to 4, but **not for effects that were added to a chain** ([T5](../TRAPS.md)).
5. **`fl/FlParamIds.inc`: the ID as the last line.** The test `[fl]` prints what is missing. It does not notice two lines that changed places ([T1](../TRAPS.md)).
6. **`src/effects/ControlHelp.cpp`:** one sentence, up to 130 characters, with a period. It is the tooltip, and the manual prints it.
7. **Use it** with `p()`, `pi()`, `pb()`, and smooth it: Motion can move every knob but Lookahead, and a test listens to each. No common test listens to menus and switches: write one for yours. What stands still while it is off is cleared with a `dsp::Switch` before it starts again ([EFFECT_DSP](../EFFECT_DSP.md#nothing-out-of-silence-d102)).
8. **If it makes the effect stronger,** a line in `amountRules()` in `src/Movement.cpp`. (Changing a line that is there changes every song with Amount away from 100 %.) If it belongs to the song and not to the sound (a key, a tuning), into `keptByFactoryPresets()` in `src/Presets.cpp`: today that function only knows Viritys.
9. **If it makes a sound of its own or holds one,** `canRest()` and `rest()`. If another control can put it out of use, `usesControl()`.
10. A test in the effect's own file in `tests/`, and the effect's section in `docs/manual/AFAX_Manual.md`.

An example with all of it: `56a8a25` (Murskaaja's 45 to 33).

A parameter outside the effects, such as Focus, is added in `AfaxProcessor::createLayout()` in a group of its own: before `if (forHost)` if every effect of a chain has it, else behind that line. It also needs its place in `findParameters()` (`sharedParams`, or it won't wake a resting effect), in `belongsToEveryEffect()` for chains, in `isShared()` in `src/Presets.cpp` if presets reset it, in `Stack::resetShared()`, and in `Lines::capture()`.

## Change a released one

| Change | What it does to people's songs |
| --- | --- |
| ID, or taking it out | Never. Settings and automation are lost |
| Range or curve of the knob | Never. Automation and versions 1 to 4 store positions, so they would mean other values |
| Default | It changes every factory preset and stack that leaves it out, new instances, and projects from before the control existed. Projects saved since keep their own value. Give the new default to new presets instead, or do it like D40: on purpose, with every preset that relies on it looked at, and in the release notes |
| Label, tooltip, group, Simple or Advanced | Free |

## Check

```sh
cmake --build build --target afax_tests
build/tests/afax_tests "[fl]"                    # All tests passed
build/tests/afax_tests "[contract],[presets],[state],[ui],[look],[spelling]"
AFAX_ZIPPER=<key> build/tests/afax_tests "[motion][smoothing]"   # prints how loud each knob's movement is
build/tests/afax_tests "[silence],[rest]"
git diff fl/FlParamIds.inc                       # only lines with + at the end
```

Then prove that old presets and stacks sound the same ([measure.md](measure.md#is-it-still-the-same-sound)).

## A complete answer or change also covers

- Old projects, versions 1 to 4, users' presets and saved chains that lack it: they get the old sound.
- All formats: FL Studio's list, the Audio Unit's hint. Every parameter's name in plain letters for FL (the wrapper does it; the FL test looks).
- Both views, the manual, the tooltip, new pictures in `docs/gallery` if the window changed, a line for the release notes.
- Presets that use it, and the owner's ears.
- Room: `motion_target` ends at 1,023 (`Movement::maxTarget`). `wc -l fl/FlParamIds.inc` says how many are taken.
