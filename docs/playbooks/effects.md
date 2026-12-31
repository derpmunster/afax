# Add an effect

Read this for a new effect, about 40 files. The last ones to look at as examples: `abec57e` (Majakka) and `ff62b9b` (Hella). The owner approved the idea, the name, the sound and the look of each one before it was merged: ask for the idea and the name **before** you build.

There is room for 31 effects in the list without moving old automation, and for 32 in `EffectHost`.

## Code, in this order

1. `src/effects/EffectRegistry.h`: the ID in front of `count`, never between others. `EffectRegistry.cpp`: a row at the end with key, name, type, theme and eight colors. **The key stays for good:** lowercase ASCII, and best a word that would survive a new name (D10, D11).
2. `src/effects/<Name>.h`: the class, from `EffectBase`. All parameters under this release's version hint ([parameters.md](parameters.md), step 2). The rules: [EFFECT_DSP.md](../EFFECT_DSP.md).
3. `src/effects/EffectFactory.cpp`: include it, and `add<Name>` at the end.
4. `fl/FlParamIds.inc`: all its IDs at the end. `src/effects/ControlHelp.cpp`: a sentence for each.
5. `src/Movement.cpp`: its rules in `amountRules()` and its case in `usualTarget()`. Without the second the plugin has no control to move: only a debug build stops on it.
6. `src/<Name>Presets.cpp`, declared in `src/Presets.h`, and in the list in `getFactoryPresets()` in `src/Presets.cpp`. 9 to 12 are called *Start Here* ([presets.md](presets.md)). Two or three stacks ([stacks.md](stacks.md)).
7. The window: `src/ui/faceplates/<Theme>.cpp`, its name in `src/ui/Look.h`, its cases in `getLook()` and `mainControlOf()` in `src/ui/Look.cpp`, an icon in `src/ui/Pictograms.cpp`. The rules: [themes.md](../themes.md).
8. `CMakeLists.txt`: the two new `.cpp` files.

## Tests

`tests/<Name>Tests.cpp` and its line in `tests/CMakeLists.txt`. Its number of presets in `tests/WorkflowTests.cpp`, the number and keys of effects in `tests/RegistryTests.cpp`, the number in `tests/FlHost.cpp` (which runs only on Windows, so you see it on GitHub), the number of stacks in `tests/StackTests.cpp`. If it bends the pitch on purpose, the exception in "Effects at default settings keep the pitch of a steady tone" in `tests/EffectDspTests.cpp`. In `tools/PresetCheck.cpp`, `sourcesFor()` if its presets need special sources, and the sum in `writeAudio()`, or `--wav` leaves the last table of new presets out (Hella's is missing there today). **Test names in plain letters:** `ctest` on Windows can't pass umlauts.

## Texts, counts and pictures

| File | What |
| --- | --- |
| `README.md` | The table, and three counts: effects, stacks, presets |
| `docs/architecture.md`, `docs/themes.md` | The number in the drawing; the number twice and a row of the table |
| `docs/manual/AFAX_Manual.md` | Its section, the overview, every place that says how many |
| `docs/manual/AFAX_QuickStart.html` | The list of effects. It must stay one page |
| `docs/manual/afax-manual-snippet.html` | The number twice and the list |
| `installer/windows/AfAX.iss`, `installer/mac/resources/welcome.html` | The number in words. The `.iss` stays UTF-8 with a byte order mark |
| `installer/art/make_art.js` | The number in the check and the comment. Then `node make_art.js` (needs Playwright), which draws into `installer/art/out`, and `python3 make_icons.py` (needs Pillow), which writes the files that are used: commit `wizard.png` and `mac-background.png` |
| `docs/gallery/` | Two pictures, and those whose number moved: `xvfb-run -a build/afax_screenshots docs/gallery` |
| `DECISIONS.md` | What it does, what is published and what is judgment, what was left out |

`git grep -niE "twenty-four|\b24 (effects|faceplates)|all 24"` finds the counts that are left.

## Check

All tests; `afax_preset_check` with loops and `--wide --presets`; `afax_audit` with `fx`, `cost`, `rates`, `blocks` and `rest` for the key; every older preset and stack the same as before ([measure.md](measure.md)). Then the pull request on GitHub: Windows, Mac and installers.

## A complete answer or change also covers

- What it does that no other effect here does, and why it isn't a mode of one of them.
- It works on mono, with an open or missing key input, from 22 to 192 kHz, at buffers from 16 to 2,048, and in a chain.
- No makers, no brands, no clubs, no logos in name, presets, theme or texts.
- Another effect branch at the same time: both append to the same lists, counts and decision numbers. The one that is merged later moves behind the other and is renumbered, in its pictures and texts too (`3d5f481`).
- The reel: ask whether a new one is wanted. The website and the release notes, with the release.
