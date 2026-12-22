# Architecture

```
AfaxProcessor (juce::AudioProcessor)
├── AudioProcessorValueTreeState  ← all params of all effects, registered once
├── effects[16]  (afax::Effect)   ← one instance per EffectId; only the selected one runs
├── dry / fade scratch buffers    ← allocated in prepareToPlay only
└── AfaxEditor                    ← scales EditorView as one unit (AffineTransform)
    ├── Theme (LookAndFeel_V4)    ← every control, drawn in the selected effect's Inks
    └── EditorView (900x600 base)
        ├── header: Pictogram, effect name (menu), ‹ preset › Save, Bypass
        ├── strip: Simple / Advanced, status line, ÄfÄX and version
        ├── body: Look (plate, object, graph) or ResponseCurve / GainHistoryView, ParamPanel in a Viewport, GR meter
        └── footer: In, Input, Mix, Output, Out · versions 1-4, Undo/Redo · Set Level, Level Match · Delta, Focus
```

## Signal flow (per block)
1. Copy input to the dry buffer.
2. Apply smoothed input gain (wet path).
3. Run the selected effect. During a switch, run old and new effect in parallel and crossfade linearly over 30 ms.
4. Blend: `out = dry + mix·wetAmount·(wet·outGain − dry)`, where `wetAmount` ramps to 0 when bypassed.

Blocks larger than the size given to `prepareToPlay` are split into chunks, so nothing is ever allocated on the audio thread.

## Effects
Each effect is a header in `src/effects/` deriving from `EffectBase` (which derives from `afax::Effect`):
1. Register parameters in `addParameters()` with `addFloat / addChoice / addBool`, in the order of the effect's `P` enum. IDs are `"<key>.<param>"`, `ParameterID { id, 1 }`. The `simple` flag puts a control in the Simple view; `setGroup()` makes Advanced-view rows.
2. `attach()` caches the raw parameter pointers; read them with `p(i)`, `pi(i)`, `pb(i)`.
3. Allocate only in `prepare()`, free in `release()`. Construction must stay cheap.
4. Optional: `getStatusText()` (status line), `isWarning()` (the mark in front of it), `hasGainReductionMeter()`, `hasResponseCurve()`, `messageThreadTick()` (assistants, Learn), `getLatencySamples()`, `getTailSeconds()`.
5. `createAllEffects()` in `EffectFactory.cpp` builds them in `EffectId` order.
6. Its faceplate is a `Look` in `src/ui/faceplates/`, returned by `getLook()`; the rules are in [themes.md](themes.md).
7. Shared DSP lives in `src/dsp/` (`DspCore.h`, `Dynamics.h`). Tests go in `tests/EffectDspTests.cpp`.

## Contracts that must never break
- `EffectId` order and `EffectInfo::key` strings (tested).
- Every parameter ID once released.
- `stateVersion`: bump and migrate in `setStateInformation` when the state format changes.
