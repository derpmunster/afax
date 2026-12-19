# Architecture

```
AfaxProcessor (juce::AudioProcessor)
├── AudioProcessorValueTreeState  ← all params of all effects, registered once
├── effects[13]  (afax::Effect)   ← one instance per EffectId; only the selected one runs
├── dry / fade scratch buffers    ← allocated in prepareToPlay only
└── AfaxEditor
    ├── Theme (LookAndFeel_V4)    ← re-skins from the selected effect's Palette
    └── effect view area          ← per-effect simple/advanced views (Phase 1+)
```

## Signal flow (per block)
1. Copy input to the dry buffer.
2. Apply smoothed input gain (wet path).
3. Run the selected effect. During a switch, run old and new effect in parallel and crossfade linearly over 30 ms.
4. Blend: `out = dry + mix·wetAmount·(wet·outGain − dry)`, where `wetAmount` ramps to 0 when bypassed.

Blocks larger than the size given to `prepareToPlay` are split into chunks, so nothing is ever allocated on the audio thread.

## Adding a real effect
1. Create `src/effects/<Name>Effect.{h,cpp}` deriving from `afax::Effect`.
2. Register parameters in `addParameters()` with IDs `"<key>.<param>"` and `ParameterID { id, 1 }`.
3. Cache raw parameter pointers in `attach()`.
4. Implement `prepare / reset / process`, plus `getLatencySamples / getTailSeconds` if needed.
5. Replace the placeholder for that slot in `createAllEffects()`.
6. Add Catch2 tests under `tests/effects/` and update PLAN.md.

## Contracts that must never break
- `EffectId` order and `EffectInfo::key` strings (tested).
- Every parameter ID once released.
- `stateVersion`: bump and migrate in `setStateInformation` when the state format changes.
