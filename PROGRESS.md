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

## 2026-12-19: Phase 1 part 1 (lean single-effect shell)
- Eetu confirmed: one effect per instance, low resource use, no chain mode. Prompt §1 and D4 updated.
- EffectHost: only the selected effect is prepared; switches prepared on the message thread (inline offline); old effect released after the crossfade.
- Optional stereo sidechain bus; ProcessContext passes it to effects.
- Output gain after blend; Delta param/button; per-effect parameter groups; in/out peak meters.
- 22 test cases pass incl. a 60k-block concurrent switching stress test; pluginval 10 passes.

## 2026-12-19: Real DSP for all 13 effects, controls-first layout
- Eetu: "implement the coming-soon features now" and "the rink should not take up most of the space, rather functional buttons", "add hockey flair elsewhere".
- Shared engines in `src/dsp/` (SVF, cut filters, envelopes, compressor characters, lookahead limiter, true peak, BS.1770, ADAA shapers, delay lines, LFOs).
- All 13 effects now process audio; each lists Simple and Advanced controls. Latency is reported and the dry path is delay-compensated.
- New editor: header scoreboard with live status (GR, LUFS, delay time, assistant advice), LED scoreboard effect selector, goal lamp, title strip with Simple/Advanced, controls on a faint-ice surface, EQ curve with draggable faceoff-dot bands, GR scoreboard meter, global controls on the boards. Whole UI scales as one.
- Tests: 30 cases pass (new: stability and silence for every effect, random-automation fuzz, limiter ceiling, flat EQ, EQ bell gain, multiband flat sum, compressor GR, delay timing). pluginval strictness 10 passes.
- Fixed: true-peak interpolator phases were 0.9x low; now unity gain.

## 2026-12-19: Workflow features
- Eetu: "looks good, let's build!" Built the next Phase 1 items.
- Undo/redo: one step per edit gesture, so host automation never fills the history; preset loads and line changes are a single step.
- Level Match: slow RMS match of the processed signal to the input (±24 dB), so Bypass and A/B compare sound, not volume.
- Line changes 1–4: A/B/C/D snapshots of the effect, its parameters, Input, Mix and Output; right-click copies the active line.
- Presets: 61 factory starting points named by source, user presets as `.afaxpreset` XML, prev/next and Save in the title strip.
- Iikuu live spectrum behind the EQ curve; the audio thread only feeds it while the curve is on screen.
- Session state now carries an EXTRAS child (view mode, preset name, lines), written and read under locks.
- Tests: 38 cases pass (new: undo, automation not recorded, preset validity/load/undo, user preset round trip, lines + state, Level Match, analyser feed). pluginval strictness 10 passes.

## Needs human
- **JUCE licence:** JUCE 8 is AGPLv3 or commercial. Choose before any closed-source or paid release.
- **Code signing:** Apple Developer ID (Application + Installer) and a Windows Authenticode option (e.g. Azure Trusted Signing).
- **FL Studio testing:** load the CI artifact in FL Studio on Windows and macOS (see README).
- **Theme colours:** confirm each club's official colours (see docs/themes.md).
