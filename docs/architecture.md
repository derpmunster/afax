# Architecture

```
AfaxProcessor (juce::AudioProcessor)
├── AudioProcessorValueTreeState  ← all params of all effects, registered once
├── effects[13]  (afax::Effect)   ← one instance per EffectId; only the selected one runs
├── dry / fade scratch buffers    ← allocated in prepareToPlay only
└── AfaxEditor                    ← scales EditorView as one unit (AffineTransform)
    ├── Theme (LookAndFeel_V4)    ← re-skins from the selected effect's Palette
    └── EditorView (900x600 base)
        ├── header: logo, scoreboard (live status), effect selector, goal lamp, Bypass
        ├── title strip: Name (Type), preset bar (< name > Save), Simple / Advanced
        ├── ice surface: ResponseCurve (EQ) + ParamPanel in a Viewport + GR meter
        └── boards: IN meter, Input, Line change 1-4, Delta, Mix, Level Match, Undo/Redo, Output, OUT meter

Processor-side helpers (message thread):
- UndoHistory: records one step per edit gesture via AudioProcessorParameter::Listener.
- Lines: four snapshots; PresetManager: factory + user presets. Both apply values as gestures inside an UndoHistory::ScopedGroup.
- Saved state = APVTS tree + an EXTRAS child (uiAdvanced, preset name, LINES).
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
4. Optional: `getStatusText()` (scoreboard), `hasGainReductionMeter()`, `hasResponseCurve()`, `messageThreadTick()` (assistants, Learn), `getLatencySamples()`, `getTailSeconds()`.
5. `createAllEffects()` in `EffectFactory.cpp` builds them in `EffectId` order.
6. Shared DSP lives in `src/dsp/` (`DspCore.h`, `Dynamics.h`). Tests go in `tests/EffectDspTests.cpp`.

## Contracts that must never break
- `EffectId` order and `EffectInfo::key` strings (tested).
- Every parameter ID once released.
- `stateVersion`: bump and migrate in `setStateInformation` when the state format changes.
