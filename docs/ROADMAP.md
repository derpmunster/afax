# Roadmap

> **A record of what was built and measured for each version,** and what the owner has heard of it. Read it for figures, not for what to do: that is in [STATUS.md](STATUS.md). New work gets its lines at the end, under the version it will be in.

Tracks `docs/prompts/LONG_RUN.md` (approved by Eetu, 2026-12-22). Status: **done** (built, measured, tested), **next**, or **planned**.
"Heard" says whether a person has listened to it. Numbers alone only show that something is safe, not that it is good.

## v0.6.0: fit and space (published 2026-12-22)

### 1. Reliability fixes

Measured with `afax_audit` at 48 kHz and 64-sample buffers on the build container; other machines will differ, the ratio should not.

| ID | Item | Status | v0.5.0 | Now | Heard |
| --- | --- | --- | --- | --- | --- |
| A3 | MultiKompro: meter, Solo and Bypass per band | done | one meter | three meters, 6 new switches | no |
| A4 | Maisteri CPU at default | done | 3.0 to 4.0 % | 1.4 to 1.9 % | sound unchanged |
| A4 | Kuri-Kalle CPU (same true-peak detector) | done | 1.2 % | 0.4 % | sound unchanged |
| A6 | PaineKompura: NO KEY, no squashing without a key | done | 15 to 25 dB of reduction | none | no |
| A7 | Tooltip on every control; Shift-drag | done | shared controls only | all, from one table | n/a |
| A8 | Maisteri: Linear EQ correct from the first offline sample | done | Natural curve, wrong timing until the kernel was ready | within 0.5 dB, at the reported latency | no |
| B5 | Iikuu: smooth automation and band switching | done | +3.0 dB of zipper noise | +0.2 dB | no |
| B6 | Kaivo: clean Size changes | done | +27 dB of zipper noise | none measurable | no |
| B10 | Räyhääjä: aliasing at 96 kHz | no fault found | -53 dB | -88 dB below 20 kHz | n/a |
| C6 | Typed values ("2k", "-3 dB", "0,5"), wheel, reset | done | numbers only | done | n/a |
| new | Gain in Kuri-Kalle and Loudness in Maisteri ramp | done | stepped once per block | ramped | no |

B10: the v0.4.0 audit counted everything up to 48 kHz. What it found sits above 20 kHz, out of hearing. Below 20 kHz the result is as clean as at 44.1 kHz, so nothing was changed.

### 2. Shared tools

| Item | Status | What was checked | Heard |
| --- | --- | --- | --- |
| Focus | done | An effect that does nothing leaves the level within 0.6 dB at every frequency, also with latency. Range, Mid/Side, Hits/Sustain and Listen each pick only their part. | no |
| Set Level | done | PaineKompura's gain reduction stays within 1 dB from -12 to -36 dBFS RMS. | n/a |
| Preset browser | done | Every factory preset has a purpose and a source. Level Match runs while it is open and stays out of bounces. | n/a |

Off, all three leave every preset and default as in PR 12.

### 3. Effects

| Effect | Items | Status |
| --- | --- | --- |
| Kaivo | Bloom, Shimmer, Echo In, Gate, Reverse, Long | done |
| Kaikuu | Smear, Reverse, resonant filter, octave/fifth, Patterns, feedback below 0 dBFS | done |
| Iikuu | Make Room, Tame, Listen, Auto Gain, 8 bands, before/after analyzer | done |
| MultiKompro | Attack and Release per band, Density, level at heavy settings | done |
| PaineKompura | Punch, Sidechain Listen, gain-reduction history | done |
| Räyhääjä | Clean Low, own cabinet file | done |
| Räyhääjä | Presets below 0 dBFS, Level knob | done |
| Murskaaja, Nakkimuki | Level knob | done |
| Väpättäjä, Piu-Pau | Auto Gain (old projects load with it off) | done |

Kaivo and Kaikuu, measured (nobody has listened to them yet):

| What | Result |
| --- | --- |
| Everything off | All presets identical to v0.5.0 |
| CPU, everything on (default) | Kaivo 2.5 % (1.5 %), Kaikuu 1.6 % (0.5 %) |
| Bloom 100 % | Loudest point moves from the first 0.1 s to after 0.3 s; energy within 2.5 dB |
| Shimmer 100 % | The shifted voice is at least as strong as the note within 8 dB; the tail is no louder (+2 dB at most) |
| Gated and Reverse | Same shape for hits 28 dB apart, down 30 dB right after the end |
| Kaikuu at 110 % Feedback, hits at -6 dBFS | Peaks below 0 dBFS in all three modes, still sounding six seconds after the last hit |
| Kaikuu filter at full Resonance, 95 % Feedback | The echo still dies away |

Iikuu, MultiKompro, PaineKompura and Räyhääjä, measured (nobody has listened to them yet):

| What | Result |
| --- | --- |
| Everything off | Presets match v0.5.0 to -124 dBFS or better, apart from the four PaineKompura sidechain presets (D20) |
| CPU, everything on (default) | Iikuu 0.8 % (0.1 %), MultiKompro 0.7 % (0.5 %), PaineKompura 0.7 % (0.5 %), Räyhääjä 1.1 % at Best (0.5 %) |
| MultiKompro at full Amount, thresholds at -60 dB | Was 21.3 dB too quiet, now 0.4 dB |
| Density 100 % | A 14 dB difference between quiet and loud parts becomes 8 dB, the same at input levels 20 dB apart; low and high keep their balance within 1 dB |
| Punch at +100 / -100 % | Hits stand out at least 3 dB more or less, the same for quiet and loud drums; a steady tone doesn't change |
| Clean Low at 150 Hz, 36 dB Drive | The bass comes out within 1.5 dB of how it went in |

### 4. Presets

| Item | Status |
| --- | --- |
| Preset test on ten dry sources (`tools/PresetCheck.cpp`) | done |
| Start Here presets for 14 effects | done, 10 to 12 each |
| Ethereal set for Kaivo and Kaikuu | done, 14 each |
| Räyhääjä presets with Clean Low | done, 8 |

Measured (the sources are synthetic stand-ins, and nobody has listened to any of the presets yet):

| What | Result |
| --- | --- |
| All 1,270 presets, 1,685 checks | None break a rule that is not listed with a reason in `tools/PresetExceptions.inc` |
| Before | About 370 faults: Väpättäjä and Piu-Pau 2 to 7 dB too quiet (243 of them), 14 MultiKompro presets with peaks above 0 dBFS |
| Old presets re-tuned under the same names | 135, nearly all only in level |

Known, for a later version: MultiKompro and Räyhääjä's Clean Low turn the phase at their crossovers, so Mix below 100 % thins the sound there. Lining the dry signal up would change old projects.

### 5. Release

| Item | Status |
| --- | --- |
| Manual, release notes, version 0.6.0 | done |
| New look: sixteen faceplates on one layout (Eetu, 2026-12-22; brief in `docs/prompts/DESIGN.md`) | done |
| Demo reel v6 with long, ethereal reverb and delay | done; less damping on the first two long reverbs, as Eetu asked 2026-12-22, and filmed in the new look |

## v0.7.0: movement and transformation

### 1. Shared tools

| Item | Status | What was checked | Heard |
| --- | --- | --- | --- |
| Effective-value layer | done | An effect reads what Amount and Motion make of its controls. The parameters are never written, and with both off the values pass through untouched. | n/a |
| Amount | done | 100 % is bit for bit the setting. Every preset at 50 and 150 %: level within 3 dB, peaks at or below +3 dBFS, mono within 4 dB (two presets are listed with a reason). | no |
| Motion | done | The shape follows the song position and is the same every time and at any buffer size. Every control it can move does so without clicks. | no |

The prompt asked for two to four controls named per preset. Amount uses one list per effect instead (D37).

### 2. Effects

| Effect | Items | Status |
| --- | --- | --- |
| Väpättäjä | Endless Up and Down, One-Shot Up and Down with Length and Start, default clear in mono | done |
| Piu-Pau | Follow (C4), Sharp, CPU (C5) | done |
| Monistaja | Double with Timing | done |
| Murskaaja | Beat Glitch (Stutter, Tape Stop, Reverse, Gate), Wobble Sync | done |
| Suodatin | Ring Mod, Shift Up, Shift Down, Formant, ten patterns, Level, level after a type change | done |
| Löyly | Worn, Character Depth | done |
| Shhh! | Split-band cuts as much as the meter says; it used to do next to nothing (D45). Found by measuring the reel. | done |

Measured at 48 kHz (nobody has listened to any of it yet):

| What | Result |
| --- | --- |
| Everything off, all v0.6.0 presets | 14 effects are bit for bit the same. Piu-Pau differs by −79 dBFS at most, in four presets (D43). Löyly differs only in one preset that was re-tuned. |
| CPU at default, 64-sample buffers (v0.6.0) | Piu-Pau 0.6 % (1.4 %), Löyly 1.0 % (0.8 %), the others unchanged. The heaviest is Kaivo with 1.5 %. |
| CPU with the new features at full | Löyly 1.6 %, Piu-Pau 1.4 %, Monistaja 0.8 %, Väpättäjä 0.8 %, Suodatin 0.5 %, Murskaaja 0.4 % |
| CPU of the open window | Unchanged; Motion adds up to 1.6 % of one core |
| Default Väpättäjä in mono | The sweep moves the bands by 5.3 dB (3.6 dB before; 6.4 dB with no stereo offset at all) |
| Löyly's two closest characters at the same Warmth | 2.1 dB apart (0.3 dB before) |
| Double in mono | No thinner than the stereo sum; the original stays most of the middle |

### 3. Presets

| Item | Status |
| --- | --- |
| New features | done, 81 presets and 6 *Start Here* |
| Motion in presets | done, 15 presets in eleven effects |
| Preset test at Amount 50, 100 and 150 % (`afax_preset_check --amount`) | done: of 1,357 presets, none breaks a rule that is not listed with a reason |

### 4. Release

| Item | Status |
| --- | --- |
| Manual, Preset Reference, Quick Start, release notes, version 0.7.0 | done |
| Demo reel v8: every effect with moving controls, a picture of its sound, and one song with all 16 (brief in `docs/prompts/DEMO_REEL.md`) | done; Eetu asked for it on 2026-12-22 and for the release right after it |

## v0.8.0: finish and polish

### 1. Effects

| Effect | Items | Status |
| --- | --- | --- |
| Shared saturation | Treble that went missing and a grain under quiet notes, in every effect that saturates (D46). Found while Nakkimuki was being tuned. | done |
| Nakkimuki | Sub Note with Sub Octave, all nine Sources tuned on real recordings (D47), meters for lows, mids and highs | done |
| Kuri-Kalle | Clip and Stereo Link (C1), Maisteri's loudness figures (B7) | done |
| Shhh! | Part and Lookahead (C2), Harsh Mids, Full Mix | done |
| **Peikko**, the 17th | Pitch and Formant apart, in Voice, Drums and Texture; Grain, Scatter, Spread, Freeze, Melody (D50 to D55). Eetu chose the name and the troll on 2026-12-22. | done |

Measured at 48 kHz, on real recordings where nothing else is said (nobody has listened to any of it yet):

| What | Result |
| --- | --- |
| Treble at 10 and 16 kHz after saturation | flat; v0.7.0 lost 2 and 6 dB |
| Grain under a quiet tone | gone; v0.7.0 had it 23 to 47 dB below the tone |
| Nakkimuki, Sub Note at 100 %: share of the sound below 80 Hz | thin bass −21 to −3 dB, thin kick −14 to −2 dB, at the same loudness within 0.5 LU |
| Kuri-Kalle, a full mix at −9 LUFS: gain reduction with Clip at 0, 3 and 6 dB | 7.3, 2.4 and 2.0 dB |
| Kuri-Kalle, a loud hit on the left: how far the right side ducks with Stereo Link at 100, 50 and 0 % | over 6 dB, half of that, under 0.05 dB |
| Shhh! in Full Mix, eight mixes: S sounds and hats | S −5.4 to −6.0 dB, hats −0.6 to −1.0 dB (before: S −3.7 to −6.1, hats −0.5 to −2.2) |
| Shhh!, Lookahead 2 ms: first peak of a sudden S | 8.0 dB down (5.6 without) |
| Shhh!, Harsh Mids at 100 % on voices | −3.5 to −5.0 dB while it stands out |
| Peikko with nothing turned up | the sound itself, 40 ms later, within −145 dBFS |
| Peikko, notes within 50 cents of where they should be | singing 96 % at +5 and +12 semitones, 92 % at −5, 87 % at −12; basses 96 to 100 %; speech 86 to 94 % |
| Peikko, Formant at ±6 | moves the resonances by 5.5 to 6 semitones; the note stays |
| Peikko, drum hits | within 1 to 6 ms of where they were, peaks within 0.4 dB from −12 to +12 semitones |
| Peikko, loudness against the input | within 0.6 LU, also at every Mix |

### 2. Presets

| Item | Status |
| --- | --- |
| Peikko: 71, twelve of them *Start Here* | done |
| Nakkimuki, Kuri-Kalle, Shhh!: 24 for the new controls | done |
| All 1,452 on real recordings, not only on generated ones | done: 82 older presets are set again, nearly all because of their level (D57) |
| Two pairs that were nearly the same preset (*Bass: Upright, Smooth*, *Pedal: Rodent into 4x12*) | done, one of each is set differently |
| Preset test at Amount 50, 100 and 150 % (`afax_preset_check --amount`), on both sets of loops | done: none breaks a rule that is not listed with a reason in `tools/PresetExceptions.inc` |

### 3. Audit of all 17 effects

The report (the owner has it) uses the same tool and loops as the one for v0.4.0. Everything in the v0.4.0 backlog is done except the first-run hint (part of C6): the tooltips and the Quick Start do that job.

### 4. Release

| Item | Status |
| --- | --- |
| Manual, Preset Reference, Quick Start, release notes, version 0.8.0 | done |
| Demo reel with Peikko and 17 signs (Eetu, 2026-12-22: "reel approved", no separate round) | done: reel v10, 4:08 (brief in `docs/prompts/DEMO_REEL.md`) |

## v1.0.0: installers

Brief: `docs/prompts/INSTALLER_1_0.md` (approved by Eetu, 2026-12-22). From here on, every release has an installer for Windows and one for Mac.

### 1. Findings of the v0.8.0 audit

| Finding | Status | Old projects |
| --- | --- | --- |
| Kaikuu: Resonance turned the echoes down with an Echo Filter on | done (D58) | keep the old sound |
| MultiKompro and Räyhääjä with Clean Low: Mix below 100 % thinned the sound | done (D59) | keep the old sound |
| Output worked after Bypass | done (D60) | change here too |
| Amount above 100 % has nothing left to turn up in some presets | the tooltip says so | no change |
| Kaivo: the tail drops where Bloom ends | no fault: the demo reel's level matching caused it | no change |

### 2. Installers

| Item | Status |
| --- | --- |
| Windows installer with its tests | done, every check passes on GitHub |
| Mac installer with its tests | installs, updates and removes on GitHub |
| Manual first, all files on every release | done |
| Icon, pictures, manual, release notes, `docs/RELEASING.md` | done |
| Demo reel v13 (Eetu, 2026-12-23): real guitarists for Piu-Pau and Räyhääjä, a piano in a hall for Löyly and a gentler opening (D66), no more Peikko on the drums (D67), Väpättäjä as a rotary speaker on an organ and as a classic pedal on a guitar (D68), Nakkimuki on the drums, Maisteri saving a bad mix (D69), and Kaikuu's brighter echoes at 1:54 | made, with everything Eetu asked for |
| Tried by hand by Eetu on Windows | the test version is on the dev page |
| Tried by hand on a Mac | nobody yet |

### 3. New in Väpättäjä

| Item | Status |
| --- | --- |
| Rotary: a rotary speaker with a Slow, Fast and Brake switch (Eetu, 2026-12-23) | done (D68) |
| Stompbox: a flanger pedal with a sweep of up to 4.5 octaves | done (D68) |
| 15 presets for them, 1,468 in total with a hi-hat preset for Iikuu | done, each one within the preset rules |
| Everything that was there before | sounds bit for bit the same: all 1,452 older presets and 17 defaults were compared |

### 4. Up to eight effects in a chain (D71 to D75)

| Item | Status |
| --- | --- |
| Engine: same sound as separate instances, fades, latency, sidechain, resting | done |
| Saving, undo, Stack Controls for automation | done |
| The chain along the top of the window | done |
| 120 ready-made stacks by job and genre | done, levels set by measurement |
| Manual, Quick Start, Preset Reference | done |
| Tried by hand by Eetu together with the effects | waiting |

### 5. Takakontti, the 18th effect (D79)

| Item | Status |
| --- | --- |
| Boost, Presence, Even Out, Original Bass, Mono Bass | done, no latency |
| 16 presets, 1,484 in total | done, each one within the preset rules |
| The car boot, its icon, manual, Quick Start, installer pictures | done |
| A scene in the demo reel, and a place in its closing song (Eetu, 2026-12-23) | done: reel v14, 4:36 (D100), approved by Eetu on 2026-12-23 |
| Heard by Eetu | waiting |

## Later

- Two chains side by side (parallel), and one Mix for the whole chain.
- Comparing whole chains with versions 1-4.

## v1.1.0: more stacks (D90, D91)

| Item | Status |
| --- | --- |
| 60 more stacks, 55 of them for one kind of drum on its own, 180 in all | done, levels set by measurement; approved by Eetu (2026-12-23) |
| Every stack on 79 different recordings, at three levels (`afax_preset_check --wide`) | done; two very quiet cases are left, see D91 |
| Recordings of Eetu's own in that test | waiting for files; any WAV with a name like `drums_mine.wav` joins in |

## v1.1.0: improvement rounds over Christmas (Eetu, 2026-12-23)

| Round | Status |
| --- | --- |
| 1. Random stacks: buffer sizes, sample rates, automation, saving, undo | done, in 1.0: four faults found and fixed (D77, D78) |
| 2. Processor use of full stacks | done: a typical stack takes 1.0 % of a core instead of 2.7 %, with the same sound (D81, D82) |
| 3. Presets in 96 kHz projects | done: 154 presets were off by more than 1 % of the loudness, now 45, 36 of them in Peikko, which picks its cuts partly by chance; projects from 1.0 keep their sound (D83 to D85) |
| 4. Factory presets that are too loud, too quiet or nearly alike | done: Suodatin's Auto Gain goes by the ear (D88), a percussion preset leaves the toms alone, and 23 presets that sounded like another one have their own sound (D89). `afax_preset_check --wide --presets` plays all of them on 79 recordings at three levels: 34 of 1,475 are too loud, too quiet or have high peaks on a few of those, because of what they are for |
| 5. The window with eight effects at every size | done: it remembers its size (D86) and rests while nothing plays (D87); a long name fits its tile; opening it or going to another effect takes about 5 ms |
| 6. Effects on silent tracks | done: every effect rests in silence, also when it is alone, and takes 0.01 to 0.1 % of a core instead of 0.1 to 1.2 %. A typical stack takes 0.08 % instead of 0.47 %. Its sweeps go on meanwhile, so nobody hears that it rested (D101). Found on the way: clicks when playback starts, or when a control is turned while nothing plays. They are gone, in old projects too (D102) |
| Peikko's Scatter on drums | done: it leaves the main kick and snare in place and swaps the hits in between (Eetu, 2026-12-25). Projects from 1.0 keep their order of hits (D103) |

## v1.2.0: Eetu's test notes (2026-12-26)

| Item | Status |
| --- | --- |
| Peikko repeats the last beat, half bar, bar or two bars, in time with the song (D104) | done, 11 presets; heard and tried in FL Studio by Eetu (2026-12-27) |
| Peikko's Scatter presets for voices, synths and pads keep the rhythm (D104) | done, eight presets; tried in FL Studio by Eetu (2026-12-27) |
| Whole-kit stacks for cinematic and 12 genres (D110) | done, 13 stacks; heard and tried by Eetu |
| Stacks for every track of NiilBongo's 25 multitrack kits (D111) | done, 196 stacks; tried in FL Studio by Eetu, up to 13 % CPU for a full set |

## v1.3.0: Viritys, the 19th effect (2026-12-27)

| Item | Status |
| --- | --- |
| Pitch correction in real time, from unheard to hard steps (D112). Eetu chose the name and the moped | done, heard by Eetu |
| The mumble rap sound: Mumble, and two stacks (D113) | done, heard by Eetu |
| Harmonies in the key, Find Key, Live (D112) | done |
| Presets and stacks | 47 presets and four stacks |
| Held notes, against the note they should be on | 0.1 to 0.2 cents (middle of ten recorded singers), 95 % within about 2 cents (one singer 6) |
| Notes that jump by an octave, ten singers | 0.2 % of the time, with Live 0.6 % (mean) |
| Quick jumps in hard tune (Eetu's second listen) | no loud note under 0.1 s in 25 takes; heard and liked by Eetu (2026-12-28) |
| Version number, release notes | done |

## v1.4.0: Viritys on rough voices (2026-12-29)

| Item | Status |
| --- | --- |
| Fewer wrong octaves, slides glide, slips are held (D117) | done; "improved", Eetu 2026-12-28 |
| Shortest Note: a hard rule against short jumps, down to 32nd notes and below (D123) | done; "approved", Eetu 2026-12-29 |
| Gaps, scraps and leaps in the tuning of Eetu's four takes | 272 before, about 30 now, mostly slides and consonants |
| A key is strongly preferred; Strict Key, notes on the dial, Find Key that says when it isn't sure (D124) | done; "approved", Eetu 2026-12-29 |
| Better hearing and 38 % less CPU (D124) | done |

## v1.4.0: Tuiske, the 20th effect (2026-12-29)

| Item | Status |
| --- | --- |
| Vocal air that lifts breath and leaves loud words alone (D120). Eetu chose the name and the blizzard | done; "approved", Eetu 2026-12-29 |
| Presets and stacks (D122) | 35 presets and three stacks |

## v1.4.0: Portsari, the 21st effect (2026-12-29)

| Item | Status |
| --- | --- |
| A gate that listens for one instrument, with Duck and Expand (D125). Eetu approved the idea and the name | done, "sound approved", Eetu 2026-12-29 |
| Find Threshold sets the line by listening (D126) | done |
| Soft Tail: the highs go before the lows (D127) | done, "sound approved", Eetu 2026-12-29 |
| Presets | 44, set on 82 recordings |
| CPU | 0.1 to 0.2 % of one core |

## v1.4.0: Hanuri, the 22nd effect (2026-12-29)

| Item | Status |
| --- | --- |
| Two voices moved in pitch, with the shift inside the echo's loop (D160). Number 5 of the vintage gear suggestions | done; approved by Eetu |
| Clean shifting without latency, and Age for the first box's faults (D161) | done; approved by Eetu |
| The dance pavilion and its accordion (D162) | done; approved by Eetu |
| Presets and stacks (D163) | 47 presets, set on 80 recordings, and 3 stacks |
| CPU | 0.3 to 0.5 % of one core |

## v1.4.0: Majakka, the 23rd effect (2026-12-29)

| Item | Status |
| --- | --- |
| A tremolo in four styles: Harmonic, Optical, Tube and Pan (D165). Eetu approved the idea | done; Eetu approved the sound, the name and the look |
| The speed and the depth follow how hard you play (D166) | built |
| Rhythms like a lighthouse's (D167) | built |
| Presets and stacks | 45 presets, set on 82 recordings, and three stacks |
| CPU | 0.1 to 0.35 % of one core |

## v1.4.0: Hella, the 24th effect (2026-12-29)

| Item | Status |
| --- | --- |
| Two vintage equalizers with fixed rings, a low boost and cut that don't cancel, and Drive (D170, D171). Number 8 of the vintage gear suggestions | done; Eetu approved the sound, the name and the look |
| Presets and stacks (D172) | 48 presets, set on 82 recordings, and three stacks |

## v1.4.0: old gear in five effects, and the release (2026-12-29)

| Item | Status |
| --- | --- |
| Six studio compressors in PaineKompura (D118, D119) | done, 19 presets |
| Hall 1978 in Kaivo (D130) | done, 15 presets |
| Three-Head Tape and Drum Echo in Kaikuu (D151) | done, 15 presets |
| 45 to 33 in Murskaaja (D135) | done, 12 presets |
| Lamp and Vibrato in Piu-Pau (D150) | done, 12 presets |
| Ten everyday stacks for vocals (D116) | done |
| Version number, release notes | done; Eetu: "Publish now, new reel after" (2026-12-29) |
| A demo reel with all 24 effects | done: reel v17, 6:54 (D173), approved by Eetu on 2026-12-29 ("Use it") |

## After 1.4

| Item | Status |
| --- | --- |
| Fourteen bass stacks for drum and bass (D174) | done, waits for Eetu's ears |
