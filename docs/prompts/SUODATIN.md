# Prompt: add Suodatin, the ÄfÄX filter (effect 16)

> **Carried out in v0.3.0, history.** What it says of one effect per instance, a standalone app and `docs/BUILD_PROMPT.md` no longer holds. Start at [CLAUDE.md](../../CLAUDE.md).

You are extending ÄfÄX, a free JUCE 8 multi-effect plugin (one effect per instance, low CPU,
VST3 + native FL Studio + CLAP/AU/Standalone). Read `docs/BUILD_PROMPT.md` and `DECISIONS.md`
first, and follow their rules. Work on the PR branch, build and
test locally in the cloud container, and let GitHub Actions build the release zips.

## Goal

Add a 16th effect, **Suodatin (Filter)**: a comprehensive creative filter that covers every
filter in the owner's own synth TapparSAW (github.com/derpmunster/tapparsaw) and the feature
set people expect from the leading filter plugins (multi-filter routing, envelope follower,
tempo-synced LFO, step sequencer, drive, vowel and comb modes, a live response display), with
an ÄfÄX twist. **No copying:** no other product's names, layouts, graphics, preset names or
code. Plain-English control labels.

## Hard rules

- Internal key `suodatin`; `EffectId::suodatin` is appended after `loyly`. Parameter IDs are
  `suodatin.<name>` and never change once released; choice lists only ever grow at the end.
- Append the new IDs to `fl/FlParamIds.inc` (frozen order, append only).
- Only the selected effect allocates memory: construction is free, `prepare()` allocates,
  `release()` frees. No allocation, locks or I/O on the audio thread.
- No endless self-oscillation: every model's resonance is capped so the output dies away
  after the input stops (the silence test must pass), yet sounds like it is about to scream.
- Display name `Suodatin`, type `Filter`, shown everywhere as "Suodatin (Filter)".

## Sound

**Filter types** (one list, used by Filter A and Filter B):

| # | Type | Character |
| --- | --- | --- |
| 0–3 | Poly 24 LP, Poly 12 LP, Poly BP, Poly 24 HP | Four-pole polysynth (OTA) cascade, saturating feedback, keeps its bass as resonance rises |
| 4–5 | Ladder 24 LP, Ladder 12 LP | Transistor-ladder style: softer, slightly lopsided saturation |
| 6–7 | Grit LP, Grit HP | State-variable core with diode-style clipping inside the loop: the scream |
| 8–12 | State LP, BP, Notch, HP, Peak | Clean state-variable filter (Peak is a resonant boost) |
| 13 | State All-Pass | Phase shift only; with Mix below 100 % it becomes a notch you can sweep |
| 14–15 | Comb +, Comb − | Tuned feedback delay (cutoff sets the pitch), damped in the loop |
| 16 | Vowel | ÄfÄX twist: formant filter that morphs through the eight Finnish vowels U O A Ä E Ö Y I as Cutoff sweeps |
| 17 | Grit BP | Band-pass version of the diode core |

Types 0–10 match TapparSAW's eleven filters. Non-linear types run at 2x the sample rate.

**Two filters and routing:** Single (A only), Serial (A into B), Parallel (A + B, with Balance),
Stereo (A left, B right), Mid/Side (A mid, B side). Filter B has its own Type and Resonance;
its cutoff is an offset in semitones from A, so one Cutoff knob and all modulation move both.
Stereo Spread offsets left and right cutoffs in opposite directions.

**Drive:** pre-gain into each model's own saturation, with make-up so loudness stays close.

**Modulation** (all in octaves on the cutoff, summed, then clamped to 16 Hz–20 kHz):
- Envelope follower: amount (±4 octaves), attack, release, sensitivity, internal or sidechain.
- LFO: depth (±3 octaves), rate in Hz or synced note, seven shapes (Sine, Triangle, Saw Up, Saw
  Down, Square, Random Steps, Random Smooth), stereo phase.
- Step sequencer (the "Gearbox" in the UI copy, plain "Sequencer" on the controls): 2–8 steps,
  synced note length, glide, amount (±4 octaves), each step 0–100 %.

**Display:** a live response curve of the modulated filter (both filters and the routing),
behind which the input spectrum is drawn, reusing the shared ResponseCurve component.

**Status readout:** model, live cutoff and resonance, e.g. `LADDER 24 LP, 1.2 kHz, RESO 35 %`.

## Look: a car mechanic's garage

- Logo icon: a typical car **oil filter** (a cylindrical canister with a printed band and a
  threaded base plate), drawn in code like the other icons.
- Body: perforated pegboard wall with tool outlines, steel diamond plate along the footer,
  yellow-and-black hazard stripes as the accent band, oil-filter orange and garage steel.
- The jumbotron becomes a dashboard display; the goal lamp becomes an amber "check engine"
  light that glows when the filter is driven hard or close to self-oscillation.
- Bypassed: "ON THE LIFT (BYPASSED)"; running: "ENGINE RUNNING".
- Controls take the space; no hockey rink, no disclaimer text in the UI.

## Presets

At least 36 factory presets named by genre and instrument (House pump, Dubstep wobble, Acid
squelch, Trance gate sequence, Drum & bass growl, Lo-fi, Synthwave sweep, Funk auto-wah, vocal
radio, talking vowels, comb metal drums, risers, mix-bus cleaners, Mid/Side and Stereo tricks…),
set by numbers, each audibly different from the others.

## Tests

- Registry: 16 effects, frozen keys include `suodatin`.
- DSP: low-pass removes highs, high-pass removes lows, band-pass keeps the middle, envelope
  follower opens the filter on loud input, LFO and sequencer move the cutoff, Vowel produces
  different formant peaks at different cutoffs, Comb puts peaks at multiples of the cutoff,
  every routing stays finite, mid/side with identical filters equals stereo.
- Existing suites must cover it: random automation (finite, bounded), silence after the tail,
  preset distinctness and level limits, FL host switching through all 16 effects.

## Docs and delivery

- README, DECISIONS (new D16), `docs/themes.md`, `docs/BUILD_PROMPT.md` (section 4.16), gallery
  screenshots.
- Re-render the demo reel (`tools/DemoReel.cpp`) with a Suodatin scene: off, on, then a tweak
  of Cutoff, Resonance and the LFO.
- Show the owner the reel and **wait for approval**; only then publish the build on GitHub.
