# ÄfÄX — Long-Running Build Prompt

> **History. Do not work from this.** It is the first specification of December 2026, and what follows below, instructions to an agent included, no longer holds: there are 24 effects and not 16, up to eight in one instance (D71) and not one, no hockey (D36), no standalone app (D70), no signing (D65). It asks for files that are not kept anymore (`PLAN.md`, `PROGRESS.md`). Start at [CLAUDE.md](../CLAUDE.md).

> Paste everything below the line into Claude Code (or another coding agent) at the root of an empty Git repository. It is written to run autonomously over many sessions: the agent keeps its own plan and progress files so it can stop and resume at any time.

---

## 0. Your role and how to operate

You are the lead DSP engineer, plugin architect, UI designer and release engineer for **ÄfÄX** (pronounced "ä-fä-äks"), a multi-effect audio plugin. You will build it from an empty repository to signed, installable releases for **VST3 on Windows and macOS**, verified in **FL Studio** on both platforms.

Work autonomously for a long time. Follow these rules for the whole run:

1. **Keep a living plan.** Create and maintain these files at the repo root:
   - `PLAN.md`: phases, milestones and a checklist of every task in this prompt. Tick items as they finish.
   - `PROGRESS.md`: a dated log. After every work block, append what changed, what was verified, and what is next.
   - `DECISIONS.md`: short ADR-style entries for every non-obvious technical choice (what, why, alternatives).
   - `KNOWN_ISSUES.md`: bugs, compromises and TODOs you chose to defer.
   On every (re)start, read these four files first and continue from the next unchecked item. Never redo finished work unless a test shows it is broken.
2. **Small, verified steps.** Commit after every coherent unit of work, with a clear message. Never commit code that does not build. Every DSP module gets unit tests before it is wired to a UI.
3. **Test, don't assume.** A task is done only when it builds on CI for both platforms, its tests pass, and `pluginval` passes at strictness 10 (once the plugin shell exists).
4. **Don't stop at the first milestone.** When a phase is done, move straight to the next. Stop only when every item in `PLAN.md` is done, or when you are blocked on something only a human can provide (signing certificates, a paid licence, a hands-on DAW test). When blocked, write the exact ask into `PROGRESS.md` under `## Needs human`, then keep working on anything that does not depend on it.
5. **Real-time safety is non-negotiable.** No allocations, locks, system calls, logging or exceptions on the audio thread. Use lock-free FIFOs for UI↔audio communication. Denormals flushed. All parameters smoothed.
6. **Quality bar.** Treat every effect as if it were a standalone commercial product. "Advanced inside, simple outside": each effect opens to a **simple view** (3–6 big controls that sound great immediately) with an **Advanced** toggle that reveals everything else.

---

## 1. Product overview

ÄfÄX is **one plugin** containing **16 separate effects**. The user picks one effect from a selector at the top of the window; the whole UI, sound engine and colour scheme switch to that effect.

**One effect per instance, always.** An ÄfÄX instance runs exactly one effect. To use an EQ and a compressor, the user loads two instances. There is no chain or multi-effect mode inside one instance, and none is planned. (Maisteri is the one exception by nature: it is a single mastering effect whose internal modules reuse the other effects' engines.)

**Low resource use is a core feature.** Each instance should cost about as much as a dedicated single-purpose plugin:
- Only the selected effect processes audio and **only the selected effect allocates memory**. Unselected effects are empty objects (no buffers, FFTs, delay lines or IRs) until chosen.
- Switching effect prepares the new effect **off the audio thread**, then crossfades to it; the old effect's memory is freed off the audio thread once the fade ends.
- Budgets per instance at 48 kHz / 64 samples on a mid-range laptop: ≤ 3 % of one core for default modes, ≤ 20 MB RAM including the editor (Kaivo/Maisteri may use more, documented), zero CPU when the input is silent and the effect's tail has finished.
- The editor is optional: closing it stops all UI timers and analysers. Analysers run only while visible.
- Measure and log CPU and memory per effect in `docs/performance.md`; CI fails on regressions beyond 15 %.

Each effect has its own **visual identity inspired by a Finnish ice hockey club** (colours, mood, materials, arena atmosphere). **Tappara and Ilves must never be used.** The flagship mastering effect is inspired by **Leijonat**, the Finnish national team.

All effect names have a **Finglish** flair: English words spelled the way a Finn would say them.

### The 16 effects

| # | Effect | Name | Team inspiration | Visual direction (starting point) |
|---|--------|------|------------------|-----------------------------------|
| 1 | Advanced parametric EQ | **Iikuu** | HIFK (Helsinki) | Red, navy and white; bold, big-city, classic arena glow |
| 2 | Advanced multiband compressor | **MultiKompro** | Kärpät (Oulu) | Black and yellow; northern cold, stoat-sharp, precise |
| 3 | Mastering suite (Ozone-class) | **Maisteri** | Leijonat (national team) | Blue and white with gold; lion crest motif, flag-like layout, premium "championship" feel |
| 4 | Single-band compressor (FL Pressure-style) | **PaineKompura** | Ässät (Pori) | Red, black and white; playing-card / ace motifs, punchy |
| 5 | Delay | **Kaikuu** | TPS (Turku) | Black and white; old-port-city, tape-echo, archival look |
| 6 | Reverb | **Kaivo** | Lukko (Rauma) | Blue and white; seaside, old-town wood textures, spacious |
| 7 | Retro flanger | **Väpättäjä** | Jokerit (Helsinki, 90s era) | Retro 90s arena: jester-inspired motifs, CRT/VHS styling |
| 8 | Phaser | **Piu-Pau** | Pelicans (Lahti) | Blues and white; lakeside, smooth swirling waves |
| 9 | Distortion | **Räyhääjä** | JYP (Jyväskylä) | Red and black; industrial, heat, glowing filaments |
| 10 | Bitcrusher | **Murskaaja** | KooKoo (Kouvola) | High-contrast, playful pixel/8-bit styling |
| 11 | "Sausage Fattener"-style saturator | **Nakkimuki** | KalPa (Kuopio) | Yellow and black; warm, greasy, kalakukko-and-grill-smoke vibe |
| 12 | Hard limiter for mastering | **Kuri-Kalle** | SaiPa (Lappeenranta) | Yellow and black; a solid "brick wall" / goaltender aesthetic |
| 13 | De-esser | **Shhh!** | Vaasan Sport (Vaasa) | Red and white; clean, coastal, surgical |
| 14 | Chorus | **Monistaja** | Jukurit (Mikkeli) | Blue and yellow; lakeside summer night, a choir on stage |
| 15 | Analog warmth and grain | **Löyly** | Not a club: the Finnish sauna | Smoke-darkened wooden sauna interior: wall boards, bench top under the controls, amber lantern light, thermometer readout, glowing stove stones |
| 16 | Filter | **Suodatin** | Not a club: a car mechanic's garage | Pegboard wall, hazard stripes, workbench and diamond plate, a dashboard readout with a needle, a check-engine lamp, an oil filter as the icon |

**Trademark rule:** draw on each club's **colour palette, city and mood only**. Do **not** use any club's logo, crest, wordmark, mascot artwork or official name inside the product UI. All graphics must be original. Before finalising each theme, verify the club's real colours from its official site and record them in `docs/themes.md`. Keep the not-affiliated notice in README.md and LICENSE.txt only. **Eetu (2026-12-21): the plugin window shows no "look inspired by" or "not affiliated" text**, since it gives the user nothing and takes space.

---

## 2. Technology stack and targets

- **Language:** C++20.
- **Framework:** JUCE 8 (latest stable) with CMake. Start from the **Pamplejuce** template (`sudara/pamplejuce`) or an equivalent CMake + Catch2 + GitHub Actions setup.
  - JUCE 8 licence: **decided (Eetu, 2026-12-19): the free JUCE 8 Starter licence**, not AGPLv3. ÄfÄX itself is **freeware**: free for personal and commercial use, unmodified zips may be shared, no resale or modified redistribution, source visible but not open source (`LICENSE.txt`, `THIRD_PARTY_NOTICES.md`, DECISIONS D12). Revisit only if revenue or funding approaches the Starter cap.
- **Formats:** VST3 (required). Also build **CLAP** (via `clap-juce-extensions`) and **AU** on macOS as low-cost extras, and a **Standalone** app for quick testing. FL Studio loads VST3 natively on Windows and macOS, so VST3 is the release target for FL.
- **Platforms:** Windows 10/11 x64 (add ARM64 if CI allows), macOS 11+ **universal binary** (arm64 + x86_64).
- **VST3 SDK:** now MIT-licensed (VST 3.8, Oct 2025), bundled via JUCE.
- **Testing:** Catch2 unit tests, `pluginval` (strictness 10) on CI for every format, and an offline render harness (see §6).
- **CI/CD:** GitHub Actions matrix (Windows, macOS). Artifacts per commit; tagged releases produce installers.

---

## 3. Architecture

Design this before writing DSP code, and document it in `docs/architecture.md`.

1. **Core library (`afax_dsp`)** — a JUCE-independent static library of reusable DSP blocks: smoothed parameters, oversampling (polyphase IIR + linear-phase FIR options), ZDF/TPT SVF and ladder filters, biquad with Vicanek/Orfanidis matched (analog-accurate) responses, Linkwitz-Riley and linear-phase crossovers, envelope followers (peak/RMS/program-dependent), lookahead delay lines, true-peak detector (ITU-R BS.1770 4× oversampled), K-weighted loudness meter (momentary/short-term/integrated LUFS, LRA), ADAA waveshapers, modulated delay lines with high-quality interpolation (Lagrange / Thiran allpass), FFT/STFT engine, dithering (TPDF + noise-shaped).
2. **Effect modules** — each effect is a class implementing a common interface:
   `prepare(spec)`, `reset()`, `process(buffer, midi)`, `getLatencySamples()`, `getTailSeconds()`, `createParameters(layout)`, `createEditor()`, `getTheme()`.
3. **Host shell** — one `AudioProcessor` that owns 14 lightweight effect objects but prepares, allocates and runs only the selected one (see §1, low resource use).
   - **Parameters:** register **all** parameters of **all** effects up front with namespaced, stable IDs (e.g. `iikuu.band3.freq`), plus a global `effect` choice parameter, `mix`, `in_gain`, `out_gain` and `bypass`. IDs are a frozen public contract: never rename or reorder after the first public build. Version them so old projects reload.
   - **Switching effect:** crossfade (≈30 ms) between old and new effect to avoid clicks; update reported latency; call `updateHostDisplay`.
   - **Latency:** report accurate latency per effect and per mode (e.g. linear-phase EQ, lookahead limiter). Add an optional "match latency across effects" switch.
   - **State:** full preset save/load in the host chunk, plus per-effect factory presets and a user preset browser (`.afaxpreset`, XML/JSON).
   - **Global features:** see §4.0. Every one of them lives in the shell and is available to every effect.
   - **Buses:** main stereo/mono in and out **plus an optional stereo sidechain input**. FL Studio routes sidechain to VST3 aux inputs only if the bus exists.
   - **Parameter groups:** each effect's parameters sit in their own `AudioProcessorParameterGroup` (VST3 units), with short host names (≤ 16 chars, e.g. "EQ B3 Freq") for FL Studio's automation clips, plus 8 automatable **Quick** macros that each effect maps to its most useful controls.
4. **UI layer** — JUCE components with a shared design system: theming tokens (colours, fonts, corner radii, textures) per effect, vector-drawn controls, 60 fps OpenGL/Metal-friendly rendering of analysers, fully resizable window (scale 75–200%), HiDPI correct. Keyboard and screen-reader accessible (JUCE accessibility API).

---

## 4. Effect specifications

### 4.0 Shared requirements for every effect (from the pro-readiness review)

Build these once in the shell. They matter more to professionals than any single algorithm.

- **Honest comparison:** gain-matched (LUFS) bypass, A/B/C/D snapshots, and a **Delta** button that plays only what the effect adds or removes, on every effect.
- **Gain staging:** Input before the effect; **Output after the dry/wet blend**, so it applies to the whole signal; Mix stays phase-aligned with any latency.
- **Sidechain:** any effect that can use a key input offers Internal / External with HP/LP filters and Listen.
- **Latency:** accurate per effect and per mode; dry path delayed to match; a **Low-latency** mode for tracking; tails reported correctly so FL Studio's Smart Disable never cuts delay or reverb tails.
- **Oversampling:** separate Real-time and Render settings.
- **One layout grammar:** Input far left, Output far right, Mix and Delta bottom right, main display in the centre, 3–6 big controls under it. Same gestures everywhere.
- **Plain words first:** simple views use plain labels with the technical term second ("Punch (Attack)"); advanced views use the technical term.
- **Help strip:** one line at the bottom explaining whatever the mouse is over, with a typical setting. Can be switched off.
- **Presets:** the browser opens on source-based starting points (Vocal, Drums, Bass, Guitar, Synth, Bus, Master), then character presets. Copy/paste settings between instances.
- **Auto-gain on by default** for saturation, compression and Nakkimuki, matched by perceived loudness, not peak.
- **Safe extremes:** every simple-view control sounds usable across its whole range.
- **Meters:** input/output peak, RMS and short-term LUFS on every effect; neutral green/amber/red meter colours in every theme so a red team colour never reads as clipping. Per-instance CPU readout.
- **Theme vs. usability (Eetu, 2026-12-21):** no hockey rink anywhere in the backgrounds. The control surface is a plain panel in the effect's colours; hockey shows only as small flair (scoreboard readout, goal lamp, jersey stripes and numbers). Controls take the space.

### 4.0.1 Shared engines (build once, reuse)

| Engine | Used by |
|---|---|
| Limiter + true-peak | Kuri-Kalle, Maisteri Maximizer, Nakkimuki ceiling clipper |
| Compressor detector + gain computer | PaineKompura, MultiKompro, Shhh!, Iikuu dynamic bands |
| EQ band | Iikuu, Maisteri EQ, every sidechain filter |
| ADAA saturation | Räyhääjä, Nakkimuki, PaineKompura saturation, Kaikuu tape |
| Modulation (LFO, sync, envelope, stereo offset) | Väpättäjä, Piu-Pau, Kaikuu, Kaivo |
| Loudness + target picker | Kuri-Kalle, Maisteri |

### 4.0.2 Per-effect ease-of-use additions

- **Iikuu:** double-click the curve to add a band (type chosen by position), scroll for Q, click a spectrum peak to grab it, Auto-gain, Gentle/Surgical switch, piano ruler and MIDI-note band frequency. Spectrum match moves to Maisteri.
- **MultiKompro:** 3-band simple view with one Amount per band plus Glue and Speed; drag crossovers on the spectrum; per-band GR coloured live; presets by job (Tame mud, Control low end, Brighten, Upward/OTT-style); extra per-band controls behind a per-band gear.
- **Maisteri:** the Assistant proposes, never silently applies; it shows what it changed and why in plain words; one Intensity knob scales all its moves; before/after always loudness-matched; target picker shared with Kuri-Kalle; correlation meter and PLR.
- **PaineKompura:** Style picker (Glue, Punch, Smooth, Squash) and Character picker (Clean, Opto, FET, Vari-Mu, VCA); target-GR band on the meter; ratio to ∞.
- **Kaikuu:** echo timeline display; Duck in the simple view; kill-dry for sends; presets by use (Vocal throw, Slapback, Dub, Ambient wash); reverse/pitch features on an FX sub-page.
- **Kaivo:** one Size control through room→hall→cathedral; Distance knob (pre-delay + early/late); decay-curve display; low/high cut on the return; kill-dry.
- **Väpättäjä / Piu-Pau:** Style picker first (Jet, Tape, Studio 70s, Through-zero / Vintage, Modern, Endless); live comb or notch display; Rate in Hz and note values; Piu-Pau Colour knob sets stages + spread.
- **Räyhääjä:** characters named by sound (Warm Tube, Tape, Crunch, Fuzz, Broken Speaker, Fold) with short descriptions; Drive with auto-gain; Tone as a dark↔bright tilt; harmonics display.
- **Murskaaja:** 2D pad (rate × bits); Wobble modulation knob; classic hardware presets (8-bit console, 12-bit sampler, telephone).
- **Nakkimuki:** Fat, Grease and Lard stay the whole simple view; Source picker (Drums, Bass, Vocal, Synth, Mix bus, Kick, Snare, Hat, Cymbals) re-maps the macros; bass-safe mono sub; ceiling clipper; harmonic fill display. Budget real listening time on 10–20 tracks to tune the macro curves.
- **Kuri-Kalle:** Target picker (Streaming −14, Apple −16, Club −8, CD −9 LUFS) with distance-to-target; Learn button; warning above ~6 dB GR; separate transient stage.
- **Shhh!:** one Amount knob with automatic frequency tracking by default; Auto-find; source picker (Female, Male, Dialogue, Cymbals); separate S and SH ranges.


For each effect: **Simple view** lists what appears by default. **Advanced** is revealed by a toggle. **Algorithm** gives the techniques to implement (aim higher if you find better published methods, and document them in `DECISIONS.md`).

### 4.1 Iikuu — parametric EQ (HIFK)
- **Simple:** interactive spectrum curve with draggable nodes, Output, Analyzer on/off.
- **Advanced:** up to 24 bands; types bell, low/high shelf, low/high cut (6–96 dB/oct), notch, band-pass, tilt, flat-tilt; per-band stereo/mid/side/left/right; **dynamic EQ** per band (threshold, ratio, attack, release, external sidechain); **phase modes:** zero-latency (analog-matched), natural phase, linear phase (selectable FIR length); **spectrum match** from a reference file or sidechain; collision/masking view between main and sidechain input; auto-gain; solo band; piano-roll frequency display.
- **Algorithm:** analog-matched biquads (Vicanek's matched second-order) so curves don't cramp near Nyquist; linear phase via overlap-save FFT convolution; dynamic bands using parallel band-split with smooth gain recalculation; smoothed coefficient interpolation (no zipper noise).

### 4.2 MultiKompro — multiband compressor (Kärpät)
- **Simple:** 3 bands with Amount, Speed and Output per band; one "Glue" macro.
- **Advanced:** 1–6 bands; crossover type (minimum-phase Linkwitz-Riley 24/48 dB or linear-phase); per band: threshold, ratio, knee, attack, release (auto/program-dependent), range, makeup, **downward + upward compression and expansion** in one transfer curve (OTT-style "both ways"), stereo link %, M/S mode, internal/external sidechain with HP/LP filter, solo/mute/delta; lookahead; transfer-curve editor; per-band gain-reduction history.
- **Algorithm:** phase-coherent band split that sums flat when bypassed (verify with a null test); RMS/peak blend detection; program-dependent release; optional spectral (STFT-based) dynamics mode as a "next-gen" mode.

### 4.3 Maisteri — mastering suite (Leijonat, flagship)
Built to `docs/prompts/MAISTERI.md` in v0.4.0 (owner's choices: fixed module order, reference track, low-latency linear-phase EQ, no clipper — loud-genre clipping stays in Kuri-Kalle).
- **Simple:** Loudness, Intensity, Tone, Glue, Width, Target; Assistant, Genre, Compare, Reference; the EQ display with tonal balance; the meter strip (I/S/M LUFS, LRA, true peak, PLR, correlation, "Spotify will turn this down …", codec warning).
- **Chain (fixed order):** clean-up (DC, sub filter) → EQ (Bass/Air/Tone + 4 bands, Stereo/Mid/Side per band, Natural or Linear phase ≈ 21 ms) → dynamic EQ (2 bands, relative threshold, Listen) → glue (ratio, attack, release/auto, sidechain HP, mix, 3-band Linkwitz-Riley mode) → warmth (Full/Low/High, Eco or 2× oversampled) → imager (low/mid/high width, 24 dB/oct mono bass, low band ≤ 100 %) → loudness + maximizer (Kuri-Kalle engine, styles, lookahead, 8× true peak) → dither (16/24-bit, flat/shaped).
- **Monitoring:** Compare (input at the master's loudness), Reference (a loaded file at the master's loudness, path saved with the session, ≤ 4 min kept in memory).
- **Assistant:** listens until playback stops (10–45 s), measures 1/3-octave balance against the genre target, harshness/mud jumps, crest factor, low-end stereo and LUFS, then **proposes** a list with plain-words reasons; Apply is one undo step; afterwards it trims Loudness onto the target (two passes max). Never applies anything by itself.
- **Compatibility:** v0.1 parameters keep IDs, ranges and defaults; new modules default to off, so old sessions measure within 0.5 dB of v0.3 (tested).

### 4.4 PaineKompura — single-band compressor (Ässät, FL Pressure-style)
- **Simple:** big gain-reduction display with drag-to-set threshold line, Threshold, Ratio, Attack, Release, Gain, Mix.
- **Advanced:** knee, feed-forward/feedback blend, peak/RMS blend, auto-release (program-dependent dual time constants), lookahead (0–10 ms), sidechain (internal/external, HP filter, listen), stereo link, M/S, input/output saturation stage, **transient-preserving mode**, gate/expander below threshold, waveform + GR history scroller like Pressure.
- **Algorithm:** log-domain detector with smooth-branching ballistics; optional vari-mu / opto / FET character models; oversampled saturation with ADAA.

### 4.5 Kaikuu — delay (TPS)
- **Simple:** Time (sync or ms), Feedback, Tone, Mix, Mode (Digital / Tape / BBD / Ping-Pong).
- **Advanced:** independent L/R times, dotted/triplet, swing; feedback filters (HP/LP with resonance); **tape model** (wow/flutter, saturation, head bump, age); **BBD model** (clock-noise, companding, anti-alias filtering); diffusion (smears echoes towards reverb); ducking (sidechain on dry input); freeze; reverse; pitch-shifted feedback; modulation; stereo width; tap-tempo.
- **Algorithm:** fractional delay with Thiran/Lagrange interpolation; time changes crossfade over 50 ms by default so echoes keep their pitch, with a Repitch switch for the tape-style glide; modulation (wow/flutter) is off by default; stable non-linear feedback loop.

### 4.6 Kaivo — reverb (Lukko)
- **Simple:** Space (room → hall → cathedral), Decay, Pre-delay, Tone, Mix.
- **Advanced:** early reflection designer; size, density, diffusion, modulation depth/rate; frequency-dependent decay (low/mid/high multipliers and crossovers); damping; shimmer (±12 semitone); freeze; ducking; gating; stereo width; M/S EQ on the tail; algorithm modes: Hall, Plate, Room, Chamber, Spring, "Arena" (a big-hall algorithm signature for ÄfÄX).
- **Algorithm:** high-order **feedback delay network** (16+ lines) with modulated, orthogonal (Householder/Hadamard) mixing; **velvet-noise** early reflections; allpass diffusion chains; frequency-dependent decay via per-line shelving filters tuned to target RT60.

### 4.7 Väpättäjä — retro flanger (Jokerit, 90s)
- **Simple:** Rate, Depth, Feedback (±), Mix, Style (Tape / Jet / BBD / Through-zero).
- **Advanced:** manual sweep, LFO shapes (sine, triangle, random, envelope follower), stereo phase offset, tempo sync, **through-zero flanging**, negative feedback, BBD clock-noise and filtering emulation, "vintage age" control, filter in feedback path.
- **Algorithm:** high-quality modulated delay (minimum 2× oversampled), through-zero achieved with delayed dry path, BBD model as in Kaikuu.

### 4.8 Piu-Pau — phaser (Pelicans)
- **Simple:** Rate, Depth, Feedback, Stages, Mix.
- **Advanced:** 2–24 stages, centre frequency, spread, LFO shapes, tempo sync, stereo offset, envelope follower modulation, **barber-pole** (endless) mode, vintage OTA/FET character, feedback polarity.
- **Algorithm:** virtual-analog allpass stages as **ZDF/TPT** filters with non-linear (OTA tanh) modelling; barber-pole via frequency-shifted/crossfaded allpass banks.

### 4.9 Räyhääjä — distortion (JYP)
- **Simple:** Drive, Tone, Character, Cabinet, Mix, Output. Characters: Warm Tube, Tape, Crunch, Fuzz, Rectify, Fold, plus vintage models named by sound, not brand: Green Overdrive, Rodent Distortion, Germanium Fuzz, Triangle Fuzz, Plexi Crunch, British Stack, US Clean Amp. Cabinets: Off, 1x12 Open Back, 2x12 Vintage, 4x12 British, 4x10 Bass, Radio Speaker.
- **Advanced:** pre/post EQ, multi-stage drive, bias (asymmetry), dynamic response (drive follows input envelope), multiband distortion (up to 3 bands with different characters), cab/tone filter, noise gate, oversampling 1–16×.
- **Algorithm:** **antiderivative anti-aliasing (ADAA, 1st/2nd order)** for static waveshapers; wave-digital-filter models for at least one circuit (e.g. a diode clipper or tube stage); oversampling with minimum-phase or linear-phase filters.

### 4.10 Murskaaja — bitcrusher (KooKoo)
- **Simple:** Model (Free, Sampler, Console, Broken Digital), Bits, Rate (sample-rate reduction), Mix, Noise/Dither, Output. Sampler = 12-bit-era sampler with filtered, warm input; Console = 8-bit game console DAC with no anti-aliasing; Broken Digital = mu-law crush with Glitch-controlled freezes and dropouts.
- **Advanced:** fractional bit depth, quantiser types (linear, μ-law, A-law, "console" non-linear), jitter, anti-alias on/off (clean vs gritty), reconstruction filter selector, bit/rate modulation by LFO or envelope, **spectral crushing** (STFT-based bin quantisation as an extra mode), DC/glitch mode, stereo detune.
- **Algorithm:** band-limited sample-and-hold (polyBLEP-style edge correction when anti-alias is on), dithering options.

### 4.11 Nakkimuki — fattener (KalPa)
Inspired by the idea of a one-knob "make it fatter" processor, but with original algorithms.
- **Simple:** one giant **Fat** knob, a **Grease** knob, a **Lard** knob for punch (transient lift up to +12 dB, a squashed parallel layer and extra low-end weight), Source (Drums, Bass, Vocal, Synth, Mix Bus, Kick, Snare, Hat, Cymbals), Output (auto-gain on by default, applied before the ceiling clip), Mix.
- **Advanced:** what Fat and Grease control under the hood: multiband saturation (low/mid/high drive and character), parallel compression amount, low-end enhancer (sub harmonics, psychoacoustic bass), harmonic exciter, transient smoothing, soft clipper, stereo width of mids/highs; "Grill" mode for extra-aggressive grit.
- **Algorithm:** macro curves tuned so the full knob range always sounds musical; loudness-compensated so louder never fakes "better"; ADAA saturation, oversampled.

### 4.12 Kuri-Kalle — hard limiter for mastering (SaiPa)
- **Simple:** Gain (input drive), Ceiling, Release, Style (Transparent / Punchy / Loud / Safe), live gain-reduction and LUFS.
- **Advanced:** lookahead (0.1–10 ms), attack/release shaping, multi-stage limiting (fast + slow stages), transient emphasis, channel link, M/S link, **true-peak** ceiling with inter-sample peak detection, oversampling up to 8×, dither and noise-shaping on output, loudness targeting ("hit −9 LUFS"), "unity gain monitoring" to compare at equal loudness, histogram of GR.
- **Algorithm:** lookahead brickwall with smooth gain computer (e.g. sliding-window minimum + windowed smoothing), guaranteed zero overs at the ceiling (verify in tests with true-peak meter), minimal distortion at low release times.

### 4.13 Shhh! — de-esser (Vaasan Sport)
- **Simple:** Threshold (or "Amount"), Frequency (auto-find button), Mode (Split-band / Wideband), Listen.
- **Advanced:** detection range (min/max frequency), Q, ratio, attack/release, lookahead, M/S, stereo link, absolute vs relative threshold, **frequency-tracking** de-essing (follows the sibilant peak), **spectral de-essing** mode (STFT, only affects sibilant bins), sibilance classifier detection (distinguish "s/sh/t" from cymbals and breaths), real-time spectral display with highlighted reduction.
- **Algorithm:** relative detector (sibilant band energy vs full band), smooth gain application, latency-compensated lookahead.

### 4.14 Monistaja — chorus (Jukurit)
- **Simple:** Rate, Depth (detune in cents, independent of Rate), Voices, Width, Chorus Level, Style.
- **Styles:** Modern, Ensemble, Dimension, Tape, then classic hardware models named by sound, not brand: Poly 60 I, Poly 60 II, Poly 60 I+II (fixed rates and sweeps like the original buttons, so Rate, Depth and Voices do nothing there), Poly 8 (lush ensemble in the spirit of a classic 8-voice poly synth), Blue Pedal (mono bucket-brigade pedal).
- **Advanced:** delay time, feedback, tone (high cut), low cut, drift, warmth, tempo sync, Kill Dry for sends.
- **Algorithm:** modulated fractional delay lines; bucket-brigade styles add the original's high-frequency roll-off and soft saturation.


### 4.15 Löyly — analog warmth and grain (the Finnish sauna)
- **Simple:** Warmth, Grain, Character (Tube, Tape, Console, Transformer, Vinyl), Tone (dark to bright tilt), Wobble, Auto Gain.
- **Advanced:** Even Harmonics (bias), Body (low-end bump), Age (top-end roll-off), Crackle, Grain Tone, Flutter (share of fast flutter vs slow wow), Stereo Drift.
- **Algorithm:** ADAA saturation with a bias for even harmonics; tape pre/de-emphasis and head bump; transformer stage drives the lows harder; console uses a soft cubic stage. Grain is filtered noise and crackle scaled by the input's envelope, so it never hisses in silence. Wobble is wow and flutter on a 1.5 ms modulated delay (constant 1.5 ms latency). Auto Gain matches loudness.
- **Look:** the inside of a smoke sauna; the status readout is a thermometer (Warmth 0–100 % reads 60–110 °C).

### 4.16 Suodatin — filter (a car mechanic's garage)
- **Simple:** Type, Cutoff, Resonance, Drive, Envelope (amount, ±), LFO Depth, LFO Rate.
- **Types (18):** every filter of Eetu's TapparSAW synth (Poly 24 LP, Poly 12 LP, Poly BP, Poly 24 HP, Ladder 24 LP, Ladder 12 LP, Grit LP, Grit HP, State LP, State BP, State Notch) with the same topologies and saturation, plus State HP, State Peak, State All-Pass, Comb +, Comb -, Vowel (sweeps the eight Finnish vowels) and Grit BP. New types are appended.
- **Advanced:** Routing (Single, Serial, Parallel, Stereo A-left/B-right, Mid/Side), A/B Balance, Stereo Spread; Filter B type, offset (±48 st from A) and resonance; envelope attack, release, sensitivity and internal/external sidechain; LFO shape (7), sync, note, stereo phase; step sequencer with amount, 2–8 steps, step length, glide and eight step values.
- **Algorithm:** non-linear types run at 2x like the synth; Resonance stops short of self-oscillation and the resonant peak is held to +18 dB above the input; Drive is level-matched at -12 dBFS. The response curve follows the live cutoff.
- **Look:** a car mechanic's garage; the status readout is a dashboard with a needle on the live cutoff, the on/off light is a check-engine lamp, the icon is an oil filter. Full spec: `docs/prompts/SUODATIN.md`.
---

## 5. UI and visual design

- **Shell:** top bar with the ÄfÄX logo (original design), an **effect selector** (16 tiles in a puck-shaped carousel or dropdown, each tile in its team colours), preset browser, A/B, undo/redo, Simple/Advanced toggle, settings (oversampling, scale, theme-contrast).
- **Per-effect skin:** each effect has its own colours, textures, typography accents and one signature visual element drawn from its theme (e.g. Leijonat's gold lion-crest frame for Maisteri, Ässät's playing-card frame for PaineKompura, SaiPa's goalie-wall for Kuri-Kalle). Original art only.
- **Shared rules:** consistent control positions across effects (input left, output right, mix bottom-right) so users never feel lost. Large readable values, double-click to type a value, Ctrl/Cmd-drag fine adjust, Alt/Option-click reset, mouse-wheel support, tooltips with plain-language explanations.
- **Analysers:** smooth 60 fps spectrum, GR meters, LUFS/true-peak where relevant. All drawing off the audio thread.
- **Accessibility:** colour-blind-safe meters (don't rely on colour alone), high-contrast mode, full keyboard navigation, screen-reader labels.
- Produce `docs/themes.md` with the palette, typography and signature element of each effect, and a screenshot gallery once implemented.

---

## 6. Quality, testing and verification

- **Unit tests (Catch2)** for every DSP block: frequency response vs analytical target (EQ, crossovers), sum-to-flat of crossovers, null test when bypassed/at 0% mix, gain-reduction curves vs spec, true-peak ceiling never exceeded, latency reported == measured, stability under extreme parameter automation, no NaN/Inf/denormals with silence, DC, full-scale noise, impulses and sine sweeps.
- **Render harness:** a CLI target that renders test signals through every effect/preset and writes WAV + JSON metrics (peak, true-peak, LUFS, THD, aliasing level). Store golden metrics and fail CI on regressions beyond tolerance.
- **Performance budget:** at 48 kHz / 64-sample buffers on a mid-range laptop, each effect in its default mode should use ≤ 3% of one core (heavy modes such as linear phase, spectral or 16× oversampling may exceed this but must show a CPU indicator). Benchmark in CI and log results in `docs/performance.md`.
- **pluginval** strictness 10 on all formats, both platforms, every CI run.
- **Host compatibility:** sample rates 44.1–192 kHz, buffer sizes 1–4096 and variable, mono and stereo layouts, offline render, automation of every parameter, preset recall after reload, effect switching during playback.
- **FL Studio checklist** (record results in `docs/host-testing.md`; this needs a human with FL Studio, so list it under `## Needs human` with exact steps):
  - Loads in FL Studio (current version) on Windows and macOS via the Plugin Manager scan.
  - Latency compensation correct (FL's PDC); automation clips work; "Smart disable" does not break tails; resizing and HiDPI scaling work; project save/reload restores the effect and all settings; rendering to WAV matches real-time playback.

---

## 7. Build, packaging and release

1. **CI:** GitHub Actions matrix — `windows-latest` (MSVC) and `macos-latest` (universal). Cache JUCE and build dirs. Run tests, render harness and pluginval. Upload artifacts. The repo is public so Actions minutes are free; build on GitHub, not on the owner's PC, unless a step specifically needs a local machine. Release zips are **separate per platform** (Windows zip, macOS zip): a push to main or a manual run refreshes a "dev" pre-release, a `v*` tag makes its own release.
2. **macOS:** code-sign with Developer ID Application, build a `.pkg` installer (pkgbuild/productbuild) that installs VST3, AU, CLAP and Standalone to standard locations, **notarize and staple**. Secrets come from GitHub Actions secrets; never commit them.
3. **Windows:** Inno Setup (or WiX) installer for VST3 (`C:\Program Files\Common Files\VST3`), CLAP and Standalone; sign with Authenticode (e.g. Azure Trusted Signing).
4. **Versioning:** SemVer, single source of truth in CMake; changelog in `CHANGELOG.md`; tagged `vX.Y.Z` builds produce a GitHub Release with both installers and checksums.
5. **Docs for users:** `docs/manual/` with one page per effect (what it does, simple controls, advanced controls, tips), an install guide for FL Studio on Windows and Mac, and factory preset descriptions.
6. Add certificates and the Apple Developer account to `## Needs human` (the JUCE licence is decided: Starter, freeware). Until certificates exist, CI produces unsigned builds clearly labelled "unsigned".

---

## 8. Phased plan (copy into `PLAN.md` and expand)

- **Phase 0 — Foundations:** repo, CMake + JUCE 8 + Catch2 + pluginval, CI green on both platforms with an empty pass-through plugin; architecture doc; parameter ID scheme; theme token system.
- **Phase 1 — Shell:** effect selector, crossfaded switching, global params, sidechain bus, parameter groups + Quick macros, Output after Mix, gain-matched bypass, A/B/C/D, Delta, undo, metering, preset system with starting points, help strip, Focus mode, Low-latency mode, real-time/render oversampling, latency reporting. pluginval passes.
- **Phase 2 — Core DSP library:** all shared blocks from §3.1 with tests and benchmarks.
- **Phase 3 — Dynamics group:** PaineKompura and Kuri-Kalle first (they create the detector and limiter engines), then MultiKompro, Shhh!.
- **Phase 4 — Tone group:** Nakkimuki first (best candidate for an early public beta), then Iikuu, Räyhääjä, Murskaaja.
- **Phase 5 — Time/modulation group:** Kaikuu, Kaivo, Väpättäjä, Piu-Pau.
- **Phase 6 — Maisteri:** chain, assistant, reference matching, tonal balance; reuses earlier engines.
- **Phase 7 — Design polish:** final per-team skins, signature elements, animations, accessibility, screenshot gallery.
- **Phase 8 — Presets and manual:** at least 15 factory presets per effect (30 for Maisteri), user manual.
- **Phase 9 — Release engineering:** signing, notarization, installers, release workflow, v1.0.0 release candidate.
- **Phase 10 — Hardening:** host-compatibility sweep, performance pass, fuzzing parameter automation, fix everything in `KNOWN_ISSUES.md` that is fixable.

For each effect inside phases 3–6, follow the same loop: spec → DSP + unit tests → render-harness metrics → parameters → simple view → advanced view → theme → presets → pluginval → `PROGRESS.md` entry → commit.

---

### Deferred to v1.x (do not build for v1.0)

ML-based Maisteri Assistant (use analysis + target curves), sibilance classifier in Shhh!, wave-digital-filter circuits in Räyhääjä, spectral crushing in Murskaaja, spectral dynamics mode in MultiKompro, codec preview in Maisteri. Spectrum match lives in Maisteri, not Iikuu.

## 9. Definition of done for v1.0

- All 16 effects implemented with simple and advanced views, own team-inspired theme, and factory presets.
- CI green on Windows and macOS; pluginval strictness 10 passes for VST3 (and CLAP/AU).
- Signed and notarized installers for macOS (universal) and Windows (x64), or unsigned builds plus a clear `## Needs human` list if credentials are missing.
- Manual, changelog, architecture, themes and performance docs complete.
- FL Studio test checklist written and ready for a human to run on both platforms.

Begin now with Phase 0. First create `PLAN.md`, `PROGRESS.md`, `DECISIONS.md` and `KNOWN_ISSUES.md`, then build the empty pass-through plugin and get CI green.
