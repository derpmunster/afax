# Architecture

How ÄfÄX is put together: parts, signal flow, threads, saved state, and where things are. Read it before you change anything outside a preset table. How to write sound code that keeps the promises of the plugin is in [EFFECT_DSP.md](EFFECT_DSP.md), the look in [themes.md](themes.md), and steps for single tasks in [playbooks](playbooks/).

```
AfaxProcessor (juce::AudioProcessor)  ← the main effect: what the host sees
├── Stack                         ← the chain: up to eight effects, the main one among them (see Stack)
├── AudioProcessorValueTreeState  ← all params of all effects, registered once
├── effects[24]  (afax::Effect)   ← one instance per EffectId; only the selected one runs
├── Movement                      ← Amount and Motion: what each control's value really is, per block
├── dry / fade scratch buffers    ← allocated in prepareToPlay only
└── AfaxEditor                    ← scales EditorView as one unit (AffineTransform)
    ├── Theme (LookAndFeel_V4)    ← every control, drawn in the selected effect's Inks
    ├── ChainBar (900x84)         ← the chain as tiles, "+ Add effect", Stacks
    └── EditorView (900x600 base) ← the controls of the chosen effect; made anew when another is chosen
        ├── header: Pictogram, effect name (menu), ‹ preset › Save, Bypass
        ├── strip: Simple / Advanced, status line, ÄfÄX and version
        ├── rows above the body, when switched on: Focus, Motion (MotionBar)
        ├── body: Look (plate, object, graph) or ResponseCurve / GainHistoryView, ParamPanel in a Viewport, GR meter
        └── footer: Amount · In, Input, Mix, Output, Out · versions 1-4, Undo/Redo · Set Level, Level Match · Delta, Focus, Motion
```

## Signal flow (per block)
1. Copy the input to the dry buffer. With Focus on, split off what the effect isn't to touch.
2. Set Level's trim, then Input: both only on the way into the effect.
3. Run the selected effect. During a switch, run old and new effect in parallel and crossfade linearly over 30 ms.
4. Take the trim back out, add Focus's other part, and delay both it and the dry sound by the effect's latency.
5. Blend: `out = (dry + mix·(wet·match − dry))·outGain`. Output comes after the blend (D5). Bypass ramps `mix` to 0 and `outGain` to 1; Delta leaves out the first `dry`.

Blocks larger than the size given to `prepareToPlay` are split into chunks, so nothing is ever allocated on the audio thread.

## Stack
`Stack` (`src/Stack.h`) owns the order. The main effect is the processor that the host knows. Every added effect is an `AfaxProcessor` made with the second constructor: one effect, its own parameters, presets, versions, Focus and Motion, and no host. Both run through `processUnit()`.
- **Threads.** The message thread builds a `Chain`, prepares its effects and stores it in `pending`. The audio thread takes it at a block edge, fades from the first place that changes, and leaves the old one in `retired`. Nothing is allocated, freed or locked on the audio thread; tests count it.
- **Two ways.** The main effect alone goes straight through `processUnit (…, alone = true)`, which also does Bypass, Delta and Level Match: `Stack::processPart()` returns early, and the chain keeps no dry sound then. Otherwise `processPart()` does those three around everything. What works on the whole chain has to be in both.
- **Time.** Later effects hear the song late by the latency of those before them, so the key and the song position are delayed by the same.
- **Resting.** After five seconds with nothing in and nothing out, or as long as its tail if that is longer, `runUnit()` calls an effect's `rest()` instead of `process()`, also when it is alone (D101). Sound, a changed control, another tempo or another effect wakes it, and it stays awake for at least as long again. With `setRestingAllowed (false)` it works on instead, but gives the same silence as if it rested, for comparisons.
- **State.** Effects, order and Stack Controls are in `EXTRAS > STACK`, only when there is more than the main effect. Damaged or unknown entries are skipped. **A stack file (`saveFile()`, `loadFile()`) holds its name and the effects, each with its switch and `toSound()`, and nothing else:** no Stack Controls, versions or settings of the whole chain.
- **Undo.** All effects write into the main effect's history. A `LayoutAction` holds the chain before and after an edit, so a removed effect comes back with its settings.
- **Automation.** The first effect keeps its full list of host parameters, for projects from before chains. `StackControl` is a host parameter that stands in for a control of an added effect, and takes over its name and text.
- **Ready-made stacks** are made of factory presets, by name ([stacks](playbooks/stacks.md)).

## Loading and showing presets
Each effect of a chain has its own `PresetManager` (`src/Presets.h`). What a factory preset sets and leaves alone: [presets](playbooks/presets.md). A user's preset holds every control of its effect, Mix, Amount and Motion.
- **The name** is only a text, `currentName`: saved in projects and in `toSound()`, and compared with the list to mark the row and to step on from it. Turning a control doesn't change it, and **undo brings the settings back, not the name**.
- **"Has it been changed?"** is asked nowhere. Who adds it has to compare with a tolerance: most knobs have no step (`addFloat()`), and values go through 0 to 1 and back.
- **`getEntries()` reads the disk,** every preset file of the user and the stars, each time. Never call it in a timer or while drawing.

## The window
- **It draws only what has changed.** `EditorView` and the displays in it look 30 times a second and call `repaint()` for the parts that are different now. An instrument goes on for six seconds after the last sound or change, because it shows the last six seconds (`somethingToShow()`). A new display has to follow this: a test counts what every window draws in silence.
- **Size.** The project keeps it as a scale, `windowScale`, and `LastWindowSize` keeps the last one chosen anywhere (D86).

## Amount and Motion
`Movement` sits between the parameters and the effect. `p(i)`, `pi(i)` and `pb(i)` return the value it holds for a control, or the parameter itself when it holds none. It never writes to a parameter, so host automation and undo don't notice it. Faceplates read the same value through `Reading::value()`.
- **Amount** uses the rules in `amountRules()`: per effect, the controls that make it stronger, the value where each does nothing, and how far each may go.
- **Motion** adds a shape that depends only on the song position, or an envelope of the track or the sidechain, to one control. Blocks are cut short while it runs, so the control moves in small steps, and the effect smooths them.
- A new control works with Motion as soon as it is in `fl/FlParamIds.inc`, because `motion_target` counts in that list.

## Controls that come and go
`usesControl(i)` says whether another control has put control `i` out of use. Such a control is left out in Simple and faint in Advanced. `getWorkingValue(i)` is what the effect makes of a control, for the bead on the ring: the value that Amount or Motion hold, or the fixed position that a knob stands for (PaineKompura's classics, D118).

## Effects
Each effect is a header in `src/effects/` deriving from `EffectBase` (which derives from `afax::Effect`):
1. Register parameters in `addParameters()` with `addFloat / addChoice / addBool`, in the order of the effect's `P` enum. IDs are `"<key>.<param>"`, with the version hint that `setVersionHint()` gave last. The `simple` flag puts a control in the Simple view; `setGroup()` makes Advanced-view rows.
2. `attach()` caches the raw parameter pointers; read them with `p(i)`, `pi(i)`, `pb(i)`.
3. Allocate only in `prepare()`, free in `release()`. Construction must stay cheap.
4. Optional: `getStatusText()` (status line), `isWarning()` (the mark in front of it), `hasGainReductionMeter()`, `hasResponseCurve()`, `messageThreadTick()` (assistants, Learn), `getLatencySamples()`, `getTailSeconds()`.
5. `createAllEffects()` in `EffectFactory.cpp` builds them in `EffectId` order.
6. Its faceplate is a `Look` in `src/ui/faceplates/`, returned by `getLook()`; the rules are in [themes.md](themes.md). When a graph shows what the effect is doing right now, let the effect work it out (`responseNow()`, `getSweep()`) and test it against the sound.
7. Shared DSP lives in `src/dsp/` (`DspCore.h`, `Dynamics.h`). An effect's tests go in a file of their own, `tests/<Name>Tests.cpp`, listed in `tests/CMakeLists.txt`.
8. Resting, silence, sample rates, vector code and old projects: [EFFECT_DSP.md](EFFECT_DSP.md).

Steps: [add a control](playbooks/parameters.md), [add an effect](playbooks/effects.md).

## Where things are

| Path | What |
| --- | --- |
| `src/PluginProcessor.*` | `AfaxProcessor`: the host's face, global parameters, saved state, `processUnit()` |
| `src/Stack.*`, `src/EffectHost.*` | The chain and its Stack Controls; one unit's effects, of which only the chosen one is prepared |
| `src/Movement.*`, `src/Lines.*`, `src/UndoHistory.*`, `src/SetLevel.h` | Amount and Motion; versions 1 to 4; undo; Set Level |
| `src/effects/` | One header per effect, `EffectRegistry.*` (ID, key, name, colors), `EffectFactory.cpp`, `ControlHelp.cpp` (tooltips, also printed in the manual), `GrownChoice.h` |
| `src/dsp/` | Sound code that effects share |
| `src/ui/`, `src/ui/faceplates/` | The window; one drawing per effect |
| `src/*Presets.cpp`, `src/PresetTags.cpp`, `src/StackPresets.cpp` | Factory presets, their purposes, ready-made stacks |
| `fl/` | The native FL Studio plugin, and `FlParamIds.inc`, the frozen order of parameters |
| `tests/`, `tools/` | Tests (Catch2; `FlHost.cpp` drives the FL plugin on Windows); tools for measuring, pictures, manual and reel |
| `installer/`, `release-assets/` | Installers and their tests; the approved reel, which every numbered release gets |

### Names on screen and names in the code

Files, classes, keys and parameter IDs keep the first name of an effect (D10):

| On screen | In the code | On screen | In the code |
| --- | --- | --- | --- |
| MultiKompro | `moltibandi` | Murskaaja | `bittikrassari` |
| Maisteri | `masteri` | Kuri-Kalle | `limitteri` |
| PaineKompura | `presoori` | Shhh! | `diiassari` |
| Kaikuu | `diilei` | Monistaja | `chorus` |
| Kaivo | `riiverbi` | Räyhääjä | `dissari` |
| Väpättäjä | `flainsari` | Piu-Pau | `feisseri` (its class is in `Flainsari.h` too) |

The other twelve are called the same, without umlauts. A parameter can also have another name than its label: Kaivo's Space is `riiverbi.mode`.

### Generated files: change the source, not the file

| File | Made by |
| --- | --- |
| Manual, Quick Start and Preset Reference as PDF (not in the repository) | `afax_manual_dump`, `tools/manual/build_manual.py`, `tools/manual/pdf.js`, on GitHub |
| `docs/gallery/*.png` | `afax_screenshots`; `stack.png` is its `stack_5.png` under another name (inferred from the picture) |
| `installer/art/*.png` and `AfAX.ico` | `installer/art/make_art.js`, then `make_icons.py` |
| `release-assets/*` | `afax_demo_reel` ([reel](playbooks/manual-website-reel.md)) |
| The NiilBongo stacks in `src/StackPresets.cpp` | A program outside the repository (D111). Small corrections by hand are fine |

## Saved state

`getStateInformation()` writes the parameters as XML, all of them with their real values, and beside them:
- `oldSound` and `v1Sound`: the effects that keep an older sound ([whose sound](EFFECT_DSP.md#whose-sound-d83)). A project without these properties is from before them, so every effect in it gets the old sound.
- `EXTRAS`: view, size of the window, name of the preset, versions 1 to 4 (`LINES`), and the chain (`STACK`) when there is more than the main effect.
- `stateVersion` and `pluginVersion`, which nothing reads. Old projects are told by what they lack: a parameter that is missing gets its default, or its value in `legacyDefaults` (`src/Presets.h`).

| Kept where | What it holds |
| --- | --- |
| The project | The above |
| Added effects in a chain, saved stacks, copies of an effect | `toSound()` and `fromSound()`: one effect with all that belongs to its sound. A missing value gets the parameter's default; **`legacyDefaults` isn't asked here** ([T5](TRAPS.md)) |
| Versions 1 to 4 | Positions from 0 to 1, not values. So a changed range changes them |
| `Documents/AfAX/Presets/<key>/*.afaxpreset`, `Favourites.txt` there, `Documents/AfAX/Stacks` | Users' presets, stars (by effect and preset **name**), users' stacks |
| `AfAX.settings` in the system's folder for settings | The size of the last window |

## Contracts that must never break

The full list with reasons and tests is in [CLAUDE.md](../CLAUDE.md#rules-that-must-hold): order and keys of effects, parameter IDs and their order in `fl/FlParamIds.inc`, choice lists, names of factory presets, and the plugin's identity.

## Spelling

Everything people read is in US English (color, center, favorite). IDs, saved keys and file names keep the spelling they were born with: `feisseri.centre`, `Favourites.txt`. A factory preset that gets a new name goes into `renamedPresets` in `src/Presets.h`, so that projects, stacks and favorites with the old name still find it. `tests/SpellingTests.cpp` guards both.
