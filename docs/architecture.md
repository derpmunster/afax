# Architecture

```
AfaxProcessor (juce::AudioProcessor)
├── AudioProcessorValueTreeState  ← all params of all effects, registered once
├── effects[16]  (afax::Effect)   ← one instance per EffectId; only the selected one runs
├── Movement                      ← Amount and Motion: what each control's value really is, per block
├── dry / fade scratch buffers    ← allocated in prepareToPlay only
└── AfaxEditor                    ← scales EditorView as one unit (AffineTransform)
    ├── Theme (LookAndFeel_V4)    ← every control, drawn in the selected effect's Inks
    └── EditorView (900x600 base)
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

## Amount and Motion
`Movement` sits between the parameters and the effect. `p(i)`, `pi(i)` and `pb(i)` return the value it holds for a control, or the parameter itself when it holds none. It never writes to a parameter, so host automation and undo don't notice it. Faceplates read the same value through `Reading::value()`.
- **Amount** uses the rules in `amountRules()`: per effect, the controls that make it stronger, the value where each does nothing, and how far each may go.
- **Motion** adds a shape that depends only on the song position, or an envelope of the track or the sidechain, to one control. Blocks are cut short while it runs, so the control moves in small steps, and the effect smooths them.
- A new control works with Motion as soon as it is in `fl/FlParamIds.inc`, because `motion_target` counts in that list. Give it a smoother: a test moves every control and listens for clicks. If it makes the effect stronger, add an Amount rule.

## Effects
Each effect is a header in `src/effects/` deriving from `EffectBase` (which derives from `afax::Effect`):
1. Register parameters in `addParameters()` with `addFloat / addChoice / addBool`, in the order of the effect's `P` enum. IDs are `"<key>.<param>"`, `ParameterID { id, 1 }`. The `simple` flag puts a control in the Simple view; `setGroup()` makes Advanced-view rows.
2. `attach()` caches the raw parameter pointers; read them with `p(i)`, `pi(i)`, `pb(i)`.
3. Allocate only in `prepare()`, free in `release()`. Construction must stay cheap.
4. Optional: `getStatusText()` (status line), `isWarning()` (the mark in front of it), `hasGainReductionMeter()`, `hasResponseCurve()`, `messageThreadTick()` (assistants, Learn), `getLatencySamples()`, `getTailSeconds()`.
5. `createAllEffects()` in `EffectFactory.cpp` builds them in `EffectId` order.
6. Its faceplate is a `Look` in `src/ui/faceplates/`, returned by `getLook()`; the rules are in [themes.md](themes.md). When a graph shows what the effect is doing right now, let the effect work it out (`responseNow()`, `getSweep()`) and test it against the sound.
7. Shared DSP lives in `src/dsp/` (`DspCore.h`, `Dynamics.h`). Tests go in `tests/EffectDspTests.cpp`.

## Contracts that must never break
- `EffectId` order and `EffectInfo::key` strings (tested).
- Every parameter ID once released. Choice lists that must grow use `GrownChoice` (`addChoice` with `releasedChoices`), so old positions stay where they were.
- `stateVersion`: bump and migrate in `setStateInformation` when the state format changes.
