# Progress log

## 2026-12-19: Phase 0
- Scaffolded CMake + JUCE 8.0.15 project; formats VST3, CLAP, AU (macOS), Standalone.
- clap-juce-extensions 0.26.0 does not compile against JUCE 8.0.15 (module split into `juce_audio_processors_headless`); pinned to main commit `cacbc07` which supports it.
- Effect registry with 13 effects, Finglish names, team-inspired starting palettes.
- Processor: global params, 30 ms crossfade on effect switch, chunking of oversized host blocks, versioned state.
- Themed shell editor.
- Verified locally (Linux, GCC 13): build OK, 12 test cases / 59,634 assertions pass, pluginval strictness 10 passes on the VST3.
- Next: push to GitHub and get Windows/macOS CI green, then Phase 1.

## 2026-12-19: Hockey look, rename, review
- Hockey-themed shell UI; effects shown as "Name (Type)"; Makkarafätti renamed Nakkimuki.
- Pro-readiness and ease-of-use review written; build prompt updated with §4.0 shared requirements, shared engines, per-effect ease-of-use items, deferrals and build order.

## Needs human
- **JUCE licence:** JUCE 8 is AGPLv3 or commercial. Choose before any closed-source or paid release.
- **Code signing:** Apple Developer ID (Application + Installer) and a Windows Authenticode option (e.g. Azure Trusted Signing).
- **FL Studio testing:** load the CI artifact in FL Studio on Windows and macOS (see README).
- **Theme colours:** confirm each club's official colours (see docs/themes.md).
