# Change how an effect sounds

Read this before you change what a released effect does to the sound: a fix, a better filter, another default inside the code. How sound code has to be written: [EFFECT_DSP.md](../EFFECT_DSP.md).

**A finished song must not change with an update** (D83). A clear fault is mended for everybody, because nobody wants a click back (D45, D46, D60, D78, D102). Everything between the two needs one of the ways below.

| What you change | Way |
| --- | --- |
| A fault: a click, a value over full scale, a control that doesn't do what it shows | Mend it for all projects. Say in a decision why it is a fault, and name it in the release notes |
| The sound of a setting that songs use | Keep the old one beside the new one, by one of the ways below |
| Speed only | Prove that it is the same: [measure.md](measure.md#is-it-still-the-same-sound) |

## Way 1: a new control

Its default is the new sound for new instances and presets, and `legacyDefaults` gives old projects the old one: Löyly's Character Depth (D41), Viritys' Strict Key (D124). Steps: [parameters.md](parameters.md). Good when the difference is worth a knob. Two things to mind: factory presets that don't name it get the new sound, and effects in chains that were saved before don't go by `legacyDefaults` ([T5](../TRAPS.md)).

## Way 2: whose sound

`Effect::Sound` says from which time the sound of an effect is, and `isFromV1()` lets the code do as it did then. **It has no place for a fix that comes now.** It knows `beforeV1`, `v1` and `latest`, and everything that 1.1 to 1.4 saved is `latest`, the same as today's. So the next fix behind such a gate has to add a generation first. Nobody has done that yet; from the code, these places know the three:

1. `src/effects/Effect.h`: the enum (in order of age), `setSound()`, a question such as `isFromV1()`, and one like `changedSinceV1()` for effects to answer. **`isFromV1()` is written as "not the latest"**: rewrite it as "`v1` or older", or songs from 1.4 get 1.0's sound. **An effect that doesn't answer is moved on to the next sound at once, so a gate in it never opens.** Today `changedInV1()` is answered by MultiKompro, Räyhääjä, Kaikuu and Löyly, `changedSinceV1()` by Suodatin, Väpättäjä, Piu-Pau, Shhh!, Murskaaja, Peikko and Löyly.
2. `src/PluginProcessor.cpp`: a new list beside `v1Sound` in `getStateInformation()` and `setStateInformation()`. A project **without** the list is from before it. The same as a property in `toSound()` and `fromSound()`, where the property that is missing has to mean the old sound too.
3. `src/Lines.cpp`: `capture()` and `recall()`, for versions 1 to 4. Two traps in `recall()`: a missing `v1_sound` counts as old, also for an effect that never writes it, so ask `changedSinceV1()` first, as is done for `old_sound`; and the new marker is no parameter, so leave it out of the last loop, which fills in missing settings and would use a null pointer.
4. `src/Presets.cpp`: the number `sound` in users' presets, in `load()` and `saveUser()`. 3 is what 1.1 to 1.4 wrote for the latest, so it becomes the new generation, and the latest gets 4.
5. `tools/Audit.cpp`: `sound=1`, so that the old sound can be compared with the old release.

Undo (`UndoHistory::changeSound`), factory presets and factory stacks need nothing: undo takes any value, and the others always bring the latest. The tests to follow are in `tests/EveryRateTests.cpp` ("Projects from v1.0.0 keep their sound until a preset is loaded", "Presets and stacks saved by v1.0.0 keep their sound") and `tests/V100Tests.cpp`.

## Check

1. `render` and `renderstacks` of the last release against the new build with the old generation switched on: bit for bit the same, or the difference explained in dB.
2. With the new sound: only the presets that should differ do. Set the level of each that got louder or quieter anew, and look at the stacks that use it.
3. All tests, `rates` and `blocks` for the effect.
4. A project, a version, a user's preset and a chain **saved by the last release**, opened in the new build. No test has such files: the tests write old states by hand.

## A complete answer or change also covers

- All six places that remember a sound: projects, versions 1 to 4, users' presets, users' stacks, chains in projects, undo.
- New instances, factory presets and factory stacks: they get the new sound.
- A clip before and after for the owner, equally loud. A change that can be heard waits for the owner's ears, and one commit for each effect makes it easy to take back.
- The release notes: what changes in old songs, or that nothing does. The decision, with the figures.
- Relatives: Suodatin's first eleven types come from TapparSAW and differ on purpose (D16).
