# ÄfÄX long-run improvement prompt

> **Carried out in v0.6.0 to v0.8.0, history.** Where it says one effect per instance: since 1.0 a chain of eight is possible (D71).

Approved by Eetu on 2026-12-22, with the recommended answers. Progress: `docs/ROADMAP.md`.

This prompt takes ÄfÄX from v0.5.0 to v0.8.0 in three releases, starting with v0.6.0.

## Decisions for Eetu

The prompt below already assumes the recommended answers. He approved them as written.

| Decision | Recommendation | What the other answer means |
| --- | --- | --- |
| Three releases or one big one? | **Three.** v0.6.0 is the next version, and each release is finished and usable on its own. | One release means a much longer wait and more risk of old projects changing. |
| May existing factory presets be re-tuned? | **Yes, keeping their names.** Saved projects store their own settings, so they don’t change. | Weak presets stay as they are, and better ones are added beside them. |
| Add a 17th effect for pitch and formant? | **Yes, last, in v0.8.0.** None of the 16 effects is built to shift pitch or formants, a big gap for transforming vocals and drums. | v0.8.0 covers only the 16 existing effects. |

## The job

You are a professional producer and mix engineer with released records in several genres, and you also build plugins. Improve ÄfÄX, a free JUCE 8 multi-effect plugin that runs one effect per instance, so a working producer reaches for it first.

Every change must serve at least one of these goals:

1. **Transform.** Turn a sound into something else entirely: a vocal into a pad, a drum loop into a texture.
2. **Character and fine-tuning.** Add colour that sounds deliberate, then control it precisely.
3. **Fit.** Make a sound sit in a mix without masking other parts, jumping in level or falling apart in mono.
4. **Fast, reliable presets.** Load one, turn one or two knobs, and keep it.

If an idea serves none of them, leave it out. A few controls that always work beat many that sometimes do.

Read these first: `docs/BUILD_PROMPT.md`, `DECISIONS.md`, `docs/architecture.md`, `docs/manual/AFAX_Manual.md`, `docs/releases/v0.5.0.md`, everything in `src/`, and the v0.4.0 producer audit (the owner has it). IDs such as A3 or B6 below refer to that audit’s backlog. Check every claim here against the code before you build on it.

## Rules that always hold

- **One effect per instance.** No chain mode, ever. Only the selected effect uses CPU and memory.
- **Old projects sound the same.** Parameter IDs, ranges and meanings never change. Parameters, choice lists and `fl/FlParamIds.inc` only grow at the end. New features load switched off in old projects.
- **Off costs nothing.** With every new feature off, the output matches v0.5.0 within −100 dBFS, apart from the listed fixes.
- **Pitch stays put** unless moving it is the feature’s purpose (decision D18). Shimmer and octave echoes are allowed because they start switched off.
- **Low CPU.** Default settings use at most 3 % of one core at 48 kHz with 64-sample buffers, and Maisteri at most 6 %. Document anything heavier.
- **Honest level.** No feature or preset may win by being louder. Maisteri and Kuri-Kalle are the exceptions, because loudness is their job.
- **Simple stays simple.** The Simple view shows at most eight controls per effect. Everything else goes in Advanced.
- **Plain words on screen**, and names shown as “Name (English type)”. No hockey rinks and no “inspired by” text.
- **Original work.** Never copy another product’s name, layout, graphics, presets or code.
- **Freeware** under the JUCE Starter licence, built only on GitHub Actions. No “coming soon” labels.

## Shared tools

These live in the frame around the effect, so one piece of work improves nearly all 16 effects.

| Tool | What the producer gets | How to build it | Release |
| --- | --- | --- | --- |
| **Focus** | The effect works on only part of the sound: a frequency range, Mid or Side, or only the hits or the sustain. Distort just the mids, or widen just the top. | Phase-matched crossovers and a transient split around the effect. The untouched part is delayed by the effect’s latency. Hidden for Maisteri and Kuri-Kalle. | v0.6.0 |
| **Set Level** | One click listens to the track and matches it to the level the presets were made for, so compressors and drives react as intended. | Trim into the effect and the opposite trim after it, stored with the project. Hidden for Maisteri and Kuri-Kalle. | v0.6.0 |
| **Preset browser** | Search, categories, favourites, and filters for the source and for Transform, Character, Fit or Fix. Level Match is on while browsing, then returns to how it was. | Tags sit beside the frozen names. Your own presets can have them too. | v0.6.0 |
| **Knob basics** | Shift-drag for fine moves, mouse wheel, typed values such as “2k” or “-3 dB”, and a tooltip on every control (A7, C6). | Tooltip text comes from one table that the manual uses too. | v0.6.0 |
| **Amount** | One knob takes the loaded preset from subtle (0 %) through as designed (100 %) to extreme (150 %). | Each preset names two to four controls and their range. | v0.7.0 |
| **Motion** | One mover per instance: tempo-synced LFO, envelope follower or sidechain key, moving any one knob of the current effect. | Uses the same layer as Amount. | v0.7.0 |

Amount and Motion must not write to the host’s parameters, because that fights automation. Add one layer that works out each control’s effective value, smoothed, and show the movement as a ring on the knob.

## Effect by effect

Each effect gets the few additions that matter most for its job. All of them start switched off or neutral.

| Effect | Add | Fix or refine | Release |
| --- | --- | --- | --- |
| **Kaivo** (Reverb) | **Bloom**: a slow swell into very long, soft tails. **Shimmer**: an octave voice in the tail, with an amount. **Echo In**: tempo-synced repeats that feed the reverb, so delay and reverb work in one instance. **Gate** and **Reverse** for drums and transitions. **Long** switch: four times the Decay time. | Glide Size changes so automation stays clean (B6). | v0.6.0 |
| **Kaikuu** (Delay) | **Smear**: blurs repeats into a wash. **Reverse** echoes. A **resonant filter** and an **octave or fifth** inside the repeats. **Patterns**: rhythmic multi-tap echoes. | Keep high feedback musical and below 0 dBFS. | v0.6.0 |
| **Iikuu** (Parametric EQ) | **Make Room**: dips only the ranges where the sidechain track needs space. **Tame**: turns down harsh resonances as they appear. Listen per band, Auto Gain and 8 bands (B4, C7). | Smooth fast automation at large buffers (B5). Analyser shows before and after. | v0.6.0 |
| **MultiKompro** (Multiband Compressor) | Meter, Solo and Bypass per band (A3). Attack and Release per band. **Density**: one knob for upward and downward compression together. | Check that heavy settings keep their level. | v0.6.0 |
| **PaineKompura** (Compressor) | **Punch**: more or less attack on each hit, separate from compression. Sidechain Listen and a gain-reduction history. | Show “NO KEY” and stop squashing when External has no signal (A6). | v0.6.0 |
| **Räyhääjä** (Distortion) | **Clean Low**: keeps the bass solid under heavy drive. Load your own cabinet file. | Aliasing at 96 kHz (B10). Presets must not peak above 0 dBFS. | v0.6.0 |
| **Maisteri** (Mastering Suite) | Nothing new. | Halve the CPU and remove spikes (A4). Correct EQ from the first sample of an offline bounce (A8). | v0.6.0 |
| **Suodatin** (Filter) | Ring modulation and frequency-shift types. Formant shift for the vowel types. More step patterns to start from. | Level jumps between types. | v0.7.0 |
| **Murskaaja** (Bitcrusher) | Tempo-synced Glitch: stutter, tape stop, reverse slices and gate patterns. | Sync for Wobble. | v0.7.0 |
| **Väpättäjä** (Retro Flanger) | Endless rising or falling mode. A synced one-shot sweep for risers. | Keep the default effect audible in mono. | v0.7.0 |
| **Piu-Pau** (Phaser) | Sweep that follows the playing (C4). Sharper notches for vocal-like movement. | Bring CPU near the flanger’s (C5). | v0.7.0 |
| **Monistaja** (Chorus) | **Double**: natural doubles for vocals and guitars with timing and pitch spread. | Keep the centre solid and safe in mono. | v0.7.0 |
| **Löyly** (Analog Warmth & Grain) | **Worn** control: dropouts, uneven tone and age, from hi-fi to barely working. | Make the five characters clearly different at the same Warmth. | v0.7.0 |
| **Nakkimuki** (Fattener) | Sub that follows the note for thin kicks and basses. Small meters for low, mid and high. | Tune every Source on real material. | v0.8.0 |
| **Kuri-Kalle** (Hard Limiter) | Clean clipper before the limiter and stereo unlink (C1). | Maisteri’s loudness meters here too (B7). | v0.8.0 |
| **Shhh!** (De-Esser) | Mid or Side only, and lookahead (C2). A second band for harsh mids. | Natural results on a full mix. | v0.8.0 |

If the 17th effect is approved, it covers pitch, formant and grain-based freezing. Propose its name and look to Eetu before building it.

## Presets

The 1,081 factory presets already cover plenty of ground. The work now is making each one dependable and easy to find, and adding presets where new features open new sounds.

**Start Here.** Every effect gets 9 to 12 *Start Here* presets, covering Transform, Character and Fit. They are the best sounds the effect makes and the first thing in the list. Maisteri and Kuri-Kalle use loudness targets and genres instead.

**Large libraries stay large.** Kaikuu, Kaivo, Monistaja, Piu-Pau, Väpättäjä and Räyhääjä keep their size and grow with their new features. Keep the frozen category list and all existing names.

**Ethereal set.** Kaivo and Kaikuu each get at least 12 long, spacious presets for vocals, pads, guitars, piano and transitions, including Echo In and Smear.

**Every preset must pass this test** on at least eight dry sources: drums, kick, bass, vocal, guitar, keys, pad and full mix. Use Eetu’s own loops once he sends them, and the generated ones until then.

| Check | Pass |
| --- | --- |
| Level | Within ±1.5 dB of the input on the sources it is meant for. Send, Sidechain, FX and limiter presets are listed exceptions. |
| Input level | Behaves the same at −24, −18 and −12 dBFS RMS after Set Level: gain reduction within 1.5 dB. |
| Peaks | Never above 0 dBFS when the input peaks at −6 dBFS. Any exception is listed with its reason. |
| Mono | Loses no more than 3 dB when summed to mono, unless its description says it is wide. |
| Purpose | Changes the sound measurably, and is not a near-copy of another preset. |
| Amount | Usable at 50, 100 and 150 %, from v0.7.0. |

Measurements only prove a preset is safe. Whether it is good is for ears, so render before-and-after audio of the Start Here and Ethereal presets for Eetu to judge.

## Order of work

Finish and publish one release before starting the next.

1. **v0.6.0: Fit and space (the next version).**
   - Reliability fixes first: A3, A4, A6, A7, A8, B5, B6 and B10.
   - Then Focus, Set Level and the preset browser.
   - Then Kaivo, Kaikuu, Iikuu, MultiKompro, PaineKompura and Räyhääjä.
   - Then their presets, the ethereal set, and the preset test for all 16 effects.
2. **v0.7.0: Movement and transformation.**
   - The effective-value layer, then Amount and Motion.
   - Then Suodatin, Murskaaja, Väpättäjä, Piu-Pau, Monistaja and Löyly, with their presets.
3. **v0.8.0: Finish and polish.**
   - Nakkimuki, Kuri-Kalle and Shhh!, with their presets.
   - The 17th effect, if approved.
   - A new audit of all effects with the same measurements as the v0.4.0 one, to show what improved.

If v0.6.0 grows too large, move PaineKompura’s and Räyhääjä’s additions to v0.7.0. Never drop the reliability fixes or the preset test.

## How to work and hand it over

**Keep a record.** Save this prompt as `docs/prompts/LONG_RUN.md` and track every item in `docs/ROADMAP.md` with its status, measurements and decisions. Read the roadmap first whenever work resumes, so nothing is repeated or lost.

**For each item:**

1. Measure today’s behaviour and write the number down.
2. Write the test that shows the item works.
3. Build the smallest version that does the job well.
4. Render before-and-after audio at matched level, and compare the measurements.
5. If it doesn’t clearly improve the sound or the workflow, remove it and say so in the roadmap.
6. Update the presets, the manual section and the tooltip.

**Every release must pass:**

- All existing tests, plus new ones for every item, on Windows, Mac and Linux, and pluginval for VST3 and AU.
- A v0.5.0 project loads and matches its old output, apart from the listed fixes.
- Fast automation of every new control has no clicks, and latency is reported exactly.
- No memory is allocated on the audio thread, and CPU stays within the limits above.
- Every new control is reachable in FL Studio, VST3, CLAP and AU.

**Each release delivers:**

- One pull request per group of related items, then the numbered release once Eetu says to merge.
- Separate Windows and Mac zips, with the manual, Preset Reference and Quick Start inside.
- Release notes in plain words, including anything that changes how an old project sounds.
- A new demo reel with its timings. It must highlight ethereal, long-decay reverb, also with delay, and let the tails ring out. Eetu approves the reel before the release goes out.

**Ask Eetu only when** a choice changes the product’s direction, an old project would sound different, or something can’t be undone. Otherwise choose, note the reason in `DECISIONS.md` and carry on. Report results honestly, including what didn’t work and what nobody has listened to yet.
