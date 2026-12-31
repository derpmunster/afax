# Prompt: make Maisteri a mastering suite a professional would trust

> **Carried out in v0.4.0, history.** What it says of one effect per instance, a standalone app and `docs/BUILD_PROMPT.md` no longer holds. Start at [CLAUDE.md](../../CLAUDE.md).

You are extending ÄfÄX, a free JUCE 8 multi-effect plugin (one effect per instance, low CPU,
VST3 + native FL Studio + CLAP/AU/Standalone). Read `docs/BUILD_PROMPT.md`, `DECISIONS.md`
and `src/effects/Masteri.h` first and follow their rules. Work on a fresh `claude/*` branch,
build and test in the cloud container, and let GitHub Actions build the release zips.

Think and listen like a mastering engineer with twenty years of sessions behind them: you
care about translation (small speakers, earbuds, club, car), headroom for lossy codecs,
mono safety, honest loudness comparisons and doing as little as needed. Every feature below
must earn its place by making a real master better or the job faster. Don't copy any other
product's names, layouts, graphics, curves, preset names or code.

## Where Maisteri is today (from the code)

- One fixed chain: Bass shelf (120 Hz) and Air shelf (6 kHz) plus a Tone tilt, one glue
  compressor with fixed 15 ms attack and auto release, tanh Warmth, mid/side Width with a
  one-pole Mono Bass, then Loudness gain into the limiter (Ceiling, Release, fixed 1.5 ms
  lookahead).
- Intensity scales everything by up to 125 %, so 100 % pushes past the values on screen.
- The Glue knob sets threshold and ratio together; attack, release, sidechain filter and
  parallel mix can't be reached. Low end pumps the glue on bass-heavy mixes.
- The mono-bass split is a 6 dB/octave one-pole, so stereo bass leaks well above the set
  frequency.
- Warmth runs at the base rate (aliasing on bright material).
- Meter: short-term LUFS only. No integrated, LRA, true-peak max, PLR or correlation.
- No loudness-matched before/after, no reference track, no tonal-balance view, no dither,
  no multiband or dynamic EQ (all promised for Maisteri in BUILD_PROMPT.md section 4.3).
- The Assistant listens for 8 s, measures three bands, crest factor and side level, then
  sets Bass, Air, Glue, Width and Loudness. It can't tell genres apart and can't undo in one
  step.

## Hard rules

- Every existing `masteri.*` parameter ID keeps its ID, range and meaning, and existing
  presets and saved sessions must sound the same or audibly better, never broken. New
  parameters are appended (`fl/FlParamIds.inc` append only); choice lists only grow at the end.
- Still one effect: Maisteri's modules live inside the one Maisteri effect and reuse the
  other effects' engines (Kuri-Kalle limiter, MultiKompro crossovers, Iikuu bands, Löyly
  saturation) where that keeps code and CPU down. No general chain mode.
- Only the selected effect allocates. A module that is switched off costs no CPU.
- CPU budget at 48 kHz / 64 samples: Simple view defaults ≤ 6 % of one core; every module
  on at High quality ≤ 20 %. Report latency correctly and keep it fixed while playing.
- UI shows "Maisteri (Mastering Suite)", Leijonat look (blue, white, gold, lion crest). No
  rink, no "inspired by" text. Plain words first, numbers beside them.

## Sound: the chain

A fixed order, the one most mastering engineers use, each module with its own on/off and
a short plain-words label. No drag-to-reorder: it adds clicks and confusion, not quality.

1. **Clean-up:** DC removal and a steep sub filter (Off / 20 / 25 / 30 Hz, 24 dB/oct).
2. **EQ:** the current Bass, Air and Tone stay as the quick controls. Advanced adds four
   bands (low shelf, two bells, high shelf) with gentle "mastering" Q range (0.3–2), a
   Natural (minimum-phase) / Linear-phase switch, and per-band Stereo / Mid / Side.
   **Linear phase (owner's choice): include it, but keep the latency as low as possible.**
   Natural stays the default and adds no latency. In Linear, use the shortest FIR that keeps
   the response within 0.5 dB of the Natural curve above 40 Hz (partitioned FFT convolution,
   kernel rebuilt off the audio thread only when a band changes, crossfaded in). Aim for
   ≤ 2048 samples (about 21 ms at 48 kHz) and show the latency next to the switch.
3. **Dynamic EQ (2 bands):** for mud (200–500 Hz) and harshness (2–6 kHz) that only cut
   when those areas jump out. Threshold, range (max 6 dB), listen-to-band button.
4. **Glue:** the current compressor, now with Threshold, Ratio (1.1–4), Attack (0.1–100 ms),
   Release (incl. Auto), Sidechain high-pass (Off–200 Hz, default 100 Hz so bass doesn't
   pump), Mix for parallel glue, and a **Multiband** switch: 3 bands with Linkwitz-Riley
   crossovers (default 150 Hz and 4 kHz), linked by default with per-band trim.
5. **Warmth / Exciter:** Löyly-style saturation at 2× oversampling (4× at High quality),
   with a Low / Full / High band choice so it can add body or sheen without both.
6. **Imager:** Width per band (low, mid, high) and a Mono Bass with a proper 24 dB/oct
   split. The low band can't go wider than 100 %.
7. **Maximizer:** the Kuri-Kalle engine: Styles (Transparent, Punchy, Loud, Safe),
   adjustable lookahead (0.5–5 ms), true-peak detection with oversampling, Ceiling default
   −1.0 dBTP. Warn in plain words when a loud target and a −0.1 dBTP ceiling will distort on
   streaming codecs.
8. **Output:** Dither (Off, 16-bit, 24-bit; flat TPDF and a gentle noise-shaped option),
   only applied at the very end.

## Listening and checking

- **Compare (loudness-matched):** one button plays the unprocessed input at the same
  loudness as the output, so "louder" never wins by accident. It is always loudness-matched.
- **Reference track:** load a WAV, AIFF, FLAC or MP3 into the instance (stored as a path, not
  in the preset). A/B it against the master at matched loudness and overlay its tonal
  balance. Memory is used only while a reference is loaded.
- **Tonal balance view:** a smoothed 1/3-octave curve of the output against a target band
  for the chosen genre (Pop, Hip-Hop, EDM, Rock, Acoustic, Orchestral, Podcast). Build the
  target bands from your own analysis, not from anyone else's curves.
- **Meters:** integrated, short-term and momentary LUFS, loudness range (LRA), true-peak
  max, PLR (peak-to-loudness), stereo correlation and a gain-reduction history. Next to the
  meter, one line such as "Spotify will turn this down 3.2 dB".
- **Targets:** keep the current list. Append: YouTube −14, Amazon Music −14, Deezer −15,
  Broadcast EBU R128 −23, Broadcast ATSC A/85 −24, each with its recommended true-peak ceiling.

## The Assistant

- Pick a genre and a target, press Listen, play the loudest part of the song (it keeps
  listening until playback stops, at least 10 s).
- It measures 1/3-octave balance, crest factor, low-end stereo content, sibilance and
  harshness, then proposes: EQ moves, dynamic-EQ bands, glue settings, width, mono-bass and
  loudness for the target.
- It never applies silently: it shows a short list ("Cut 300 Hz by 1.5 dB: the low mids are
  heavier than most Pop masters") with Apply and Apply all, and one Undo for the whole set.
- Intensity scales its moves from 0 to 100 % (no hidden 125 %; keep the old curve for
  existing presets via a version flag if needed).
- Deterministic: the same audio gives the same suggestion.

## Simple view (what most people see)

Loudness, Intensity, Tone, Glue, Width, Target, Assistant, Compare, plus the loudness meter
and the "turned down by" line. Advanced shows the module strip with on/off switches and each
module's controls, and the tonal-balance view.

## Presets

Rework the existing Maisteri presets so they use the new modules where it helps (keep the
names). Add at least 15 genre presets (e.g. "Hip-Hop: Heavy Low End", "Pop: Radio Bright",
"Techno: Club Master", "Lo-Fi: Tape Bus", "Metal: Dense Wall", "Jazz: Open Dynamics",
"Podcast: Spoken Word −16") and a "Start Here" preset per target.

## Tests (add to `tests/`)

- Old sessions load with identical parameter values; old presets measure within 0.5 dB of
  their previous loudness.
- Every target hits its LUFS within ±0.5 LU on pink noise and on a music-like test signal
  after the Assistant runs.
- True-peak output never exceeds the ceiling by more than 0.1 dB (measured at 4×).
- Mono Bass: side signal 1 octave below the split is at least 24 dB down.
- Compare is loudness-matched within 0.5 LU.
- Silence in gives silence out; reported latency matches measured latency in every mode.
- CPU guard for the Simple-view default.
- The existing [pitch] tests still pass.

## Kuri-Kalle

Kuri-Kalle shares the target list and the maximizer engine, so it gets the new targets,
the oversampled true-peak detection and the plain-words codec warning for free. Don't change
its parameters beyond appending.

## Deliver

1. Code, tests and presets on one PR; CI green on Windows, Mac and Linux.
2. Update `docs/BUILD_PROMPT.md` section 4.3 and the manual inventory.
3. Bump the version to **v0.4.0** and add `docs/releases/v0.4.0.md` (what changed in Maisteri,
   the six reel presets, the new demo reel).
4. After the owner says to merge and release: publish v0.4.0 with the Windows zip, the Mac zip,
   the demo reel MP4 and its timings (timings.json, chapters.vtt, timings.txt) as release
   downloads.

## Owner's decisions (Eetu, 2026-12-21)

- Fixed module order. No drag-to-reorder.
- Include the reference-track loader.
- Include linear-phase EQ, with the lowest latency that still sounds right (see EQ above).
- No clipper in Maisteri: loud-genre clipping stays in Kuri-Kalle.
