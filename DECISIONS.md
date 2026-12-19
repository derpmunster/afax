# Decisions

## D1: JUCE 8 + CMake, dependencies via FetchContent
JUCE gives VST3/AU/Standalone from one codebase and is the industry default. FetchContent pins exact versions without submodules. Alternative: iPlug2 (permissive licence, smaller community). Licence choice is open (see PROGRESS.md › Needs human).

## D2: VST3 is the release format for FL Studio
FL Studio loads VST3 natively on Windows and macOS. CLAP and AU are cheap extras. VST2 is not built (no SDK licence available to new developers).

## D3: One processor, all effects' parameters registered up front
Hosts need a fixed parameter list for automation. Every effect registers namespaced IDs (`<key>.<param>`), and the `effect` choice parameter selects which one runs. Effect keys are ASCII and frozen (tested in `RegistryTests`). Append-only.

## D4: One effect per instance; only the selected effect uses CPU or memory
Eetu (2026-12-19): effects run separately with low resource usage; multiple effects never run in the same instance. So there is no chain mode. Unselected effects hold no DSP memory. A switch is prepared on the message thread (or inline when rendering offline), then crossfaded over 30 ms; the outgoing effect is released on the message thread after the fade. A lock-free claim/prepared handshake keeps the audio thread from ever touching an effect that is being prepared or released.

## D5: Input gain drives the effect only; Output gain applies after the blend
Mix 0 % passes the untouched dry signal through Output, so Output always sets the level of the whole signal (pro-review recommendation, 2026-12-19). Delta outputs (blend − dry) × Output.

## D6: clap-juce-extensions pinned to a main-branch commit
Release 0.26.0 is incompatible with JUCE 8.0.15. Move to the next tagged release once one exists.

## D7: Sidechain is an optional stereo aux input
Disabled by default (as hosts expect); mono or stereo accepted. Effects receive it via ProcessContext::sidechain (nullptr when not connected).
