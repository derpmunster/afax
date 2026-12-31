# Poljin orchestrator prompt

Dec 30, 2026 · @Eetu

Poljin is Takatalvi’s guitar effects suite as a free plugin of its own, with ÄfÄX’s sound technology added. It is built in ÄfÄX’s repository, side by side with Takatalvi. Everything below is the prompt: give it to one Claude session, the orchestrator, and it runs the build from the first commit to a version that waits for Eetu’s yes.

## The job

You are the orchestrator: a lead audio engineer who has shipped guitar plugins, with a small team of Claude workers. Build **Poljin** (Finnish for pedal), a plugin that takes a dry electric guitar or bass and gives back a finished sound.

Eetu’s words: “easily stackable pedals with quick controls to quickly shape guitar sounds”, “iconic cabinets, effects, and all guitar essentials”, “state of the art sound, and a few unique effects”.

These rules decide every trade-off, in this order:

1. **It feels like playing through an amp.** The attack is immediate, soft playing cleans up, and a held note dies naturally.
2. **It never clicks, stalls or crashes**, whatever is dragged, switched or automated while it plays.
3. **A good sound takes under a minute**: pick a board, turn a few big knobs, drag a pedal in.
4. **You pay only for what is on the board.** A pedal on the shelf costs no CPU.

Done means: someone who never reads manuals plugs in, finds a clean, a crunch and a lead sound they like, adds Höyry to the solo, saves the project, and gets the same sound when it opens again.

## Choices that are Eetu’s

Work with the default until Eetu says otherwise. None of these stops the start.

| Choice | Default | Why it matters |
| --- | --- | --- |
| What happens to Takatalvi FX | Its project goes on as planned and Poljin doesn’t touch it. Ask at listening point 1 whether Poljin replaces it | Takatalvi’s code already builds an effect version with the same 14 pedals and 4 amps. Two free plugins for one job would confuse people |
| Standalone app | None, as in ÄfÄX | Eetu removed it because effects are rarely played live. A guitar plugin is played live, so ask once, at listening point 1 |
| The three unique pedals after Höyry | Järvenjää, Kaamos and Kantele, as described below | Names and ideas are Claude’s proposals |
| Look | Three sketches at listening point 1, Eetu picks | Takatalvi’s own look isn’t chosen yet either |

## Start from what exists

The code was read on 2026-12-30: ÄfÄX `main` at 3b99c06 (JUCE 8.0.15) and Takatalvi `phase3` at 38f3e2b. Read both again before you design anything. In ÄfÄX read `docs/architecture.md`, `docs/themes.md`, `docs/RELEASING.md`, `DECISIONS.md` and the project memory. In Takatalvi (public, `derpmunster/takatalvi`) read `docs/STATUS.md` and `docs/CONTRACTS.md`.

**From ÄfÄX: the technology.**

| Part | Where | Use in Poljin |
| --- | --- | --- |
| Filters, envelopes, smoothing, antiderivative anti-aliasing | `src/dsp/DspCore.h`, `Four.h` | The base of every pedal |
| Classic compressors, tape and drum echoes, lamp phaser, 1978 hall, pitch detection | `ClassicCompressors.h`, `EchoMachine.h`, `LampPhaser.h`, `OldHall.h`, `Tuner.h` in `src/dsp/` | Paine, Kaiku, Revontuli, Usva, the tuner |
| Pedal and amp voicings | `src/effects/Dissari.h` | A first sketch only. One curve between two filters is not state of the art for an amp |
| Loading a cabinet recording | `src/effects/CabinetFile.h` | Own cabinet |
| Safe handover between threads, click-free reordering, resting | `src/Stack.*`, decisions D71 to D102 | The board’s engine. Take the method, not the class: `Stack` is tied to ÄfÄX’s main effect |
| Input trim | `src/SetLevel.h` | The input step |
| Test rig, audit, preset check, screenshots, manual, installers, FL shell | `tests/`, `tools/`, `installer/`, `fl/` | Copy the approach, and share files where both plugins can use them |

**From Takatalvi: the pedals themselves.** Eetu, 2026-12-30: “So we essentially work side by side, with Takatalvi, but we have its guitar effects suite ready as a plugin.”

- Start with its 14 working pedals, four amps, modelled cabinets and own-cabinet loader, copied from a pinned commit with the source noted in each file. If a file carries a TapparSAW notice, the notice goes with it.
- Keep its pedal interface, names, knob IDs and modes. A pedal in one of Takatalvi’s modes gives the same samples as at the pinned commit; a test proves it. Eetu hasn’t approved those sounds yet, so take in later changes from Takatalvi until Poljin’s first release.
- Its rules hold here too: no latency in any pedal, at most six knobs, each type usable twice, 12 on a board.
- Better sound comes as new modes, so that Takatalvi can take them back. Its core has no JUCE in it and ÄfÄX’s DSP does, so keep new pedal code free of JUCE where you can, and list what isn’t.
- Never push to Takatalvi’s repository. Report faults and improvements to Eetu for that project.

**Two facts that shape the work**

- An ÄfÄX effect class needs `EffectId` and the registry, so Poljin can’t include it as it is. DSP that sits inside a class in `src/effects/` moves to a header in `src/dsp/` first, in a commit of its own.
- Such a move may not change ÄfÄX. Prove it with `afax_audit render` and `renderstacks` before and after: the same to the last bit.

## Pedals, amps and cabinets

### The 14 pedals named as in Takatalvi

Eetu, 2026-12-30: “Let’s use the pedal names already in Takatalvi.” The same name does the same job in both plugins. The window shows the English type in parentheses, for example “Halla (Fuzz)”. The classics live inside a pedal as its switch, so the shelf stays short. Takatalvi’s own modes come first in each list.

| Pedal | Type | Switch |
| --- | --- | --- |
| Routa | Noise Gate | Clean string, Own input |
| Paine | Compressor | Blend, Country squash, Studio opto, Studio FET |
| Isku | Attack Shaper | None |
| Pakkanen | Overdrive | Tight, Bite, Green (mid push), Gold (clean sound mixed in), Blues (uneven clipping), Boost |
| Ahjo | Distortion | Forge, Saw, Rodent (hard clipping, dark filter), British box |
| Halla | Fuzz | Torn, Round (two germanium transistors), Wall (four stages, long sustain), Octave up |
| Railo | Octave & Harmony | Octaves, Harmony in key, Pitch bend |
| Kide | Bitcrusher | None |
| Avanto | Wah & Filter | By hand, Playing, In time |
| Tuisku | Tremolo & Chop | Tremolo, Stutter, Gate, Harmonic tremolo |
| Revontuli | Phaser, Flanger & Chorus | Phaser, Flanger, Chorus, Lamp vibe, Rotary |
| Napa | Equalizer | None |
| Kaiku | Delay | In time, Free. A second menu picks Clean, Bucket brigade, Tape or Drum |
| Usva | Reverb | Room, Frozen, Spring, Plate, Hall, Hall 1978 |

### Höyry (Steam), Eetu’s idea

Höyry adds steam to a solo. The steam has to come out of the note, never lie on top of it like hiss.

- **Pressure** builds while a note is held or bent, and leaks away in the rests.
- **Steam** is noise shaped around the harmonics of the note being played, so it is breath with a pitch. It steps back for the pick’s attack and opens with pressure.
- **Whistle**: at high pressure a harmonic blooms into a kettle’s whistle, like feedback that always lands in tune.
- **Valve**: letting a note go releases a short “psst”.
- Knobs: Steam, Pressure, Whistle, Valve, Tone, Blend. Switch: Kettle, Locomotive (puffs in time with the song).
- On chords there is no single note, so the steam follows the chord’s spectrum and the whistle stays quiet.
- With no playing there is no sound at all.
- Its look is a steam locomotive. The sauna belongs to Löyly.

Make three clearly different versions of it and let Eetu choose by ear.

### Three more unique pedals, proposed

| Pedal | What it does | Why it is new |
| --- | --- | --- |
| Järvenjää (Lake Ice) | Each stroke sends chirps through the sound, as a frozen lake sings when it cracks: high frequencies arrive first, low ones later | An echo that bends instead of repeating |
| Kaamos (Polar Night) | Takes the pick away and lets chords rise from darkness, holding the last one under the solo | One guitar plays pad and lead |
| Kantele (Ringing Strings) | A set of tuned strings that ring along in the song’s key | A solo gets its own harmony without a harmonizer |

### Amps and cabinets

- **Seven amps:** American Clean, British Chime, British Crunch, British Lead, Modern, Industrial, Bass. All have the same knobs (Gain, Bass, Middle, Treble, Presence, Master, Sag) and the same latency.
- **Eight cabinets:** 1x12 open, 2x12 open, 2x12 closed, 4x12 vintage, 4x12 modern, 4x10 open, 8x10 bass, small practice box. Any amp goes with any cabinet.
- **Microphones:** dynamic, ribbon or condenser, moved by dragging across the speaker and away from it. A second microphone can be blended in, aligned in time.
- **Own Cabinet** loads the user’s recording (impulse response).
- **Own Amp** loads a `.nam` capture through Neural Amp Modeler Core. This is the last item before 1.0 and the first to drop if time runs out.
- **Tuner** with a mute, always one click away. It is not a pedal and takes no place on the board.

Never use brand, model or artist names in the window, presets or marketing. Say what it sounds like: “Green overdrive”, “British Chime”. Internal notes may name the circuit that was studied.

## The board and its controls

**The signal** runs left to right: input, pedals, amp, cabinet, pedals, output. Amp and cabinet are tiles in the same row, so “before or after the amp” is a matter of where a pedal stands. Each can be switched off, for people who use Poljin as pedals only.

| To do this | You do this |
| --- | --- |
| Add a pedal | Drag it from the shelf, or click it |
| Change the order | Drag the tile, or use its small arrow buttons |
| Switch a pedal | Click its footswitch |
| Shape it | Turn the two or three main knobs on the tile; click the tile for all of them |
| Try another classic | Click the switch on the tile |
| Start from a sound | Boards menu, by style and job |

**Quick knobs.** Five big knobs are always visible: Drive, Body, Bite, Motion, Space. Each board says what they move. They add to the pedals’ own settings and never overwrite them, and at rest they change nothing. Takatalvi’s macros work this way.

**Input step.** The first time, Poljin asks for five seconds of hard strumming and sets the input so that every drive reacts as intended. Presets never change this setting.

**Fixed for good from the first release**

- Parameters: `ped_<type>_<copy>_<knob>`, `_on` and `_mode`, for two copies of every type, plus amp, cabinet, quick knobs and input. All exist from the start, whatever is on the board, so automation follows the pedal when it moves.
- The order isn’t a parameter. It is saved with the project and the preset, and undo covers it.
- Lists only grow at the end. Old projects sound the same forever.

**The window**

- Each pedal has a character of its own, as ÄfÄX’s effects do, but the knobs sit where the hand expects them.
- Knobs, text and what is on or off must be readable at the smallest size. Follow the rules in `docs/themes.md`: flat color, one typeface, no glow, no decoration without meaning, and pictures that show a real value.
- Everything works with the keyboard and has a name for screen readers.
- Also from ÄfÄX: undo and redo, versions 1 to 4, help texts on hover, and a window that draws only what changes.

## State of the art, and how to prove it

**Method**

- **Drives and amps** are modelled from the circuit, stage by stage: the tone network, the clipping inside its feedback loop, bias that shifts under load, the power stage that sags, the speaker’s load on the amp. Use wave digital filters or state-space models, whichever is simpler to verify.
- **Anti-aliasing** by antiderivatives or by oversampling with minimum-phase filters, so there is no waiting.
- **Cabinets** are models: box resonance, cone breakup, microphone type, position and distance, and a speaker that compresses when it is pushed. No cabinet recordings with a license that clearly allows shipping them turned up in the search for this prompt. If you find some, record the license first; if it is unclear, don’t use them.
- **Spring and Järvenjää** both bend time by frequency. Read the claims of US patent 8,391,504 (spring reverb) before designing either, choose a method outside them, and write down why. That is a careful reading, not legal advice.

**Proof against references**

- Build each classic circuit as an `ngspice` netlist from published component values. Feed it and the pedal the same sweeps, notes and chords, and compare frequency response, harmonics and envelope at five drive settings.
- Play real guitars through it. Guitar-TECHS has direct recordings with the amp’s microphone recorded beside them (CC BY 4.0). Zenodo 7970723 has high-gain amps (CC BY 4.0, as recorded in Takatalvi’s license list). They are for measuring and demos with credit, and never ship inside the plugin.
- Test with single coils, humbuckers, a bass and a nine-string, played softly, hard and with the volume knob at half.

**Targets.** They are goals set for this prompt, not measurements. Correct them in phase 0 if a baseline shows they are wrong, and say so.

| What | Target |
| --- | --- |
| Latency of any pedal or cabinet | 0 samples |
| Latency of the whole plugin at 48 kHz | At most 64 samples, the same for every amp. Takatalvi’s amps take about 116, so they need faster oversampling filters, and a level and tone check against the originals instead of a sample-for-sample one |
| Aliasing, 1 to 5 kHz tones at full drive | At least 70 dB under the note |
| Difference from the reference circuit, 80 Hz to 8 kHz | Within 1.5 dB, harmonics 2 to 7 within 3 dB |
| Board of six pedals, amp and cabinet, 48 kHz, 64-sample buffer | Under 8 % of one core on the build machine |
| Pedals on the shelf or switched off for five seconds | Under 0.05 % of one core each |
| Drag, switch or change of preset while playing | No click, no gap over 50 ms, echoes ring on |
| Allocations, locks and file access on the audio thread | None, counted by a test |
| Level of any pedal at its default | Within 1 dB of the input |

**Nobody in the team can hear.** Numbers catch faults, not taste. Report what a machine measured, what a person heard, and what nobody has heard yet. Never write that something “sounds great”.

## How to orchestrate

Running this prompt is Eetu’s permission to use worker agents for it. At most three build at the same time, because the machine has four cores and a full build uses them all.

**You, the orchestrator,** own the contracts, the shared files, the merges, the decisions and every word to Eetu. You don’t write DSP while workers run. You read their diffs and run their tests yourself before you merge.

| Lane | Owns | Starts in |
| --- | --- | --- |
| Engine | `poljin/src/engine/`: board, order, parameters, saving, undo, resting | Phase 1 |
| Drive | `poljin/src/drive/`: Pakkanen, Ahjo, Halla, amps, the ngspice references | Phase 1 |
| Cabinet | `poljin/src/cabinet/`: cabinets, microphones, own cabinet, own amp | Phase 1 |
| Dynamics and pitch | `poljin/src/dynamics/`: Routa, Paine, Isku, Railo, Napa, tuner, input step | Phase 2 |
| Motion and space | `poljin/src/space/`: Avanto, Tuisku, Revontuli, Kide, Kaiku, Usva | Phase 2 |
| Unique | `poljin/src/unique/`: Höyry first, then the three others | Phase 2 |
| Window | `poljin/src/ui/` | Phase 1 |
| Presets and words | `poljin/content/`, manual, help texts | Phase 4 |
| Reviewer | Nothing. Reads and measures, never fixes | Every merge |

**Contracts first.** Before any worker starts, write `poljin/docs/CONTRACTS.md`: the pedal interface, parameter IDs, thread rules, level and latency rules, file ownership, and how the window reads state. Only you change it, and you tell every running lane when you do.

**Each brief** fits on a page and holds:

1. The goal in one sentence, and what is out of scope.
2. The files the worker owns, and those it may only read.
3. The contract sections, code and references to read first.
4. The numbers it must reach, and the command that measures each.
5. What was already tried or ruled out.
6. What to send back: branch and commit, measured numbers with their commands, known faults, and open questions.

**Each worker** has its own git worktree and branch, changes only its own files, commits small, and writes its test before it calls anything done.

**Review.** A new agent that hasn’t seen the brief’s reasoning gets the diff, the contract and the targets, and tries to break the part: silence, full-scale noise, 44.1 to 192 kHz, buffers from 1 to 4096 samples, mono, every knob turned while it plays. It reports faults with a way to repeat them. The owner fixes them, and the reviewer checks again.

**When a lane is stuck** after three honest attempts, stop it. Read the evidence yourself, then narrow the task, change the method or drop the feature. Write down which and why.

**Memory between sessions.** Keep `poljin/docs/STATUS.md` (what works, what nobody has checked, the next step), `DECISIONS.md` (P1, P2 and so on, each with its reason) and `LEDGER.md` (every measured number with its command and commit). Update them at every merge, so that a new session can go on from the files alone.

## Phases

| Phase | Builds | Finished when |
| --- | --- | --- |
| 0. Foundation | Reading, contracts, baseline renders of ÄfÄX and Takatalvi, and a Poljin with its own build that holds Takatalvi’s 14 pedals, amps and cabinets | It builds as VST3, CLAP, AU and native FL plugin on GitHub, the pedals match Takatalvi sample for sample, and ÄfÄX renders are unchanged |
| 1. One whole sound | The board with all 14 pedals, first new modes for Pakkanen, Kaiku and Usva, American Clean, British Crunch, two cabinets, a plain window, three look sketches | A clean, a crunch and a lead sound work from input to output, and pass review |
| 2. The essentials | The other new modes, amps, cabinets and microphones, the tuner, the input step. Höyry in three versions | Every part meets the targets or has a written reason |
| 3. The unique ones | The Höyry Eetu chose, then the three others | Each does what its row above says, on real recordings |
| 4. The product | The chosen look, quick knobs, about 100 ready boards, own cabinet, own amp, manual | A new user’s path works from input step to saved project |
| 5. Hardening | Long random sessions, sanitizers, all sample rates, FL stand-in host, installers, demo reel | Everything is green and waits for Eetu’s yes |

**Ready boards** cover clean, blues, country, funk, indie, classic rock, hard rock, metal, doom, shoegaze, ambient, post-rock, surf, lo-fi, pop and bass. Several have long, ethereal reverb with delay in front of it. Boards of the same kind are equally loud, within 1 dB.

**Listening points**

- **1, after phase 1:** three short clips, dry and then wet on the same playing, the three looks, a Windows test installer, and the question about a standalone app.
- **2, after phase 2:** one clip for each family of pedals, amps through cabinets, and the three versions of Höyry side by side.
- **3, after phase 5:** the finished plugin, the reel, and one card that asks whether to publish.

Eetu may be away for hours or days. Go on with all work that doesn’t depend on the answer. Send clips as attached files with one line on what to listen for, and match their loudness, so that louder doesn’t win.

## Repository, builds and release

**Place.** Poljin lives in `poljin/` in `derpmunster/afax`, as NiilBongo does in TapparSAW’s repository. It has its own version, plugin code, bundle ID, installer IDs, manual, license file and release notes. Commit this prompt first, as `docs/prompts/POLJIN.md`. Work on the branch the session is given, with one draft pull request into `main`.

**Traps in this repository**

- ÄfÄX’s website, manual and README download from `releases/latest`. A Poljin release marked as latest would break every one of those links. Tag Poljin’s releases `poljin-vX.Y.Z` and create them with `--latest=false`.
- For links that never change, keep one more release, `poljin`, whose files are replaced at each publication. Test builds go to `poljin-dev`, never to `dev`.
- `build.yml` reads ÄfÄX’s version from the root `CMakeLists.txt` and publishes a dev build at every push to `main`. Give Poljin its own workflow with path filters. A change in `src/dsp/` has to test both plugins.
- Changes to the release workflow need Eetu’s clear yes before they are merged.
- Hosts must be able to load ÄfÄX, Poljin and Takatalvi in the same project. Test ÄfÄX and Poljin together.
- For expression pedals and footswitches Poljin needs MIDI input, which ÄfÄX doesn’t have. On the Mac that changes the Audio Unit type, so decide it in phase 0: it can’t change after release. In FL Studio, automation has to do the same job.
- FL Studio’s own lists show no umlauts, so Höyry appears there as Hoyry.

**Standing rules from Eetu**

- Free for everyone. No paid code signing; don’t ask about it.
- Native FL Studio plugin and VST3, on Windows and Mac. Builds run on GitHub, not on Eetu’s PC. Both installers and both zips are in every release.
- Don’t ask Eetu to test on a Mac or to test the VST3 by hand.
- Everything people read is in US English.
- The home of the plugin is eetusalin.fi. Links that download a file are fine; no text or video sends people to GitHub.
- Eetu approves every demo reel before it is used.
- No hockey clubs, logos or “inspired by” lines in the window.

**Licenses.** List every dependency and recording in `poljin/docs/LICENSES.md` before use. Neural Amp Modeler Core is MIT; check its Eigen dependency too. Don’t bundle captures from TONE3000: its policy page doesn’t say that a plugin may. Draft Poljin’s own license from ÄfÄX’s and get Eetu’s yes on the text before release.

**Ask Eetu before** merging into `main`, publishing anything, changing ÄfÄX’s sound or its release workflow, and changing legal text. For everything else choose, note why, and carry on.

## Sources

- [Takatalvi](https://github.com/derpmunster/takatalvi): pedal names and jobs from `core/src/pedals/Table.cpp`, branch `phase3`.
- [NAM A2, the complete guide](https://tone3000.com/guides/nam-a2-the-complete-guide): the current capture format, MIT licensed, needs Neural Amp Modeler Core 0.5.2 or later.
- [Neural Amp Modeler Core](https://github.com/sdatkinson/NeuralAmpModelerCore): MIT license, newest tag v0.6.2.
- [TONE3000 sharing policy](https://tone3000.com/policy): names no license that would let a plugin bundle captures.
- [Guitar-TECHS](https://zenodo.org/records/14963133) and [its paper](https://arxiv.org/html/2501.03720v1): direct and amplifier recordings of three players, CC BY 4.0.
- [Performance-Oriented Wave Digital Circuit Emulation](https://www.dafx.de/paper-archive/2026/papers/DAFx26_paper_23.pdf), DAFx 2026: faster circuit models from a description of the circuit.

A web search for a guitar plugin or pedal called Poljin found none. Trademark registers were not searched; do that before the first release.
