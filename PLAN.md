# ÄfÄX plan

> **History. This plan stopped on 2026-12-19.** Open boxes are no longer to-dos: most were built since, others dropped (signing, eight Quick macros, the hockey look). What is open now: [docs/STATUS.md](docs/STATUS.md).

Full spec: [docs/BUILD_PROMPT.md](docs/BUILD_PROMPT.md). Tick items as they finish; log details in PROGRESS.md.

## Phase 0: Foundations
- [x] Repo, CMake, JUCE 8.0.15 via FetchContent
- [x] Catch2 tests wired into CTest
- [x] Pass-through plugin shell: VST3, CLAP, AU (macOS), Standalone
- [x] Effect registry: 14 effects, stable keys, palettes, team inspiration
- [x] Global params (effect, in/out gain, mix, bypass) with versioned IDs
- [x] Crossfaded effect switching, oversized-block handling, state save/load with version
- [x] Themed shell editor (per-effect colours, resizable, fixed aspect)
- [x] pluginval strictness 10 passes locally (Linux VST3)
- [x] GitHub Actions: Windows x64, macOS universal, Linux; tests + pluginval
- [ ] CI green on GitHub (needs repo)
- [x] Architecture, decisions, known-issues docs

## Phase 1: Shell
- [x] Lazy effect lifecycle: only the selected effect is prepared/allocated; switch prepared off the audio thread; lock-free claim/prepared handshake (stress-tested)
- [x] Optional stereo sidechain input bus
- [x] Parameter groups per effect (global + one folder per effect)
- [ ] Short host names, 8 Quick macros
- [x] Output gain after the dry/wet blend
- [x] Delta button
- [x] Level Match (gain-matched bypass), line changes 1–4 (A/B/C/D snapshots, saved with the session)
- [ ] Low-latency mode; separate real-time / render oversampling
- [x] Rink fades to a faint backdrop behind real controls (hockey flair moved to scoreboard, nameplates, buttons, boards)
- [ ] Help strip, Focus toggle
- [x] Starting-point presets (by source) as the browser's first page (61 factory presets)
- [x] Per-effect editor hosting (Simple / Advanced views, saved with the session), EQ curve with draggable bands, GR scoreboard
- [x] Preset system (factory + user, `.afaxpreset` in Documents/AfAX/Presets), prev/next browser, Save
- [x] Undo/redo (per gesture; presets and line changes are one step; Ctrl+Z / Ctrl+Shift+Z)
- [x] Input/output peak meters (lock-free UI feed); LUFS later
- [x] Latency reporting per effect + dry-path delay compensation
- [ ] Optional "match latency"
- [x] Whole UI scales as one (75 % to 200 %), crisp at any size
- [ ] UI scale setting, accessibility pass

## Phase 2: Core DSP library
- [x] Parameter smoothing, oversampling (polyphase IIR, 2x/4x)
- [ ] Linear-phase FIR oversampling for offline renders
- [x] ZDF/TPT SVF (all EQ shapes), Butterworth cut cascades, TPT one-poles
- [ ] Ladder filter, matched (Vicanek) biquads
- [x] Linkwitz-Riley crossovers with allpass compensation (sum-to-flat test)
- [ ] Linear-phase crossovers
- [x] Envelope followers, lookahead delay, 4x true-peak detector, BS.1770 loudness meter (M/S/I)
- [x] ADAA waveshapers, modulated delay lines (cubic Hermite), TPDF dither, Householder FDN reverb
- [x] Live spectrum analyser behind the Iikuu curve (runs only while shown)
- [ ] FFT/STFT engine for linear phase
- [ ] Offline render harness + golden metrics

## Phase 3: Dynamics: PaineKompura + Kuri-Kalle first (shared engines), then MultiKompro, Shhh!
- [x] DSP v1 for all four (characters, lookahead, sidechain, auto gain/release, loudness targets + Learn, relative de-essing with auto-tracking)
## Phase 4: Tone: Nakkimuki first (early beta), then Iikuu, Räyhääjä, Murskaaja
- [x] DSP v1 for all four (6-band EQ with dynamic bands and M/S routing, 6 oversampled distortion characters, 3 quantizers, source voicings)
## Phase 5: Time/mod: Kaikuu, Kaivo, Väpättäjä, Piu-Pau, Monistaja
- [x] DSP v1 for all four (tempo sync, tape/BBD modes, freeze, 5 reverb spaces, through-zero flanger, endless phaser)
## Phase 6: Maisteri (chain, assistant, reference matching)
- [x] Chain, 8-second assistant, true-peak limiter, LUFS readout
- [ ] Reference matching
## Phase 7: Design polish (final skins, signature elements, a11y, gallery)
## Phase 8: Presets and manual
## Phase 9: Release engineering (signing, notarization, installers)
## Phase 10: Hardening

Per-effect loop: spec → DSP + tests → render metrics → params → simple view → advanced view → theme → presets → pluginval → log → commit.
