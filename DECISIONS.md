# Decisions

## D1: JUCE 8 + CMake, dependencies via FetchContent
JUCE gives VST3/AU/Standalone from one codebase and is the industry default. FetchContent pins exact versions without submodules. Alternative: iPlug2 (permissive licence, smaller community). Licence choice is open (see PROGRESS.md › Needs human).

## D2: VST3 is the release format for FL Studio
FL Studio loads VST3 natively on Windows and macOS. CLAP and AU are cheap extras. VST2 is not built (no SDK licence available to new developers).

## D3: One processor, all effects' parameters registered up front
Hosts need a fixed parameter list for automation. Every effect registers namespaced IDs (`<key>.<param>`), and the `effect` choice parameter selects which one runs. Effect keys are ASCII and frozen (tested in `RegistryTests`). Append-only.

## D4: Only the selected effect processes audio
Idle effects use no CPU. Switching crossfades over 30 ms, then resets the outgoing effect.

## D5: Input gain applies to the wet path only; Mix 0 % is the untouched dry signal
Makes Mix a true parallel blend. Output gain is also wet-only for now; revisit with the user if they expect output gain on the dry path.

## D6: clap-juce-extensions pinned to a main-branch commit
Release 0.26.0 is incompatible with JUCE 8.0.15. Move to the next tagged release once one exists.
