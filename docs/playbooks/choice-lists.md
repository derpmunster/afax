# A new entry in a choice list

Read this before you add a model, a style, a type or an effect to anything that a menu offers.

**Never insert, reorder or take out.** Presets, stacks and projects store the entry's number. The menu shows the stored order, and nothing can show another one.

**Appending moves automation unless the list is a `GrownChoice`.** Hosts store a position from 0 for the first entry to 1 for the last, spread evenly, so a longer list shifts them all. `GrownChoice` (`src/effects/GrownChoice.h`) leaves the entries of the first release where they were and puts later ones into the gaps between them. It is chosen by the last argument of `addChoice`, how many entries the list had **when it was first released**.

| | Do this |
| --- | --- |
| The list has never grown | Append, and add its present length as the last argument: `addChoice (g, "model", "Model", { "Free", "Sampler", "Console", "Broken Digital", "New" }, 0, true, 4);` |
| It has grown before | Append and **leave the number as it is** (for the effects it is the 16 in `AfaxProcessor::createLayout()`) |
| Several controls share it, such as `noteDivisionNames()` | It grows in all of them: each needs the argument, and Motion Length needs a `GrownChoice` too (next line) |
| It is made without `addChoice` (Motion's lists in `src/Movement.cpp`, Focus's in `src/PluginProcessor.cpp`) | Make it a `GrownChoice` by hand, as `effect` is in `AfaxProcessor::createLayout()`: a plain `AudioParameterChoice` moves its automation |
| It is full (below) | Don't append. Make a new control instead (D31, D39), or ask the owner: the entries that were added later would move |

## How much room there is

Entries that came with the first release never move. The later ones keep their places only until the gaps have to be cut into smaller parts:

| List | First released with | Now | Room up to |
| --- | --- | --- | --- |
| The effects (`effect`) | 16 | 24 | 31 |
| PaineKompura Character | 5 | 11 | 13 |
| Kaikuu Mode | 3 | 5 | **5, full** |
| Kaivo Space (`riiverbi.mode`) | 5 | 6 | 9 |
| Väpättäjä Style | 4 | 6 | 7 |
| Piu-Pau Style | 3 | 4 | 5 |
| Monistaja Style | 9 | 10 | 17 |
| Shhh! Detection | 2 | 3 | **3, full** |
| Suodatin Type and B Type | 18 | 21 | 35 |

A list with N entries at first and M now has room up to N + (N - 1) x k, where k is (M - N) / (N - 1), rounded up. No test warns at the end of the room: with a sixth Mode in Kaikuu, tried on 2026-12-31, Three-Head Tape moves from 0.75 to 0.83 and Drum Echo from 0.25 to 0.33, and its automation test still passes. Every other list has never grown: with N entries, N - 1 can be added.

Limits of other kinds: `EffectHost` keeps the effects in a 32-bit mask, and conditions in `amountRules()` see entries 0 to 31 only.

## What has to grow with it

- The effect's `enum`, and every table and `switch` that goes with it. Look for each place that uses the enum: what a new number falls through to still compiles.
- `amountRules()` in `src/Movement.cpp`, where a rule holds only for some entries (Suodatin's `lowPass` and `highPass`).
- `usesControl()`, if the new model lacks some controls (D119).
- The instrument in `src/ui/faceplates/` that draws it, and the tooltip in `ControlHelp.cpp` if it names the entries.
- Tests that count: `git grep -n "choices.size()\|places.size()" tests` (Väpättäjä's Style, PaineKompura's Character, Kaikuu's Heads).
- An automation test for a list that grows for the first time: a line in "Lists that got longer leave old automation, versions and projects where they were" (`tests/V070FeatureTests.cpp`), with its first length.

## Check

```sh
build/tests/afax_tests "*utomation*"                       # the lists that have grown: Detection's is in PaineKompura's "Automation of Character from before the classics stays where it was"
build/tests/afax_tests "[state],[choices],[presets],[look]"
```

Then the [comparison of old presets and stacks](measure.md#is-it-still-the-same-sound): none may differ.

## A complete answer or change also covers

- Three memories: the number (presets, projects), the position (automation, versions 1 to 4), and names in the manual.
- What an older ÄfÄX does with a project that holds the new number. It can't be mended, so say it.
- Every sample rate and both buffer extremes for the new sound, rest and silence ([EFFECT_DSP](../EFFECT_DSP.md)).
- No maker's or product's name (D12, D118): describe the sound.
- Presets for it, the manual, the gallery, a decision with what is published and what is judgment, the owner's ears.
