# Architecture

```
AfaxProcessor (juce::AudioProcessor)  ← the main effect: what the host sees
├── Stack                         ← the chain: up to eight effects, the main one among them (see Stack)
├── AudioProcessorValueTreeState  ← all params of all effects, registered once
├── effects[22]  (afax::Effect)   ← one instance per EffectId; only the selected one runs
├── Movement                      ← Amount and Motion: what each control's value really is, per block
├── dry / fade scratch buffers    ← allocated in prepareToPlay only
└── AfaxEditor                    ← scales EditorView as one unit (AffineTransform)
    ├── Theme (LookAndFeel_V4)    ← every control, drawn in the selected effect's Inks
    ├── ChainBar (900x56)         ← the chain as tiles, "+ Add effect", Stacks
    └── EditorView (900x600 base) ← the controls of the chosen effect; made anew when another is chosen
        ├── header: Pictogram, effect name (menu), ‹ preset › Save, Bypass
        ├── strip: Simple / Advanced, status line, ÄfÄX and version
        ├── rows above the body, when switched on: Focus, Motion (MotionBar)
        ├── body: Look (plate, object, graph) or ResponseCurve / GainHistoryView, ParamPanel in a Viewport, GR meter
        └── footer: Amount · In, Input, Mix, Output, Out · versions 1-4, Undo/Redo · Set Level, Level Match · Delta, Focus, Motion
```

## Signal flow (per block)
1. Copy input to the dry buffer.
2. Apply smoothed input gain (wet path).
3. Run the selected effect. During a switch, run old and new effect in parallel and crossfade linearly over 30 ms.
4. Blend: `out = dry + mix·wetAmount·(wet·outGain − dry)`, where `wetAmount` ramps to 0 when bypassed.

Blocks larger than the size given to `prepareToPlay` are split into chunks, so nothing is ever allocated on the audio thread.

## Stack
`Stack` (`src/Stack.h`) owns the order. The main effect is the processor that the host knows. Every added effect is an `AfaxProcessor` made with the second constructor: one effect, its own parameters, presets, versions, Focus and Motion, and no host. Both run through `processUnit()`.
- **Threads.** The message thread builds a `Chain`, prepares its effects and stores it in `pending`. The audio thread takes it at a block edge, fades from the first place that changes, and leaves the old one in `retired`. Nothing is allocated, freed or locked on the audio thread; tests count it.
- **One effect alone** goes straight through `processUnit (…, alone = true)`, which also does Bypass, Delta and Level Match as before. In a chain, `Stack::processPart()` does those three around everything.
- **Time.** Later effects hear the song late by the latency of those before them, so the key and the song position are delayed by the same.
- **Resting.** After five seconds with nothing in and nothing out, `runUnit()` calls an effect's `rest()` instead of `process()`, also when it is alone (D101). Sound, a changed control, another tempo or another effect wakes it, and it stays awake for five seconds more. With `setRestingAllowed (false)` it works on instead, but gives the same silence as if it rested, for comparisons.
- **State.** Effects, order and Stack Controls are in `EXTRAS > STACK`, only when there is more than the main effect. Damaged or unknown entries are skipped.
- **Undo.** All effects write into the main effect's history. A `LayoutAction` holds the chain before and after an edit, so a removed effect comes back with its settings.
- **Automation.** `StackControl` is a host parameter that stands in for a control of an added effect.
- **Factory presets** are in `src/*Presets.cpp`. `afax_preset_check <loops>` checks them on one loop of each kind, and `afax_preset_check <wide loops> --wide --presets "part of a name"` plays them on many recordings of the kinds they are for, at three levels. A stack is made of factory presets, so when one of those changes, the stack that uses it needs the old settings as its own, or a new check.
- **Ready-made stacks** are in `src/StackPresets.cpp`, made of factory presets. `afax_preset_check <loops> --stacks` checks their levels, `afax_preset_check <wide loops> --wide` plays each one on many recordings of its kind at three levels, and `afax_audit stack` measures what chains cost.

## The window
- **It draws only what has changed.** `EditorView` and the displays in it look 30 times a second and call `repaint()` for the parts that are different now. An instrument goes on for six seconds after the last sound or change, because it shows the last six seconds (`somethingToShow()`). A new display has to follow this: a test counts what every window draws in silence.
- **Size.** The project keeps it as a scale, `windowScale`, and `LastWindowSize` keeps the last one chosen anywhere (D86).

## Amount and Motion
`Movement` sits between the parameters and the effect. `p(i)`, `pi(i)` and `pb(i)` return the value it holds for a control, or the parameter itself when it holds none. It never writes to a parameter, so host automation and undo don't notice it. Faceplates read the same value through `Reading::value()`.
- **Amount** uses the rules in `amountRules()`: per effect, the controls that make it stronger, the value where each does nothing, and how far each may go.
- **Motion** adds a shape that depends only on the song position, or an envelope of the track or the sidechain, to one control. Blocks are cut short while it runs, so the control moves in small steps, and the effect smooths them.
- A new control works with Motion as soon as it is in `fl/FlParamIds.inc`, because `motion_target` counts in that list. Give it a smoother: a test moves every control and listens for clicks. If it makes the effect stronger, add an Amount rule.

## Controls that come and go
`usesControl(i)` says whether another control has put control `i` out of use. Such a control is left out in Simple and faint in Advanced. `getWorkingValue(i)` is what the effect makes of a control, for the bead on the ring: the value that Amount or Motion hold, or the fixed position that a knob stands for (PaineKompura's classics, D118).

## Effects
Each effect is a header in `src/effects/` deriving from `EffectBase` (which derives from `afax::Effect`):
1. Register parameters in `addParameters()` with `addFloat / addChoice / addBool`, in the order of the effect's `P` enum. IDs are `"<key>.<param>"`, `ParameterID { id, 1 }`. The `simple` flag puts a control in the Simple view; `setGroup()` makes Advanced-view rows.
2. `attach()` caches the raw parameter pointers; read them with `p(i)`, `pi(i)`, `pb(i)`.
3. Allocate only in `prepare()`, free in `release()`. Construction must stay cheap.
4. Optional: `getStatusText()` (status line), `isWarning()` (the mark in front of it), `hasGainReductionMeter()`, `hasResponseCurve()`, `messageThreadTick()` (assistants, Learn), `getLatencySamples()`, `getTailSeconds()`.
5. `createAllEffects()` in `EffectFactory.cpp` builds them in `EffectId` order.
6. Its faceplate is a `Look` in `src/ui/faceplates/`, returned by `getLook()`; the rules are in [themes.md](themes.md). When a graph shows what the effect is doing right now, let the effect work it out (`responseNow()`, `getSweep()`) and test it against the sound.
7. Shared DSP lives in `src/dsp/` (`DspCore.h`, `Dynamics.h`). Tests go in `tests/EffectDspTests.cpp`.
8. Work on both sides at once and in runs, see below.

### Resting (D101)
Nobody may hear that an effect has rested. What it remembers of the sound has faded by then, but whatever moves by itself has to go on, or a sweep comes back at another place:
- **`rest()`** takes the place of `process()` and moves phases, random numbers, countdowns and meters on, without any sound. Use the same steps as `process()`, sample by sample where it does so: one large step is rounded differently, and after a minute that can be heard. `process()` and `rest()` should share the function that takes the step.
- **`canRest()`** says no as long as something hasn't settled, such as the gain of a compressor, or while the effect holds a sound (Peikko's Freeze). An effect that hisses stays awake without it. `getTailSeconds()` has to be at least as long as the longest gap between two echoes.
- **Save no work for the moment of waking.** Fifty tracks that come in on the same beat would all need their time at once.
- **A smoother may never arrive**, because its last steps are smaller than what a float can hold. Ask whether it still moves, not whether it is there (`GainPath::hasLetGo()`).
- **Quiet means quiet by itself.** The effect's own output has to be silent, before Mix, Bypass and Focus Listen (`Rest::quiet`). Where a control inside the effect can hide a sound that still goes round, `canRest()` has to say so (Kaikuu's Level).

Check it with `afax_audit rest <key>`, which plays music, a pause and the music again, with and without the rest, for every preset. `AFAX_STRESS_FROM=1 AFAX_STRESS_ROUNDS=500 AFAX_STRESS_ONLY=<key> afax_tests "[tours]"` does it with controls, tempo and song position that change in the pause.

### Nothing out of silence (D102)
- **A part that isn't always used** keeps the end of the last sound it heard. Clear it before it starts again, with a `dsp::Switch`: `if (toneOn.starts (tilted)) lowShelf.reset();`. A lookahead line goes on listening instead. Don't clear what the old and the new setting both use, or it clicks in the music.
- **A curve with a bias** gets `leanTo (bias)` before every block, and what silence gives on it is taken off exactly, by the same formula and not by a rounded figure.

`afax_tests "[silence]"` starts every preset in silence, and turns every control while nothing plays. `AFAX_STRESS_FROM=1 AFAX_STRESS_ROUNDS=100 AFAX_STRESS_ONLY=<key>` makes it a long search, and a session that fails prints all it did.

### Four samples at once (D81)
`dsp::Four` is four floats that go through the same arithmetic together. Three ways to use it, from the usual one to the rare one:
- **Left and right side by side.** `LeftRight` reads and writes a stereo sample as a `Four`, and filters have a `Both` cursor that takes their state along for a run. A mono sound is the same twice.
- **Runs.** `inRuns()` cuts a block into runs of up to 32 samples. Each step of an effect does the whole run before the next step starts, so a step without feedback can take several samples at a time: `DelayLine::delay()` and `read()`, `Compressor::process (run)`, `Adaa::process (run)`, `TruePeakDetector::process()`.
- **Four things side by side**: voices, bands, delay lines, all-passes.

What waits for the sample before it (a filter, an envelope, feedback) doesn't get faster from fewer operations but from a shorter way from one sample to the next.

**Is it still the same sound?** Make two builds with `-DCMAKE_CXX_FLAGS=-DAFAX_LIBRARY_CURVES=1`, before and after, and compare what `afax_audit render`, `renderstacks` and `wander` write. They have to be the same to the last bit, unless the order of the sums has changed; then the difference has to stay near -110 dB.

**Is a new curve right?** One made of parts can be wrong for a handful of numbers and right for the other billions, and a wrong one is a click. After a change to a curve, run `afax_tests "[everynumber]"`, which tries every float there is (two minutes, not part of a normal run).

### The same sound at every sample rate (D83)
What an effect does from one sample to the next changes with the sample rate, unless it is told not to: an all-pass, a loop that is a sample longer than its delay, noise, a dice that is thrown for every sample.
- **Taking turns.** `dsp::InTurns<Part>` holds one, two or four of such a part, one for every 44.1 or 48 kHz of the sample rate (`turnsAt (sr)`). They take the samples in turns, so each of them lives at 44.1 or 48 kHz. Give filters the rate `sr / getCount()`. What happens by chance or by a clock happens on the first one's turn (`isFirst()`), for all of them. Noise needs `sqrt (getCount())` more level to be as loud below 20 kHz.
- **Nothing once a block.** What is worked out once a block depends on the buffer size, so work it out every so many samples instead (Shhh!, D84).
- **Measure it**: `afax_audit rates <key>` and `afax_audit blocks <key>`.

### Whose sound (D83)
A fix that changes how something sounds must not change a song that is finished. `Effect::Sound` says from when the sound of an effect is: `beforeV1`, `v1` or `latest`. Projects, versions, presets and stacks keep the one they were saved with. Factory presets, factory stacks and new instances have the latest. An effect that has such a fix says so with `changedSinceV1()`, asks `isFromV1()` where the two differ, and undo takes the sound back along with the settings. Check with `afax_audit sound=1 render` against 1.0's own.

## Contracts that must never break
- `EffectId` order and `EffectInfo::key` strings (tested).
- Every parameter ID once released. Choice lists that must grow use `GrownChoice` (`addChoice` with `releasedChoices`), so old positions stay where they were.
- `stateVersion`: bump and migrate in `setStateInformation` when the state format changes.

## Spelling

Everything people read is in US English (color, center, favorite). IDs, saved keys and file names keep the spelling they were born with: `feisseri.centre`, `Favourites.txt`. A factory preset that gets a new name goes into `renamedPresets` in `src/Presets.h`, so that projects, stacks and favorites with the old name still find it. `tests/SpellingTests.cpp` guards both.
