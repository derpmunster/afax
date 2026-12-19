# ÄfÄX plan

Full spec: [docs/BUILD_PROMPT.md](docs/BUILD_PROMPT.md). Tick items as they finish; log details in PROGRESS.md.

## Phase 0: Foundations
- [x] Repo, CMake, JUCE 8.0.15 via FetchContent
- [x] Catch2 tests wired into CTest
- [x] Pass-through plugin shell: VST3, CLAP, AU (macOS), Standalone
- [x] Effect registry: 13 effects, stable keys, palettes, team inspiration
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
- [ ] Gain-matched bypass, A/B/C/D snapshots
- [ ] Low-latency mode; separate real-time / render oversampling
- [ ] Help strip, Focus toggle, rink fades to a frame behind real controls
- [ ] Starting-point presets (by source) as the browser's first page
- [ ] Per-effect editor hosting (simple / advanced views)
- [ ] Preset system (factory + user, `.afaxpreset`), preset browser
- [ ] A/B compare, undo/redo
- [x] Input/output peak meters (lock-free UI feed); LUFS later
- [ ] Latency reporting per effect + dry-path delay compensation + optional "match latency"
- [ ] UI scale setting, HiDPI check, accessibility pass

## Phase 2: Core DSP library
- [ ] Parameter smoothing helpers, oversampling (IIR + linear-phase FIR)
- [ ] ZDF/TPT SVF + ladder, matched (Vicanek) biquads
- [ ] Linkwitz-Riley + linear-phase crossovers (sum-to-flat tests)
- [ ] Envelope followers, lookahead delay, true-peak detector, BS.1770 loudness meter
- [ ] ADAA waveshapers, modulated delay lines (Lagrange/Thiran), FFT/STFT engine, dither
- [ ] Offline render harness + golden metrics

## Phase 3: Dynamics: Presööri + Limitteri first (shared engines), then Moltibändi, Diiässäri
## Phase 4: Tone: Nakkimuki first (early beta), then Iikuu, Dissari, Bittikrässäri
## Phase 5: Time/mod: Diilei, Riiverbi, Fläinsäri, Feisseri
## Phase 6: Mästeri (chain, assistant, reference matching)
## Phase 7: Design polish (final skins, signature elements, a11y, gallery)
## Phase 8: Presets and manual
## Phase 9: Release engineering (signing, notarization, installers)
## Phase 10: Hardening

Per-effect loop: spec → DSP + tests → render metrics → params → simple view → advanced view → theme → presets → pluginval → log → commit.
