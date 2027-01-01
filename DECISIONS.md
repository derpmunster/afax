# Decisions

Why things are as they are, in the order they were decided. This is a file to search, not to read through: find your topic in the index, then the entry with `grep -n "^## D83:" DECISIONS.md`. The ones that bind work on anything are in one page, [docs/BINDING_DECISIONS.md](docs/BINDING_DECISIONS.md).

- **Holds** means as written, apart from counts, which were right on the day. **Changed** means that something in it no longer holds: the first line of the entry says what and by which decision.
- "Eetu" is the owner (GitHub `derpmunster`). An entry with that name and a date in its title is the owner's own choice. The others were made while building, on the measurements they name.
- **A new decision** goes to the end with the next free number, and gets a line in the index. Never rewrite an old entry: mark it as changed, here and there. `python3 tools/check_docs.py` checks that the two agree.
- Numbers have gaps and D8 stands before D7. Branches that ran side by side reserved numbers, so remarks such as "D105 to D109 are kept" are obsolete, and a commit message from before a merge may name another number.

### Formats and dependencies

| | Decision | State |
| --- | --- | --- |
| D1 | JUCE 8 and CMake, libraries by FetchContent | Changed |
| D2 | VST3 is the format for FL Studio; CLAP and AU are extras | Holds |
| D6 | clap-juce-extensions pinned to a commit | Holds |
| D9 | A native FL Studio plugin, Windows only | Holds |
| D12 | Freeware, built under the JUCE 8 Starter license | Holds |
| D70 | A plugin only, no standalone app | Holds |

### Parameters, lists and automation

| | Decision | State |
| --- | --- | --- |
| D3 | All parameters registered up front, append-only | Holds |
| D10 | Renaming an effect changes only its display name | Holds |
| D11 | Monistaja is effect 14; what a longer effect list does | Changed |
| D31 | Own Cabinet is a separate switch | Changed |
| D39 | Lists that get longer keep their old positions | Changed |
| D72 | Added effects reach the host through 32 Stack Controls | Holds |

### Old projects and whose sound

| | Decision | State |
| --- | --- | --- |
| D41 | Löyly's Character Depth: 0 % in old projects | Holds |
| D45 | Shhh! cuts what its meter says, in old projects too | Holds |
| D46 | Lost treble comes back, in old projects too | Holds |
| D47 | Nakkimuki's Sources tuned anew, for every project | Holds |
| D58 | Kaikuu's resonance; the mark for projects from before 1.0 | Holds |
| D59 | The dry sound turns with the crossover | Holds |
| D60 | Output rests in Bypass, in old projects too | Holds |
| D78 | Murskaaja never goes over full scale with Mu-law | Holds |
| D83 | The same sound at every sample rate; projects from 1.0 keep theirs | Holds |

### The chain, latency and rest

| | Decision | State |
| --- | --- | --- |
| D4 | One effect per instance | Changed |
| D71 | Up to eight effects in a chain | Holds |
| D73 | Bypass, Delta and Level Match work on the whole chain | Holds |
| D74 | Effects rest in silence | Changed |
| D75 | Latency is right before the first block | Holds |
| D101 | Every effect rests, and nobody hears it | Holds |

### Signal path and shared controls

| | Decision | State |
| --- | --- | --- |
| D5 | Input drives the effect, Output comes after the blend | Holds |
| D7 | Sidechain is an optional stereo input | Holds |
| D20 | External sidechain with no key means no reaction | Holds |
| D22 | Tooltips have one source | Holds |
| D23 | Focus splits with crossovers that add back together | Holds |
| D24 | Set Level aims at -18 dBFS RMS and undoes itself | Holds |
| D34 | Set Level never lifts peaks above -3 dBFS | Holds |
| D37 | Amount works from one list per effect | Holds |
| D38 | Motion is worked out from the song position | Holds |
| D119 | Controls that a model doesn't have step aside | Holds |

### Rules for the sound of every effect

| | Decision | State |
| --- | --- | --- |
| D18 | Effects keep the pitch unless bending it is the point | Holds |
| D77 | Nothing that isn't sound gets in | Holds |
| D81 | Four samples at once, and the same sound | Holds |
| D82 | True peaks only where they matter | Holds |
| D84 | Nothing depends on the buffer size (Shhh!) | Holds |
| D102 | Where nothing plays, nothing sounds | Holds |

### The window

| | Decision | State |
| --- | --- | --- |
| D8 | Controls first, hockey as flair | Changed |
| D36 | One instrument, a faceplate for every effect | Changed |
| D80 | Takakontti is the owner's own car | Holds |
| D86 | The window remembers its size | Holds |
| D87 | An open window rests while nothing plays | Holds |
| D121 | Tuiske's windsock | Holds |
| D162 | Hanuri's dance pavilion | Holds |

### Factory presets

| | Decision | State |
| --- | --- | --- |
| D19 | The long-run prompt sets v0.6.0 to v0.8.0 | Done, history |
| D25 | Tags sit beside the frozen names | Holds |
| D33 | Presets carry their own Level | Holds |
| D35 | What the preset test asks | Holds |
| D57 | Presets are checked on real recordings too | Holds |
| D89 | Look-alike presets got their own sound | Holds |

### Stacks

| | Decision | State |
| --- | --- | --- |
| D90 | Most new stacks are for one drum | Holds |
| D91 | A stack has to work on more than its own loop | Holds |
| D110 | One stack for a whole kit, per genre | Holds |
| D111 | Stacks for NiilBongo's multitrack kits | Changed |
| D116 | Ten everyday stacks for vocals | Holds |
| D174 | Fourteen bass stacks for drum and bass | Waits for the owner (Q1) |

### Demo reel

| | Decision | State |
| --- | --- | --- |
| D66 | Real players, with their names on it | Holds |
| D67 | The reel only shows what a song can use | Holds |
| D69 | Maisteri saves a bad mix | Holds |
| D100 | Takakontti in the reel | Holds |
| D114 | Reel v15 has Viritys | Done, history |
| D115 | Reel v16 shows the stacks | Done, history |
| D173 | Reel v17 shows all 24 effects | Holds |
| D175 | Agents make the reel, the owner approves it | Holds |

### Builds, installers, releases, texts

| | Decision | State |
| --- | --- | --- |
| D13 | Builds run on GitHub Actions | Changed |
| D17 | Numbered releases start at v0.3.0 | Holds |
| D61 | Installers put the plugins where everybody's go | Holds |
| D62 | The Windows installer looks before it touches anything | Holds |
| D63 | The installer's pictures are the faceplates | Holds |
| D64 | The same C++ runtime inside every Windows file | Holds |
| D65 | No signing | Holds |
| D176 | READMEs send people to the website too | Holds |
| D177 | Fixes to copied code are carried over by hand | Holds |
| D178 | US English in everything people read | Holds |
| D179 | Poljin is a separate product | Holds |

### Single effects

| | Decision | State |
| --- | --- | --- |
| D14 | Nakkimuki: Lard and drum sources | Holds |
| D15 | Löyly: analog warmth and grain | Changed |
| D76 | Löyly: crackles like a stove | Holds |
| D16 | Suodatin: the filter | Changed |
| D44 | Suodatin: Auto Gain after a change of type | Holds |
| D85 | Suodatin: keeps the treble it lets through | Holds |
| D88 | Suodatin: Auto Gain goes by the ear and by power, the smaller gain of the two | Holds |
| D21 | Kaivo: crossfades between sizes | Holds |
| D26 | Kaivo: gated and reversed tails are drawn | Holds |
| D130 | Kaivo: Hall 1978 | Holds |
| D27 | Kaikuu: nothing inside the loop adds gain | Holds |
| D151 | Kaikuu: two machines with a motor | Holds |
| D28 | Iikuu: Make Room compares two tracks | Holds |
| D29 | MultiKompro: Density follows each band's average | Holds |
| D30 | MultiKompro: Auto Gain beyond 18 dB | Holds |
| D32 | Väpättäjä and Piu-Pau: keep their level by default | Holds |
| D40 | Väpättäjä: Stereo Phase starts at 45 degrees | Holds |
| D42 | Väpättäjä: a one-shot sweep waits for Start | Holds |
| D68 | Väpättäjä: a rotary speaker and a pedal | Holds |
| D43 | Piu-Pau: notches every eight samples | Holds |
| D150 | Piu-Pau: a lamp | Holds |
| D48 | Kuri-Kalle: Clip is always in the path | Holds |
| D49 | Kuri-Kalle: loudness starts afresh after a pause | Holds |
| D50 | Peikko: three ways to take a sound apart | Holds |
| D51 | Peikko: does nothing until you turn something | Holds |
| D52 | Peikko: as loud as what goes in | Holds |
| D53 | Peikko: Spread disappears in mono | Holds |
| D54 | Peikko: whole semitones, presets in key | Holds |
| D55 | Peikko: Freeze waits for something worth holding | Holds |
| D56 | Peikko: what Freeze holds stays as loud | Holds |
| D103 | Peikko: on drums, Scatter keeps the beat | Holds |
| D104 | Peikko: repeats the last bar | Holds |
| D79 | Takakontti: a bass booster with three knobs | Holds |
| D112 | Viritys: corrects the pitch in real time | Changed |
| D113 | Viritys: Mumble is a mouth, not a filter | Holds |
| D117 | Viritys: calm with a rough voice | Changed |
| D123 | Viritys: Shortest Note | Holds |
| D124 | Viritys: prefers the notes of the key | Holds |
| D118 | PaineKompura: six studio classics | Holds |
| D120 | Tuiske: vocal air | Holds |
| D122 | Tuiske: presets and stacks | Holds |
| D125 | Portsari: a gate that knows whom to let in | Holds |
| D126 | Portsari: Find Threshold | Holds |
| D127 | Portsari: Soft Tail | Holds |
| D135 | Murskaaja: the 45-to-33 trick | Holds |
| D160 | Hanuri: moves the pitch inside the echo | Holds |
| D161 | Hanuri: clean on purpose, dirty by choice | Holds |
| D163 | Hanuri: presets and stacks | Holds |
| D165 | Majakka: a tremolo of four kinds | Holds |
| D166 | Majakka: Touch Speed and Touch Depth | Holds |
| D167 | Majakka: Flashes | Holds |
| D170 | Hella: two old equalizers | Holds |
| D171 | Hella: Drive | Holds |
| D172 | Hella: presets, stacks and the stove | Holds |

## D1: JUCE 8 + CMake, dependencies via FetchContent
**Changed by D70: there is no standalone app. JUCE, CMake and FetchContent hold.**

JUCE gives VST3/AU/Standalone from one codebase and is the industry default. FetchContent pins exact versions without submodules. Alternative: iPlug2 (permissive licence, smaller community). Licence: see D12.

## D2: VST3 is the release format for FL Studio
FL Studio loads VST3 natively on Windows and macOS. CLAP and AU are cheap extras. VST2 is not built (no SDK licence available to new developers).

## D3: One processor, all effects' parameters registered up front
Hosts need a fixed parameter list for automation. Every effect registers namespaced IDs (`<key>.<param>`), and the `effect` choice parameter selects which one runs. Effect keys are ASCII and frozen (tested in `RegistryTests`). Append-only.

## D4: One effect per instance; only the selected effect uses CPU or memory
**Changed by D71: from 1.0 on, up to eight effects fit in one instance. What it says about memory and switching still holds.**

Eetu (2026-12-19): effects run separately with low resource usage; multiple effects never run in the same instance. So there is no chain mode. Unselected effects hold no DSP memory. A switch is prepared on the message thread (or inline when rendering offline), then crossfaded over 30 ms; the outgoing effect is released on the message thread after the fade. A lock-free claim/prepared handshake keeps the audio thread from ever touching an effect that is being prepared or released.

## D5: Input gain drives the effect only; Output gain applies after the blend
Mix 0 % passes the untouched dry signal through Output, so Output always sets the level of the whole signal (pro-review recommendation, 2026-12-19). Delta outputs (blend − dry) × Output.

## D6: clap-juce-extensions pinned to a main-branch commit
Release 0.26.0 is incompatible with JUCE 8.0.15. Move to the next tagged release once one exists.

## D8: Controls first, hockey as flair (Eetu, 2026-12-19; rink removed 2026-12-21)
**Changed by D36: the scoreboard, the jersey plates and the goal lamp are gone too. Every effect has a faceplate, and the window is 900 x 684 with the chain on top (D71).**

The rink no longer fills the window. Since 2026-12-21 (Eetu) there is no rink at all: the control surface is a plain panel in the effect's colours, the footer is a plain band, and the plugin no longer shows "Look inspired by" or "Not affiliated" text, which gave the user nothing and took space (the trademark notice stays in README.md and LICENSE.txt). Earlier: Controls sit on a dark ice surface with faint markings; hockey shows in the scoreboard (status readout), LED-style selector, goal lamp, jersey nameplates on every control, faceoff-dot toggle buttons, the GR scoreboard and the boards along the bottom. The UI is laid out at 900x600 and scaled as one component, so it stays proportional and sharp at 75–200 %.

## D7: Sidechain is an optional stereo aux input
Disabled by default (as hosts expect); mono or stereo accepted. Effects receive it via ProcessContext::sidechain (nullptr when not connected).

## D9: A native FL Studio plugin next to the VST3 (Eetu, 2026-12-19)
`fl/` wraps the same `AfaxProcessor` with Image-Line's SDK; no DSP or UI is duplicated. FL stores native automation by parameter number, so `fl/FlParamIds.inc` freezes the order: append only, checked by the `[fl]` unit test. Smart disable is off for it, since it would cut delay and reverb tails. Windows only until the macOS version can be tested.

## D10: Renaming an effect changes only its display name (Eetu, 2026-12-20)
Moltibändi is now MultiKompro. Its key stays `moltibandi`, because saved projects, presets and automation refer to it. Mästeri is now Maisteri in the same way (key `masteri`). Presööri is now PaineKompura (key `presoori`). Diilei is now Kaikuu (key `diilei`). Riiverbi is now Kaivo (key `riiverbi`). Fläinsäri is now Väpättäjä (key `flainsari`). Feisseri is now Piu-Pau (key `feisseri`). Dissari is now Räyhääjä (key `dissari`). Bittikrässäri is now Murskaaja (key `bittikrassari`). Limitteri is now Kuri-Kalle (key `limitteri`). Diiässäri is now Shhh! (key `diiassari`). Iikuu and Nakkimuki keep their names.
New choices (Räyhääjä characters and cabinets, Murskaaja models, Nakkimuki sources) are appended to their lists, so saved projects keep their settings.

## D11: Monistaja, a chorus, is effect 14 (Eetu, 2026-12-20)
**Changed by D39: the `effect` selector is a `GrownChoice` counting from 16 effects, so a new effect no longer moves its automation.**

First built under the working name Kuoro; Eetu named it Monistaja. Added at the end of every frozen list. Its key is the neutral `chorus`, so a new display name never looks odd next to it. Depth is the detune in cents rather than the sweep in milliseconds, so Rate and Depth can be set independently. The `effect` selector now has 14 steps, so host automation of the selector itself recorded with 13 effects lands on the wrong effect; saved settings are unaffected.
Models of classic hardware are appended to its Style list (Poly 60 I, II and I+II, Poly 8, Blue Pedal) so earlier style indices keep their meaning. Their names describe the sound without using any manufacturer's trademarks. The Poly 60 modes fix rate and sweep like the original buttons, so Rate, Depth and Voices do nothing there; the status line says so.

## D12: ÄfÄX is freeware, built under the JUCE 8 Starter licence (Eetu, 2026-12-19)
Free for personal and commercial use; the unmodified release zips may be shared; no resale or modified redistribution. The source is public so GitHub Actions builds run for free, but it is not open source (LICENSE.txt). JUCE is used under the free Starter tier (no splash screen, revenue/funding cap around $20k a year), not AGPLv3. Third-party licences are listed in THIRD_PARTY_NOTICES.md and ship in every zip.

## D13: Builds run on GitHub Actions; releases are separate Windows and macOS zips (Eetu, 2026-12-19)
**Changed by D61: every release also has an installer for each system. The zips stay beside them.**

No local builds on Eetu's PC unless a step specifically needs it. `build.yml` builds Windows x64 and macOS Universal, runs the tests and pluginval, and zips each platform on its own. A push to main or a manual run publishes a "dev" pre-release; a `v*` tag publishes its own release.

## D14: Nakkimuki's Lard and drum sources (Eetu, 2026-12-20)
Lard adds punch on top of Fat and Grease: a transient lift of up to 12 dB on each hit, a squashed parallel layer and extra low-end weight. Auto Gain now runs before the ceiling clip, so the lifted hits survive. Kick, Snare, Hat and Cymbals are appended to the Source list after Drums, Bass, Vocal, Synth and Mix Bus.

## D15: Löyly, analog warmth and grain, is effect 15 (Eetu, 2026-12-21)
**Changed by D36, D41 and D76: the look was redrawn, the five characters differ more, and Crackle is softer. The latency is 1.5 ms only while Quality is Eco: High adds the delay of its oversampling.**

Key `loyly`, appended to every frozen list. Characters: Tube, Tape, Console, Transformer, Vinyl. Grain (hiss and crackle) follows the music's envelope, so it never hisses on its own and falls silent with the input. Wobble is wow and flutter on a 1.5 ms modulated delay, so Löyly always reports 1.5 ms of latency (constant, so automating Wobble never changes the latency). Its look is the inside of a wooden smoke sauna instead of a hockey club: wall boards, a bench top under the controls, a thermometer instead of the scoreboard and stove stones instead of the goal lamp. The wood is drawn once into an image (at most 2x pixels) because the meters repaint 30 times a second.

## D16: Suodatin, the filter, is effect 16 (Eetu, 2026-12-21)
**Changed by D36, D85 and D88: the look was redrawn, the filters keep their treble, and Auto Gain goes by the ear and by power, the smaller gain of the two. There are 21 types now (`typeNames()` in `src/effects/Suodatin.h`).**

Key `suodatin`, appended to every frozen list (EffectId, registry, FL parameter order). It has every filter type of Eetu's TapparSAW synth (Poly 24 LP, Poly 12 LP, Poly BP, Poly 24 HP, Ladder 24 LP, Ladder 12 LP, Grit LP, Grit HP, State LP, State BP, State Notch) with the same topologies and saturation, plus seven ÄfÄX types: State HP, State Peak, State All-Pass, Comb +, Comb -, Vowel (sweeps the eight Finnish vowels U O A Ä E Ö Y I) and Grit BP. Features follow the leading filter plugins without copying any of them: two filters with Single, Serial, Parallel, Stereo (A left, B right) and Mid/Side routing, an envelope follower with an external sidechain option, a seven-shape LFO with tempo sync and stereo phase, and a 2 to 8 step sequencer with glide. Gain staging differs from the synth on purpose: Resonance stops short of self-oscillation and the resonant peak never rises more than 18 dB above the input (past that, more Resonance narrows the peak instead of getting louder), and Drive is level-matched at -12 dBFS so it adds density rather than volume. The look is a car mechanic's garage: pegboard wall, steel header with a hazard stripe, workbench under the controls, diamond plate under the global controls, a dashboard with a needle that follows the live cutoff instead of the scoreboard, an amber check-engine lamp (glows hard at high Resonance or Drive) instead of the goal lamp, and an oil filter as the logo icon. The response curve shows the cutoff as it moves.

## D17: Numbered releases start at v0.3.0 (Eetu, 2026-12-21)
Eetu asked for a numbered release once Suodatin was in main. 0.3.0 is the 16-effect version (0.2.0 was the Löyly version and was never tagged). A `v*` tag now makes a full release marked Latest, with its notes taken from `docs/releases/<tag>.md` when that file exists; the "dev" pre-release still follows main. To publish one without pushing a tag: Actions, "Build & Validate", "Run workflow" on main, and type the version (for example v0.3.0). It must match the version in CMakeLists.txt; the release and its tag are made from that commit.

## D18: Effects keep the pitch unless bending it is the point (Eetu, 2026-12-21)
Eetu heard pitch changes from Kaikuu and some other effects. A steady 440 Hz tone through every effect, at defaults and with every factory preset, at 44.1, 48 and 96 kHz, showed two causes. Kaikuu slid its read position whenever the time changed (knob, automation, tempo sync), which bends the echo like a tape machine, and its Tape mode wobbled at the default Modulation of 15%. Kaivo's tail wobbled audibly in a few presets. Fixes: Kaikuu now crossfades to the new time over 50 ms, so echoes keep their pitch; a new Repitch switch (appended as `diilei.repitch`, off by default) brings back the tape-style glide; Modulation defaults to 0 and its wow and flutter are half as deep; three mainstream presets lost their modulation (lo-fi, shoegaze and dub presets keep it on purpose). Kaivo's tail modulation is half as deep and half as fast. Chorus, flanger, phaser, Suodatin's LFO and sequencer, and the Wobble controls of Löyly and Murskaaja still move the pitch, because that is what they are for. A [pitch] test checks that every other effect keeps a tone within 1.5 cents at defaults, and that Kaikuu's crossfade and Repitch behave as described.

## D19: The long-run improvement prompt sets v0.6.0 to v0.8.0 (Eetu, 2026-12-22)
Eetu approved `docs/prompts/LONG_RUN.md` as written: three releases, existing factory presets may be re-tuned under the same names, and a 17th effect (pitch and formant) comes last. Progress, measurements and smaller decisions are in `docs/ROADMAP.md`.

## D20: External sidechain with no key means no reaction, in PaineKompura too (2026-12-22)
The other sidechain effects already worked this way (v0.5.0). PaineKompura fell back to its own input, which squashed the track by 15 to 25 dB with the ducking presets. It now leaves the sound alone and shows NO KEY. This changes old projects only where External was chosen and nothing was routed, which is the case the audit (A6) reported as broken.

## D21: Kaivo crossfades between sizes instead of sliding (2026-12-22)
Sliding the delay lengths would bend the pitch of the whole tail (against D18), so a new Size fades in over 80 ms, like Kaikuu's time changes.

## D22: Tooltips have one source (2026-12-22)
`src/effects/ControlHelp.cpp` holds one sentence per parameter ID. The editor shows it and the manual prints it. A test fails when a control has none, so new controls can't ship unexplained.

## D23: Focus splits the sound with crossovers that add back together (2026-12-22)
Focus sends one part of the sound to the effect and lets the rest wait for the effect's latency. The crossovers are phase-matched, so the two parts sum to the original level with only a small phase shift; the dry signal for Mix, Delta and Level Match takes the same path, so nothing comb-filters. Maisteri and Kuri-Kalle don't have Focus or Set Level, because they own the whole mix's level. Presets never change Focus; Line changes store it.

## D24: Set Level aims at -18 dBFS RMS and undoes itself after the effect (2026-12-22)
It is a trim into the effect and the opposite trim out, so only the effect notices. It is a normal parameter (saved, undoable), and it moves only when the user clicks.

## D25: Preset tags sit beside the frozen names (2026-12-22)
The source is the category in the name. The purpose (Transform, Character, Fit, Fix) comes from rules in `src/PresetTags.cpp`, with exceptions listed by name. The browser uses Level Match without touching its parameter, so opening the list never writes automation, never adds undo steps, and never changes an offline bounce.

## D26: Kaivo's gated and reversed tails are drawn, not triggered (2026-12-22)
They are 96 jittered taps with a fixed envelope instead of a threshold and a timer, so a quiet ghost note and a loud hit get the same shape and there is nothing to set up. They replace the natural tail, and use Tail Length instead of Decay.

## D27: Nothing inside Kaikuu's loop adds gain (2026-12-22)
Smear, the resonant filter and the pitch voice are all at or below unity in the loop. The filter's peak is made up only in what you hear. Feedback therefore keeps its meaning whatever else is on. Above 95 % Feedback the echoes are held under full scale, which can make a runaway echo quieter than in v0.5.0 when it would have clipped.

## D28: Make Room compares two tracks instead of ducking one (2026-12-22)
Iikuu's Make Room dips an area only when the key is playing there and this track is loud enough there to cover it. A track that already sits below the key is left alone, so the control can stay on without thinning the mix. Tame works on what sticks out from its neighbours, not on absolute level, so it needs no threshold.

## D29: Density follows each band's own average instead of a threshold (2026-12-22)
A fixed threshold makes a one-knob control depend on the input level and changes the tone, because the highs are always quieter than the lows. Density pulls each band towards its own three-second average from both sides and takes out its own average gain, so tone and level stay.

## D30: Auto Gain beyond 18 dB only pays back reduction that is happening now (2026-12-22)
MultiKompro can turn the sound down by 40 dB, more than Auto Gain could make up. It now can, but the part above 18 dB is limited to the reduction at that moment, so the first hit after a pause can't come out 40 dB too loud.

## D31: Own Cabinet is a separate switch (2026-12-22)
**Changed by D39: a list can now grow without moving old automation. Own Cabinet stays a switch.**

Another choice in the Cabinet list would have moved automation and stored line changes to a different speaker, because hosts save choices as a position between 0 and 1. New choices should only be added where that is acceptable.

## D32: Väpättäjä and Piu-Pau keep their level by default (2026-12-22)
A deep sweep made nearly every preset 2 to 7 dB quieter than the track. Auto Gain follows over 1.5 seconds, slowly enough to leave the sweep's own movement alone. It is on for new instances and presets, and projects saved before v0.6.0 load with it off, so they sound the same.

## D33: Presets carry their own Level where the effect has nothing else to set it with (2026-12-22)
Räyhääjä, Murskaaja and Nakkimuki match the average power, but a distorted guitar or a sharpened hat is heard louder or quieter than its power says. Each got a Level knob (0 dB by default, so old projects don't change), and the presets use it. Nakkimuki's sits before Ceiling Clip, so raising it can't push the output over full scale.

## D34: Set Level never lifts peaks above -3 dBFS (2026-12-22)
Hats and claps have peaks 20 dB or more over their average. Bringing the average to -18 dBFS put those peaks over full scale and into every clipper behind them. For such sounds the peak decides.

## D35: What the preset test asks (2026-12-22)
`afax_preset_check <folder of dry loops>` plays every preset on the sources its name is made for, at the level Set Level gives: loudness within 1.5 dB (LUFS), peaks at or below 0 dBFS for input peaking at -6 dBFS, no more than 3 dB lost in mono, a measurable change, and no near-copies. Exceptions need a reason in `tools/PresetExceptions.inc`. It is a tool, not a CI step, because the vocal loop needs a speech synthesiser to make. De-essers were not weakened to pass: they may be quieter.

## D36: One instrument, sixteen faceplates (Eetu, 2026-12-22)
**Changed since: every new effect brought a faceplate of its own, 24 by v1.4.0. The rules hold; `docs/themes.md` has them all.**

Eetu gave twelve effects new themes and asked for a professional look that avoids the habits of AI-made design. The brief is `docs/prompts/DESIGN.md`, the result is described in `docs/themes.md`. It replaces D8: no hockey is left in the plugin. The licence's line about hockey clubs went in v0.8.0, with Eetu's OK. Löyly and Suodatin keep their themes and were redrawn in the same system. The earlier look gave each effect glows, gradients, pills and a faded picture behind its controls; now the plate is flat, the controls never move between effects, and the theme sits in one object that shows a real value. "Line change" was a hockey word, so the four snapshots are called versions 1 to 4. They work as before, and saved projects keep them.
Automatic checks (`tests/LookTests.cpp`) cover contrast, cut-off text and overlapping controls, because those are the faults a person stops seeing after the tenth screen.

## D37: Amount works from one list per effect, not from a list in every preset (2026-12-22)
The brief said that each preset names two to four controls and their range. One list per effect (`amountRules` in `src/Movement.cpp`) covers all 1,357 presets, users' own presets and any setting somebody has tweaked, and it stays true when a preset is re-tuned. Each entry has the value where the control does nothing, and how much of the change it takes below and above 100 %. Low-pass and high-pass filters open instead of being mixed, because a filtered sound blended with the dry one combs. 0 % keeps a fifth of the setting, so the knob always has something to show; Mix and Bypass are there for none at all.

## D38: Motion is worked out from the song position (2026-12-22)
A free-running LFO would land elsewhere on every playback. The shape, and its random steps too, are a function of the beat, so a bounce sounds like the playback and like the bounce before it. Without a host position it counts from where it started. Input Level compares the track with its own recent peaks, so the depth is the same for quiet and loud tracks. Lookahead can't be moved, because it is the plugin's latency.

## D39: Lists that get longer keep their old positions (2026-12-22)
**Changed by D118: a list can grow more than once, but only as far as its spare places go. How many are left: `docs/playbooks/choice-lists.md`.**

This updates D31. Hosts save a choice as a position between 0 and 1, so a longer list used to move old automation and stored versions to other items. `GrownChoice` leaves the first items exactly where they were and puts the new ones half way between, from the top down. Monistaja's Style and Suodatin's Type use it. A list can grow this way once; after that a new control is the better answer.

## D40: Väpättäjä's Stereo Phase starts at 45 degrees (2026-12-22)
At 90 degrees the two sides fill each other's notches when summed, and nearly half of the sweep was gone in mono. 45 keeps most of it (5.3 of 6.4 dB) and still sounds wide. Projects have their own value saved, so this changes only new instances and factory presets that don't set it.

## D41: Löyly's characters differ by Character Depth (2026-12-22)
At the same Warmth the five characters were as close as 0.3 dB. Each now has its own tone, saturation and bandwidth, scaled by Character Depth: 100 % in new instances and presets, 0 % in projects, presets and versions saved before v0.7.0, which therefore sound as they did.

## D42: A one-shot sweep waits for Start (2026-12-22)
Starting it from the song position would tie it to one place in the arrangement, and starting it on play would surprise. Start is a switch the host can automate. A project that was saved with it on doesn't play the sweep when it opens.

## D43: Piu-Pau works out its notches every eight samples (2026-12-22)
It did so for every sample, which made it the second most expensive effect. In between, the tuning is interpolated and the feedback gain follows from it, so the loop stays stable. Four old presets differ by −79 to −98 dBFS, where the brief asks for −100. That is far below anything audible, and it saves more than half of the CPU.

## D44: Suodatin's Auto Gain measures afresh after a change of type (2026-12-22)
Some types are 10 to 20 dB quieter than others, and Auto Gain needed seconds to catch up. After a change of type or routing it now measures over 50 ms and grows back to its usual length.

## D45: Shhh! cuts what its meter says, in old projects too (2026-12-22)
Split-band mode took a high-pass filter's output out of the sound and added a quieter copy back. The two halves had different phases, so most of the cut was undone: at 10 dB of reduction an S around the set frequency came out as loud as before, or even 0.6 dB louder. It showed while the demo reel was being measured. Two high shelves in a row now do the cutting: at rest they pass the sound through untouched, from the set frequency up they reach at least 80 % of the reduction, and an octave below they do almost nothing. As with Nakkimuki's level in v0.5.0, a fault is fixed for every project, not only new ones. The presets keep their settings, which were chosen as real decibels: on a voice full of S sounds they now cut them by 3 to 12 dB, *Lisp Effect* by 23.

## D46: Lost treble comes back, in old projects too (2026-12-22)
The shared anti-aliased shaper averaged its curve between two samples all the time, which at 48 kHz took 2 dB at 10 kHz and 6 dB at 16 kHz from every effect that uses it, and left a grain 23 to 47 dB under quiet notes. It is a fault like the ones in D45 and v0.5.0, so it is fixed for every project. The plain curve plays now, and the averaging fades in only while a sound is loud and fast enough to need it. Kaikuu's Tape and BBD modes and Monistaja's vintage styles keep the darker sound, because there it is part of the character: they have it as a filter of their own.

## D47: Nakkimuki's Sources are tuned on real recordings, for every project (2026-12-22)
They were tuned on generated drums. On recordings of real basses, kicks and snares the lows came up and the treble didn't, so everything got 1 to 3 dB darker. A setting for the old tuning would have been a control that nobody understands, so old projects get the better one. Level offsets in the snare, hat and cymbal presets were 2 to 4 dB too large after D46 and are measured again.

## D48: Kuri-Kalle's Clip is always in the path (2026-12-22)
It needs 16 samples to tell a short peak from a long note. Adding them only when Clip is up would move the plugin's latency under a playing song, so they are there at 0 too, where the clipper lets the sound through bit for bit. Notes and lows that stay over the ceiling are left to the limiter, because clipping those is what makes a master sound broken.

## D49: Loudness figures start afresh after a pause (2026-12-22)
Kuri-Kalle shows the same figures as Maisteri. After two seconds of silence the next sound starts a new measurement, so playing the song from the top gives the song's own loudness without a click. A click on the figures still does it at once.

## D50: Peikko takes a sound apart in three ways (Eetu chose the name and the troll, 2026-12-22)
No single way to cut suits every sound. One grain for each wave of the note keeps a singer clear and lets size and pitch go separate ways, but needs one note at a time. Pieces that start on each hit keep drums whole and in time. Long pieces that overlap where they fit each other best carry chords. So Mode asks what the sound is, and names it: Voice, Drums, Texture. All three take 40 ms, the shortest that still holds two waves of a low bass note, and the latency is the same in each so that switching doesn't move the song.

## D51: Peikko does nothing until you turn something (2026-12-22)
Its default is a clean pass, like an EQ's. A default that already shifts the pitch would put the first project it is loaded into out of tune (D18). *Start Here* is there for the first impression.

## D52: Peikko is as loud as what goes in, at every Mix (2026-12-22)
Shifted sounds come out up to 9 dB louder or quieter, and louder always seems better, so the level match has no switch. Mix used to lose 3 dB half way, because two different notes don't add up like two copies of the same one. Peikko now measures how alike the two are and makes up the difference. The other effects blend as before.

## D53: Peikko's Spread disappears in mono (2026-12-22)
The second voice goes to one side as it is and to the other upside down. A plain double would comb on a phone speaker; this one leaves the original and nothing else. Lows stay in the middle.

## D54: Peikko's Pitch moves in whole semitones, and its presets stay in key (2026-12-22)
A knob that stops between two notes makes a song sound broken, and Fine is there for those who want it. Presets that join a song move by octaves, fifths and fourths only, because every note moves by the same distance and a third would be wrong on half of them. Notes are named with C4 as middle C, like most hosts; the tooltip says that FL Studio calls it C5. Amount leaves the pitch and the note alone.

## D55: Freeze waits for something worth holding (2026-12-22)
Switched on in silence, it holds the first sound that comes. If that sound is still opening up, like a pad, it waits until it stops getting louder, at most a second and a half. Otherwise a preset with Freeze on held the first quiet moment of a pad for ever. In Drums the last hit rolls on in time, because a frozen moment of a drum is only a buzz.

## D56: What Freeze holds stays as loud as it was (2026-12-22)
Formant and Pitch change how loud a held moment is, by up to 14 dB, so a frozen voice faded away while you turned it into a giant. Peikko now matches the loudness of the held sound to the moment it was frozen, slowly enough that nothing pumps. In Drums it keeps the gain it had, because there the last hits are supposed to rise and fall.

## D57: Factory presets are checked on real recordings too (2026-12-22)
Until now every preset was set and checked on generated loops. On real voices, basses, drums, guitars and whole songs, 82 older ones were too loud or too quiet, so they are set again under the same names (Eetu allowed that when he approved the long-run prompt). Projects keep the sound they were saved with, because a preset only acts when it is loaded. The recordings come from free sample libraries and stay out of the repository.

## D58: Kaikuu's resonance is for the ear, the loop gets a plain filter (2026-12-22)
The resonant filter sat in the loop. To keep it from growing without end it had to be turned down by its own peak, so everything away from the peak died after a few repeats, even at 107 % Feedback. With Low-Pass and High-Pass, a plain filter now goes round the loop and the resonant one only colours what you hear. Band-Pass still rings in the loop, because there the note is the point. Projects and user presets saved before v1.0.0 keep the old sound: a mark in the saved state says which one they were made with. Loading a factory preset brings the new one.

## D59: The dry sound turns with the crossover (2026-12-22)
MultiKompro and Räyhääjä's Clean Low split the sound, and a split turns its phase. Blended with an untouched copy, parts of it cancelled at half Mix. The copy that Mix blends in now goes through the same turn, and at Mix 0 % or in Bypass it is the untouched sound as before. Old projects keep the old blend, with the mark from D58.

## D60: Output rests in Bypass, in old projects too (2026-12-22)
Bypass is for comparing with the sound that came in. With Output at -12 dB the comparison was off by 12 dB. This is the one audit fix that changes old projects, and only while Bypass is on.

## D61: Installers put the plugins where everybody's go (2026-12-22)
On the Mac the old zips said `~/Library`; the installer uses `/Library`, as other makers do, and needs a password. Both at once would show ÄfÄX twice, so old copies in `~/Library` are moved to the Trash after a check of their bundle ID. They are moved, never deleted.

## D62: The Windows installer looks before it touches anything (2026-12-22)
A plugin that is open in a DAW can't be replaced, and half an update is worse than none. Setup first checks that every file it will replace is free, and stops with nothing changed if one isn't. It finds FL Studio by looking in Program Files and at the folder that FL Studio notes for its user; any other folder can be picked by hand.

## D63: The installer's pictures are the plugin's faceplates (2026-12-22)
A rack of plates in the colours of all effects, drawn from the palettes in the code by `installer/art/make_art.js`. The icon is an A with two amber dots, so it still reads at 16 pixels.

## D64: The same C++ runtime inside every Windows file (2026-12-22)
The files needed Microsoft's runtime, which a new PC may not have. It is now part of each of them, and every build checks that none asks for it.

## D65: No signing (Eetu, 2026-12-23)
"We are not making money with this project, so for all synths and effects, no signing." A signature costs 99 USD a year from Apple and more for Windows. The installers go out unsigned, and the manual, the website snippet and the release notes say what to click when the system warns.

## D66: Real players in the demo reel, with their names on it (2026-12-23)
Eetu asked for a guitar that sounds like someone playing it, and for a piano with reverb in Löyly's scene. The guitars are recordings now: strumming from GuitarSet and a blues riff from Guitar-TECHS. Their licence (CC BY 4.0) allows any use as long as the players are named, so the names are on the end card, in `timings.json`, in the cue sheet and in the release notes. To reach 120 BPM, every struck note starts in time and keeps its own speed, and nothing is stretched. The piano is a phrase written for the reel, played with single notes of the University of Iowa's Steinway, which are free for any use. The recordings stay out of the repository; `tools/reel/make_recorded_loops.py` fetches them.

## D67: The demo reel only shows what a song can use (2026-12-23)
Eetu heard Peikko's scene on the drums as off the beat, and Väpättäjä as too much like Piu-Pau. On the drums every hit had still landed on its 1/16, but Scatter had put a kick on beat 2 and a snare on beat 3, and then one long roll took the place of the last two beats. A bar without its snare in the right place has no beat. That scene is gone; Peikko keeps the voice scene and its part in the song. Väpättäjä plays over a rock organ now, which `tools/reel/make_standin_loops.py` makes. Its delay runs to 0.25 ms and back at a steady speed, so some thirty evenly spaced notches rush upwards into the first beat of a bar and back down again. A phaser has a few broad ones. Before, the delay slowed down where it was shortest, and there a flanger has only a few broad ones too. Piu-Pau comes after Löyly, so the two are no longer side by side.

## D68: Väpättäjä gets a rotary speaker and a pedal (Eetu, 2026-12-23)
Eetu wanted Väpättäjä to sound "more like a leslie/classic flanger than a phaser" and chose to have both in 1.0. No setting of the older styles could do either. Half of what they play is the dry sound, so with a fast sweep every note drops out several times per turn, where a rotary speaker bends and pulses it once. And Jet, Tape and Studio 70s sweep by less than an octave, where a pedal covers four or more. Changing those styles would have changed old projects, so there are two new ones at the end of the list, where `GrownChoice` keeps old automation in place.

**Rotary** is worked out from the cabinet itself: a horn and a drum of the real size, split at 800 Hz, 48 and 400 turns a minute for the horn and 15 % fewer for the drum, a top end that points like a torch, and the weight that makes the drum slower to follow than the horn. Away from the crossover, a steady note through it swings in level and pitch as in a model of the cabinet, within half a decibel and three cents. It has a switch of its own, because Rate starts at 0.25 Hz, which is far too slow for a speaker, and because organ players know that switch. The brake lets the rotors roll on until they face the microphone, so a stopped speaker always sounds the same. The panel says Rotary: the well-known name is a trademark.

**Stompbox** moves the delay by the same number of octaves a second all the way, up to 2.25 to each side of Manual, as the clock of a pedal does.

## D69: Maisteri saves a bad mix in the demo reel (Eetu, 2026-12-23)
Eetu asked for "a badly mixed track" that shows "how the plugin makes it sound better". The reel makes one from its own loops: 6 dB too much around 270 Hz, the highs 7 dB down, and a third of the width. Maisteri takes the mud out, opens the highs and brings the sides back, one after the other, and then goes off and on once more, equally loud. The settings are strong, 11 dB out at 240 Hz among them, because the mix is that bad. They stay inside what the window's own graph can show.

The picture under the window is new: the mix from low to high against the range that Maisteri itself draws for finished pop songs, red wherever it lies outside. Each third of an octave is taken together with its two neighbours, so one long bass note doesn't count as boom. The bad mix fits in 3 of 25 places and the repaired one in all of them. The reel also runs the plugin's own timer now, so the balance line in Maisteri's window moves as it does in a DAW.

In the same round Nakkimuki went back to the drums at his wish, with more Sub Weight and less Mid Drive than in reel v8, so more of the new body lies where the kick is.

## D70: ÄfÄX is a plugin only (Eetu, 2026-12-23)
The standalone app is out of the build, the installers and the zips from 1.0 on. "Synths have a novelty in that they can be played via a controller or keyboard, the effects platform much less so." An app somebody copied from an older zip stays where they put it.

## D71: Up to eight effects in a chain (Eetu, 2026-12-23)
Eetu asked for "up to 8 sequenced plugins in one instance", light on CPU and RAM, without any loss of sound quality, and chose to have it in 1.0. This replaces the "no chain mode" of D4. The full brief is `docs/prompts/STACKING.md`.

**Every added effect is a small processor of its own** (`AfaxProcessor` with one effect in it), and runs the same code as the first. So a chain sounds the same as separate instances by construction, and a test compares the two. With one effect in the chain the sound takes the same path as before; all 1,467 presets and 17 defaults were compared with the version before and are bit for bit the same.

**The audio thread never waits, allocates or frees.** The window builds the next chain, prepares its effects and leaves it to be picked up. The audio thread fades out what changes (8 ms), switches in silence and fades in. Only the message thread frees the old one.

## D72: Added effects reach the host through 32 Stack Controls (2026-12-23)
Hosts want a fixed list of parameters. All controls of eight effects would be about 3,400 of them, which makes projects heavy and lists useless, and "Slot 3, Threshold" would mean another control as soon as the order changes. So the first effect keeps its full list, which keeps old projects and automation working, and any control of an added effect can be given one of 32 parameters with a right-click. It belongs to the effect and follows it through the chain.

## D73: Bypass, Delta and Level Match work on the whole chain (2026-12-23)
They answer "is this better than what came in", and that question is about the chain. Each effect has its own switch on its tile. Switched off, it keeps its latency, so comparing never shifts the track in time.

## D74: Effects rest in silence (2026-12-23)
**Changed by D101: every effect rests now, also when it is alone.**

Eight effects on every track would use CPU between the parts too. An effect that has heard nothing for five seconds, whose tail has ended and whose output is silent, stops until sound comes back. In 1.0 that was so for nine effects: those with a sweep, a rotor, noise or a meter that measures the whole song never rested, nor did an effect that is alone in its instance. Now every effect rests (D101).

## D75: Latency is right before the first block (2026-12-23)
Six effects (PaineKompura, Shhh!, Kuri-Kalle, Maisteri, Väpättäjä, Räyhääjä) worked out their latency while playing, so for the first moment the host heard an old figure. They now work it out when they are prepared. In a chain that would have meant a second change right after adding an effect.

## D76: Löyly crackles like a stove, not like static (Eetu, 2026-12-23)
"The effect is too clicky. Let's try to remove a lot of the abrupt static click sounds and spikes from the ambience, especially at lower thresholds." Each tick was a bare spike of up to half of full scale, and in a quiet part hardly any quieter: up to 20 dB louder than the music under it. Low settings only made the spikes rarer, so each one stood out more. A tick is now rounded off instead of a bare edge, follows the music's level, and gets quieter as well as rarer at low settings. Crackle at 100 % ticks 30 times a second instead of 40, and Vinyl's own dust less than half as often as before. Projects saved before v1.0.0 keep the old clicks, with the mark from D58; loading a factory preset brings the new ones.

## D77: Nothing that isn't sound gets in (2026-12-23)
One sample that is not a number, from a fault in another plugin, stayed in the filters and echoes of eleven effects and silenced them until they were loaded again. Such samples, and any beyond +120 dBFS, become silence at the door. Crossovers stay below half the sample rate, where their filters blow up. Both were found with random sessions (`tests/StressTests.cpp`), which run with the other tests; a long search is one environment variable away.

## D78: Murskaaja never goes over full scale with Mu-law (Eetu, 2026-12-23)
With Mu-law or Broken Digital, high Noise and three Bits or fewer, a step above full scale was raised to a power and came out up to 61 dB too loud, which can hurt ears and speakers. Steps now end at full scale, in old projects too: only samples that went over it change. Eetu had the fix put into 1.0.

## D79: Takakontti is a bass booster with three knobs (Eetu, 2026-12-23)
Eetu asked for "a simple bass presence, and low end boosting plugin", as simple as Waves' RBass or FL Studio's Low Lifter, with "a few generic, and genre specific presets, not more than 16", and chose the name and the subwoofer in a car boot.

**Presence** divides the lows by their own level, bends them with Chebyshev polynomials and puts the level back. A quiet note gets the same overtones as a loud one, and nothing above the fourth can appear, so it needs no oversampling and has no latency. **Even Out** moves the lift itself instead of compressing the bass, so the attack of a note stays, and pauses don't count towards the usual level. **There is no Auto Gain:** meters hardly hear the deepest notes, so it would either do nothing or take away what Boost gave. The presets carry their own Level instead. It has six Start Here presets where other effects have nine or more, because sixteen is all Eetu wants there.

## D80: Takakontti is Eetu's own car (Eetu, 2026-12-23)
Eetu asked for it to resemble his car, an emerald metallic green saloon from 2000, with the plate LOW-3455 "in Finnish EUR plate style". The car has no badge and no model name, because no theme uses a logo. Metallic paint is three flat greens, since the look has no gradients. The plate used to show Frequency; the line above the graph says it now.

## D81: Four samples at once, and the same sound (2026-12-24)
Eetu wants eight effects in one instance at "low CPU/RAM usage, stable, no loss of sound quality". A stack of 1.0 took 2.7 % of a processor core as the middle one of 180, and 5.6 % at most. Now that is 1.0 % and 2.6 % (48 kHz, blocks of 64 samples, one core at 2.1 GHz). At 96 kHz it went from 5.3 % to 1.9 %.

| Effect, middle preset | 1.0 | Now |
| --- | --- | --- |
| Nakkimuki | 2.24 % | 0.61 % |
| Kaivo | 1.78 % | 0.43 % |
| Maisteri | 1.77 % | 0.90 % |
| Peikko | 1.44 % | 0.81 % |
| Löyly | 1.31 % | 0.44 % |
| Räyhääjä | 1.02 % | 0.46 % |
| Kuri-Kalle | 0.86 % | 0.30 % |
| Monistaja | 0.76 % | 0.39 % |
| Piu-Pau | 0.72 % | 0.46 % |
| Kaikuu | 0.65 % | 0.40 % |
| MultiKompro | 0.60 % | 0.36 % |
| PaineKompura | 0.56 % | 0.20 % |

The others were light and stayed so. Peikko's search for the next place to cut from took up to 30 % of a block's time at 48 kHz, and at 96 kHz more than there was, which can be heard as a dropout. It now takes 6 % and 11 % at most.

**How.** `dsp::Four` (`src/dsp/Four.h`) is four floats in one register, on Intel with SSE2 and on Apple processors with NEON. Left and right go through an effect side by side, delay lines are read in runs of up to 32 samples, and each step does a whole run before the next one starts. Curves such as the exponential and the logarithm are the plugin's own, as exact as those of the C library.

**The sound is the same.** A build with `-DAFAX_LIBRARY_CURVES=1` uses the C library's curves again. It was compared with 1.0's effects sample by sample: all presets, all 180 stacks and 160 random tours for each rewritten effect, with moving controls, odd buffer sizes, keys and sample rates from 22 to 192 kHz. 17 effects are the same to the last bit. Piu-Pau adds its numbers up in another order and differs by -106 dB or less. With the plugin's own curves the last digits differ, at -105 dB or less; with Dither on, that can put a sample one step higher or lower.

**The tools** for this are in `afax_audit`: `cost` measures every preset and stack, `render`, `renderstacks` and `wander` write what two versions play. Two effects that are 1:1 on paper still differ in speed when each step waits for the one before, so measure before and after.

## D82: True peaks are only worked out where they matter (2026-12-24)
Kuri-Kalle and Maisteri look for peaks between the samples with 384 taps, twice: in the limiter and in the loudness meter. That was more than two thirds of Kuri-Kalle's work. The 16 taps in the middle say nearly all, and the most that the others can add is known. So the others are only worked out where they could still take a peak over the ceiling, or over the highest peak so far. Nothing else can change the sound or the figures, and those are the same as before.

## D83: Presets sound the same at every sample rate, and old projects keep their sound (2026-12-24)
Every factory preset was played at 44.1, 48 and 96 kHz. Nine of ten sounded the same at 96 kHz as at 48 kHz, where they were made. The others didn't, because of what an effect does from one sample to the next: a phaser's all-passes turn the sound by less when the samples lie closer together, a flanger's loop is a sample longer than its delay, and a crusher that rolls a dice for every sample rolls it twice as often. 154 of 1,484 presets were off by more than 1 % of the loudness.

| Effect | Worst preset at 96 kHz, 1.0 | Now |
| --- | --- | --- |
| Suodatin | 10.9 % (Psychedelic: Barber Pole Going Up, Vocal: Megaphone) | 0.9 % |
| Murskaaja | 5.2 % (FX: Corrupted File) | 0.9 % |
| Shhh! | 4.2 % (Vocal: Harsh Sibilance Fix, on a full mix) | 2.4 %, when Auto-Track has two bands to choose from |
| Piu-Pau | 3.8 % (Drums: Ducking Notches), some notches 5 dB off | 1.3 % |
| Väpättäjä | 3.1 % (Electronic: Electro Robot Comb) | 0.8 % |
| Löyly | 2.7 % (FX: Broken Tape Machine) | 0.9 % |

The numbers are the share of the loudness that moves, in third-octaves as the ear weighs them; 1 % is hard to hear even side by side. The other effects were within 1.4 % and stay as they are. Peikko is off by 1.6 % on average, but the same music started 3 ms later is off by 2.4 %: it cuts at places that it picks partly by chance.

**How.** From 88.2 kHz up, two or four copies of such a part take the samples in turns, so each of them lives at 44.1 or 48 kHz (`dsp::InTurns`). Up to 24 kHz that is exactly the sound at 48 kHz, it costs next to nothing, and it adds no latency. Running the whole effect at 48 kHz inside would have cost latency and everything above 24 kHz.

**Old projects.** A song that is finished shouldn't change with an update. So a project, a version, a preset or a stack that was saved with 1.0 plays these effects as 1.0 did, to the last bit in four of them and to within rounding in Piu-Pau and Löyly. Loading a factory preset or a factory stack, or adding an effect, brings the latest sound (`Effect::Sound`). The same rule already kept the old clicks of Löyly (D76) and the old sound of the fixes of 1.0.

## D84: How hard Shhh! works no longer depends on the buffer size (2026-12-24)
Auto-Track moved towards the S once per buffer, so with a buffer of 32 samples it was there eight times as soon as with 256. On a voice that made up to 2.7 dB in one band and 1.9 % of the loudness. Now it looks every 256 samples, or twice as many at 96 kHz, whatever the buffer. 256 samples at 48 kHz is what the presets were made with, so they sound as they were meant to. The bands it listens to are the same at every sample rate too. Projects from 1.0 keep theirs (D83).

## D85: Suodatin keeps the treble that it lets through (2026-12-24)
At 44.1 and 48 kHz most of Suodatin's filter types dulled the very top, even a clean high-pass: 0.55 dB at 5 kHz, 1.4 dB at 10 kHz and 3.6 dB at 16 kHz, twice as much with two filters in a row. It came from the middle of two samples that the filter takes for its distortion. Now the loss is given back after the filter, for all types but Comb, Vowel, Ring Mod and Shift, which didn't have it. What a low-pass takes away stays away, because the correction works on what the filter lets through. Projects from 1.0 keep their sound (D83).

It is a change of its own (commit ea4d513) and can be taken back on its own. **To be heard by Eetu:** `suodatin-treble-before-after.mp3`.

## D86: The window remembers its size (2026-12-24)
The window always opened at 900 × 684, however large somebody had made it. On a large or a sharp screen that means dragging the corner again every time, and with eight effects in one ÄfÄX the window is open a lot. Now every project keeps the size of its windows, and a new ÄfÄX opens at the size that somebody last chose, in any project and any host. It opens smaller where the screen hasn't room for it. A window that is open stays as it is when a project or a host's preset is loaded. The native FL Studio version did remember the size, but only until the project was closed.

**How.** The project holds a scale, because the shape is fixed. The last one chosen is in `AfAX.settings`, in AppData on Windows and in `~/Library/Application Support` on a Mac. Only a plugin that a host has loaded uses that file, so the tests and the tools always get windows of the normal size. A change of 4 pixels or less isn't counted as a choice: it is how a host rounds the size on a screen at 125 %, and it would add up every time the window opens.

## D87: An open window rests while nothing plays (2026-12-24)
The window drew its meters and its instrument 30 times a second for as long as it was open, also when the song had stopped. That took 3 to 5 % of a processor core on the test machine, for a picture that didn't change. Now it draws only what has changed. An instrument shows the last six seconds, so after six seconds without a sound and without a change of a control it stands still, and with it the things that move by themselves: Kaikuu's beam and Löyly's steam. What is left is a tenth of what it was. With music it costs what it did, about 5 %.

`tests/LookTests.cpp` counts what every effect's window draws in silence: nothing.

## D88: Suodatin's Auto Gain goes by the ear and by power, the smaller gain of the two (2026-12-24)
Auto Gain kept the power of the sound the same. In a drum loop most of the power is in the kick, so a band-pass that takes the kick away was turned up until the hats alone had the power of the whole loop: "Drum and Bass: Amen Band-Pass" was up to 10 dB louder than the loop, with peaks 17 dB over full scale at the level that Set Level gives. Now it also measures how loud the sound is to the ear, with less weight on the bass, and takes the smaller of the two gains. The same preset now stays within 2.5 dB of all eight drum loops at that level, and its highest peak is 11 dB lower. A low-pass, which takes away what the ear hears best, is still judged by its power, or Auto Gain would push the bass.

14 presets that had a Level to make up for the old gain have a new one, so they are as loud as they were meant to be. Projects from 1.0 keep their gain (D83), and it costs no measurable processor time.

It is a change of its own and can be taken back on its own. **To be heard by Eetu:** `suodatin-auto-gain-before-after.mp3`.

## D89: Presets that sound like another one get their own sound (2026-12-24)
Whoever tries five presets and hears the same thing five times stops trying. So all 1,484 presets were played on two recordings of every instrument they are for, and compared by how much of the loudness differs, in thirds of an octave and twelve times a second. Below 1 % two presets are hard to tell apart even one right after the other. 23 presets were that close to another one, or close to several. They got settings that do what their names say: Stadium Dotted Shimmer adds an octave above the echo, Podcast Voice has the body of a voice close to the microphone, Trap Bounce lets the kick push the rest down. The better known or the more general one of each pair stayed as it was. Every changed preset was then played on all recordings of its kind, and is within 1 dB of the loudness of the input in the middle.

**Left as they are:** what is alike by nature. The targets of Kuri-Kalle and Maisteri differ in loudness only, the presets of Shhh! differ in where they look for the S, and one-shot sweeps are the same until they start. "Send: Crushed Parallel" is alike only on guitars.

**The stacks sound as they did.** Those that use a changed preset now carry the old settings themselves, and all 180 were compared bit for bit. Songs keep the settings they were saved with.

There is one commit per effect, so each can be taken back on its own. **To be heard by Eetu:** the clips `lookalikes-*-before-after.mp3`, and `percussion-shine-before-after.mp3` for a preset that made toms 9 dB quieter (its low cut was at 200 Hz, and is at 70 Hz now).

## D90: Most new stacks are for one drum (Eetu, 2026-12-23)
"My preference is to process hats, cymbals, snares, and kicks separately so I won't be utilizing many full drumkit stacks, but these are useful for loops." So 55 of the 60 stacks added after 1.0 are for one kind of drum, and the five for whole kits say Loop in their name. Eetu "really liked the Rock Drum Room Attitude stack": its pair of effects (a squashed room, then a garage) is now there for each kind of drum. The stacks of 1.0 are one per genre; the new ones are named after what they do. The menu header says "One drum" instead of "One drum, by genre".

## D91: A stack has to work on more than the loop it was made with (Eetu, 2026-12-23)
"We need to test the stacks more universally when there are more presets." `tools/reel/make_wide_loops.py` makes 79 loops from free recordings: acoustic and electronic kits, breaks, bongos, shakers, basses, guitars, keys, pads and voices. `afax_preset_check wide --wide` plays every stack on every loop of its kind, as loud as Set Level makes it, hot (peaks at -1 dBFS) and quiet (peaks at -18 dBFS). The limits are wider than for the loop a stack was made with, and a compressor may give a quiet sound more and a hot one less.

It found about 15 stacks of 1.0 that were too loud, too quiet or peaked on some material. They are corrected, and the level of each stack is now set by the middle of all recordings instead of one loop, while its own loop stays within 1.5 dB. Old projects keep the settings they were saved with. Two cases are left, both with very quiet input: "Percussion: Techno, Hypnotic Loop" stays 8 dB down on a shaker, because its filter opens with the sound, and "Ambient: Frozen Lake" loses 5.4 dB in mono on one pad. "FX: Old Radio in the Next Room" may change the level, because a radio has no lows.

## D100: Takakontti in the demo reel (Eetu, 2026-12-23)
(D81 to D99 are kept for work on other branches.) Eetu said yes to a new reel with all 18 effects, and the scenes he had approved stay as they were. They are the same to the last sample, except Löyly's, which has the softer crackle of 1.0 (D76).

**The scene** follows Löyly's piano, so the beat comes back there. It plays drums and a bass guitar with the lows turned down by 11 dB, the way a laptop plays them. On a loop that is already full, matching the loudness would take back most of what Boost adds, because the lift reaches over two octaves. Presence slides first, since it makes its overtones from the lows that go in, before Boost has touched them. Then Boost goes to 12 dB while Frequency goes down to 45 Hz: 8 dB more below 80 Hz at the same loudness. 15 dB would add only 1 dB of depth and push the drums back by 2 dB more.

**The bass guitar** is new, because the reel's own bass has nothing below 87 Hz. `tools/reel/make_recorded_loops.py` plays a written line with the fingered bass of Frank Wen's FluidR3 soundfont (MIT licence). Its samples start up to 50 ms before the string sounds, so every note is cut where it sounds and then placed on the beat.

**In the closing song** Takakontti plays on the drums. On that song's bass it changed next to nothing. On the drums the kick gets 5 dB deeper below 60 Hz, and the rest of the mix stays within 2.5 dB.

## D101: Every effect rests in silence, and nobody hears it (2026-12-25)
In a large project most tracks are silent most of the time. An effect that was alone in its ÄfÄX still took as much of the processor in silence as with music, 0.1 to 1.2 % of a core on the test machine, and in a chain nine of the 18 never rested (D74). Now every effect rests, alone or in a chain, once nothing has come in or gone out for five seconds, or for as long as its tail if that is longer. What goes out is measured before Bypass and Mix, so an echo that nobody hears behind them still dies away. A silent track then takes 0.01 to 0.1 % of a core, and a typical stack 0.08 % instead of 0.47 %.

**Nobody may hear that it rested.** By then all that an effect remembers of the sound has faded. What moves by itself goes on: sweeps, rotors, wow and flutter, random numbers, the steps of a sequence. It goes on in the same small steps as with music, because one large step is rounded differently. So when the music comes back, every sweep is where it would have been. The loudness meters of Kuri-Kalle and Maisteri go on as well: Compare plays the input as loud as the master by them, and a click on the figures starts them afresh.

**A resting effect gives silence, to the last bit.** Without the rest it would still give what is left in its filters, 140 dB or more below the music. Two effects choose by such a leftover from the effect before them when the music comes back: Peikko where it cuts, and Nakkimuki's Sub Note which half of the wave it starts with. So after a pause they may start with another wave than without the rest. Both choices are as good, and they were as much a matter of chance before.

**What wakes an effect** is a sound, also at its sidechain, a control that moves, another tempo, or another effect or preset. Then it stays awake for at least five seconds, so a control still gets to its new place smoothly. Nothing is saved up for that moment, or fifty tracks that come in on the same beat would all ask for their time at once.

**What stays awake:** an effect with Motion on, whatever hisses or sings by itself (tape and bucket-brigade noise, dither, a filter or an echo that feeds itself), Peikko while it holds a frozen sound, Maisteri while its reference track plays, and a compressor or limiter until it has let go completely.

**How it was checked.** All 1,484 presets, 18 defaults and 180 stacks played music, a pause and the music again, once with the rest and once without it, at 48 and 96 kHz. Most come back the same to the last bit; what differs is 119 dB below the music or less. Random sessions do the same while controls, tempo, song position and chains change in the pause, and a few of them run with every test. With music there is no difference to before, to the last bit.

## D102: Where nothing plays, nothing sounds (2026-12-25)
While round 6 was tested in silence, clicks came to light that nothing had gone in for. They are in 1.0 too, and they are fixed for old projects as well, because nobody wants a click back (as in D78).

**When playback or a bounce starts.** A distortion with a bias has a constant offset, and the filter that takes it off needs a moment to settle. Eleven presets of Räyhääjä, Löyly and Nakkimuki clicked by that, at -28 to -50 dB, and turning Räyhääjä's Bias in silence thumped at up to -9 dB. Now such a curve starts from where silence lies on it, and Räyhääjä's Fold and Suodatin's ladder take off exactly the offset that they have.

**When a part is switched on again.** Whatever stands still while it isn't used keeps the end of the last sound it heard: a filter, a lookahead, the half of an effect that works at twice the sample rate. Switched on again in silence, it let that sound out. The loudest was PaineKompura's Lookahead, at up to +12 dB. In 13 effects such a part now starts empty, or it goes on listening. What the old and the new setting both use goes on as before, so turning a list while music plays sounds as it did.

**What still sounds in silence** is what should: an echo or a tail that hasn't ended when it comes out from behind Bypass or Mix, a sound that Peikko holds, an echo that feeds itself, and Murskaaja's own Noise.

**How it was checked.** Every preset starts in silence, and the loudest gives -73 dB, the hiss of an underwater sound. Random sessions turn every control of an effect while music plays, wait until all of it has died away and turn it back. In 1,008 of them nothing came out louder than -65 dB, and that is the hiss that Väpättäjä's Studio 70s has by itself. Both tests run with all the others, the second one with a session for each effect. With music nothing has changed, except in the first moment after a start, where the clicks were, and Suodatin's ladder, by less than -80 dB.

## D103: On drums, Scatter keeps the beat (Eetu, 2026-12-25)
In Drums, Scatter plays another of the last ten hits in place of the one that comes. In 1.0 that could happen to any hit, so the kick on 1 and the snare on 2 went as well, and with them the beat. Eetu was asked whether the main kick and snare should stay in place, and said yes. Now only the hits in between are swapped. What comes in their place may still be a kick or a snare, at a softer level as before, so there is something new to hear between the beats.

**Which hits carry the beat** is decided 20 ms after each one, half of the time that Peikko is late by anyway. Such a hit has a body below 1.8 kHz, which a hi-hat doesn't have. And it is one of the strong ones of the last bar: within 5 dB of the loudest, or within 10 dB if its lows are about as strong as the strongest, because a kick is often softer than the snare. Hats, shakers and soft snares are in between.

**Where nearly every hit is a strong one**, as on congas or on a break with a kick on every eighth, nothing would be left to swap. There the hits on the host's beats stay, give or take a sixth of a beat, because drummers drift. Below 90 BPM a beat is an eighth.

**How it was checked.** With *Start Here: Drums, Loop in a New Order*, all 18 main hits in three bars of the Amen break stay in place, and with 1.0 it was 4 of 18. On a rock beat it is 15 of 15 instead of 11, and on a loose breakbeat 11 of 12 instead of 5. The one that moves there is a kick under the tail of another one, which Peikko doesn't hear as a hit of its own. Two tests play a two-step beat at 44.1, 48 and 96 kHz and congas at four tempos.

Projects, versions, presets and stacks from 1.0 keep their order of hits, to the last bit. The three factory presets with Scatter on drums have the new one, and no stack uses them. Along the way, a hit that is swapped in from more than 1.4 seconds ago gets the right level at 88.2 kHz and up, in new instances.

## D104: Peikko repeats the last bar, and Scatter keeps the rhythm (Eetu, 2026-12-26)
Eetu's notes on 1.1: Scatter "works somewhat, but only well in the drum presets. Tune it, and add presets with simple, predictable results, such as 'last bar repeat'". Scatter could never do that: it picks by chance, from 2 seconds back at most.

**Repeat** (`src/dsp/BarRepeat.h`) plays what came out exactly one beat, half bar, bar or two bars ago, so a beat 2 is always replaced by a beat 2. It comes after everything else in Peikko, for two reasons. What comes again is what was heard, with nothing left to chance. And Peikko is 40 ms late anyway, so an automation that a host sends a block early or late still lands on the beat: a switch within 60 ms before a beat waits for it. Each change is an 8 ms crossfade that is over a millisecond before the beat, so attacks stay whole.

**Left out: Scatter by whole notes.** An unfinished try on the branch `claude/project-thread-z09tg5` (`3470a9b`) has a control Scatter By that swaps whole 1/16, 1/8 or 1/4 notes. Its message says that pull request 25, this decision's, replaced it; why this part was left out isn't written down.

**Why not Murskaaja's Beat Glitch?** That one repeats the first slice of a window, at most 4 seconds, counts every bar as 4/4 and works on what comes in. Changing it would change old projects.

**A piece that goes round for ever** needs no more memory than its own length: meanwhile the memory records what comes out. Repeats of a phrase that are no longer than what they repeat leave the memory listening to the input, or bar 4 would play bar 2's repeat.

**The song's place.** `ProcessContext` now has a `dsp::Meter`: the length of a bar and a beat, where the bars begin, and whether the song plays. In 6/8 a beat is a dotted quarter, and half a bar is always whole beats. FL's own format gets the time signature, too.
- When the song stops, the repeat ends; when it starts, nothing from before comes again. With Until Off on from the start, one round plays first.
- A jump by whole bars keeps going, any other jump starts afresh. A short loop in the host counts on, or bar 4 of 4 would never come while somebody works on a one-bar pattern.
- A bar in which nothing played doesn't take the place of one in which something does, so a singer's entry is never muted.
- Hosts that report their place in rough steps are followed gently.

**Memory:** 8.2 seconds, two bars at 60 BPM. Where that isn't enough, the next shorter length plays, and the status line says which. It is always there, because a switch in an automation needs the bar before it. Peikko takes 6.4 MB instead of 3.3 at 48 kHz, and no more processor time to speak of (0.51 % of a core instead of 0.50).

**Scatter's presets.** Measured on the stand-in loops: how much of the rhythm of a sound (the rises of its level) is left. In Texture it is 85 to 97 % at Scatter 15, 50 to 71 % at 25, and next to nothing at 50, except on pads. In Voice it is about 80 % at 50 and 22 to 46 % at 85. So eight presets for voices, synths, strings and chords went down to at most 30 in Texture and 52 in Voice, or 40 for *Glitter Above the Clouds*, which lies beside the sound itself. The two ambient clouds stay as they were, because washing the rhythm away is their job, and so do the two presets that stacks use. The control itself is unchanged.

**How it was checked.** Projects from 1.1 keep their sound: with Repeat off, the default and 71 presets of Peikko gave the same samples as 1.1, bit for bit, on two loops. `tests/RepeatTests.cpp` follows every sample from input to output at 61 to 174 BPM, 44.1 to 96 kHz, in six time signatures, down to 10 BPM, through jumps, loops, stops and tempo changes.

## D110: One stack for a whole kit on one track, per genre (Eetu, 2026-12-26)
(D105 to D109 are kept for work on other branches.) "Single-channel drum stacks for a whole kit on one track. One for cinematic is a must." They are called "Drums: genre, Whole Kit", like the genre stacks for single drums: cinematic first, then the same 12 genres that single drums have.

**The cinematic one** has six effects: an equalizer that clears the boxy range, a gentle multiband compressor, Nakkimuki, Takakontti at 45 Hz, a 4.5-second hall from Kaivo and a limiter. The reverb ducks under the hits, so a fast tom roll stays readable and the tail comes up in the gaps. Nakkimuki's Mono Bass is off, so wide booms stay wide.

**A metallic sound, twice (Eetu, 2026-12-26).** On the first clip: "a little bit of a metallic wobble in the beginning of some hits". On the second: "think the metallic sound is part of the kit itself". That was right: the test loop had a metal impact that rings at 1.2 kHz, and it is swapped for a tom and a kick. Looking for it also showed that Kaivo's Arena gives a few separate echoes in its first 100 ms, which beat against single hits: on clean toms and snares the level above 400 Hz ripples by up to 2.1 dB, against 1.0 to 1.4 dB dry. With the Hall, Early/Late at 100 % and full Diffusion it is 1.2 to 1.3 dB, so all the whole-kit stacks use a tail like that. Kaivo itself and the presets and stacks from before are as they were. Eetu passed the 12 genre stacks by ear.

**What they are tested on:** no loop had film drums, so `make_drum_loops.py` and `make_wide_loops.py` now make four, and a live and a machine kit on one track. `afax_preset_check in.wav --play out.wav "<stack>"` plays a whole recording through one stack, for clips; `5=off` leaves out its fifth effect, to find out which effect does what.

## D111: Stacks for NiilBongo's multitrack kits (Eetu, 2026-12-26)
**Changed since: NiilBongo has 31 kits now. The six that came after these 25 have no stacks (open question Q2 in `docs/STATUS.md`).**

"More stacks, including ones for NiilBongo's multitrack kits." From 1.1.0 NiilBongo can play every kit on eight mixer tracks. Each kit gets one stack per track, named after both: "Drums: NiilBongo House 1, Kicks and Subs" is for track +1. That makes 196 for the 25 kits, because Breakbeat, Pop Rock, GM Acoustic and Metal have nothing on track 8. They have a menu of their own under Stacks, kit by kit in the order of the tracks, or they would bury the other drum stacks. House came first; Eetu heard it ("good starting point, let's do the other kits as well"), and it then moved to NiilBongo's final track order. The names and numbers of the tracks are in NiilBongo's `engine/Tracks.h`, which says they stay as they are once released.

**One room for each kit.** A multitrack kit opens dry, so its stacks share one Kaivo room (with the dense start of D110 and never the Arena) in different amounts: none or next to none on most kicks, little on the hats, most on claps, toms and effects. The colour follows the genre: the machine kits are punchy, Lo-fi Chill and Hip-Hop are sampled and taped, Jazz is barely touched, Synthwave has gated snares and toms, and the cinematic and orchestral kits are in a hall.

**Set on the real kits.** All 25 were rendered from NiilBongo's own source as multitrack kits, 12 bars with every pad playing, each track on its own output. Almost every stack is as loud as its dry track within 1 dB (the largest difference is 1.5 dB), and a whole kit through its stacks within 0.5 dB, so the balance of the kit stays. The recipes and the program that writes them into `StackPresets.cpp` are in the project's files (`afax/stacking/niilbongo-all-kits`).

## D112: Viritys corrects the pitch in real time (Eetu, 2026-12-27)
**Changed by D117, D123 and D124: the shortest note is a control, slides pass as they were sung, notes of the key are preferred, and Find Key compares another way and can say that it isn't sure.**

"Real time pitch-correction inspired by autotune and melodyne, where we can also produce the mumble rap autotune sound." It is the 19th effect. Eetu chose the name, Finnish for tuning and for souping up a moped, and the look, a tuned moped whose speedometer shows the note. The moped has no maker's name or badge.

**Why not a mode of Peikko.** Peikko moves everything by a distance; Viritys has to know which note was meant. It needs a key, a scale, a speed and nothing about drums or chords.

**How it works** (`src/dsp/Tuner.h`). The voice is cut into its single waves with the marks that Peikko uses, and the waves are laid out again at the distance of the wanted note. The waves themselves aren't stretched, so the singer keeps their size, and Formant changes only that. Where there is no note, or nothing to correct, the waves go back to exactly where they were. The marks move a little to find the best place to cut, which put held notes up to 17 cents off; that is now measured and taken out again, and held notes are within about a cent.

**Which note** (Eetu, 2026-12-27, after the first clips). "Instead of doing rapid variations between notes when one sustained note is being attempted by the source, either select one note that best matches, if we detect attempt at vibrato, incur that. that mumble rap-like rapid cacophony should also be possible, but toggleable." Then, about the second clips: "there are still some quick jumps there, let's aim to get rid of most of them." So it looks 0.2 seconds ahead and finds the row of notes that explains the melody best, where every new note costs something. No note is shorter than 0.16 seconds, except at the end of a word. A slide past other notes, a drift, a note that is hit too high at first: none of them is a new note. Even swings, 3 to 11 of them in a second, are a vibrato: it tunes the middle of them, and the vibrato comes through as it was sung, also at Speed 0. On 25 takes of ten singers, no loud note is shorter than a tenth of a second.

**Flutter** brings the rapid jumping back. It is off, and on in the presets for mumble rap. Trills sets how easily it jumps.

**Late by 200 ms, or 10 with Live.** What a singer means shows only a moment later. While a song plays, the DAW evens it out; for singing through it there is Live, which holds its notes less well.

**Presets never set a key.** The key belongs to the song. Key, Scale, A4, My Notes and Live stay as they are when a factory preset is loaded. Your own presets and "Default" set everything.

**Find Key** counts how long each of the twelve notes is sung and compares that with how major and minor songs use theirs. It may take a key for its relative, which has the same notes, so nothing is tuned differently.

**What it can't do.** Melodyne lets you draw single notes after the recording. An effect that hears the song as it plays can't, so Viritys doesn't try.

## D113: Mumble is a mouth, not a filter (2026-12-27)
The sound that Eetu asked for is hard tuning on a voice that hardly opens its mouth. Hard tuning alone sounds like pop. Mumble adds the rest in one control: each wave is mixed with the ones just before it, so vowels run into each other; the highs step back; S sounds and breath get quieter; and soft words come up while loud ones go down. The end of a word still fades, because lifting it as well brought up the noise of the room.

## D114: Demo reel v15 has Viritys (2026-12-28)
A scene of its own at 1:50, and the voice of the closing song. Every other scene is v14's. The singer is from VocalSet (CC BY 4.0), bent out of tune on purpose, and the screen says so. A new kind of picture draws the sung note before and after, measured from the scene's own sound. It never went into `release-assets/`: v16 took its place.

## D115: Demo reel v16 shows the stacks (2026-12-28)
Eetu: "we need stacks in the demo reel", "let's use the niilbongo multikits", "quick cuts to each channel", "and then on off for the whole stack". Two scenes before the closing song: *Hip-Hop: Mumble Rap, Lost in the Haze* comes on one effect per bar on the reel's singer, and NiilBongo's Synthwave kit plays on eight tracks, each through its own ready-made stack. The kit goes in at the level NiilBongo gives it, because its stacks were set at that level; a track that plays alone is turned up or down after its stack, dry and wet alike, and the whole kit gets one level for all eight stacks. The two existing plugins in a row (Kaikuu into Kaivo) stay as they were. Approved by Eetu on 2026-12-28 (card "Approve the new demo reel with stacks and publish 1.3?").

## D116: Ten everyday stacks for vocals (Eetu, 2026-12-28)
"Let's create a few more vocal stacks, ones that are generally useful, some of the presets are extreme like the monster in a cavern and whole chorus." The older ones stay as they are. The new ones do ordinary jobs, are all called "Vocal: ..." so that they stand together in the menu, and none of them tunes the voice: Everyday Lead; Dry and Close, No Reverb; Natural, in a Small Room; Bright and Airy; Warm Tape and Slapback; Ballad, Long but Clear; Wide Lead, Still Centered; Over Loud Guitars; Harmonies, Smooth Together; Harsh Recording, Made Kinder.

**Set on real voices:** nine sung and four spoken takes from VocalSet, plus the test loop. At a normal level each is as loud as its dry voice in the middle of the takes, and never more than 5 dB off on a single one. The first round was too dull: with the presets' own thresholds the de-esser also turned down vowels, by about 3 dB above 5 kHz, so *Bright and Airy* wasn't bright. These stacks give Shhh! a higher threshold and a smaller range; now only the S sounds go down.

**"Subtle EQ and room tuning, maybe delay and chorus. Not formant or pitch changes" (Eetu, later that evening).** So the saturation went out, except for a light tape in the stack that is named after it; every compressor is a gentle leveler; the double in *Wide Lead* became a quiet chorus; and *Over Loud Guitars* lost its second compressor. A held vowel through each stack keeps its pitch within 2 cents and its formants where they were (dry, the same measurement moves by 1.2 cents).

## D117: Viritys keeps its calm with a rough voice (Eetu, 2026-12-28)
**Changed by D123 and D124: they add the hard rule against short notes and search the settings of `WaveMarks` anew. The rest holds.**

Eetu sang into 1.3: "there are still a lot of artifacts and sudden jumps with bad vocals I recorded", and wants them "smoothed out without any jumps". The recordings are Eetu's own and stay out of the repository. 1.3 had only been measured on trained singers. On the four takes it was an octave off for 3 % of the time, and at Speed 10 it made 62 jumps in the pitch that nobody sang; now it is 0.1 % and 21, and what is left is mostly sung.

**Wrong octaves.** A rough voice repeats after half a wave or after two waves almost as well as after one. `WaveMarks` used to decide on the spot. Now it keeps several ways to hear every moment and takes the way through all of them that jumps the least (`setLooksBack`), and corrects the last moments when that changes. Only Viritys uses it, so Peikko sounds as before. With a Speed above 0 every short mistake used to throw the voice an octave away for a moment, which was probably most of the artifacts.

**Slides glide.** A note was held until the voice was nearer to the next one, so a scoop of eight semitones came out as two or three steps. Now a long, fast slide passes as it was sung. Everything else is held to its note, however far off it is (D123); in Live, where nobody knows what comes next, by 1.6 semitones at most (more where the scale has larger gaps). A slip of a tenth of a second that comes back, as at a B or a G, is still held flat.

**From note to note it takes a moment**: six times Speed, at most a tenth of a second, around the moment when the voice changes. At Speed 0 it is still a step, because that is the sound of hard tuning.

**A wobble isn't a vibrato.** A vibrato now needs three even swings in a row, and comes through at up to half a semitone each way. A wider one is narrowed to that.

**Single waves** that are more than 0.15 semitones off the ones around them are put right at once, whatever Speed says; they are what makes a voice sound torn. **The harmonies** follow what the first voice did at the same place, not what it does by the time they sing.

Projects made with 1.3 sound smoother with the same settings. There is no switch for the old way: it was a fault, and 1.3 was a day old.

## D118: PaineKompura models six studio classics (Eetu, 2026-12-29)
Number 1 of the vintage gear suggestions. The five characters from before are one engine with different numbers, and a blind listener wouldn't name the unit. The six new ones have an engine of their own (`src/dsp/ClassicCompressors.h`) and stand at the end of the Character list, without makers' names: Tube Opto, All Buttons, Tube Bus, Diode Bridge, Console Bus and Talkback Smash.

**How they let go.** The reduction lives in up to three stores that leak at their own speeds, like the capacitors of a release circuit. What the quick one loses while the sound stays loud is filled up again, a little of it into the slow ones. So a single hit is forgotten quickly and a chorus slowly, and nothing has to decide which is which. The opto cell also remembers how hard it has worked in the last seconds.

**What is measured** (`tests/ClassicCompressorTests.cpp`), against what is published:

| Model | Published | Here |
|---|---|---|
| Tube Opto | 10 ms attack, half back in 60 ms, the rest in 1 to 15 s | the same |
| All Buttons | 12:1 to 20:1, attack 20 to 800 us, release 50 to 1100 ms, a lag on the first hit | 16:1, and about 5 dB too much reduction right after the hit |
| Tube Bus | 1:1 rising to 20:1, six time settings | the same |
| Diode Bridge | ratios 1.5 to 6, full 5 to 10 dB above the threshold, attack 3 ms, release 100 to 1500 ms or 40 to 800 ms by itself | the same |
| Console Bus | six attacks, four releases and Auto, ratios 2, 4 and 10 | the same |

**What is judgment,** because no figures were found: everything about Talkback Smash except that it is fixed, fast and hard; the two speeds of the Console Bus's Auto; how far All Buttons overshoots; and how much color each model adds. Nobody here owns the hardware, so Eetu's ears decide.

**Color.** Tube Opto has mostly the second harmonic, the tube pairs of Tube Bus and the diode bridge the third, and the last two have iron that thickens lows first. All Buttons and Talkback Smash get dirtier with the reduction. The dirt of those two follows Threshold, because the originals were driven by their input.

**Old projects** keep their sound: the default and all 74 presets of PaineKompura from before and all stacks give the same samples as 1.3.0, bit for bit. `GrownChoice` can now add more choices than there are gaps between the old ones, so old automation of Character stays where it was.

**Processor time:** 0.35 to 0.5 % of a core, against 0.15 to 0.3 % for the older characters.

## D119: Controls that a model doesn't have step aside (2026-12-29)
The originals had few controls. A knob that does nothing would be a lie, so it is left out in Simple and faint in Advanced, where everything keeps its place. A knob between two fixed positions keeps standing where it was put, and the bead on its ring shows the position in use. Tube Time appears only with Tube Bus. Mid/Side works with every character and is off by default.

## D120: Tuiske, vocal air (Eetu, 2026-12-29)
The vintage gear research proposed "Avanto (Vocal Air)", after the engineers of the 1970s who ran voices through the encoding half of a tape noise reduction system. Eetu: "Instead of Avanto; Tuiske, blizzard theme." It is the 20th effect. The maker of the original isn't named in the plugin.

**How it works** (`src/effects/Tuiske.h`). As in the original, the sound itself is never turned up or down. A copy of each band is added to it, and the copy stops growing once its band is louder than Reach: `copy = band × most / (1 + level / Reach)`. A breath can come up by 15 dB while a shout gets less than 1 dB, and since only the small copy is ever moved, there is next to no distortion. The bands overlap above 9 kHz, also as in the original, so Air and Presence add up. The filters lie between a plain high-pass and a shelf (`s² + 0.7 s`): a high-pass added to its own sound would dig a hole below its corner.

**More than a copy.**
- **S Guard.** An S and a breath are both bright; only the S is loud. On twelve voices from VocalSet at Air 60 and Presence 20, breaths come up by about 7 dB above 9 kHz and S sounds by 2 to 3, against 3.5 to 5 without the guard. It only holds back the lift. Turning an S down is Shhh!'s job.
- **Follow Level.** Reach and Hiss Floor count from how loud the track usually is, an average over the last three seconds of playing without the pauses. Without it, every recording level would need a preset of its own.
- **Hiss Floor.** What is quieter than that is the noise of the room, and stays down.
- **Crush** is one band, pressed from both sides towards the usual level. The first wave of a hit after a pause is held at a ceiling, or a kick would come through 6 dB over full scale.

No latency, no oversampling, 0.2 % of a core (0.5 % with Crush).

## D121: The windsock (2026-12-29)
A blizzard is white on white, so the plate is the color of ice and the one strong thing on it is a red and white windsock. It fills with what is added at the top right now, and the snow flies as hard as that: on an S both drop for a moment. Nothing moves in silence. The drift on the ground is Crush. Bypassed, the sky is clear and the sock hangs.

## D122: Presets and stacks for Tuiske (2026-12-29)
35 presets: 9 starting points, 13 for voices, and 13 for guitars, piano, strings, cymbals, rooms and whole songs. Three stacks: *Vocal: Expensive Air, Small Plate*, *Vocal: Whispered in Your Ear* and *Vocal: Ethereal, Lost in the Blizzard*. The everyday stacks of D116 stay as Eetu approved them.

## D123: Shortest Note, a hard rule against jumps (Eetu, 2026-12-29)
Eetu heard D117's first version: "improved, the goal is no artifact jumps or stutters at all, we can maybe do it as a hard rule on a slider, forbid jumps shorter than a given value", and "Let's go at least 32nd notes there, as some talented singers can do very rapid runs".

**The control** goes from 30 to 400 ms and starts at 160, which was the fixed limit before. No note inside a word is shorter than 85 % of it, because singers aren't machines. At 60 ms, 32nd-note runs at 120 BPM come through, the turn at the top included; only an even back and forth counts as a vibrato then. A new word more than 2.5 semitones away may start sooner. With Flutter on the rule is off: rapid jumps are what that switch is for. It is in milliseconds, not in note lengths, because a voice slips just as long at every tempo.

**The stutters** weren't notes at all, so the rule alone would not have caught them. The four takes had 272: gaps of a few milliseconds in the tuning, scraps of a note, and short leaps, most of them at the edges of words. `WaveMarks::tidyUp` now looks at the pitch as pieces and keeps the row of them that explains the most with the fewest new beginnings. A hole of up to 40 ms in a word is filled, unless it is a consonant; a piece shorter than that which belongs to nothing is left untuned. The last wave of a word used to get a made-up length, which was a wrong note of 5 ms at the end of every word. About 30 are left.

**Speed starts sooner.** With 200 ms of warning, the pull begins up to 30 ms before the voice moves, so it is there in time instead of lagging behind and swinging past. It never reaches over a break in the voice. Below 100 ms, a word also begins on its note instead of being pulled there.

**Presets:** *Fix: Rough Take, No Jumps* is new, and *R&B: Runs Stay Fast, Notes Land* now lets fast runs through.

## D124: Viritys prefers the notes of the key, and hears better (Eetu, 2026-12-29)
Eetu: "One thing I am thinking of is if a key is selected, autodisabling discordant notes for the key", then "maybe the default should be highly prefer a note within the key, especially if it is the second most confident detected note". And: "Let's work on the detection algorithm overnight as well. Let's make it as accurate and resource efficient when detecting as possible."

**Choosing a key takes effect at once.** Before, Key did nothing while Scale was Chromatic, and nothing said so. Now the menu says Any there, and picking a key sets Scale to Major or Minor, whichever fits what has been sung. The twelve note switches always show what is allowed, and a click on one, or on a note of the speedometer, makes the notes your own. All of that happens in the menus: a parameter that a project automates still does only what it always did.

**A strong preference, not a ban.** The best note of the key wins over a better one outside it. A note outside gets through only where it stands still for an eighth of a second within 15 cents of its pitch, and the singer has been within 23 cents of some note lately (25 is what chance would give). On 74 songs sung by ordinary people (Tararira) that lets about 30 % of the time on real outside notes through, and puts 1.2 % of the rest of the time on a wrong one. A looser rule lets more of both through. **Strict Key** in Advanced never leaves the key. Live, Flutter and My Notes are always strict: Live can't wait an eighth of a second, and who picked the notes by hand meant it. Projects and presets saved before this open with Strict Key on, which is what they were made with.

**Find Key** now compares the whole spread of the pitch, in quarters of a semitone, with how much music in each key uses each note (Albrecht and Shanahan 2013), instead of twelve sums with Krumhansl's profile. The right notes come out on 70 % of those songs instead of 54 %. It says "Not sure yet" until one key fits clearly better than the next; before, it set a wrong key with the same confidence as a right one.

**Hearing.** The settings of `WaveMarks` for a rough voice were chosen by hand in D117. They are now searched against sung recordings whose pitch is known (vocadito, also made rough, bright, pressed and noisy, and synthetic voices), on one half of them and checked on the other, together with Eetu's takes. The biggest gain is a comparison over at least 10 ms instead of 4. The pitch is right within half a semitone for 97.0 % of the time instead of 96.1 %, an octave off for 0.2 % instead of 0.8 %, and breath is taken for a note less often. After a short break, a note no longer holds on when the voice comes back somewhere else.

**Four faults behind the jumps that were left,** each with a test of its own. A breath that ran into a word without a gap kept its low note for a tenth of a second: from one moment to the next nobody gets that far, so it is another word. A creaking voice repeats after two waves instead of one, which is the same note an octave lower: the tuning dived by five semitones for 25 ms on the way there, and now doesn't move. A very rough voice seemed to be on its way somewhere all the time, so its pitch counted for nothing and the note before could stay for half a second. And at the end of a word the tuning let go for a moment when the voice fell by more than seven semitones.

**Lighter.** Viritys needs 38 % less of the processor: the way through the notes is worked out four at a time and every other time, the filters before the search run only as often as it looks, and grains at their own speed skip the interpolation. Except for those filters the sound is the same to -130 dB.

**What was tried and left out:** cheaper note changes (0.4 % more right notes, but more back and forth on Eetu's takes); a prior for the steps of the scale or for small steps in the melody; following the singer's own tuning; looking ahead only every third or fourth time (bad in Live). With the start of every note known in advance, 200 ms of warning gives 92 to 95 % right notes against 88 % now: most of what is left is in the singing.

**What got worse:** in Live with Shortest Note at 60 ms, runs of half steps faster than 100 ms a note come through less often, because of the longer comparison. A creaking spot in one of Eetu's takes is now taken for the note an octave lower. That is how it repeats, and the tuning is the same either way. Projects from 1.3 may choose another note here and there.

## D125: Portsari is a gate that knows whom to let in (Eetu, 2026-12-29)
From the research into vintage studio gear: "Portsari sounds good." It is a gate with a bouncer at the door of a disco. *Portsari* is Finnish for a bouncer.

**The bouncer's clothes** are Eetu's: black pants, a black polo and a small yellow tag on the left breast, a tight fit, and gloves and a palm held up while the door is shut. The tag should read JÄRJESTYKSENVALVOJA, but at the size of the picture nineteen letters are a gray line, so it says JV, as Eetu allowed.

**It listens to a filtered copy.** What gets the door open is filtered; what goes through it isn't. Listen For names the usual cases (Kick, Snare, Toms, Hi-Hat, Vocal, Guitar) instead of two frequencies, and Low Limit and High Limit narrow it further. That is what keeps a hi-hat from opening a snare mic.

**It measures the highest peak of the last few milliseconds, not an average.** The first version followed the wave with a falling curve, and a low note made the gate flutter in time with its own waves. The window is as long as half a wave of the lowest sound that is heard, so a steady note gives a steady level. After a pause the window starts again with the sound; without that, an effect that had rested shut up to 6 ms earlier or later than one that hadn't.

**Three modes, one door.** Gate, Duck (the door shuts when something loud comes) and Expand (it opens bit by bit). PaineKompura still ducks like a compressor, by how loud the key is. Duck here always goes down by Range, however loud the key.

**The sidechain** opens the door for another track: a sub under a kick, or a pad chopped by a hi-hat. With no key routed in, everybody gets in and the status line says so, because a silent track looks like a fault.

**A graph of its own.** The graph that shows a compressor's reduction shows a gate's guests: the level is colored while the door is open.

## D126: Find Threshold tries every threshold at once (2026-12-29)
A gate has one number that no preset can know: how loud your track is. Find Threshold runs 71 small gates side by side, one for each dB, and counts how often each opens. Between the hits and the bleed there is a stretch where the count stays the same, and the line goes there, a little below the middle so that softer hits get in too. It needs 3 seconds of sound, and up to 10 when there is little to count. Then it switches itself off, like Find Key.

If two seconds of sound go by and nobody gets in, the status line says so and names Find Threshold.

The preset check has 44 presets on 82 recordings at three levels. A track that peaks at -18 dBFS doesn't open a gate that was set for a normal one, so the check doesn't count that against a gate.

## D127: Soft Tail shuts the highs first (2026-12-29)
A drum that is cut off sounds cut off because its highs stop. Turned down, a real drum loses them first and its body rings on. So Soft Tail splits the sound at 500 Hz while the door shuts, and lets the part above fall up to six times as fast. While the door is open the two halves add up to exactly the sound that came in.

## D130: Hall 1978 in Kaivo (Eetu, 2026-12-29)
Number 4 of the vintage gear suggestions: the first digital halls of the late 1970s. (The numbers from D117 on that are missing here are in pull requests that were open at the same time.) It is the sixth choice in Space, without a maker's name, and has a network of its own, `src/dsp/OldHall.h`. The pre-delay, reflections, diffusers, Bloom, Shimmer, Echo In, Tail Shape, Duck and Freeze around it are the same for every space.

**What is published** about the original, and used here: separate decay for lows and mids with a movable crossover; delays that move all the time, called chorus by its makers; 12-bit converters whose gain moves in steps; a bandwidth of 8 to 10 kHz; about a second of memory; and moving delays that jump in small steps, which leaves a halo of noise. **What is judgment:** the layout and lengths of the loop, how fast and how far it wanders, how loud the halo is, and how low and high Grain goes. The original's own algorithm isn't published, and nobody here owns one, so Eetu's ears decide.

**Measured** at 48 kHz, on a hit or a 440 Hz tone, Hall against Hall 1978 with the same settings:

| | Hall | Hall 1978 |
|---|---|---|
| Fade time at 1 kHz with Decay at 2.2 s | 2.1 s | 2.3 s |
| Fade time at 4 kHz | 1.4 s | 2.0 s |
| Loudest resonances above the average, late in the tail | 16 dB | 11 dB |
| How wide a held note has become | 5 cents | 16 cents |
| Noise around that note | -54 dB | -35 dB, and -52 dB with Grain at 0 |
| Processor time of one core | 0.4 % | 0.5 % |

**Highs that last.** Eetu likes long, ethereal reverbs with little damping. A trip round this loop is long and passes Tone once in each quarter, so the highs live longer than in Hall. The long presets keep Grain at 20 to 35 %, which leaves the highs open up to 12 to 15 kHz.

**Grain only exists here,** so it is left out in Simple and faint in Advanced with the other spaces (`usesControl()`, which came with the PaineKompura models). **Bass Below** works in every space and stands at the 250 Hz where it was fixed before.

**Old projects** keep their sound: the default and all older presets of Kaivo and all stacks give the same samples as before, bit for bit.

## D135: Murskaaja gets the 45-to-33 trick (Eetu, 2026-12-29)
Number 9 of the vintage gear suggestions. Producers played a 33 rpm record at 45 into a 12-bit drum sampler to save memory, and tuned it back down on the machine. It is one switch, **45 to 33**, next to Model and off by default. (D116 to D134 are used or kept for work on other branches.)

**What it does.** The machine runs at one rate. A record that spins 1.35 times too fast (45 against 33 1/3) gets 1.35 times fewer samples for the same music: 19.3 kHz instead of 26.04. To get the pitch back, the machine plays some samples twice. So there are two clocks here: one stores a new value, the slower one, and one plays what was stored last. The filter in front of the converter moves down by the same factor, and the output filter stays where it was, so the grit of the repeats gets through. Nothing is shifted in pitch and nothing gets late.

**How rough it is.** A 1 kHz tone through the Sampler at 26.04 kHz has 14 dB more grit at 48 kHz than without the switch, and 11 dB more at 44.1, where the old sampler is a bit rougher by itself. With the switch the grit is within 0.6 dB from 44.1 to 192 kHz. The two clocks alone, without filters, are within about 2 dB of an ideal machine computed at 20 times the rate, so nothing finer is needed. An 11 kHz tone falls by about 9 dB.

**What is left out.** The machine could be tuned only in fixed steps, so real records came back slightly off pitch. An effect must stay in tune with the song. It works with every Model, because there is no reason to forbid it.

**Old projects** keep their sound: the default and all 70 older presets of Murskaaja (44.1, 48 and 96 kHz) and all stacks give the same samples as main, bit for bit. Twelve presets are new. Nobody has compared it with the real machine. `tests/SpeedTrickTests.cpp` checks the clocks, the pitch, the tempo, the grit and that no old sound comes back.

## D150: Piu-Pau gets a lamp (Eetu, 2026-12-29)
Number 10 of the vintage gear suggestions: the phaser of the late sixties with a light bulb between four light-sensitive resistors. It is a new choice at the end of Style, called Lamp, without a maker's name, with its own engine in `src/dsp/LampPhaser.h`. (D117 to D149 are used or kept for work on other branches.)

**What is published:** the four phase capacitors (15 nF, 220 nF, 470 pF, 4.7 nF) and how much each stage passes below and above its place, both measured on a real unit in a paper from DAFx 2019 ("Digital Grey Box Model of the Uni-Vibe Effects Pedal", table 1). The 1 uF coupling and the 4.7 kilohm resistors are from a published list of parts. `tests/LampTests.cpp` checks the sound against the circuit on paper, within 0.3 dB.

**What is judgment:** the paper stored the resistance of its unit as a table that isn't published. Here the bulb is a small calculation instead: a wire that is heated by the current and loses its heat the faster the hotter it is, and resistors that recover slowly in the dark. That gives the uneven sweep, and a smaller one at high speed, without drawing a curve. The two time constants (20 ms each) and the range of the resistors were set so that full Depth covers about what builders have measured. Nobody has compared it with real hardware. The soft clipping is that of the Vintage style, not the paper's.

**Beyond the original:** Feedback, Follow, Sync, a second bulb for the right side (Stereo Phase), and Center, where 800 Hz is the original. Stages and Sharp have nothing to do in Lamp and step aside (D119).

**Vibrato** is the other half of the original's switch: only the moving sound, without the dry one. It is a new control, off by default, and works in every style.

**Old projects** keep their sound: the default, all older presets of Piu-Pau (44.1 and 96 kHz) and all 403 stacks give the same samples as main, bit for bit. Automation of Style stays where it was (`GrownChoice`).

**Processor time:** about 0.6 % of a core, the same as the four-stage Vintage style.

## D151: Kaikuu gets two machines with a motor (Eetu, 2026-12-29)
Number 6 of the vintage gear suggestions: a tape echo with three heads and a drum echo with four. They are new choices at the end of Mode, without makers' names, with an engine of their own (`src/dsp/EchoMachine.h`) and two new controls, Heads and Motor. (D116 to D129 are used or kept for work on other branches.)

**The motor is the point.** The older Tape glides its delay time when Repitch is on. Here the delay of a head is the time in which the motor has moved the tape by the distance to that head. So all heads bend together, a sound recorded at the old speed keeps bending until it has passed the last head, and wow adds up along the way. Once the motor runs evenly, every head is at its exact place again.

**What is published, and what is here:**

| | Published | Here |
|---|---|---|
| Tape heads | 69 to 177, 131 to 337 and 189 to 489 ms, together | 36.3, 69.1 and 100 % of the echo time |
| Tape combinations | seven different ones on the switch | all seven |
| Drum heads | a 16th, an eighth, a dotted eighth and a quarter | exact quarters of the echo time |
| Drum combinations | twelve on the switch | all fifteen |
| Drum against tape | built to have less wow and flutter | 35 % of the tape's |

Echo time goes from 1 ms to 4 s, which no machine did. The spring reverb of the tape echo is left out (patent, see the suggestions), and so is its hiss.

**What is judgment,** because no figures were found or no unit was at hand: how fast the motor is (so it is a control), the saturation of tape and tubes, how much duller a slow machine gets, the small bass lift of the heads, and a third of the wobble for the drum.

**Heads never change how long or how loud.** All heads that play share the loop, so it can't grow below 100 % Feedback, and what you hear is made up again. Feedback says what is left after a whole way to the last head: a near head goes round more often and keeps more each time. Above 100 % the loop gets a stronger push than in the other modes, because heads at uneven distances rarely agree on a tone, and at 106 % nothing sang.

**Old projects** keep their sound: the default, all older presets of Kaikuu (44.1, 48 and 96 kHz) and all stacks give the same samples as main, bit for bit. Automation of Mode stays where it was (`GrownChoice`).

**Processor time:** about 0.9 % of a core, against 0.6 % for the older modes. `tests/EchoMachineTests.cpp` checks places, pitch, motor, loudness, length, singing, Freeze, clicks and rest.

## D160: Hanuri moves the pitch inside the echo (Eetu's pick, 2026-12-29)
Number 5 of the vintage gear suggestions: the first digital box that moved a pitch, from the mid 1970s. *Hanuri* is Finnish slang for an accordion. The name and the look are Claude's proposal.

**Why a new effect,** when Peikko shifts, Monistaja widens and Kaikuu has an octave: none of them has the shift inside a short echo, which is where the falling snare comes from, and none of them widens without moving. That is the first knob: Detune, left up and right down. Shift in Kaikuu adds a fifth or an octave to long echoes; here any half step works from 0 ms.

**The loop:** what comes in, plus Feedback, goes through Low Cut, Tone and Age into the memory. The heads that read it run faster or slower, so every round moves the pitch once more. With Climb off, a second pair of heads at the plain speed feeds the loop, and every echo keeps the same distance.

**The middle stays in the middle.** Without Detune and Right Later both sides jump at the same moment, or a stereo track would lose its center.

**As loud as before.** The dry sound gives way as Voices comes up, so A/B is fair. Kill Dry leaves only the voices.

**Above 100 % Feedback** a limiter in the loop keeps it at -3 dBFS or below. It turns the loop down as a whole, so it doesn't distort.

## D161: Clean on purpose, dirty by choice (2026-12-29)
A head that reads at another speed runs away from its place and has to jump back. The first box jumped wherever it was, with a click. `src/dsp/Splicer.h` looks for the place that fits best (it compares 10 ms of sound, shape and level) and fades over in 10 ms. In pauses it goes back to its place unheard. On single notes at Age 0 what is left beside the note is 80 dB down or more, and the pitch is right within half a cent, except far down in the bass.

**No latency:** the place to jump to is always in the past, so nothing has to wait. The price is that the delay moves by up to Splice while the pitch is changed.

**Age** gives the faults back, step by step: the search gets worse and the fade shorter, the clock wanders by up to ten cents or so, the top falls to about 9 kHz and grain follows the sound. These amounts are judgment. No original was at hand to compare with.

## D162: The dance pavilion (2026-12-29)
A summer dance by a lake. The bellows, the buttons and the lamps show real values: how far the pitch is moved, which interval, and how many echoes are above -36 dB. The graph shows each echo in time and pitch, because that is what Pitch and Feedback do together, and no other effect draws it.

## D163: Presets and stacks for Hanuri (2026-12-29)
47 presets and three stacks. No maker or model is named. All presets stay within the limits on 80 recordings at three levels.

## D165: Majakka is a tremolo of four kinds (Eetu, 2026-12-29)
Number 7 of the vintage gear suggestions ("Then follow up with the rest"). The name and the lighthouse were suggested by Claude. No effect was a tremolo before: Motion can move a level in time, but it can't split lows from highs or go from side to side. No maker is named in the plugin.

| | What is known of the originals | Here |
|---|---|---|
| Harmonic | A low-pass and a high-pass go to two tubes whose bias moves in opposite directions. Where they cross, their phases differ, and a notch moves up and fades ([Premier Guitar on the 1959 to 1963 amplifiers](https://www.premierguitar.com/articles/the-59-63-fender-concert-vibrato-1)) | Two low-passes and two high-passes in a row. What neither of them has is the middle, and Notch says how much of it is taken away. With all of it, the notch sits where the ratio of the two gains puts it, so it moves with the beam |
| Optical | A lamp that is on or off gives a nearly square pulse, open for most of the time ([Strymon's paper on amplifier tremolo](https://www.strymon.net/amplifier-tremolo-technology-white-paper/)) | The lamp lights below a line, the resistor follows in 4 ms and lets go in 16 |
| Tube | The bias of the output tubes moves. Crossover distortion appears near silence (the same paper) | The formula of two tubes that work against each other, with a round bend at the bias. At Depth 0 it is the sound itself, but for rounding |
| Pan | The stage piano's square tremolo became a pan in 1969 ([history of its effects](https://www.fenderrhodes.com/history/effects.html)) | Equal loudness on the way across. The side that the sound leaves hands over what it has, so a stereo sound loses nothing |

**What is judgment,** because no figures were found or no unit was at hand: the 700 Hz of Split, the two times of the lamp's resistor, and how rough Drive gets.

**The beat.** With a soft wave, the top comes on the beat. With a hard one, the opening edge does. Shape moves the turn from the one to the other, so a gate is open when the note starts.

**Pitch.** Harmonic pulls a tone near Split by up to 16 cents, because the two halves differ in phase there. The old amplifiers did the same, which is why the control was called Vibrato. The test that no effect moves the pitch allows it 20 cents.

**Loudness.** Harmonic and Pan stay as loud as the sound. Optical and Tube give back half of what they take, in dB.

**No clicks.** Every gain goes through two smoothers of 1 ms, also in a square wave. A change of Style takes four times as long.

## D166: Touch Speed and Touch Depth (2026-12-29)
No old tremolo does this. The effect follows how hard you play against how hard you usually play (an average of the last seconds), so the knobs need no threshold and do the same to a quiet track. 9 dB louder is as fast as it gets, 2.8 times at 100 %. Touch Speed rests while Sync is on, because a turn that is in time can't also be faster.

## D167: Flashes (2026-12-29)
Real lighthouses are told apart by their rhythm. Flashes leaves out turns: 3 of 4, 2 of 4 or 3-3-2. The turns are counted from the start of the song, so a pattern of eight stays where it is.



## D170: Hella, two old equalizers (Eetu, 2026-12-29)
Number 8 of the vintage gear suggestions; Eetu: "Then follow up with the rest." The name and the stove are the suggestion's. Makers' names stay out of the plugin.

**The low trick is a circuit, not a drawing** (`src/dsp/VintageEq.h`). The original loses 20 dB in resistors and makes them up with tubes. Low puts a resistor with a capacitor beside it under the output, Low Cut puts another pair in the way. Both corners belong to the same frequency but lie apart, so the two never cancel. The filters are worked out from that circuit with its ratio of 10 to 1; the poles and zeros of resistors and capacitors are real, so two one-pole steps play it exactly.

| | Published | Here |
|---|---|---|
| Both knobs a quarter up | about +3 dB in the lows, a dip of about -2 dB (review in Sound on Sound, read off its plots) | +3.2 and -1.8 dB |
| Where the dip is, from the lowest ring to the highest | about 250 Hz to 2 kHz | about 400 Hz to 2.1 kHz |
| Treble, narrow against broad | up to 9 dB more | not copied: the knob says how many dB, at any Width |
| Console: mid, shelves, high-pass | 0.36 to 7.2 kHz; 35 to 220 Hz and 12 kHz; 18 dB an octave from 50, 80, 160 or 300 Hz | the same places, and all rings work in both models |

**What is judgment,** because no figures were found: how wide Console's Mid is (Q 0.9), how its shelves bend, and all of Drive. No schematic was at hand, so the capacitors were set to fit the review. Nobody has compared it with the real units.

**Rings instead of free frequencies** are the point of it: Iikuu already does the rest. Both models have every ring, since a list that changes with the model would move the knobs of a preset.

## D171: Hella's Drive (2026-12-29)
Tube leans the curve to one side: second overtone, rising with the level, as the review measured. Console bends both sides alike, and gives the lows more push before the curve and takes the same away after it, so only their overtones grow, like a transformer. At 0 % the sound passes untouched, bit by bit up to rounding. No latency.

## D172: Presets, stacks and the stove (2026-12-29)
48 presets (10 to start with) and three stacks: *Vocal: Old Studio Chain*, *Bass: Tubes From End to End* and *Mix Bus: Two Old Racks*. In the window every ring glows with what its knob adds and goes blue with what it takes away, and the pot on Drive steams as far as the sound is bent.

## D173: Demo reel v17 shows all 24 effects (2026-12-29)
Eetu: "Publish now, new reel after". Five new scenes, one for each effect that is new in 1.4, and all five play in the closing song; every other scene is v16's. Close relatives stay apart: Portsari sits between a phaser and a chorus, Hanuri between the fattener and the pitch correction, and Hella comes four scenes after Iikuu.

**Majakka stands in the part with the long reverbs.** Its guitar plays in Kaivo's Hall 1978, and when the guitar stops, the light goes on sweeping over what rings. The hall is in the source there, so the source plays on through the tail (`rings`). **Portsari** gets the kicks and snares of NiilBongo's kit in a hall, because the drum loop has hits on every eighth and leaves a gate nothing to shut. **Tall hits:** one gain sets the whole film, so those two scenes go in 1.6 to 1.8 dB lower (`quieter`) and the film stays about as loud as v16. Approved by Eetu on 2026-12-29 ("Use it").

## D174: Fourteen bass stacks for drum and bass (Eetu, 2026-12-30)
"Let's create some contemporary drum and bass bass stacks. Some for bass character/boost, others for more wild 'solo' bass sound that are the highlight of a song portion." There was one before, *Reese With Teeth*, and it stays. The names begin alike, so the two kinds stand together under Electronic in the menu:

- **Bass** (character and boost): Sub With Bite; Warm Roller; Liquid and Round; Reese Wide on Top; Heard on a Phone; Dancefloor Wall.
- **Solo Bass** (the lead of a drop): Talking Machine; Metal Throat; Foghorn at the Harbor; Jump-Up Bounce; Cut to Pieces; Reese That Never Lands; Robot Two Octaves Up; Siren in the Breakdown.

**The sub stays put.** Every effect that sweeps, spreads or cuts has Focus from 110 to 150 Hz up, or a Clean Low of its own. So the filter may do what it likes while the bottom stays even, and below 90 Hz the sides of a mono bass are at least 20 dB under the middle. The solo stacks start with some of Takakontti's Presence, which gives even a bare sine overtones to work on.

**Solo means louder in the middle, not louder.** *Over the Top* sets how loud the mids are through its threshold, not its gain: with the Mid Threshold at -16 dB instead of -30, the growl comes up beside the sub. The level of each stack is then set to the middle of 12 basses, seven of them made for this at 174 BPM (`tools/reel/make_dnb_bass_loops.py`). `afax_preset_check` has `--bpm` for stacks that move in time, and `--stacks` takes names.

## D175: Agents make the reel by script, and the owner approves it (owner, 2026-12-31)
This is how every reel to v17 was made, and it stays so for all the music projects that work this way. A reel is only used, and a version with a new one only released, after the owner has approved it. A version doesn't always need a new reel: ask first.

## D176: READMEs send people to the website too (owner, 2026-12-29 and 2026-12-31)
eetusalin.fi/projects/afax is where people go. Links to GitHub in the README are for building and for the source code. Links that download a file straight away are fine, and the reel's MP4 stays on GitHub's releases, because it is too large for the site.

## D177: Fixes to copied code are carried over by hand (owner, 2026-12-31)
The music projects share code by copying it. Whoever mends something that a relative may have too says so in the report to the owner, and every repository has a short Relatives section (in `CLAUDE.md`).

## D178: US English in everything people read (owner, 2026-12-26 and 2026-12-31)
IDs, saved keys and file names keep the spelling they were born with, such as `feisseri.centre` and `Favourites.txt`. `tests/SpellingTests.cpp` checks the plugin's own words. Older decisions, briefs and code comments may still have British spellings.

## D179: Poljin is a separate product (owner, 2026-12-31)
Guitar pedals, amps and cabinets, in `poljin/` (pull request 46). It has its own docs, version and builds, and it replaces Takatalvi FX. It is not a part of ÄfÄX.
