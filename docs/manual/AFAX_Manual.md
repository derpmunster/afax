# ÄfÄX User Manual

**Version {{VERSION}}** · Freeware · Windows & macOS · VST3 / AU / CLAP / FL Studio
[eetusalin.fi/projects/afax](https://eetusalin.fi/projects/afax/)

---

## 1. Cover + Quick Start

### What is ÄfÄX?

ÄfÄX (say it "ef-ax", like a Finn saying "FX") is one plugin that holds 24 audio effects, up to eight of them in a chain: EQ, compressors, a mastering chain, delay, reverb, flanger, phaser, distortion, bitcrusher, a fattener, a limiter, a de-esser, chorus, analog warmth, a filter, a pitch and voice changer, pitch correction, a gate, vocal air, detune with pitch echo, tremolo and a vintage EQ. You pick an effect from the menu at the top, add more with **+ Add effect**, or load a ready-made **stack**. Only the effects in the chain use CPU and memory. Every effect has a short Simple view, a full Advanced view and its own folder of factory presets named after the job they do.

### Quick Start in 30 seconds

1. **Load ÄfÄX on a drum loop** (insert slot on the drum channel).
2. **Pick an effect, then a preset.** Open the effect menu at the top and choose **Nakkimuki (Fattener)**. In the preset box, choose **Drums: Thick Kit**.
3. **Turn Mix to 50 %.** The Mix knob is the middle knob along the bottom. Do this *after* loading the preset, because loading a preset sets Mix back to 100 % (or to the preset's own Mix value).
4. Done. Hit **Bypass** (top right) to hear before and after. Turn on **Level Match** (bottom row) first, so the comparison is about the sound and not about loudness.

> **Try This:** With the drum loop playing, click **Delta** (bottom right). Now you only hear what Nakkimuki *adds*. That's the fat. Click it off again.

### Installation

**Windows:** download [AfAX-Windows-x64-Setup.exe](https://github.com/derpmunster/afax/releases/latest/download/AfAX-Windows-x64-Setup.exe) and run it.
**Mac (macOS 11 or newer):** download [AfAX-macOS-Universal.pkg](https://github.com/derpmunster/afax/releases/latest/download/AfAX-macOS-Universal.pkg) and open it.

Close your DAW first, click through the pages, and open the DAW again. Everything is ticked from the start; untick what you don't use.

| | Windows | Mac |
|---|---|---|
| VST3 | `C:\Program Files\Common Files\VST3` | `/Library/Audio/Plug-Ins/VST3` |
| CLAP | `C:\Program Files\Common Files\CLAP` | `/Library/Audio/Plug-Ins/CLAP` |
| AU (Logic, GarageBand) | – | `/Library/Audio/Plug-Ins/Components` |
| FL Studio's own format | `Plugins\Fruity\Effects\AfAX` in every FL Studio you have | – |
| Manual, Quick Start, Preset Reference | `C:\Program Files\AfAX\Manual`, and the Start menu | `/Library/Application Support/AfAX/Manual` |

**If the system warns you:** the installers aren't signed with a paid certificate, so Windows and macOS don't know who made them.
- **Windows** may say *Windows protected your PC*. Click **More info**, then **Run anyway**.
- **macOS** says that it can't check the file. Click **Done**, open *System Settings › Privacy & Security*, scroll down to the message about AfAX-macOS-Universal.pkg, click **Open Anyway** and confirm.

**Update:** run the newer installer. It replaces the old version, also one that you copied into place by hand. On a Mac, old copies in your own `~/Library` go to the Trash. Your projects and your own presets (`Documents/AfAX`) stay as they are.

**A new FL Studio:** every yearly version has its own folder, so run the installer again after you install one.

**Remove:** on Windows, open *Settings › Apps › Installed apps*, find ÄfÄX and choose *Uninstall*. On a Mac, double-click `Uninstall AfAX.command` in `/Library/Application Support/AfAX`. Your own presets stay.

**By hand:** the release page also has a zip for each system with the same files. Copy them to the folders in the table.

**Rescan your DAW:**
- **FL Studio:** *Options › Manage plugins › Find installed plugins*. The native plugin and the VST3 show up as two separate plugins. A project keeps whichever one it was made with. FL shows the effect names without umlauts (e.g. "Vapattaja").
- **Ableton Live:** *Settings › Plug-Ins*, turn on VST3 (and set the custom folder if you use one), then *Rescan*.
- **Logic Pro (Mac):** uses the AU. Restart Logic, or open *Plug-in Manager* and *Reset & Rescan Selection*.



## 2. The Idea Behind ÄfÄX

### The 2am explanation

Think of ÄfÄX as a rack with 24 units to choose from and room for eight of them. It opens with one. Need an EQ? Iikuu. Need grit? Räyhääjä. Want another effect after it? Click **+ Add effect**, and the sound goes through both, from left to right. Only the effects in the chain use CPU and memory, and one that has nothing to do goes to sleep.

The "advanced but simple" bit comes from the two views. **Simple** shows the 5 to 7 controls you'll touch 90 % of the time. **Advanced** shows every control, grouped in rows. The controls always sit in the same places, and every effect has its own faceplate, so you can tell at a glance which one is open: Monistaja is an office copier, Kaikuu a submarine's sonar, Kaivo a well, Maisteri a university book, Peikko a troll in the forest, Takakontti a subwoofer in a car boot, and so on.

### What happens to your audio (every effect in the chain)

```
         ┌─► dry copy ─► 3 delay to match latency ──────────┐
Input ───┤                                                  ▼
         └─► 1 Input Gain ─► 2 Effect ─► 4 Level Match ─► 5 Mix / Delta / Bypass ─► 6 Output Gain ─► Output
```

| Stage | What happens | Where in the code |
|---|---|---|
| 1. Input Gain | Turns the signal up or down *into the effect only*. The dry copy is taken before this, so Mix 0 % is always your untouched input. | `src/PluginProcessor.cpp`, `processUnit()` |
| 2. Selected effect | The effect from the menu processes the audio. When you switch effects, the old and new run side by side and crossfade over 30 ms, so there's no click. | `src/EffectHost.cpp` (`fadeSeconds = 0.03`), `src/effects/*.h` |
| 3. Dry alignment | If the effect has latency (lookahead or oversampling), the dry copy is delayed by the same amount, so Mix, Delta and Bypass never comb-filter. For MultiKompro and Räyhääjä's Clean Low, the part that Mix blends in also gets the turn that their crossovers give the sound, so a half-way Mix stays as full as either end. | `processUnit()`, `dryDelay` |
| 4. Level Match | When on, measures the dry and processed loudness over about 1.5 s and evens them out (up to ±24 dB). | `updateLevelMatch()` |
| 5. Blend | `out = dry + mix × (wet − dry)`. Peikko turns the blend up by what the two lose when they are different notes, so a harmony at 50 % is as loud as either alone. Delta outputs only the difference. Bypass ramps the wet path to zero. | `processUnit()` |
| 6. Output Gain | Sets the final level of the whole blend. It rests while Bypass is on, so you hear exactly what came in. | `processUnit()` |

Stereo handling: ÄfÄX runs in mono or stereo (input layout = output layout). Most effects process left and right with linked settings, and many have their own stereo controls (Width, Stereo Phase, Stereo Link, per-band Mid/Side/Left/Right routing). An optional stereo **Sidechain** input feeds PaineKompura, Portsari, Suodatin, MultiKompro and Shhh!, Iikuu's Make Room, the Duck of Kaikuu and Kaivo, and Motion on every effect. With Sidechain (or Duck Source) set to External and no key routed, those effects don't react at all, so nothing moves by surprise. PaineKompura, MultiKompro and Iikuu also say **No key** in the status line, so you know why.

### Why would a producer want this?

- **Lo-fi character:** Murskaaja (bitcrusher), Löyly (tape, vinyl, grain, wobble) and Räyhääjä's Radio Speaker cabinet turn clean sounds into dusty, crunchy, nostalgic ones.
- **Vocal telephone and radio effects:** Iikuu **FX: Telephone**, Suodatin **Basic: Band-Pass Telephone**, Murskaaja **FX: Phone Line** and Räyhääjä **Vocal: Megaphone** give you four flavors of "voice through a bad speaker".
- **Experimental sound design:** Suodatin's step sequencer and Vowel filter, Väpättäjä's Through-Zero flanger and rotary speaker, Piu-Pau's endless phaser and Kaikuu/Kaivo's Freeze turn any source into motion and texture.

> **Try This:** Put ÄfÄX on a vocal, choose Iikuu and load **FX: Telephone**. Then switch the effect menu to Suodatin and load **Basic: Band-Pass Telephone**. Same job, two different phones. For the whole trick, open **Stacks** and load **Vocal: Telephone Call**.



## 3. UI Tour

From top to bottom the window has the **chain**, a **header**, a **status line**, the **effect's own controls** and the **bottom row**, which is the same for every effect. Drag the corner to resize from 75 % to 200 %. The layout keeps its shape. Your project remembers the size, and a new ÄfÄX opens at the size you last chose.

### The chain

The dark strip along the top shows the effects in the order the sound goes through them. The one with the white frame is the one whose controls you see below.

| To do this | Do this |
|---|---|
| **Add an effect** | Click **+ Add effect** and choose. It goes to the end. Up to eight fit in one chain, and the same effect may be there more than once. |
| **See its controls** | Click its tile. |
| **Change the order** | Click the arrows at the bottom of the tile. Keep clicking and the same effect moves on, place by place. Or drag the tile onto another one to take its place; a white line shows where it will land. |
| **Switch it off and on** | Click the square on the tile. The timing stays the same, so nothing shifts against the other tracks. |
| **Replace, duplicate, remove, add in front** | Right-click the tile. Replace also works from the effect's name in the header. |
| **Load a ready-made chain** | Click **Stacks** (see below). |

The line under each name is the level it sends on, so you can see where a chain gets too loud or goes quiet. Every change fades over a few milliseconds, so you can rebuild the chain while the song plays, and **Undo** brings back whatever you removed with all its settings.

**With the keyboard:** click a tile first. Left and right choose the next one, Ctrl/Cmd+left and right move it, Space switches it off and on, and Delete removes it.

**What belongs to one effect and what to the whole chain?** Presets, versions 1–4, Amount, Input, Mix, Output, Set Level, Focus and Motion belong to the effect you see. **Bypass**, **Delta** and **Level Match** work on the whole chain.

> **Try This:** Put Kaikuu in front of Kaivo, then drag Kaivo in front of Kaikuu. Echoes that dissolve into a hall turn into a hall that echoes.

### Stacks

**Stacks** holds {{STACKS}} ready-made chains, sorted by job (vocals, drums and bass, guitars, mix and master), by single drum (kick, snare and clap, hats, cymbals, percussion, for twelve genres from pop to drum and bass, and more named after what they do) and by genre. **NiilBongo's multitrack kits** has a set of stacks for every multitrack kit of the drum machine NiilBongo, which plays on eight mixer tracks: open your kit, then put stack 1 on track +1, stack 2 on track +2 and so on. A track that is empty in a kit has no stack. The stacks bring the room, so leave NiilBongo's own effects on Dry. For a voice, start with **Vocal: Everyday Lead**, or with **Vocal: Dry and Close, No Reverb** if the reverb is on a track of its own. For drum and bass, the **Drum and Bass: Bass** stacks give a bass line weight and character, and the **Solo Bass** ones turn it into the lead of a drop; most of their movement follows the tempo, and the sub stays clean below it. Some have only two effects, some all eight; the menu tells you how many. Loading one replaces the chain in a single step, so one Undo brings yours back. They are as loud as the dry sound, except the two masters and the send, which say so by their job, and the old radio, which has no lows.

**Save this chain as a stack** keeps your own, and you find it under **My stacks** in every project. The files are in `Documents/AfAX/Stacks/` and can be shared.

### Automating a chain

The **first effect you loaded** has all its controls in your DAW's list, as before. The controls of **added effects** are not there, because a host can't get new parameters while it runs. Instead, right-click the control and choose **Automate this control**. It then appears in the DAW as one of 32 **Stack Controls**, for example "Stack Control 1: Kaivo Decay", and the knob and the automation follow each other. The automation belongs to the effect, so it follows when you move it. Right-click again and choose **Stop automating** to free it.

### Header (left to right)

| Element | What it does | Technical | Try This |
|---|---|---|---|
| **Effect name** (`effect`) | It's a menu: click the name to put another of the 24 effects in this place. | Choice 0–23, default Iikuu. Only the chosen effect allocates memory. 30 ms crossfade on switch. | Automate it for a drop: EQ in the verse, Räyhääjä in the chorus. |
| **‹ Preset box ›** | Shows the loaded preset. Click it to open the preset browser (below). The arrows step to the previous/next preset, and stay inside the filters you set in the browser. | Loading a preset is one undo step. | Step through *Start Here* with the arrows while the track plays. |
| **Save** | Saves your settings as a user preset. Give it a Purpose and a Source, and the browser's filters find it too. | `.afaxpreset` files in `Documents/AfAX/Presets/<effect>/`. | — |
| **Bypass** (`bypass`) | You hear the dry input: the whole chain is out. The faceplate loses its signal color, so you can see it from across the room. | Ramps the wet amount to 0, delay-compensated. Default Off. | Use with Level Match on for honest A/B. |

### Status line

| Element | What it does |
|---|---|
| **Simple / Advanced** | Simple shows the main controls and the effect's instrument. Advanced shows every control, in named rows. The view is saved with your project. |
| **Status** | The number that matters right now: "GR -3.2 dB" for compressors, "-14.1 LUFS" for Maisteri, "375 ms" for Kaikuu, "Learning" while Kuri-Kalle learns. A small square in front of it means something needs you: a sidechain with no key, a cabinet file that is missing, a peak that a lossy format would clip, or Suodatin's Drive or Resonance close to the edge. |

### Preset browser

Click the preset name to open the list over the controls. The track keeps playing, and one click (or the up and down arrows) loads a preset.

| Element | What it does |
|---|---|
| **Search** | Finds words in the name, source or purpose, in any order: "vocal hall", "lo-fi drums". |
| **All / Transform / Character / Fit / Fix** | What you want the preset to do: turn the sound into something else, add color, help it sit in the mix, or repair a problem. |
| **Sources** | One instrument, genre or job. |
| **Star, Favorites** | Click a star to keep a preset, and Favorites to see only those. Favorites are shared by all your projects. |
| **Done** (or Esc, Enter) | Closes the list and keeps the loaded preset. |

*Start Here* presets come first. **Level Match works while the list is open**, so a preset can't win by being louder. It goes back to how you had it when you close the list, and it never affects a bounce.

### The effect's own controls

- **Knobs and menus** for the selected effect (see Section 4). Hold the pointer over any of them for a one-sentence explanation. The largest knob is the one to try first.
- **The instrument** (Simple): an object that shows what the effect is doing, beside a graph of the real sound or setting. Kaivo's bucket hangs deeper as Decay grows, Nakkimuki's cup fills with Fat, PaineKompura's dial and MultiKompro's press show the gain reduction. It moves only when the sound or a setting does.
- **Response curve** (Iikuu, Maisteri and Suodatin): shows the filter shape over a live spectrum. On **Iikuu** and **Maisteri**, drag a dot to move a band's frequency and gain, use the **mouse wheel** on a dot to change Q, and **double-click** a dot to switch the band on or off.
- **Loudness figures** (Maisteri and Kuri-Kalle): momentary, short-term and whole-song loudness, loudness range, true peak and what streaming services will do with it. Click them to start measuring afresh.
- **Gain reduction meter** (Advanced view of MultiKompro, PaineKompura, Kuri-Kalle and Shhh!, both views of Maisteri): a bar marked 3/6/12/18/24 dB with the figure above it. Watch it: if it lives below 6 dB on a mix bus, you're squashing. MultiKompro shows one bar per band (L, M, H).

### Bottom row (left to right)

| Name (UI) | Param ID | Plain English | Technical | Range / default | Try This |
|---|---|---|---|---|---|
| **Amount** | `amount` | One knob for the whole setting: 0 % is subtle, 100 % is as designed, 150 % is extreme. | Scales the controls that make the effect stronger, and leaves the others alone. Your knobs and automation are never changed. See Amount below. | 0–150 % / 100 % | Load any preset, then turn only this. |
| **In** | — | Input peak level. | Peak per block, both channels. | — | If it's pinned, lower the track before ÄfÄX. |
| **Input** | `in_gain` | How hard you hit the effect. | Smoothed gain on the wet path only; dry is untouched. | −24 to +24 dB / 0 dB | On Räyhääjä, +6 dB Input = more drive without touching Drive. |
| **Mix** | `mix` | Dry/wet blend. | Linear blend after latency alignment. | 0–100 % / 100 % | 30 % of a heavy preset often beats 100 % of a light one. |
| **Output** | `out_gain` | Final volume. | Applied after the blend. | −24 to +24 dB / 0 dB | Use it to level-match by ear when Level Match is off. |
| **Out** | — | Output peak level. | — | — | — |
| **Compare versions 1–4** | — (saved in project) | Four sets of settings to switch between. | Each stores the effect choice, its parameters, Input, Mix, Output, Focus, Amount and Motion. Bypass, Delta, Level Match and Set Level stay as they are. | 4 versions | Dial a sound on 1, click 2, change it, flip between them. |
| **Undo / Redo** | — | Undo/redo edits, preset loads and switching versions. | One step per knob gesture. | — | Ctrl+Z (Cmd+Z), Ctrl+Shift+Z or Ctrl+Y. |
| **Set Level** | `trim` | Brings the track to the level the presets are made for, so compressors and drives react as intended. Play the track and click it. After four seconds of sound it sets itself, and never lifts peaks above −3 dBFS. Right-click to go back to 0 dB. Not on Maisteri and Kuri-Kalle. | Measures RMS while something plays (silence is skipped), trims to −18 dBFS RMS going into the effect, and takes the same amount back out after it. | −24 to +24 dB / 0 dB | Click it once on every new track, before you try presets. |
| **Level Match** | `gain_match` | Keeps the effect as loud as the input, so comparisons are fair. The figure beside it shows the correction in dB. | RMS of dry vs. processed over ~1.5 s, correction clamped to ±24 dB, holds through silence. | Off/On / Off | Turn it on before judging any preset. Louder always sounds "better". |
| **Delta** | `delta` | Hear only what the effect adds or removes. | Outputs `blend − dry`. Turns off while bypassed. | Off/On / Off | On a de-esser, Delta = you hear only the "s" sounds being removed. |
| **Motion** | `motion` | Moves one control for you: in time with the song, with the playing, or with a sidechain. Opens a row of controls above the effect's own. | See Motion below. | Off/On / Off | Turn it on with Suodatin loaded: the filter starts to sweep on the beat. |
| **Focus** | `focus` | The effect works on only a part of the sound. Opens a row of controls above the effect's own. Not on Maisteri and Kuri-Kalle. | See Focus below. | Off/On / Off | Distort just the mids of a bass and keep the sub clean. |

### Focus

| Control | Param ID | What it does |
|---|---|---|
| **From / To** | `focus_low`, `focus_high` | The frequency range the effect gets. Everything outside it passes untouched. |
| **Channels** | `focus_part` | Stereo, only the middle (Mid) or only the sides (Side). |
| **On** | `focus_when` | Everything, only the Hits, or only the Sustain between them. |
| **Listen** | `focus_listen` | Plays only the part the effect will get, so you can find it by ear. |

The untouched part is delayed to match the effect, so nothing smears. The split bends the phase slightly at its edges, like any crossover, so turn Focus off when you don't need it. Presets never change Focus.

> **Try This:** Räyhääjä on a bass, Focus on, From 200 Hz. The growl grows and the low end stays put. Or Kaivo on drums with On set to Sustain: the reverb blooms between the hits, and the hits stay dry.

### Amount

Every effect has controls that make it stronger and controls that shape it. Amount turns the strong ones up or down together: Drive on Räyhääjä, Warmth, Grain and Worn on Löyly, Reverb Level and Decay on Kaivo. For filters, 0 % opens the filter instead of just mixing it away.

- **100 %** is the setting itself, bit for bit.
- **0 %** still leaves a fifth of it, so there is always something to hear. For nothing at all, use Mix or Bypass.
- **150 %** goes past the design. Feedback stops before it runs away.
- The knobs stay where you put them. While Amount is away from 100 %, a mark on each affected knob shows the value the effect really uses.
- Loading a preset sets Amount back to 100 %.

> **Try This:** Automate Amount from 40 % in the verse to 120 % in the chorus. It's the quickest way to make one effect follow a whole arrangement.

### Motion

| Control | Param ID | What it does |
|---|---|---|
| **Moves** | `motion_target` | The control that moves. It starts on the one most worth moving, for example Cutoff on Suodatin. |
| **With** | `motion_source` | **Shape** follows the song's tempo and position, so a bounce sounds like the playback. **Input Level** follows how hard the track plays. **Sidechain** follows another track. |
| **Depth** | `motion_depth` | How far it moves, as a share of the knob's whole range (−100 to +100 %, 40). Below zero it moves the other way. |
| **Length** (Shape) | `motion_note` | The length of one round, from 1/64 to 4 bars. |
| **Shape** (Shape) | `motion_shape` | Sine, Triangle, Rising, Falling, Square, Steps (a new random value each round) or Drift (random, but smooth). |
| **Fall** (Input Level, Sidechain) | `motion_speed` | How quickly the control comes back after a hit (10–2000 ms, 150). |

The bead on the knob shows where the control is right now. The knob itself, and any automation on it, stays yours: Motion moves around it. A few controls can't be moved, such as Lookahead, because the plugin's latency has to stand still. Presets can use Motion. The ones that don't turn it off.

> **Try This:** Kaivo on a vocal, Motion on, With set to Input Level, Depth −35 %. The reverb steps back while the singer sings and comes up between the lines.

### Working with knobs

- **Drag** up or right to turn up, down or left to turn down. **Hold Shift** for ten times finer moves, at any point in the drag.
- **Mouse wheel:** 1 % per step, 0.1 % with Shift. Knobs that count in whole steps, such as Peikko's Pitch, move one step at a time.
- **Click the number** to type a value: `2k`, `2.5 kHz`, `-3 dB`, `1.2 s`, `4:1` and `0,5` all work. Many DAWs accept the same text in their own parameter boxes.
- **Double-click** (or Alt-click) a knob to reset it.

### Hidden tricks

- **Right-click any control** (knob, menu, button) to open your DAW's own menu for that parameter: automation, MIDI learn, etc. (where the host offers it). On an added effect, right-click offers a Stack Control first (see Automating a chain).
- **Right-click a version button** (1–4) to copy the current settings into it.
- **Keyboard:** Ctrl/Cmd+Z undo, Ctrl/Cmd+Shift+Z or Ctrl+Y redo.
- **Every** parameter is visible in the UI (Simple or Advanced). The only others in your DAW's list are the 32 Stack Controls and Main Effect On, which is the square on the first effect's tile.

> **Try This:** Load any preset. Click version 2 (it starts as a copy of 1). Load a different preset there. Now click 1, 2, 1, 2 with Level Match on. That's the fastest way to choose between two presets.

<div class="page-break"></div>

## 4. Parameter Deep Dive

### 4.1 The shared controls

| Control | At 0 / low | In the middle | At max | Best for | If you automate it | Good to know |
|---|---|---|---|---|---|---|
| **Input** (`in_gain`) | −24 dB: the effect barely gets fed. Distortion goes clean, compressors stop working. | 0 dB: as you recorded it. | +24 dB: everything non-linear goes wild. Compressors clamp, crushers and drives scream. | Gain-staging drives and compressors | Input rides on Räyhääjä/Nakkimuki = drive builds. | Input changes how hard the effect works. For plain volume, Output is the better knob. |
| **Mix** (`mix`) | Dry only. | 50 %: parallel processing. You keep the punch and get the color. | Fully wet. | Everything; essential on drums and buses | Mix 0→100 % over 8 bars is the simplest transition in the plugin. | Loading a preset resets Mix, so set it afterwards. |
| **Output** (`out_gain`) | −24 dB | 0 dB | +24 dB | Final level | — | If the sound breaks up, check first that the output isn't in the red. |
| **Delta** | — | — | — | Checking what an EQ cut, de-esser or compressor removes | — | Turn it off before you bounce, or you'll print only the difference. |
| **Level Match** | — | — | — | A/B, preset shopping | — | Turn it off while you set a limiter's loudness, because it undoes the loudness you just added. |

### 4.2 The 24 effects

Each table lists the **Simple-view** controls with exact ranges and defaults from the code, and what they sound like low → mid → high. The other controls are named under each table; full ranges are in the Preset Reference appendix and `inventory.md`.

---

#### Iikuu (Parametric EQ) · key `iikuu`
Six bands (Low Cut, Low shelf, Low Mid, High Mid, High shelf, High Cut), plus two spare bands for detail work. Each band can be Bell, Low/High Shelf, Low/High Cut, Notch or Band Pass, run on Stereo, Mid, Side, Left or Right, and be made **dynamic**. The analyzer shows the sound after the EQ as a filled shape and before it as a dashed line. **Best on:** everything.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Low Cut | `iikuu.b1freq` | 20 Hz–22 kHz (20 Hz) | 20 Hz: nothing cut → 100 Hz: rumble gone, vocals tidy → 400 Hz+: thin, telephone-like |
| Low | `iikuu.b2gain` | −24 to +24 dB (0) | −6: lean, cleaner mix → 0 → +6: warm, then boomy |
| Low Mid | `iikuu.b3gain` | −24 to +24 dB (0) | −4: clears mud, "more expensive" → 0 → +4: boxy, cardboard |
| High Mid | `iikuu.b4gain` | −24 to +24 dB (0) | −3: softer, further away → 0 → +4: forward, then harsh |
| High | `iikuu.b5gain` | −24 to +24 dB (0) | −3: darker, vintage → 0 → +4: air, sparkle, then hiss |
| High Cut | `iikuu.b6freq` | 20 Hz–22 kHz (22 kHz) | 22 kHz: open → 8 kHz: tape-dark → 2 kHz: muffled, next room |

Advanced per band: **On, Type, Freq, Gain, Q** (0.10–18, default 0.71), **Slope** (12/24/36/48 dB, default 24 dB), **Stereo** (Stereo/Mid/Side/Left/Right), **Dyn Thresh** (−60 to 0 dB, default −24) and **Dyn Range** (−24 to +24 dB, default 0: static). A band turns dynamic once Dyn Range is not 0: it moves by up to Dyn Range as its own frequency area crosses Dyn Thresh (not on Low Cut / High Cut types).
**Band 7 and Band 8** start switched off (200 Hz and 5 kHz). Double-click their dot on the curve to use them.

New in v0.6.0, all off until you use them:

| Control | ID | Range (default) | What you hear |
|---|---|---|---|
| Make Room | `iikuu.makeroom` | 0–100 % (0) | Send the lead (vocal, kick) to the sidechain input. This track dips only in the areas where the lead is playing, only while it plays, and only where the two really overlap. 30–50: you notice the vocal, not the EQ → 100: up to about 9 dB, clearly audible |
| Tame | `iikuu.tame` | 0–100 % (0) | Finds a frequency that sticks out (whistle, ring, harsh vowel) and turns down just that. Even sounds are left alone. 30: safety net → 100: firm |
| Listen | `iikuu.listen` | Off / Band 1–8 (Off) | Plays only what one band works on. On a cut you hear what it takes away. Turn it off again when you're done |
| Auto Gain | `iikuu.autogain` | Off/On (Off) | Keeps the loudness steady while you boost and cut, so you judge the tone, not the volume |

**Fit a synth under a vocal:** put Iikuu on the synth, route the vocal to the sidechain input, and raise Make Room until the words are clear. If the status line says **No key**, the vocal isn't arriving.
**Automate:** High Cut from 2 kHz to 22 kHz = the classic "filter opens into the drop".
**Good to know:** Boosting more than +6 dB with a narrow Q can get harsh on a vocal. A dynamic boost is usually smoother (see the "(Dynamic)" presets).

---

#### MultiKompro (Multiband Compressor) · key `moltibandi`
Three bands on phase-coherent Linkwitz-Riley crossovers, compressing down **and** up. **Best on:** buses, vocals, bass.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Low Amount | `moltibandi.lowamount` | 0–100 % (30) | 0: lows untouched → 30: tight → 100: ratio 8:1, pumping lows |
| Mid Amount | `moltibandi.midamount` | 0–100 % (30) | same scale for the mids: 0 → even → 100 squashed |
| High Amount | `moltibandi.highamount` | 0–100 % (30) | 0 → smoother top → 100: flat, lifeless cymbals |
| Speed | `moltibandi.speed` | 0–100 % (50) | 0: slow (30 ms attack, 400 ms release), smooth → 100: fast (1 ms / 40 ms), grabby and aggressive |
| Upward | `moltibandi.upward` | 0–100 % (0) | 0: normal → 50: quiet details come up → 100: everything dense, breaths and room loud |
| Auto Gain | `moltibandi.autogain` | Off/On (On) | On: more compression ≠ quieter. Projects saved before v0.5.0 load with it Off, so they sound the same |

Advanced: **Low/Mid** crossover (40–1000 Hz, 200), **Mid/High** (1–12 kHz, 3 kHz), and per band **Threshold** (−60 to 0 dB, −24), **Gain** (−12 to +12 dB, 0), **Solo** (hear only that band; several can be on at once) and **Bypass** (that band passes through untouched). To set a band: Solo it, find the Threshold where its bar moves 3 to 6 dB, then turn Solo off. Amount maps to ratio 1:1–8:1. **Sidechain** (Internal/External): External lets a key signal (e.g. the kick) drive all three bands.
New in v0.6.0, all off until you use them:

| Control | ID | Range (default) | What you hear |
|---|---|---|---|
| Density | `moltibandi.density` | 0–100 % (0) | Loud parts come down and quiet detail comes up in all three bands at once, around each band's own average level. There is no threshold to set, it works the same on quiet and loud tracks, and the tone stays. 20–40: fuller → 100: a wall |
| Low / Mid / High Attack | `moltibandi.lowattack` … | 0.10x–10.00x (1.00x) | How fast that band clamps down compared with Speed. 2x is twice as slow, so more of the hit gets through |
| Low / Mid / High Release | `moltibandi.lowrelease` … | 0.10x–10.00x (1.00x) | How fast that band lets go compared with Speed. Slower lows stop the bass from pumping |

**Try this:** set the three Amounts to 0 and turn up only Density. It is the quickest way to make a thin loop feel finished.
Auto Gain now keeps the level at any setting. Before v0.6.0 the heaviest settings came out up to 21 dB too quiet.
**Good to know:** Upward lifts the noise too, so noisy recordings do better with less of it.

---

#### Maisteri (Mastering Suite) · key `masteri`
A full mastering chain in a fixed order: clean-up (DC and sub filter) → 4-band EQ (Natural or Linear phase) → 2 dynamic EQ bands → glue compressor (single or 3-band) → warmth → imager with mono bass → maximizer (true-peak limiter) → dither. On top of that: loudness meters, a tonal-balance view against genre targets, a **reference track** slot, a level-matched **Compare**, and an **Assistant** that listens and *proposes* changes you can review. **Best on:** the master bus, finished stems.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Loudness | `masteri.loudness` | 0–24 dB (3) | 0: no push → 4–6: streaming-loud → 12+: crushed, club-only |
| Intensity | `masteri.intensity` | 0–100 % (60) | Scales Tone, Glue and Warmth (and Width up to as-set) together, and how strong the Assistant's proposals are. 0: just EQ, Loudness and the limiter → 80: settings apply as set → 100: 25 % stronger |
| Tone | `masteri.tone` | −100 to +100 % (0) | −: warmer (more low, less top) → 0 → +: brighter (less low, more air) |
| Glue | `masteri.glue` | 0–100 % (30) | 0: off → 30: gentle glue → 100: obvious bus compression |
| Width | `masteri.width` | 0–200 % (100) | 0: mono → 100: as is → 200: very wide (bass stays mono below Mono Bass) |
| Target | `masteri.target` | Off / Streaming −14 / Apple Music −16 / Podcast −16 / CD −9 / Club −8 / YouTube −14 / Amazon Music −14 / Deezer −15 / Broadcast EBU R128 −23 / Broadcast ATSC A/85 −24 (Streaming −14) | Loudness and true-peak ceiling the Assistant aims for |
| Assistant | `masteri.assistant` | Off/On (Off) | Turn on and play the song (the loudest part is enough). When it has heard enough it turns itself off and the strip shows **Review N suggestions**. Nothing changes until you apply them. |
| Genre | `masteri.genre` | Pop / Hip-Hop / EDM / Rock / Acoustic / Orchestral / Podcast (Pop) | Tonal-balance target drawn as a gold band on the curve, and used by the Assistant |
| Compare | `masteri.compare` | Off/On (Off) | Plays the unprocessed input at the *same loudness* as the master, so you hear the change, not the volume |
| Reference | `masteri.reference` | Off/On (Off) | Plays the loaded reference track, level-matched to your master |

**The strip under the curve**
- **Load reference / x**: load a WAV, AIFF, FLAC, MP3 or OGG (the first 4 minutes are used). Its loudness and tonal balance are measured once; its curve is drawn dashed on the display. The file path is saved with the project.
- **Meter line**: momentary, short-term and integrated LUFS, true-peak max, loudness range (LRA) and stereo correlation. Click it to reset. A playback note says how platforms will treat your level (e.g. "Spotify will turn this down 3.2 dB"); it turns orange if the ceiling is too high for lossy streaming.
- **Review N suggestions**: a list with a tick box per suggestion and the reason in plain words ("Band 2 −1.5 dB at 300 Hz: this area sticks out compared with most Pop masters."). **Apply selected** makes it one undo step. If Loudness is applied, Maisteri then fine-trims Loudness to the target over the next few seconds of playback.

**Advanced** (in this order on the panel):
- **Tone:** Bass and Air (±6 dB, 0), Sub Filter (Off/20/25/30 Hz), **EQ Phase** Natural or Linear. Linear phase adds about 21 ms latency (1023 samples at 48 kHz) and keeps the phase of the mix intact.
- **Band 1–4:** low shelf 80 Hz, bells 300 Hz and 2.5 kHz, high shelf 12 kHz. Freq, Gain (±12 dB), Q (0.3–2) and Channels (Stereo/Mid/Side).
- **Dynamic EQ 1/2:** On, Freq (100 Hz–12 kHz; 300 Hz and 3.5 kHz), Threshold (0–12 dB above the band's own average, 4), Range (0–6 dB cut, 3). **Listen** solos a band so you hear what it catches. Use it for mud that comes and goes, or harsh peaks on loud notes.
- **Glue:** Ratio (Auto/1.5/2/3/4:1), Attack (0.1–100 ms, 15), Release (20–1000 ms, 150), Auto Release (on), Sidechain HP (20–300 Hz; 20 = off) so kick and bass don't pump the mix, Glue Mix (parallel, 100 %).
- **Multiband glue:** Multiband (off), Low Split (150 Hz), High Split (4 kHz). Three bands glued separately.
- **Warmth:** Warmth (0–100 %, 15), Warmth Band (Full/Low/High), Quality (Eco / High 2x oversampled).
- **Imager:** Mono Bass (20–300 Hz, 120), Low/Mid/High Width (low band can only narrow).
- **Maximizer:** Ceiling (−3 to 0 dB, −1), Release (10–500 ms, 60), Style (Transparent/Punchy/Loud/Safe), Lookahead (0.5–5 ms, 1.5).
- **Output:** Dither (Off/16-bit/24-bit), Dither Shape (Flat/Shaped). Only dither when you export at that bit depth.

27 extra presets cover genres (e.g. Pop: Iskelmä, Hip-Hop, EDM, Rock, Acoustic, Orchestral, Podcast) and a **Start Here: <target>** preset for every Target.
**Good to know:** Maisteri into Kuri-Kalle works best when only one of them pushes the loudness. Maisteri leaves deliberate clipping to Kuri-Kalle.

---

#### PaineKompura (Compressor) · key `presoori`
A single-band compressor with five all-round characters, models of six studio classics and an external sidechain. **Best on:** vocals, drums, bass, buses.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Threshold | `presoori.threshold` | −60 to 0 dB (−18) | 0: does nothing → −18: working → −40: everything compressed |
| Ratio | `presoori.ratio` | 1:1 to ∞:1 (4:1) | 1.5:1 gentle → 4:1 controlled → 20:1+ limiting |
| Attack | `presoori.attack` | 0.05–200 ms (10) | 0.05 ms: kills transients → 10 → 50+ ms: lets the punch through, more snap |
| Release | `presoori.release` | 5 ms–2 s (120 ms) | 5 ms: distorts lows, pumps → 120 → 1 s: slow, smooth, leveling |
| Gain | `presoori.makeup` | −12 to +24 dB (0) | Added on top of Auto Gain |
| Character | `presoori.character` | Clean / Opto / FET / VCA / Vari-Mu, and six classics, see below (Clean) | Clean: transparent · Opto: smooth vocal leveling · FET: bite with built-in saturation · VCA: punchy bus · Vari-Mu: soft, warm glue |

Advanced: **Knee** (0–24 dB, 6), **Auto Gain** (On), **Auto Release** (Off), **Peak/RMS** (0–100 %, 0), **Stereo Link** (0–100 %, 100), **Lookahead** (0–10 ms, 0; adds latency), **Sidechain** (Internal/External), **SC High-Pass** (20–1000 Hz, 20), **Saturation** (0–100 %, 0).
New in v0.6.0, all off until you use them:

| Control | ID | Range (default) | What you hear |
|---|---|---|---|
| Punch | `presoori.punch` | −100 to +100 % (0) | Shapes the start of each hit, apart from the compression. −50: a drum steps back, a pick gets softer → +50: more snap. It follows the hit, not the level, so quiet and loud hits change alike |
| Sidechain Listen | `presoori.sclisten` | Off/On (Off) | Plays what the compressor reacts to. Turn SC High-Pass until only the part you want triggers it, then switch it off |

**The six classics** are at the end of the Character menu. The first five characters are one engine with different numbers. Each classic has its own curve, its own way of letting go and its own color, modeled on how the original is documented to behave:

| Character | What it is like | Reach for it on |
|---|---|---|
| Tube Opto | A tube leveler with a light cell. Half of the reduction is gone in about 60 ms, the rest takes 1 to 15 seconds, longer after heavy use. Ratio below 10:1 compresses, from 10:1 it limits | Vocals, bass |
| All Buttons | A fast transistor limiter with all its ratio buttons pushed in. The hit slips through, then it bites too far, and it gets dirtier the harder it works | Room mics, parallel drums, bass with attitude |
| Tube Bus | A large tube limiter. Hardly 1:1 on small peaks and 20:1 on loud ones. **Tube Time** takes the place of Attack and Release | Mixes, strings, piano |
| Diode Bridge | A broadcast compressor. Soft at first, a little thick, with a fixed attack | Drums, guitars, speech |
| Console Bus | The compressor in the middle of a large mixing desk. Nearly clean. With Auto Release, a hit is over quickly and a chorus slowly | Drum bus, whole mix |
| Talkback Smash | The one-knob limiter of a desk's talkback microphone. Flattens everything: turn only Threshold | 80s drum rooms, blended in with Mix |

The originals had fixed positions for many things, so controls that a classic doesn't have disappear in Simple and turn faint in Advanced. Where a knob has a few fixed positions, a bead on its ring shows the one in use.

| Control | ID | Range (default) | What you hear |
|---|---|---|---|
| Tube Time | `presoori.tubetime` | 1–6 (1) | Tube Bus only. 1 to 4 let go in 0.3, 0.8, 2 and 5 seconds. 5 and 6 are quick after a single hit and slow after a loud passage |
| Mid/Side | `presoori.midside` | Off/On (Off) | Compresses the middle and the sides apart, with every character. A loud vocal no longer pulls the reverb at the sides down. Stereo Link has no effect then |

> **Try This:** Load **Drums: All Buttons, Room Explodes** on a drum loop, then turn **Mix** down to 30 %. The room grows and the hits stay.

**The history graph** above the controls shows the last five seconds: the level the compressor hears rises from the bottom, and the gain reduction hangs from the top in yellow (the full height is 24 dB). Drag the pale line to set the Threshold right where the loud parts start.
**Good to know:** The "Sidechain: … (needs key input)" presets need a sidechain routed into ÄfÄX. Without a key they do nothing and the status line says **No key**. (Before v0.6.0 they compressed on their own input instead.)

---

#### Kaikuu (Delay) · key `diilei`
Stereo delay with tempo sync, ping-pong, ducking, Digital / Tape / BBD characters in the feedback loop, and two machines with several heads and a motor. Echoes keep their pitch when the time changes (50 ms crossfade) unless you turn on Repitch. **Best on:** vocals, leads, guitars, on a send.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Sync | `diilei.sync` | Off/On (On) | On: Note sets the time from your tempo · Off: Time (ms) |
| Note | `diilei.note` | 1/64 … 4/1 (1/8D) | 1/16: rhythmic flutter → 1/8D: classic throw → 1/2: big spacey |
| Feedback | `diilei.feedback` | 0–110 % (35) | 0: one echo → 35: a few → 100+: runaway, self-building (saturation keeps it musical) |
| Echo Level | `diilei.level` | 0–100 % (50) | Echo volume. The dry signal stays (see Kill Dry) |
| Tone | `diilei.tone` | 500 Hz–20 kHz (7 kHz) | 500 Hz: dark, dubby → 7k → 20k: bright, digital |
| Duck | `diilei.duck` | 0–100 % (0) | 0: echoes always loud → 60: echoes hide while you sing, bloom in gaps |
| Mode | `diilei.mode` | Digital / Tape / BBD, and Three-Head Tape / Drum Echo, see below (Tape) | Digital: clean · Tape: warm, saturated · BBD: dark (tone capped at 4.5 kHz), with a little noise |

Advanced: **Time** (1–2000 ms, 375), **Ping-Pong**, **Low Cut** (20–2000 Hz, 120), **Modulation** (0–100 %, 0), **Saturation** (0–100 %, 20), **L/R Offset** (0–50 %, 0), **Width** (0–100 %, 100), **Freeze**, **Kill Dry**, **Repitch**, **Duck Source** (Internal/External: External ducks the echoes under the sidechain key, e.g. the lead vocal, while the delay sits on another track).

New in v0.6.0, all off until you use them:

| Control | ID | Range (default) | What you hear |
|---|---|---|---|
| Smear (Simple) | `diilei.smear` | 0–100 % (0) | 20: repeats lose their edges → 50: they melt together → 100: an echo that turns into a reverb |
| Reverse | `diilei.reverse` | Off/On (Off) | Each echo plays backwards. The second repeat of a reversed echo is forwards again |
| Pattern | `diilei.pattern` | Off / Gallop / Triplets / Dotted Pair / Rising / Bouncing Ball / Scatter (Off) | Extra echoes between the main ones, at the same total loudness |
| Echo Pitch, Pitch Amount | `diilei.pitch`, `diilei.pitchamt` | Off / Octave Up / Fifth Up / Octave Down (Off), 0–100 % (50) | Each repeat is shifted again, so echoes climb or sink. Low amounts add a halo |
| Echo Filter, Filter Freq, Resonance | `diilei.filter`, `diilei.filterfreq`, `diilei.filterreso` | Off / Low-Pass / Band-Pass / High-Pass (Off), 80 Hz–12 kHz (1 kHz), 0–100 % (40) | A resonant filter on the echoes. With Low-Pass and High-Pass, a plain copy of it sits in the loop, so the repeats darken or thin out without dying early. With Band-Pass, each repeat sounds more like the filter's own note |

**The two machines** are at the end of the Mode menu. They have several playback heads and one motor:

| Mode | What it is like | Reach for it on |
|---|---|---|
| Three-Head Tape | A 70s tape echo. The heads sit a little unevenly, at about 36, 69 and 100 % of the echo time, so the echoes stumble and thicken. The tape squashes the highs first, and gets duller the slower it runs | Dub, reggae, techno chords, surf guitar, snares |
| Drum Echo | A 60s echo with a steel drum. Four heads at exact quarters of the echo time, thicker from its tubes. With the same Modulation it drifts about a third as much as tape | Slow lead guitar, organ, sequences |

| Control | ID | Range (default) | What you hear |
|---|---|---|---|
| Heads | `diilei.heads` | All, 1 to 4 alone, pairs and threes (All) | Which heads play. The last one plays at the echo time, the others before it. The tape has no head 4. However many play, the echoes stay about as loud and last about as long |
| Motor | `diilei.motor` | 20 ms–4 s (400 ms) | How long the motor takes to get to a new echo time. Short: a quick chirp. Long: the echoes slowly bend up or down |

A change of Time, Note or tempo always bends the pitch of a machine's echoes, with Repitch on or off. Pattern does nothing here, because the heads are the rhythm. Reverse plays the whole echo time backwards at once. Above 100 % Feedback a machine soon sings by itself, but never above full scale. Turn Feedback down to make it stop.

> **Try This:** Load **Reggae: Three Heads, Heavy Motor**, play one chord, and turn Note from 1/4D to 1/8 while it echoes. Then automate **Heads** to change the rhythm.

Nothing in the loop adds gain up to 100 %, so Feedback alone decides how long the echoes live. Above 95 % Feedback, runaway echoes stop at full scale instead of clipping your track. Pattern plays forwards even when Reverse is on.
**Good to know:** On a send, Kill Dry works best on. The "Send: … Echo Only" preset has it set for you.

---

#### Kaivo (Reverb) · key `riiverbi`
Algorithmic reverb: early reflections, diffusion and an 8-line modulated feedback delay network with separate bass decay. **Best on:** sends, vocals, drums, pads.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Space | `riiverbi.mode` | Room / Hall / Plate / Chamber / Arena / Hall 1978 (Hall) | Room: small, lots of reflections · Hall · Plate: dense, bright, no early reflections · Chamber · Arena: huge, with a slap off the boards · Hall 1978: an early digital hall, see below |
| Size | `riiverbi.size` | 0–100 % (50) | 0: tight box → 50 → 100: cavernous |
| Decay | `riiverbi.decay` | 0.2–20 s (2.2) | 0.3 s: ambience → 2.2 s: hall → 10 s+: endless pad |
| Pre-delay | `riiverbi.predelay` | 0–250 ms (15) | 0: glued to the source → 30–60: vocal stays upfront, reverb behind → 150+: a separate echo |
| Tone | `riiverbi.damping` | 1–20 kHz (7 kHz) | 1 kHz: dark, wool → 7 kHz → 20 kHz: shiny, can get splashy |
| Reverb Level | `riiverbi.level` | 0–100 % (30) | Reverb volume on top of the dry signal |

Advanced: **Low Cut** (20–1000 Hz, 100), **High Cut** (2–20 kHz, 16 kHz), **Early/Late** (0–100 %, 40), **Diffusion** (0–100 %, 75), **Modulation** (0–100 %, 30), **Width** (0–150 %, 100), **Bass Decay** (0.5–2×, 1.1×), **Duck** (0–100 %, 0), **Duck Source** (Internal/External), **Freeze**, **Kill Dry**.

New in v0.6.0, all off until you use them:

| Control | ID | Range (default) | What you hear |
|---|---|---|---|
| Bloom (Simple) | `riiverbi.bloom` | 0–100 % (0) | 30: a softer start → 100: no attack at all, the reverb swells up over most of a second |
| Shimmer (Simple), Shimmer Pitch | `riiverbi.shimmer`, `riiverbi.shimmerpitch` | 0–100 % (0), Octave Up / Fifth Up / Octave Down | A pitched voice sings in the tail: 15 for air, 60 for angels. The tail stays as loud as before |
| Long (4x) | `riiverbi.long` | Off/On (Off) | The tail lasts four times what Decay says, up to 80 seconds |
| Tail Shape, Tail Length | `riiverbi.tail`, `riiverbi.taillength` | Natural / Gated / Reverse, 80–2000 ms (400) | Gated: full, then stops, like an 80s snare. Reverse: swells, then stops. Both react the same to quiet and loud hits. They use Tail Length instead of Decay |
| Echo In, Echo Note, Echo Repeats | `riiverbi.echoin`, `riiverbi.echonote`, `riiverbi.echorepeats` | 0–100 % (0), 1/16–1/1 (1/8D), 0–95 % (45) | Echoes in time with the song that play into the reverb: delay and reverb in one instance |

**Hall 1978** is modeled on the first digital halls that studios could buy. The other five spaces share one modern network. This one has a network of its own: one long loop, about a second around, whose lengths never stop wandering. Each time the sound goes round, its pitch bends a little differently, so a long tail turns into a soft choir instead of ringing. The highs last about twice as long as in Hall at the same Tone.

| Control | ID | Range (default) | What you hear |
|---|---|---|---|
| Grain (Simple) | `riiverbi.grain` | 0–100 % (50) | Hall 1978 only: the rough arithmetic of the time. 0: open and clean → 50: a bandwidth of 10 kHz and a faint halo of noise that follows the tail → 100: dark and dusty |
| Bass Below | `riiverbi.bassbelow` | 80–2000 Hz (250) | Bass Decay works on what is below this frequency, in every space. 500 with Bass Decay at 1.7: a warm, slow bottom |

In Hall 1978, Modulation goes much deeper than in the other spaces: 30 is lush, 80 is a chorus in the tail.

> **Try This:** Load **Ambient: Hall 1978, Never Quite Ends** on a single piano note or a guitar, and let it ring. Then turn Grain up slowly.

**Good to know:** A vocal reverb gets muddy with Low Cut at 20 Hz. 200–250 Hz is a good place to start.

---

#### Väpättäjä (Retro Flanger) · key `flainsari`
Jet, tape, 70s studio and through-zero flanging, a rotary speaker, a pedal with a wide sweep, sweeps that rise or fall without end, and one-shot risers in time with the song. **Best on:** guitars, organs, drums, synths, transitions.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Rate | `flainsari.rate` | 0.02–10 Hz (0.25) | 0.05: slow jet plane → 0.25 → 5+: wobbly, vibrato-like. Rotary follows it only with Rotor As Rate |
| Depth | `flainsari.depth` | 0–100 % (70) | 0: static comb → 70 → 100: full sweep |
| Feedback | `flainsari.feedback` | −95 to +95 % (50) | negative: hollow, nasal · 0: soft · +80: metallic, screaming jet |
| Manual | `flainsari.manual` | 0.2–10 ms (2.5) | 0.2: high, zingy → 2.5 → 10: low, chorus-like |
| Style | `flainsari.style` | Jet / Tape / Studio 70s / Through-Zero / Rotary / Stompbox (Jet) | Jet: bright, classic · Tape: two-machine flange, softer feedback · Studio 70s: dark BBD with Age noise · Through-Zero: the sweep passes "through" the dry signal (adds latency = Manual) · Rotary: a spinning organ speaker · Stompbox: a pedal's sweep, up to 4.5 octaves wide where the first three move by less than one |
| Sweep | `flainsari.sweep` | Back and Forth / Endless Up / Endless Down / One-Shot Up / One-Shot Down (Back and Forth) | Endless: seems to rise or fall forever, at Rate · One-Shot: silent until you press Start, then one long sweep |
| Length | `flainsari.length` | 1 / 2 / 4 / 8 / 16 bars (4) | how long a one-shot takes, in the song's tempo |
| Start | `flainsari.start` | Off/On (Off) | plays the one-shot. Off and on again plays it once more |
| Rotor | `flainsari.rotor` | Slow / Fast / Brake / As Rate (Slow) | for Rotary: 0.8 or 6.7 turns a second, stopped, or as fast as Rate |

Advanced: **Sync**, **Note** (default 1/1), **Stereo Phase** (0–180, 45; it was 90 before v0.7.0, but in mono 45 keeps far more of the sweep), **LFO Shape** (Sine/Triangle/Random; for Back and Forth), **Age** (0–100 %, 20; darkens, adds noise in Studio 70s), **Auto Gain** (On; Off in projects saved before v0.6.0) keeps a deep sweep as loud as the input.
**The rotary speaker:** set Style to Rotary and play the Rotor switch, or automate it: Slow under the verse, Fast on the last chord. A horn turns for the highs and a drum for the lows. The horn takes about a second to change speed and the drum about four, as in the heavy wooden cabinets behind electric organs. Depth is how strongly it swings, Stereo Phase the angle between the two microphones, and Feedback at 0 % the purest sound. Sweep and LFO Shape rest in this style, because a rotor only goes round. There is no dry sound in it, so blend with Mix if you want some.
**A riser that ends on the drop:** Sweep One-Shot Up, Length 4 bars, and automate Start to switch on exactly four bars before the drop. The dry sound is back on the downbeat.
**Good to know:** Feedback near ±95 % whistles on full mixes. Under 60 % is a comfortable range on buses.

---

#### Piu-Pau (Phaser) · key `feisseri`
2 to 24 allpass stages, OTA-style feedback, an Endless (barber-pole) mode and a 60s pedal with a light bulb inside. **Best on:** keys, guitars, pads, hats.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Rate | `feisseri.rate` | 0.02–10 Hz (0.4) | 0.1: slow swirl → 0.4 → 6: fast warble |
| Depth | `feisseri.depth` | 0–100 % (70) | sweep range |
| Feedback | `feisseri.feedback` | −95 to +95 % (40) | 0: gentle → 40 → 90: peaky, vocal, whistly |
| Stages | `feisseri.stages` | 2/4/6/8/12/16/24 (4) | 2: subtle → 4: classic pedal → 24: deep, jet-like with many notches |
| Center | `feisseri.centre` | 100 Hz–5 kHz (800) | where the sweep sits: low = throaty, high = airy |
| Style | `feisseri.style` | Vintage / Modern / Endless / Lamp (Vintage) | Vintage: warm pedal · Modern: clean · Endless: rises forever · Lamp: an uneven throb, see below |
| Follow | `feisseri.follow` | −100 to +100 % (0) | +: harder notes push the sweep up · −: they push it down. Works at any input level |
| Sharp | `feisseri.sharp` | 0–100 % (0) | 0: the classic phaser → 50: vowels appear → 100: thin, whistling notches |

Advanced: **Sync**, **Note** (1/1), **Stereo Phase** (0–180, 90), **Auto Gain** (On; Off in projects saved before v0.6.0), **Follow Fall** (20–2000 ms, 200; how quickly Follow lets go), **Vibrato** (Off; `feisseri.vibrato`: leaves the dry sound out, so the pitch wobbles instead of the tone. Works in every style).

**Lamp** works like the late-60s pedals that were built to imitate a rotating speaker. A light bulb shines on four light-sensitive resistors, and each of them moves a stage of its own. Two things make it limp instead of swirl:
- The four stages sit far apart, so the two notches are wide and uneven.
- The bulb lights up faster than it goes out. The sweep hurries up and dawdles down, and gets smaller when Rate is high, because the bulb can't keep up.

For the classic sound, set Feedback and Stereo Phase to 0 and Rate between 1 and 2 Hz. Center moves all four stages together; 800 Hz is where the original has them. This style has no use for Stages and Sharp, so they step aside. Raise Stereo Phase and each side gets a bulb of its own.

> **Try This:** Load **Psychedelic: Slow Lamp, Big Guitar** on a guitar with some drive before it. Then turn **Vibrato** on and Rate up to 5 Hz.

**Good to know:** 24 stages with heavy feedback eat the fundamental of a bass. Fewer stages or less feedback keep it solid.

---

#### Räyhääjä (Distortion) · key `dissari`
Anti-aliased distortion (ADAA plus 2× or 4× oversampling): six shapers plus seven pedal/amp voicings, and a speaker cabinet. **Best on:** guitars, bass, drums, synths, vocals for character.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Drive | `dissari.drive` | 0–48 dB (12) | 0: clean warmth → 12: crunch → 30+: full distortion → 48: wall |
| Character | `dissari.character` | Warm Tube / Tape / Crunch / Fuzz / Rectify / Fold / Green Overdrive / Rodent Distortion / Germanium Fuzz / Triangle Fuzz / Plexi Crunch / British Stack / US Clean Amp (Warm Tube) | Tube/Tape: soft · Crunch: amp-ish · Fuzz: square, splatty · Rectify: octave-up, harsh · Fold: wavefolder, metallic · the rest: pedal and amp voicings |
| Tone | `dissari.tone` | −100 to +100 % (0) | −: dark, woolly → 0 → +: bright, fizzy |
| Auto Gain | `dissari.autogain` | Off/On (On) | On: more Drive ≠ louder |
| Cabinet | `dissari.cabinet` | Off / 1x12 Open Back / 2x12 Vintage / 4x12 British / 4x10 Bass / Radio Speaker (Off) | Speaker voicing after the tone. Radio Speaker = small and boxy, lo-fi |

Advanced: **Bias** (0–100 %, 0; asymmetry, even harmonics), **Dynamic Drive** (0–100 %, 0; harder hits drive harder), **Pre High-Pass** (20–1000 Hz, 20), **Post Low-Pass** (1–20 kHz, 20 kHz), **Quality** (Good 2× / Best 4×).
New in v0.6.0, all off until you use them:

| Control | ID | Range (default) | What you hear |
|---|---|---|---|
| Clean Low | `dissari.cleanlow` | Off, 20–500 Hz (Off) | Everything below this frequency skips the distortion and comes back untouched. 100–150 Hz: a bass keeps its weight while the top growls → 300 Hz+: only the edge is dirty |
| Own Cabinet | `dissari.owncab` | Off/On (Off) | Uses the cabinet file you loaded instead of the built-in cabinets |
| Level | `dissari.level` | −24 to +12 dB (0) | Volume after the distortion and cabinet |

With Clean Low, keep **Mix** at 100 %: the split turns the phase around its frequency, so blending the dry sound back in thins the bass.

**Your own cabinet:** press **Load cabinet** at the bottom, or drop a file on the strip. It takes speaker recordings (impulse responses) as WAV, AIFF or FLAC; the first half second is used and the level is evened out for you. The file's path is saved with the project and with your own presets, so keep the file where it is. If it is missing, the strip says so and the built-in Cabinet plays instead.
**Good to know:** On a lead vocal, Fuzz or Rectify at full Drive and 100 % Mix makes the words hard to follow. Mix at 30–45 % keeps them clear.

---

#### Murskaaja (Bitcrusher) · key `bittikrassari`
Bit depth and sample-rate reduction, wobble, noise, four converter models (Free, Sampler, Console, Broken Digital), **45 to 33**, the old sampling trick, and **Beat Glitch**, which cuts the sound up in time with the song. **Best on:** drums, synths, vocals for FX.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Bits | `bittikrassari.bits` | 1–16 bit (8) | 1–4: fizz and gated buzz → 8: game console → 12: 80s sampler → 16: clean |
| Rate | `bittikrassari.rate` | 200 Hz–48 kHz (11025 Hz) | 2 kHz: metallic aliasing, robot → 11 kHz: AM radio → 40 kHz: almost clean |
| Noise | `bittikrassari.noise` | 0–100 % (0) | hiss under the signal |
| Wobble | `bittikrassari.wobble` | 0–100 % (0) | modulates the rate: 0 → 30 warble → 100 seasick sweep |
| Model | `bittikrassari.model` | Free / Sampler / Console / Broken Digital (Free) | Sampler: 80s drum sampler · Console: 8-bit game console · Broken Digital: failing codec, freezes and dropouts |
| 45 to 33 | `bittikrassari.trick` | Off/On (Off) | On: as if the record was sampled at 45 rpm and tuned back down. Darker on top, with a sandy grit, at the same pitch and tempo |
| Level | `bittikrassari.level` | −24 to +12 dB (0) | Volume after crushing |
| Beat Glitch | `bittikrassari.beat` | Off / Stutter / Tape Stop / Reverse / Gate (Off) | Stutter: repeats the first slice · Tape Stop: slows to a standstill · Reverse: plays each slice's predecessor backwards · Gate: opens and closes in a pattern |
| When | `bittikrassari.beatwhen` | All the Time / Every 2nd Beat / Last Beat / Last 2 Beats / Last Beat of 2 Bars / Last Bar of 4 / Now and Then (Last Beat) | which part of the song it works on; the rest plays as usual |

Advanced: **Wobble Rate** (0.05–20 Hz, 2), **Quantizer** (Linear / Mu-law / Soft Input), **Anti-Alias** (Off), **Smooth Output** (Off), **Jitter** (0–100 %, 0), **Glitch** (0–100 %, 30; how often Broken Digital breaks), **Slice** (1/64 to 4 bars, 1/16; the length of each piece), **Gate Pattern** (Straight, Off-Beat, Gallop, Trance, Stabs, Double, Broken, Long and Short), **Wobble Sync** (Off) and **Wobble Note** (1/8).
**45 to 33:** Early samplers had room for only a few seconds. So producers played a 33 rpm record at 45, sampled it, and tuned it down again on the machine. That left about a quarter fewer samples for the same music, and the machine played some of them twice to get the pitch right. The switch does both, with any Model, and nothing gets slower or later. The status line shows the rate that is left: at 26 kHz it is 19.3 kHz. For the classic sound, take the Sampler model, 12 bits and 26 kHz, or load **Sampler: 45 to 33, the Whole Break**. It is easiest to hear on chords, bass and vocals, because drums hide some of the grit. A lower Rate makes it stronger. The Free model with Anti-Alias on and Smooth Output off leaves the grit unfiltered, as in **Sampler: 45 to 33, Bare Output**.
**Beat Glitch only:** set Bits to 16 and Rate to 48 kHz, and Murskaaja cuts without crushing. It follows the song position, so the glitches land in the same place every time, also in a bounce. Bars are counted in 4/4.
**Good to know:** Below 6 bits at 100 % Mix, a vocal turns into a robot. For a clearer voice, try 10–12 bits, or Mix at 50–70 %.

---

#### Nakkimuki (Fattener) · key `nakkimuki`
"Make it greasier." Two macros drive multiband saturation, psychoacoustic bass, parallel squash and an exciter, all loudness-matched. **Lard** adds punch: a transient shaper, a squashed parallel layer and low-end weight. **Best on:** drums, bass, kicks, snares, vocals.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Fat | `nakkimuki.fat` | 0–100 % (35) | body and weight: 0 → 35 thick → 100 chunky, dense |
| Grease | `nakkimuki.grease` | 0–100 % (20) | saturation and grit: 0 clean → 20 → 100 sizzling |
| Lard | `nakkimuki.lard` | 0–100 % (0) | punch: 0 → 40 every hit jumps → 100 smashed, huge |
| Sub Note | `nakkimuki.subnote` | 0–100 % (0) | a deep, clean tone that follows the note: 0 off → 50 a thin kick or bass gets its bottom back → 100 a real sub |
| Source | `nakkimuki.source` | Drums / Bass / Vocal / Synth / Mix Bus / Kick / Snare / Hat / Cymbals (Drums) | Re-maps the crossovers and how hard each region is pushed. **Set this to what you're processing.** |
| Auto Gain | `nakkimuki.autogain` | Off/On (On) | On: fatter, not louder |
| Level | `nakkimuki.level` | −24 to +12 dB (0) | Extra volume before Ceiling Clip. Short hits (hats, snares) can come out quieter than a steady sound; this makes up for it |

Advanced: **Low Drive, Mid Drive, Exciter, Sub Weight, Squash** (each 0–200 %, 100), **Ceiling Clip** (On), **Mono Bass** (On), **Sub Octave** (Auto / Same / One Down: where Sub Note sits. Auto plays it an octave down when the note is above about 78 Hz), **Quality** (Eco / High 2x: oversampled saturation, less harshness on bright sources, a few samples of latency).
**Sub Note:** finds the note of a kick or bass, even when its own lowest tone is missing, and plays a sine under it. It fills in only what isn't there, so a bass that is already deep hardly changes. It follows one note at a time, so leave it at 0 on chords and on a whole mix.
The bars on the faceplate show how loud the lows, mids and highs are before and after.
Since v0.5.0 Ceiling Clip no longer adds about 3 dB to everything, so Nakkimuki at its default is as loud as the input. Older projects get the corrected level too.
Since v0.8.0 the top end is no longer dulled and every Source is tuned on real recordings. Older projects get this too: basses and kicks come out 1 to 3 dB brighter.
**Good to know:** On a vocal, Source sounds best on Vocal instead of Drums (or start from **Vocal: Upfront**).

---

#### Kuri-Kalle (Hard Limiter) · key `limitteri`
Lookahead true-peak limiter with loudness targets and Learn Gain. **Best on:** the master, last in the chain.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Gain | `limitteri.gain` | 0–24 dB (0) | how hard you push into the ceiling: 0 → 4 typical → 10+ squashed |
| Clip | `limitteri.clip` | 0–6 dB (0) | shaves this much off short peaks before the limiter has to turn the whole song down: 0 off → 3 the snare still cracks → 6 as loud as it goes. Long notes are left alone |
| Ceiling | `limitteri.ceiling` | −12 to 0 dB (−1) | max output peak. −1 dB is safe for streaming |
| Release | `limitteri.release` | 1 ms–1 s (80 ms) | 1 ms: loud but distorts lows → 80 → 500+: smooth, more pumping |
| Style | `limitteri.style` | Transparent / Punchy / Loud / Safe (Transparent) | Punchy: faster release, ≥1 ms lookahead · Loud: soft-clips the top 2 dB first · Safe: slower, 0.3 dB lower ceiling, ≥3 ms lookahead |
| Target | `limitteri.target` | Off / Streaming −14 / Apple Music −16 / Podcast −16 / CD −9 / Club −8 / YouTube −14 / Amazon Music −14 / Deezer −15 / Broadcast EBU R128 −23 / Broadcast ATSC A/85 −24 (Streaming −14) | Loudness for Learn Gain |
| Learn Gain | `limitteri.learn` | Off/On (Off) | Play ~6 s of music; it sets Gain to hit the Target, then switches off |

Advanced: **Lookahead** (0.5–10 ms, 2; = latency), **True Peak** (On), **Stereo Link** (0–100 %, 100: both sides are turned down together. Lower keeps a hit on the left from ducking the right), **Dither** (Off / 16-bit / 24-bit).
**Loud without the pumping:** raise Gain until the gain reduction passes 4 dB, then raise Clip until it is back under 3. On our test mix at −9 LUFS, 3 dB of Clip took the limiter from 7 dB of work to 2.5.
**Loudness figures:** the ledger beside the graph reads the finished sound, as in Maisteri. Click it at the top of the song to start afresh.
**Good to know:** Dither is made for your final export. Everywhere else it can stay off.

---

#### Shhh! (De-Esser) · key `diiassari`
De-esser with a level-independent (Relative) detector, split-band or wideband reduction and Auto-Track that follows the "s". **Best on:** vocals, also cymbals and acoustic guitar squeak.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Threshold | `diiassari.threshold` | −40 to 0 dB (−14) | 0: rarely acts → −14 → −35: every "s" and "t" gets hit |
| Frequency | `diiassari.freq` | 2–16 kHz (6.5) | 4–5 kHz: deep voices → 6.5 → 9–10 kHz: bright female, airy |
| Max Reduction | `diiassari.range` | 0–24 dB (10) | cap on how much it can cut: 4 natural → 10 → 20 lispy |
| Harsh Mids | `diiassari.harsh` | 0–100 % (0) | softens the hard edge of loud vowels around 3 kHz, only while it stands out: 0 off → 50 calmer → 100 shouting loses its edge |
| Mode | `diiassari.mode` | Split-band / Wideband (Split-band) | Split-band: cuts only the "s" range · Wideband: turns the whole voice down on "s" (smoother, more natural on some voices) |
| Listen | `diiassari.listen` | Off/On (Off) | Hear only what Shhh! removes. If you hear words, not just "sss", it's cutting too much |

Advanced: **Auto-Track** (On), **Mids Frequency** (1.5–6 kHz, 3.2: where Harsh Mids works), **Detection** (Relative / Absolute / Full Mix), **Part** (All / Mid / Side), **Sidechain** (Internal/External: External listens to a key signal for the esses, e.g. an unprocessed vocal copy), **Attack** (0.1–10 ms, 0.5), **Release** (5–300 ms, 50), **Lookahead** (0–5 ms, 0: catches the first bite of an S too, and adds the same latency).
**Detection:** Relative suits a voice on its own, sung quietly or loudly. Absolute goes by level. **Full Mix** finds the singer's S in a finished song and leaves the hats alone.
**Part:** Mid works on the middle only, where the singer usually is, and doesn't touch the sides. Side is the other way round, for cymbals that spit.
**A sharp singer in a finished song:** load **Mix Bus: Sharp Singer, Finished Song**, turn on Listen and set Threshold so that you hear only "sss".
**Good to know:** While Listen is on, you hear only the removed esses, not your vocal. Turn it off when you have finished setting up.

---

#### Monistaja (Chorus) · key `chorus`
Up to 8 voices, plus models of classic hardware: Poly 60 I/II/I+II, Poly 8, Blue Pedal. **Double** is not a chorus: it adds the same part played or sung again. Depth is detune in cents, so a faster Rate doesn't also go more out of tune. **Best on:** synths, keys, clean guitars, backing vocals.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Rate | `chorus.rate` | 0.02–10 Hz (0.6) | 0.1: slow shimmer → 0.6 → 5+: vibrato-ish |
| Depth | `chorus.depth` | 0–100 % (35) | detune: 10 subtle double → 35 → 80 seasick |
| Voices | `chorus.voices` | 1–8 (4) | 1: simple pedal → 4 → 8: ensemble, string-machine thick |
| Width | `chorus.width` | 0–150 % (100) | 0: mono → 100 → 150: extra wide |
| Chorus Level | `chorus.level` | 0–100 % (60) | chorus volume on top of the dry |
| Style | `chorus.style` | Modern / Ensemble / Dimension / Tape / Poly 60 I / Poly 60 II / Poly 60 I+II / Poly 8 / Blue Pedal / Double (Modern) | Poly 60 modes have fixed rate and depth like the original buttons, so Rate, Depth and Voices do nothing there |
| Timing | `chorus.timing` | 0–100 % (40) | Double only: how loosely the doubles follow. 10: a tight, careful take → 40 → 100: a sloppy crowd, up to 28 ms late |

Advanced: **Delay** (2–30 ms, 10), **Feedback** (−80 to +80 %, 0), **Tone** (1–20 kHz, 12 kHz), **Low Cut** (20–1000 Hz, 120), **Drift** (0–100 %, 20), **Warmth** (0–100 %, 10), **Sync**, **Note** (1/1), **Kill Dry**.
**Double:** every voice is two separate takes, one on each side, that wander in time and pitch on their own. The original stays alone in the middle, so the center is as solid as before, and in mono nothing hollows out. Depth sets how far out of tune, Rate how restless. Voices 1 is a classic double, 2 a quad-tracked guitar, 8 a crowd.
**Good to know:** A bass stays mono and solid when Low Cut keeps the chorus above 120 Hz.

---

#### Löyly (Analog Warmth & Grain) · key `loyly`
Analog stages (Tube, Tape, Console, Transformer, Vinyl), music-following grain, wow and flutter. Loudness-matched. The thermometer shows the "sauna temperature" (60 °C + Warmth/2). **Best on:** everything that sounds too clean.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Warmth | `loyly.warmth` | 0–100 % (40) | 0: clean → 40: rich → 100: saturated, compressed |
| Grain | `loyly.grain` | 0–100 % (15) | hiss and texture that follow the music (never hisses on its own): 0 → 15 → 60 dusty |
| Character | `loyly.character` | Tube / Tape / Console / Transformer / Vinyl (Tube) | Tube: forward mids, soft top · Tape: full lows, rounded top · Console: tight, present, open · Transformer: heavy lows, scooped mids · Vinyl: narrow, dusty, crackly |
| Tone | `loyly.tone` | −100 to +100 % (0) | −: darker, older → +: brighter |
| Wobble | `loyly.wobble` | 0–100 % (0) | tape wow: 0 → 20 subtle drift → 100 broken tape machine |
| Worn | `loyly.worn` | 0–100 % (0) | the state of the machine: 0 hi-fi → 25 a tired tape → 60 the tone sags and the sound drops out → 100 barely working |
| Auto Gain | `loyly.autogain` | Off/On (On) | warmer ≠ louder |

Advanced, *Color*: **Even Harmonics** (0–100 %, 35), **Body** (0–100 %, 30), **Age** (0–100 %, 20), **Quality** (Eco / High 2x: the analog stages run oversampled, cleaner top end), **Character Depth** (0–100 %, 100; how much of the character's own tone comes through. Projects saved before v0.7.0 load with 0 %, which is how the characters sounded then). *Grain and wobble*: **Crackle** (0–100 %, 0; soft ticks that stay below the music, fewer and quieter at low settings), **Grain Tone** (1–16 kHz, 6 kHz), **Flutter** (0–100 %, 35), **Stereo Drift** (0–100 %, 30).
**Good to know:** Wobble and Worn suit single tracks better than the master. Pitch drift on a whole mix sounds like a fault, not a vibe.

---

#### Suodatin (Filter) · key `suodatin`
Two filters (A, and B tuned relative to A) in five routings. 21 types: Poly, Ladder, Grit, State, Comb, Vowel (the eight Finnish vowels U O A Ä E Ö Y I), Ring Mod and two frequency shifters. Three modulators: envelope follower, LFO, 8-step sequencer. Resonance is capped below self-oscillation. **Best on:** synths, drums, basses, transitions.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Type | `suodatin.type` | 21 types (Ladder 24 LP) | LP = remove highs, HP = remove lows, BP = telephone-ish, Comb = metallic, Vowel = talking, Ring Mod = bells and robots, Shift Up / Shift Down = everything slides out of tune |
| Cutoff | `suodatin.cutoff` | 20 Hz–20 kHz (1.2 kHz) | on a LP: 200 Hz underwater → 1.2 k muffled → 20 k open |
| Resonance | `suodatin.resonance` | 0–100 % (25) | 0: smooth → 50: vocal peak → 90+: squelchy, acid |
| Drive | `suodatin.drive` | 0–100 % (10) | density and grit, not volume |
| Envelope | `suodatin.envamount` | −100 to +100 % (0) | +: louder notes open the filter (auto-wah) · −: louder notes close it |
| LFO Depth | `suodatin.lfodepth` | 0–100 % (0) | how far the LFO moves Cutoff |
| LFO Rate | `suodatin.lforate` | 0.02–20 Hz (1) | slow sweep → fast wobble (or Sync in Advanced) |

Advanced: *Routing* **Routing** (Single / Serial / Parallel / Stereo A-left B-right / Mid-Side), **A/B Balance**, **Stereo Spread** (±24 st). *Filter B* **B Type, B Offset** (±48 st, +12), **B Resonance**. *Envelope* **Attack, Release, Sensitivity, Sidechain**. *LFO* **Shape** (7 shapes), **Sync, Note, Stereo Phase**. *Sequencer* **Amount, Steps** (2–8), **Step Length**, **Glide**, **Step 1–8**, **Pattern** (Own Steps, Rise, Fall, Arch, Zigzag, Stairs, Off-Beats, Pump, Trance, Gallop, Acid; anything but Own Steps replaces the Step knobs). **Formant** (±12 st, 0): a bigger or smaller voice saying the same vowel. **Level** (−24 to +12 dB, 0). **Auto Gain** (On; Off in projects saved before v0.5.0) keeps a filtered sound about as loud as the input, and catches up at once when you change the Type.
**Ring Mod and Shift:** Ring Mod multiplies the sound by a tone at Cutoff. Shift moves every frequency by the same number of Hz, a twentieth of Cutoff, and the status line shows it. Under 10 Hz with Resonance up and Mix near 50 %, it becomes an endless spiral.
**Good to know:** Drive and Resonance add up quickly on a full mix. When the check-engine lamp lights, turn one of them down.

---

#### Peikko (Pitch & Formant) · key `peikko`
Moves the note and the size of whoever sings it, each without the other. Turn only **Formant** and the same tune is sung by a giant or a goblin. Turn only **Pitch** and the same person sings it higher or lower. Underneath, the sound is cut into short pieces and put together again, so the pieces can also be shuffled, spread out or stopped. The troll on the faceplate is as big as the sound, and Freeze turns it to stone. **Best on:** vocals, drums, basses, pads, transitions.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Mode | `peikko.mode` | Voice / Drums / Texture (Voice) | Voice: a singer, a bass, anything that plays one note at a time · Drums: every hit stays in time · Texture: chords, pads and whole songs. **Set this to what you're processing.** |
| Pitch | `peikko.pitch` | −24 to +24 st (0) | the note, in whole semitones: −12 an octave down → 0 as it was → +12 an octave up |
| Formant | `peikko.formant` | −12 to +12 st (0) | the size: −12 giant → −3 bigger singer, deeper drum → 0 → +3 smaller → +12 goblin |
| Grain | `peikko.grain` | Auto, 10–400 ms (Auto) | how long the pieces are: Auto fits them to the sound · 30 rough and fluttering → 150 vowels hang in the air → 400 slow, smeared, robotic |
| Scatter | `peikko.scatter` | 0–100 % (0) | takes the pieces from further back: 20 loosened → 50 a blur → 100 the words fall apart. In Texture, stay below 30 to keep the rhythm. In Drums the hits between the main kicks and snares swap places |
| Spread | `peikko.spread` | 0–100 % (0) | a second voice at the sides: 30 wider → 100 all around you. In mono it cancels out and leaves the original |
| Freeze | `peikko.freeze` | Off/On (Off) | holds this moment until you let go. In Drums the last hit rolls on in time |
| Repeat | `peikko.repeat` | Off / Last Beat / Last Half Bar / Last Bar / Last 2 Bars (Off) | plays what you just heard again, in time with the song |
| Repeat When | `peikko.repeatwhen` | Until Off / Last Beat of Bar / Last Half of Bar / Every 2nd Bar / Last 2 Bars of 4 / Last Bar of 4 / Last Bar of 8 (Until Off) | where in the phrase it repeats. Until Off goes round until you set Repeat to Off |

Advanced: **Fine** (−100 to +100 cents, 0). For Voice only: **Melody** (Own keeps the tune, Nearest Note tunes it to the closest semitone, One Note sings it all on one note), **Note** (C1–C6, A3: the note for One Note. C4 is middle C, which FL Studio calls C5), **Glide** (0–500 ms, 30: how slowly the voice slides to its new note. 0 is a robot).
**Harmonies:** every note moves by the same distance, so octaves, a fifth (+7) and a fourth (−5 or +5) stay in key nearly everywhere, and a third doesn't. The presets that join a song use only those. Mix sets how loud the second voice is, and the whole stays as loud as it was.
**Drums:** Pitch works like tuning a drum: lower is also bigger and darker. Formant changes the size and leaves the timing and the pitch of the hit alone. Scatter keeps the beat: the main kicks and snares stay where they are, and softer hits and hats swap places. Where every hit is a strong one, as on congas, those on your DAW's beats stay.
**Repeat:** the quickest way in is the preset **Rhythmic: Last Bar Repeat**: bars 1 to 3 play as they are, and bar 4 plays bar 3 again. Pick a short Repeat and a long When for a fill: Last Beat with Last Bar of 4 plays one beat four times. To do it by hand, leave When at Until Off and automate Repeat: switch it on where the repeat should begin and off where the song should go on. A switch that comes just before a beat waits for the beat. If Repeat is on when playback starts, one round plays first. Repeat follows your DAW's tempo and time signature and only works while the song plays. Below 60 BPM (in 4/4) there is room for one bar, so Last 2 Bars repeats one. Pitch, Scatter and the rest are in what comes again, exactly as you heard them.
**Freeze:** switched on in silence it waits for the next sound, and if a pad is just opening up it waits until it has. Automate it for a breakdown.
Peikko is always as loud as what goes in, and always 40 ms late. The DAW evens that out, but don't sing through it live.
**Good to know:** Voice listens for one note at a time, and a chord makes it stumble. For chords, there is Texture.

---

#### Takakontti (Bass Booster) · key `takakontti`
More bass with three knobs. *Takakontti* is Finnish for a car's boot, and that's where the subwoofer goes. **Boost** makes the lows deeper, **Presence** makes them audible on speakers that have no lows, and **Even Out** makes every note carry. **Best on:** basses, 808s, kicks, drum loops, a thin mix.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Boost | `takakontti.boost` | 0–15 dB (5) | lifts about two octaves around Frequency: 2 a little warmer → 6 clearly deeper → 12+ the boot lid rattles |
| Presence | `takakontti.presence` | 0–100 % (25) | adds overtones of the bass note, equally for quiet and loud notes: 20 fuller → 50 you hear the bass on a laptop → 80+ the overtones lead |
| Frequency | `takakontti.frequency` | 30–160 Hz (65) | where the lift is: 45 deep 808s → 55 kicks → 80 bass guitars → 120 the warmth of a small speaker |
| Even Out | `takakontti.even` | 0–100 % (0) | lifts weak notes and holds back booming ones, by up to 9 dB: 40 steadier → 70 every note carries → 100 all the same |
| Level | `takakontti.level` | −24 to +12 dB (0) | volume after the boost |

Advanced: **Original Bass** (On): off takes out the deep lows and leaves the overtones, for a phone or to make room for a kick. **Mono Bass** (Off): puts the lowest notes in the middle.
**Finding Frequency:** turn Boost up high, sweep Frequency until the bass blooms, then turn Boost back down.
**Which one, Takakontti or Nakkimuki?** Takakontti lifts the bass and leaves the rest of the sound alone. Nakkimuki thickens and saturates all of it, and its Sub Note can play a low note that isn't there.
**Good to know:** 6 dB more bass needs up to 6 dB more room, so keep an eye on the meter and turn Level down when Out goes into the red.

---

#### Viritys (Pitch Correction) · key `viritys`
Sings in tune, whether the singer did or not. *Viritys* is Finnish for tuning, and also for what a teenager does to a moped. It listens for the note, picks the nearest one that your song allows, and moves the voice there while the singer stays the same person. Slow it is a repair that nobody hears; at 0 ms it is the hard, stepped sound of modern pop and rap; with **Mumble** it is the melodic mumble rap sound. On the speedometer the thin hand is the note that was sung and the big hand the note that comes out; click a note there to leave it out or allow it. **Best on:** one voice at a time, and also basses, guitar leads and synth leads that play one note at a time.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Key | `viritys.key` | C to B (C) | the key of your song. The menu says Any while all twelve notes are allowed. Choosing a key leaves out the notes that aren't in it, at once |
| Scale | `viritys.scale` | Chromatic / Major / Minor / Harmonic Minor / Major Pentatonic / Minor Pentatonic / Blues / Dorian / Phrygian / Lydian / Mixolydian / My Notes (Chromatic) | which notes are allowed. Chromatic is all twelve: it works in every song, but a note that is more than half a semitone off lands on the wrong neighbor |
| Find Key | `viritys.findkey` | Off/On (Off) | listens to the voice, sets Key and Scale once it is sure, and switches itself off |
| Speed | `viritys.speed` | 0–400 ms (40) | how long the way to the note takes: 0 hard steps → 15 radio tight → 40 to 80 natural → 200+ only held notes are tuned |
| Shortest Note | `viritys.shortest` | 30–400 ms (160) | it never jumps to a note that lasts less than this: 60 lets fast runs through (32nd notes at 120 BPM) → 160 holds slips and wobbles still → 250+ long, calm notes from a rough take |
| Correct | `viritys.correct` | 0–100 % (100) | how far it goes: 50 half of the way, 100 all the way |
| Humanize | `viritys.humanize` | 0–100 % (0) | lets held notes keep their small slides and unsteadiness: 30 livelier → 60 natural |
| Flutter | `viritys.flutter` | Off/On (Off) | Off holds one note for as long as the singer means one, and a vibrato comes through as it was sung. On jumps rapidly between notes on every slide and vibrato, as in mumble rap |
| Formant | `viritys.formant` | −12 to +12 st (0) | the size of the singer: −3 bigger → 0 → +3 smaller. The note stays |
| Mumble | `viritys.mumble` | 0–100 % (0) | closes the mouth: 25 softer → 55 slurred → 100 half asleep. Vowels run into each other, S sounds and breath step back, and every word is about as loud |
| Harmony | `viritys.harmony` | Off / Octave Below / Octave Above / Third Below / Third Above / Fifth Above / Third and Fifth / Two Octaves (Off) | other voices that sing along. Thirds and fifths follow the scale, so they stay in key |
| Harmony Level | `viritys.harmonylevel` | −30 to 0 dB (−8) | how loud the other voices are: −14 felt → −8 heard → 0 as loud as the lead |

Advanced: **Vibrato** (0–100 cents, 0) and **Vibrato Rate** (3–9 Hz, 5.5) add a vibrato to held notes. **Voice** (Any, Low Voice, High Voice, Instrument): choose who is singing if you hear a note jump by an octave. **Live** (Off): 10 ms late instead of 200, for singing through it. It then hears less of what comes next, so its notes are less steady: record with it and mix without it. **Tolerance** (0–50 cents, 0): notes that are off by less are left alone. **Trills** (0–100 %, 35): how easily Flutter jumps to the next note. **Transpose** (−12 to +12 st, 0). **A4** (425–455 Hz, 440). **Strict Key** (Off): never sings a note outside the key, however clearly it was sung. **Notes** (C to B): a switch for each note, showing what the key allows. Switch one and Scale becomes My Notes: the notes you had, with or without that one.
**Set the key first.** It helps more than any other control here: a voice that is off lands on a note of your song instead of the one beside it. Switch Find Key on and play the verse or the chorus. It takes from 4 seconds of held notes to half a minute, and says "Not sure yet" for as long as two keys fit about as well. It can mistake a key for its relative, such as A minor for C major. For tuning that makes no difference, because the notes are the same. Presets leave Key, Scale, A4, Strict Key, Notes and Live as they are, so you can try them all in your song.
**Notes outside the key.** With a key set, a note that isn't in it only gets through if it is clearly meant: held for an eighth of a second or longer, right on the pitch, by a singer who has been in tune. Otherwise the nearest note of the key wins. If a blue note doesn't get through, allow it on the dial. If a wrong one does, switch Strict Key on. Live, Flutter and My Notes are always strict.
**The mumble rap sound** is four things: Speed at 0, Flutter on, singing or rapping that slides between notes, and a mouth that hardly opens. For the calmer kind, where every note is held, switch Flutter off. Start with **Start Here: Vocal, Mumble Rap**, or load the stack **Hip-Hop: Mumble Rap, Ready to Record**, which adds the de-esser, compressor, echo and reverb. Record with long vowels and lazy slides: the more the voice moves, the more there is to step.
**A rough take that jumps around:** turn Shortest Note up until it calms down, or start with the preset **Fix: Rough Take, No Jumps**. If fast runs or ornaments go missing, turn it down. A 32nd note lasts 7,500 divided by the tempo: 62 ms at 120 BPM, 44 ms at 170. Shortest Note does nothing while Flutter is on.
**The natural sound:** Speed 35 or slower, Humanize 40 or more. Leave Flutter off.
**Where in the chain:** first, before compressors, distortion, delay and reverb. It needs to hear one clean voice.
Breath and S sounds pass through untouched. The voice comes 200 ms late, because Viritys listens ahead before it chooses a note. The DAW evens that out when a song plays. To hear yourself while you sing, switch Live on (10 ms).
**Which one, Viritys or Peikko?** Viritys knows the key of the song and makes a voice sing it. Peikko moves everything by the same distance, and also takes drums and chords.
**Good to know:** Viritys listens for one note at a time, so it suits a single voice or instrument better than chords or a whole song.

---

#### Tuiske (Vocal Air) · key `tuiske`
Brings out the breath and the shine of a voice without making it sharp. *Tuiske* is snow that the wind drives. It copies a trick from the 1970s, when engineers ran voices through half of a tape noise reduction system: what is quiet in the highs comes up, what is loud stays as it was. An equalizer would lift both. The windsock fills with what is being added right now. **Best on:** lead and backing vocals, spoken voices, acoustic guitar, strings, overheads and room mics.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Air | `tuiske.air` | 0–100 % (50) | the top, from 9 kHz: 30 a little shine → 65 expensive → 100 breath in front of everything (up to 15 dB on the quietest sounds) |
| Presence | `tuiske.presence` | 0–100 % (20) | from 3 kHz up: 10 hardly there → 40 clear words → 80 the full old trick. It adds to Air |
| Body | `tuiske.body` | 0–100 % (0) | the same for 100 Hz to 3 kHz: soft words come closer |
| Crush | `tuiske.crush` | 0–100 % (0) | presses the whole sound to one level from both sides: 30 even → 60 pumping → 90 a crushed room mic |
| S Guard | `tuiske.guard` | 0–100 % (60) | tells an S from a breath and lifts the S less: 0 off → 100 an S gets almost nothing |
| Level | `tuiske.level` | −24 to +12 dB (0) | volume after the lift |

Advanced: **Reach** (−60 to 0 dB, −32): how loud a sound may be and still be lifted. Higher reaches full words, lower only breath and the ends of words. **Follow Level** (On): judges quiet and loud by how loud your track usually is, so a preset does the same to a quiet recording as to a loud one. Off goes by the level as it is, like the old units. **Hiss Floor** (−100 to −40 dB, −66): what is quieter is noise and isn't lifted. **Recovery** (20–500 ms, 80): how soon the lift is back after a loud sound. **Air From** (5–14 kHz, 9) and **Presence From** (1.5–5 kHz, 3). **Lows** (0–100 %, 0): the same below 100 Hz.
**Where in the chain:** after an equalizer that cleans up, before the compressor and the reverb. If it stands behind a compressor, there is less quiet left to lift.
**If S sounds get sharp:** S Guard up first, then Presence down. It never makes an S quieter than it was sung; that is what Shhh! is for.
**If hiss comes up in the pauses:** Hiss Floor up, to −58 or so.
**The old way:** the preset **Vocal: The Two Upper Bands** has the guard, the following and the hiss floor off.
**Good to know:** it hardly changes how loud the track is, so listen to the ends of words and to the breaths, and use Bypass to hear the difference.

---

#### Portsari (Gate) · key `portsari`
Decides who gets in. *Portsari* is Finnish for a bouncer. Loud enough, and the door opens; too quiet, and it stays shut. That takes the hi-hat out of a snare mic, the hum out of a guitar's pauses and the headphones out of a vocal, and it makes drums stop dead like they did in the 80s. The bouncer shows what is going on: a gloved palm held up when it is shut, an arm out when somebody gets in. In the graph, everything that got in is colored; drag the line to set Threshold. **Best on:** single drums, room mics, vocals, guitars, noisy synths.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Mode | `portsari.mode` | Gate / Duck / Expand (Gate) | Gate: loud sounds in, quiet ones out · Duck: the other way round, it makes room when something loud comes · Expand: opens bit by bit, the gentle one for voices |
| Threshold | `portsari.threshold` | −70 to 0 dB (−36) | how loud a sound has to be: too low and the bleed gets in too, too high and soft notes stay outside |
| Find Threshold | `portsari.find` | Off/On (Off) | play the track: after 3 to 10 seconds it puts Threshold between the hits and the bleed and switches itself off |
| Range | `portsari.range` | 0–80 dB (40) | how far the rest is turned down: 10 to 20 natural → 40 clean → 80 silence |
| Hold | `portsari.hold` | 0–1000 ms (40) | how long the door stays open after a hit: 20 to 60 tight drums → 200 to 300 the 80s stop, and the pauses between words |
| Release | `portsari.release` | 5–4000 ms (150) | how long it takes to fall shut: 10 to 40 chopped → 100 to 200 drums → 400+ voices and pads |
| Soft Tail | `portsari.tail` | 0–100 % (0) | the highs go first and the lows ring on, like a door that falls shut on a loud room. It makes a gated drum sound shorter instead of cut |
| Listen For | `portsari.listenfor` | Anything / Kick / Snare / Toms / Hi-Hat / Vocal / Guitar (Anything) | what opens the door. The sound itself isn't filtered: with Snare the hi-hat can't open it, but the snare comes through whole |

Advanced: **Attack** (0.05–100 ms, 0.3): turn it up if a bass or a pad clicks. **Lookahead** (0–10 ms, 2): opens a little before the hit; adds latency. **Expand Ratio** (1.2–10:1, 2): how much quieter a quiet sound gets in Expand. **Hysteresis** (0–20 dB, 4): how far below Threshold a sound has to fall before the door shuts; turn it up if the gate chatters. **Low Limit** (20–4000 Hz) and **High Limit** (100 Hz to 20 kHz): what the gate hears, on top of Listen For. **Sidechain** (Internal/External) and **Sidechain Listen** (hear what the gate hears).
**Start with Find Threshold.** The presets are set for a track at a normal level, and every track has its own. If the status line says **Nobody gets in**, your track is quieter than the preset expects.
**The 80s drum sound:** a big reverb first, then Portsari with **Start Here: Drums, 80s Stadium Stop**. The room is huge, and then it is gone. Hold sets how long it lasts. In a stack, put Kaivo before Portsari. (Kaivo's Gated tail does it too, but there only the reverb stops.)
**Another track as the guest list:** set Sidechain to External and route a track in. A low sine that opens with the kick gives a thin kick a sub. A held pad that opens with the hi-hat plays the hat's rhythm. A reverb return that opens with the snare stops with it.
**Ducking: Portsari or PaineKompura?** PaineKompura goes down more when the kick is louder. Portsari always goes down by Range, for as long as Hold says.
**Where in the chain:** first, before compressors. A compressor brings the bleed up, and then the gate has a harder job.
**Good to know:** a gate doesn't remove noise *under* a sound, only in its pauses.
---

#### Hanuri (Detune & Pitch Echo) · key `hanuri`
Two voices, one on each side, that are moved in pitch and come a little late. *Hanuri* is Finnish slang for an accordion. A few cents apart, they make a vocal or a guitar wide without the wobble of a chorus. Move the pitch further and add Feedback, and every echo is moved once more: a snare falls down the stairs, a pad climbs to the stars. The first digital box that could do this came in 1975, and Age brings back its clicks and its wandering clock. In the picture, the bellows open as far as the pitch is moved, and one lamp burns for every echo you can hear. **Best on:** vocals, guitars, snares, toms, pads, synth leads.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Detune | `hanuri.detune` | 0–50 ct (9) | left up, right down by this much: 5 to 12 wide and clean → 15 to 25 two players → 30+ out of tune on purpose |
| Pitch | `hanuri.pitch` | −12 to +12 st (0) | both voices, in half steps: −1 the falling snare · +7 a fifth · +12 an octave |
| Age | `hanuri.age` | 0–100 % (10) | 0 clean → 30 to 50 a little rough → 100 the box of 1975, with clicks, drift and a dull top |
| Sync | `hanuri.sync` | Off/On (Off) | on: Note sets the time, off: Delay does |
| Delay | `hanuri.delay` | 0–1000 ms (20) | 10 to 30 thickens → 60 to 120 doubles → 200+ separate echoes |
| Note | `hanuri.note` | 1/64–4/1 (1/8) | the same as a note of the song |
| Feedback | `hanuri.feedback` | 0–110 % (0) | how many echoes, and each is moved by Pitch and Detune once more. Above 100 % it never ends, but it can't get louder than a set limit |
| Width | `hanuri.width` | 0–100 % (100) | 0 both voices in the middle → 100 one on each side |
| Voices | `hanuri.level` | 0–100 % (70) | how loud the voices are beside the sound itself. The whole stays as loud as it was |

Advanced: **Fine** (±100 ct, 0): between the half steps. **Follow Hits** (0–100 %, 0): a loud hit bends all the way, a soft one hardly at all. **Climb** (On): off, every echo stays at the same distance instead of moving on. **Right Later** (0–60 ms, 0): the right voice comes later, which is wider still. **Splice** (10–120 ms, Auto = 36): how far a voice may run ahead before it jumps back; longer is smoother on low notes, shorter is tighter on drums. **Low Cut** (20 Hz = Off, to 2 kHz) and **Tone** (1–20 kHz): both are inside the loop, so they work on every echo once more. **Kill Dry** (Off): only the voices, for a send.
**The falling snare:** Pitch −1, Delay 20 to 40 ms, Feedback 70 to 80 %. Or load **Start Here: Snare, Falls Down the Stairs**. Longer Delay makes the steps audible, shorter makes it one long fall.
**Hanuri, Monistaja or Peikko?** Monistaja (Chorus) moves all the time. Hanuri stands still, so it widens without swaying. Peikko shifts the whole sound cleanly and can keep a voice's character, but it is 40 ms late; Hanuri has no latency.
**In mono:** a voice detuned by a few cents and 10 to 30 ms late colors the sound a little when both sides are added up. Turn Voices down if that matters.
**Good to know:** big intervals on full chords sound rough, as they did then. Single notes and drums are what it likes.

#### Majakka (Tremolo) · key `majakka`
Makes the sound come and go. *Majakka* is Finnish for a lighthouse: the beam goes round, and when it points at you, the sound is at its loudest. The sea on each side is as bright as the lows there are loud, and the sky as bright as the highs. **Best on:** electric guitar, electric piano, pads, synths

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Style | `majakka.style` | Harmonic / Optical / Tube / Pan (Harmonic) | Harmonic: lows and highs take turns, halfway to a phaser · Optical: a hard pulse, as in surf · Tube: soft, and rough on the way down · Pan: from side to side, like a stage piano |
| Depth | `majakka.depth` | 0–100 % (60) | how far the sound goes down: 30 a shimmer → 60 a clear tremolo → 100 gone in between. In Pan: how far to the sides |
| Shape | `majakka.shape` | 0–100 % (0) | 0 a soft wave → 50 a pulse → 100 on and off |
| Speed | `majakka.rate` | 0.05–20 Hz (5) | 0.1 to 1 slow light → 3 to 7 the old amps → 10+ a buzz |
| Sync | `majakka.sync` | Off/On (Off) | On: Note takes the place of Speed, and the sound opens on the beat |
| Note | `majakka.note` | 1/64 to 4/1 (1/8) | how long one turn takes |
| Touch Speed | `majakka.touchspeed` | −100 to +100 % (0) | up: turns faster when you play harder and winds down as a note fades (up to 2.8 times either way) · down: the other way round. Rests while Sync is on |
| Width | `majakka.width` | 0–100 % (0) | how far the right side is behind the left one: 0 together → 50 circling → 100 taking turns. Not in Pan |

Advanced: **Lean** (−100 to +100 %, 0): to the right it comes quickly and goes slowly, like a plucked string; to the left it swells and drops. **Flashes** (Every Turn / 3 of 4 / 2 of 4 / 3-3-2): leaves out some of the turns for a rhythm. **Start** (−180 to +180°, 0): moves the beam ahead or back against the beat. **Touch Depth** (−100 to +100 %, 0): to the left, loud notes stay steady and the tremolo comes up as they fade. **Split** (150–3000 Hz, 700): in Harmonic, where the lows end and the highs begin. **Notch** (0–100 %, 60): in Harmonic, how hollow it gets where the two cross; 0 leaves the middle alone. **Drive** (0–100 %, 25): in Harmonic and Tube, how rough the sound gets on the way down, and how much louder notes push through. **Level** (−24 to +12 dB, 0).
**Harmonic or a plain tremolo?** Harmonic never gets quiet, because lows and highs take turns. It suits a part that has to stay in the mix. Optical and Tube leave gaps, and that is their rhythm.
**A gate in time:** Style on Tube, Drive at 0, Depth at 100, Shape at 75 or more, Sync on and Note at 1/16. Flashes on 3-3-2 gives the dance rhythm.
**A pad that makes room for the kick:** the preset **House: Chords That Bounce Off the Kick** has Start at 180°, so the sound is down on the beat and back up between. It needs no sidechain, but the kick has to be on every beat.
**Majakka or Motion?** Motion moves any one control of any effect. Majakka splits lows from highs, goes from side to side and behaves like the old gear.
**Good to know:** a tremolo takes loudness away. Majakka gives half of it back, and Level does the rest.

---

#### Hella (Vintage EQ) · key `hella`
Two old equalizers with a few big knobs. *Hella* is a kitchen stove: every knob has a ring, and you only choose which one it stands on. Where Iikuu can draw any curve, Hella is quick, and hard to get wrong. **Best on:** kicks, basses, vocals, and a whole mix that needs a little weight and shine.

| Control | ID | Range (default) | Low → Mid → High |
|---|---|---|---|
| Low | `hella.low` | −16 to +16 dB (0) | −6 slimmer → +4 fuller → +10 heavy |
| Low Cut | `hella.lowcut` | 0–16 dB (0) | beside Low: 3 a little tidier → 7 heavy and clean → 12 hollow. Alone it thins the sound |
| Mid | `hella.mid` | −16 to +16 dB (0) | −5 clears a boxy sound → +3 forward → +8 honky |
| High | `hella.high` | −16 to +16 dB (0) | −4 softer → +4 shine → +10 all air |
| Drive | `hella.drive` | 0–100 % (15) | 0 off → 30 warm → 60 thick → 90 dirty |
| Low At | `hella.lowat` | 20, 30, 35, 60, 100, 110, 220 Hz (60) | the ring for Low and for Low Cut: 30 deep → 60 a kick's weight → 220 a snare's body |
| High-Pass | `hella.highpass` | Off, 50, 80, 160, 300 Hz (Off) | takes away what lies below, 18 dB an octave |
| Mid At | `hella.midat` | 200 Hz–7.2 kHz, ten rings (700 Hz) | 360 body → 700 wood → 3.2k words and attack |
| High At | `hella.highat` | 3, 4, 5, 8, 10, 12, 16 kHz (10) | 5 attack → 10 shine → 16 air |
| Model | `hella.model` | Tube / Console (Tube) | **Tube:** broad bells, even overtones from Drive. **Console:** firm shelves, odd overtones, and the lows give in first |

Advanced: **Width** (0–100 %, 50): how wide Mid is, and in Tube also High. **High Cut** (0–16 dB, 0) and **High Cut At** (5, 10, 20 kHz): rounds off the top; with High up at 5 kHz it keeps the attack and loses the fizz. **Level** (−24 to +12 dB, 0).
**The old low trick:** turn Low and Low Cut up together, on the same ring. On most equalizers that would cancel. Here the two curves have different corners, so the bottom gets heavier while the mud above it goes. The graph shows both curves thin and what comes of them thick. Try **Kick: The Old Low Trick at 60**.
**Where in the chain:** before the compressor to shape what it reacts to, after it for the last touch.
**Which one, Hella or Iikuu?** Hella for broad strokes and color. Iikuu for one ringing note, narrow cuts, and bands that move with the sound.

> **Try This (whole section):** On any effect, set Mix to 0 %, then slowly bring it up while watching Level Match's readout. The point where it starts to sound "different" rather than "louder" is usually your Mix setting.



## 5. Presets: Documenting the Existing Ones

ÄfÄX ships with **{{PRESETS}} factory presets**. Each one is filed under its effect, so switch the effect first and then pick a preset. The **ÄfÄX Factory Preset Reference** (separate document) lists every one with its exact values.

### How presets behave (from the code)
- Names follow **Category: Job**, so the bit before the colon tells you where it goes. Since v0.5.0 every effect uses one fixed list of categories: *Start Here*, *Basic*, *Classic*, *Mix Bus*, *Master*, *Send* (for an aux/return track), *Sidechain* (needs a key input), *Fix*, *FX*, *Rhythmic*, *Space*, sources (*Drums*, *Kick*, *Snare*, *Hats*, *Vocal*, *Bass*, *Guitar*, *Keys*, *Synth* …), gear (*Pedal*, *Amp*, *Sampler*, *Console*) and genres (*Pop*, *Hip-Hop*, *Metal*, *Techno*, *Lo-Fi* …). The list is frozen, so names you learn now stay. A few v0.4 names moved into it (e.g. *Streaming: Balanced* is now *Master: Streaming, Balanced*); the settings are unchanged.
- Loading a preset **resets every control of that effect to default**, applies the preset, sets **Amount to 100 %**, turns **Motion** on or off as the preset has it, and sets **Mix to 100 %** unless the preset has its own Mix ({{MIX_PRESETS}} presets do, e.g. *Send: Crushed Parallel* = 25 %). **Input, Output, Set Level and Focus are kept.**
- Every preset has a purpose (Transform, Character, Fit or Fix) and a source, which the preset browser filters by.
- **Start Here:** 10 to 12 presets per effect (Maisteri has one per loudness target, Kuri-Kalle has genres). The name says what they are for, e.g. *Start Here: Vocal, Clear in a Busy Mix*.
- **Ethereal:** search the browser for "ethereal" in Kaivo and Kaikuu for 28 long, spacious presets: vocals, pads, guitars, piano and transitions.
- Presets are leveled on dry test sounds: on the source they are made for, they stay within 1.5 dB of the input. Send, Sidechain and FX presets, limiters, de-essers and plain filters can differ more, because that is their job. Click **Set Level** first so your track arrives at the level they expect.
- *Default* at the top of the list = all controls at default.
- One preset load = one undo step. Ctrl+Z gets your old settings back.
- **Send:** presets turn on Kill Dry (or set a low Mix) and are meant for a return track. On an insert they'll sound wrong: too wet, or nearly dry.

### Quick reference: which preset for which job

| Source / Job | Works well | Not a good fit (why) |
|---|---|---|
| Drum loop, thicker | Nakkimuki › **Drums: Thick Kit** | Nakkimuki › Mix Bus: Little Extra (too gentle, Mix Bus source) |
| Drum loop, lo-fi | Murskaaja › **Drums: Lo-Fi Break** | Murskaaja › Console: Arcade Drums (8-bit console, much harsher) |
| Drums, parallel crush | PaineKompura › **Drums: Parallel Smash** (Mix 35 %) | PaineKompura › Drums: Bus Glue (gentle glue, not smash) |
| Kick, more punch | Nakkimuki › **Kick: Big Lard Thump** | Nakkimuki › Kick: Lo-Fi Soft Thud (softens it) |
| Snare, ring removal | Iikuu › **Drums: Snare, Remove Ring** | Iikuu › Drums: Snare, Body and Crack (boosts, doesn't remove) |
| Lead vocal, clean EQ | Iikuu › **Vocal: Clean and Present** | Iikuu › FX: Telephone (telephone band only) |
| Lead vocal, leveling | PaineKompura › **Vocal: Leveler** | PaineKompura › Vocal: Catch the Peaks (fast peak control, not leveling) |
| Vocal sibilance | Shhh! › **Vocal: Bright Voice** / **Vocal: Deep Voice** (by voice) | Shhh! › Cymbals: Tamer (tuned for cymbals) |
| Drum break or loop, 80s and 90s hip-hop | Murskaaja › **Sampler: 45 to 33, the Whole Break** | Murskaaja › Console: Arcade Drums (a game, not a sampler) |
| Vocal, lo-fi but clear | Löyly › **Vocal: Lo-Fi Bedroom** | Murskaaja › Vocal: Radio Robot (destroys intelligibility) |
| Vocal, telephone | Iikuu › **FX: Telephone** or Suodatin › **Basic: Band-Pass Telephone** | Murskaaja › FX: Dropouts (glitches out words) |
| Vocal, megaphone | Räyhääjä › **Vocal: Megaphone** or Suodatin › **Vocal: Megaphone** | Räyhääjä › Synth: Fuzz Wall (way too much drive) |
| Vocal delay on a send | Kaikuu › **Send: Vocal Delay, Echo Only** | Kaikuu › Vocal: Slapback on a send (dry not killed, doubles the vocal) |
| Vocal reverb on a send | Kaivo › **Send: Vocal Plate, Reverb Only** | Kaivo › Space: Cathedral (huge, washes out a vocal) |
| Bass, thicker | Nakkimuki › **Bass: Sausage Fat** | Nakkimuki › Drums: Thick Kit (Drums source maps the bands wrong) |
| Bass, grit under the mix | Räyhääjä › **Bass: Grit Under the Mix** (Clean Low 180 Hz) | Räyhääjä › Bass: Fuzz Bass (full Germanium fuzz through a bass cab, not subtle grit) |
| Bass, deeper and steadier | Takakontti › **Start Here: Bass, Deeper and Even** | Takakontti › Start Here: Bass, Boot Full of Subs (an effect, not a repair) |
| 808, audible on phones | Iikuu › **Bass: 808 Audible on Phones** | Iikuu › Bass: Sub Only (removes what phones can play) |
| Pad, nostalgic | Löyly › **Synth: Pad Cassette** | Löyly › FX: Broken Tape Machine (too broken for a bed) |
| Pad, endless space | Kaivo › **Synth: Pad, Endless** | Kaivo › Drums: Tight Room (short, drum room) |
| Synth, filter sweep build | Suodatin › **Pop: Intro Low-Pass Build** | Suodatin › Techno: Acid Squelch (resonant acid, not a build) |
| Mix bus, a little extra | Nakkimuki › **Mix Bus: Little Extra** or Löyly › **Mix Bus: Tape Machine** | anything "FX:" |
| Master, streaming | Maisteri › **Master: Streaming, Balanced** or Kuri-Kalle › **Master: Streaming Safe -1 dBTP** | Kuri-Kalle › Master: Club, Hard and Loud (aims for −8 LUFS) |
| Master, final 16-bit file | Kuri-Kalle › **Master: CD (16-bit Dither)** | Kuri-Kalle › Master: 24-bit Final (24-bit dither) |
| Podcast voice | PaineKompura › **Vocal: Podcast and Voice-Over**, then Kuri-Kalle › **Voice: Podcast Broadcast Safe** | Maisteri › Master: Club, Loud and Wide |
| Ducking under a kick | PaineKompura › **Sidechain: Ducking (needs key input)** + a routed sidechain | the same preset with no key routed (does nothing, shows "No key") |
| Guitar, classic jet | Väpättäjä › **Classic: Jet** | Väpättäjä › FX: Goal Siren (an FX, not a guitar sound) |
| Keys, slow swirl | Piu-Pau › **Keys: Slow Swirl** | Piu-Pau › FX: Endless Rise (barber-pole riser) |
| Vocal, sung twice | Monistaja › **Start Here: Vocal, Sung Twice** | Monistaja › Vocal: Backing, Stacked Eight High (a crowd, not a double) |
| Vocal, a harmony without a singer | Peikko › **Pop: Vocal Fifth Above the Hook** or **R&B: Vocal Fourth Below, Tucked In** | Peikko › Start Here: Vocal, Goblin (another creature, not a harmony) |
| Vocal, in tune and nobody notices | Viritys › **Start Here: Vocal, Nobody Will Notice** | Viritys › Start Here: Vocal, Tuned Hard (everybody notices) |
| Vocal, hard autotune | Viritys › **Start Here: Vocal, Tuned Hard** | Peikko › Melody Nearest Note (doesn't know your key) |
| Vocal, breath and shine | Tuiske › **Start Here: Vocal, Expensive Air** | Iikuu › Vocal: Airy Pop (lifts the S sounds too) |
| Vocal, mumble rap | Viritys › **Start Here: Vocal, Mumble Rap** | Murskaaja › Vocal: Radio Robot (harsh, not lazy) |
| Snare mic full of hi-hat | Portsari › **Start Here: Snare, Keep the Hi-Hat Out** | Portsari › Drums: Loop, Chopped Short (listens to everything, so the hi-hat opens it) |
| Drums, the big 80s room that stops | Portsari › **Start Here: Drums, 80s Stadium Stop** on a room mic or after a reverb | Portsari › Start Here: Drums, Tight and Dry (the opposite) |
| Vocal, headphones in the pauses | Portsari › **Fix: Headphone Bleed on a Vocal** | Portsari › Vocal: Rap, Tight Pauses (cuts harder, for a clean take) |
| Pad with the rhythm of the hats | Portsari › **Sidechain: Pad Chopped by the Hi-Hat (needs key input)** | Murskaaja › House: Stab Gate (a pattern, not your hats) |
| Vocal, wide without a chorus | Hanuri › **Start Here: Vocal, Wide Without a Chorus** | Hanuri › Voice: Broken Intercom (Age at full) |
| Snare that falls in pitch | Hanuri › **Start Here: Snare, Falls Down the Stairs** | Hanuri › Snare: Rises Like a Question (the other way) |
| Echoes that climb | Hanuri › **Guitar: Stairs of Fourths** | Hanuri › FX: Rocket, Up and Away (hardly ever ends) |
| Guitar, old amp tremolo | Majakka › **Start Here: Guitar, Brown Amp Swirl** or **Start Here: Guitar, Surf Chop** | Majakka › FX: Morse From the Rock (a rhythm, not a tremolo) |
| Electric piano, side to side | Majakka › **Start Here: Keys, Stage Piano Side to Side** | Majakka › Keys: Electric Piano, Hard Left and Right (jumps in time with the song) |
| Kick or bass, heavier but not muddy | Hella › **Start Here: Kick, Heavy but Not Muddy** | Iikuu › a low shelf (brings the mud up too) |
| Vocal, quick shape and shine | Hella › **Start Here: Vocal, Finished in Three Knobs** | Hella › Vocal: Ethereal, Only Light (nothing below the air) |
| Vocal, deeper but the same tune | Peikko › **Start Here: Vocal, Same Tune, Bigger Singer** | Peikko › Hip-Hop: Vocal Hook, Octave Down (moves the tune too) |
| Thin kick, real sub | Nakkimuki › **Kick: Thin Sample, Real Chest** | Iikuu › a low shelf (there is nothing down there to turn up) |
| S sounds in a finished song | Shhh! › **Mix Bus: Sharp Singer, Finished Song** | Shhh! › Vocal: Bright Voice (made for a voice on its own, hits the hats too) |
| Master, loud but not pumping | Kuri-Kalle › **Master: Loud Without the Pumping** | Kuri-Kalle › Master: Club, Hard and Loud with more Gain (the limiter does all the work) |
| Drum loop, new hits between the beats | Peikko › **Start Here: Drums, Loop in a New Order** | Murskaaja › FX: Dropouts (holes, not a new beat) |
| Riser into a drop | Väpättäjä › **FX: Riser, Four Bars to the Drop**, with Start automated | Väpättäjä › Techno: Endless Tension (never arrives) |
| The last bar once more | Peikko › **Rhythmic: Last Bar Repeat** | Peikko › Start Here: Drums, Loop in a New Order (new hits, not the same bar) |
| Stutter before the next bar | Murskaaja › **Rhythmic: Stutter Into the Next Bar** | Murskaaja › FX: Dropouts (random, not in time) |
| Tape that is falling apart | Löyly › **Start Here: Mix, Barely Working** | Löyly › Mix Bus: Tape Machine (a healthy one) |
| Synth, wider | Monistaja › **Synth: Supersaw Spread** | Monistaja › FX: Seasick Tape (Kill Dry on, full pitch wobble) |

**Preset families at a glance:** {{PRESET_FAMILIES}}.

> **Try This:** Use the **‹ ›** arrows with Level Match on. Ten seconds per preset, eyes closed. Stop at the first one that makes you nod, then make it yours with one knob.



## 6. Recipes (existing presets + tweaks)

All recipes except 9 start from a factory preset. Values in brackets are the preset's own values from the code.

**1. Lo-fi vocal that still sounds professional**
- **Source:** lead vocal · **Routing:** insert
- **Start:** Löyly › **Vocal: Lo-Fi Bedroom** [Tape, Warmth 55, Grain 35, Wobble 20, Age 50, Tone −25]
- **Tweak:** Mix → 60 %. If words blur, Wobble → 10 %. Put a second ÄfÄX first with Shhh! › Vocal: Bright Voice, because lo-fi makes "s" sounds stick out.

**2. Drop / riser transition with automation**
- **Source:** synth or full instrumental bus · **Routing:** insert
- **Start:** Suodatin › **Pop: Intro Low-Pass Build** [Ladder 24 LP, Cutoff 900 Hz, Reso 20 %, LFO Depth 60 %, Saw Up, synced 4/1]
- **Automate:** Cutoff 300 Hz → 20 kHz over the last 8 bars, then Mix 100 → 0 % on the downbeat. For a crushier riser, use Murskaaja › **Trance: Bitcrushed Riser** [8 bit, Rate 12000 Hz, Wobble 60 %, Wobble Rate 0.1 Hz, Mix 60 %] and automate Rate up to 48 kHz.

**3. Parallel degradation on a send**
- **Source:** drum bus or vocals sent to an aux · **Routing:** send/return
- **Start:** Murskaaja › **Send: Crushed Parallel** [6 bit, Rate 15000 Hz, Mix 25 %]
- **Tweak:** on a return, set Mix to 100 % (the send level is your blend). Add Iikuu › Drums: Loop, Make Room for Kick after it, so the crushed copy doesn't muddy the kick.

**4. Drums sampled from a broken machine** ("the broken fax")
- **Source:** drum loop · **Routing:** insert
- **Start:** Murskaaja › **FX: Dropouts** [Broken Digital, 12 bit, 32000 Hz, Glitch 50]
- **Tweak:** Glitch → 25 % for occasional breaks, Mix 70 %. Second ÄfÄX after it: Suodatin › **Basic: Band-Pass Telephone** [State BP, 1500 Hz, Reso 40] at Mix 40 % for the tiny-speaker squawk.

**5. Haunted / nostalgic pad**
- **Source:** pad · **Routing:** two inserts
- **Start:** Löyly › **Ambient: Warped Memory** [Tape, Warmth 40, Grain 45, Wobble 60, Flutter 25, Stereo Drift 80, Age 50], then Kaivo › **Synth: Pad, Endless** [Hall, Size 90, Decay 8 s, Width 140 %]
- **Tweak:** on Kaivo, Tone → 4 kHz for a darker ghost. **Automate** Löyly Wobble 20 → 60 % across a breakdown.

**6. Master bus without destroying the mix**
- **Source:** master · **Routing:** insert, before your limiter
- **Start:** Löyly › **Master: Gentle Analog Touch** [Transformer, Warmth 20, Grain 0, Body 25, Age 10]
- **Tweak:** Mix 10–20 %. Leave Wobble at 0. Turn Level Match on, A/B with Bypass, and keep it only if it's better at equal level.

**7. Stereo trick: different left and right**
- **Source:** synth, guitar · **Routing:** insert (stereo track)
- **Start:** Suodatin › **FX: Wide Split Sweep** [Routing Stereo A-left B-right, LFO Stereo Phase 180]. The code runs filter A on the left and B on the right, and the LFO is 180° apart, so the sweep moves across the stereo field.
- **Tweak:** B Offset +7 st for a fifth apart. (Iikuu can also EQ Left or Right only, via each band's Stereo menu.)

**8. Resampling: bounce it twice**
- **Source:** any loop · **Routing:** insert, then render
- **Start:** Murskaaja › **Sampler: Dusty Breaks** [Sampler, 12 bit, 22050 Hz, Noise 10]. Bounce/resample the result, then put ÄfÄX on the bounce with Löyly › **Drums: Boom Bap Dust** [Vinyl, Warmth 50, Grain 40, Crackle 35].
- **Why:** the second pass crunches the first pass's noise and aliasing too, which you can't get in one go.

**9. Ethereal cloud from anything**
- **Source:** vocal, guitar, piano, pad · **Routing:** send or insert
- **Start:** Kaivo at Default. Space Hall, Size 80, Decay 8 s, **Bloom 70 %**, **Shimmer 35 %**, Reverb Level 60 %.
- **Tweak:** add **Echo In** 60 % at 1/4 so the cloud keeps moving, and Duck 40 % so it waits for the source. Turn on **Long** for a breakdown and let the last note ring.

**10. A riser that lands on the drop**
- **Source:** synth bus, drums or the whole instrumental · **Routing:** insert
- **Start:** Väpättäjä › **FX: Riser, Four Bars to the Drop** [Jet, One-Shot Up, Length 4 bars, Feedback 82 %]
- **Automate:** Start to On exactly four bars before the drop, and back to Off anywhere after it. The sweep follows the tempo, ends on the downbeat and leaves the dry sound. For more, put Murskaaja › **FX: Tape Stop Before the Drop** after it.

**11. A lead vocal that sounds sung twice**
- **Source:** lead vocal · **Routing:** insert
- **Start:** Monistaja › **Start Here: Vocal, Sung Twice** [Double, 1 voice, Timing 40, Depth 35]
- **Tweak:** Timing → 20 % for a tight pop double, Chorus Level → 35 % when it should be felt and not heard. For the chorus, set Voices to 3 and automate Amount from 60 to 120 %.

**12. A second singer who never complains**
- **Source:** lead vocal, in the chorus · **Routing:** insert
- **Start:** Peikko › **Pop: Vocal Fifth Above the Hook** [Voice, Pitch +7, Formant +1.5, Spread 45, Mix 38 %]
- **Tweak:** Pitch → +12 or −12 if a note sticks out: an octave fits every song. Formant sets whether the second singer is smaller or bigger than the first. **Automate** Mix from 0 to 38 % for the last line only.

**13. Time stands still before the drop**
- **Source:** pad, synth bus or the whole instrumental · **Routing:** insert
- **Start:** Peikko › **Start Here: Pad, Turned to Stone** [Texture, Scatter 45, Spread 70, Freeze on]. Switch Freeze off.
- **Automate:** Freeze to On on the last beat of the bar before the drop, and Off on the downbeat. For more, let Formant sink from 0 to −12 while the sound stands still.

**14. A chest for a thin kick**
- **Source:** kick sample with no bottom · **Routing:** insert
- **Start:** Nakkimuki › **Kick: Thin Sample, Real Chest** [Kick, Fat 30, Grease 5, Lard 40, Sub Note 100]
- **Tweak:** Sub Note down until it sits with the bass. If the two fight, set Sub Octave to Same or One Down, whichever leaves the bass its own place.

**15. Mumble rap, the whole chain**
- **Source:** one rapped or sung take, dry · **Routing:** insert
- **Start:** Viritys › **Start Here: Vocal, Mumble Rap** [Speed 0, Flutter on, Trills 45, Mumble 55, Formant −1], then Shhh! › **Vocal: Male Rap**, PaineKompura › **Vocal: Rap, Locked In**, Kaikuu › **Vocal: Trap, Triplet Echo** and Kaivo › **Hip-Hop: Trap Vocal Space**. The stack **Hip-Hop: Mumble Rap, Ready to Record** loads all five.
- **Tweak:** switch Find Key on and play the take once. Then Mumble → 80 % for less words and more mood, Trills → 80 % for more jumps, or Flutter off to hold every note. Set Harmony to Octave Below on the ad-libs.

> **Try This:** Recipe 4 on a clean 808 loop. Ten seconds, guaranteed grin.



## 7. Troubleshooting + FAQ

**It's too quiet or too loud.**
Input only feeds the effect, and Output sets the final level. Effects with **Auto Gain** (PaineKompura, MultiKompro, Räyhääjä, Nakkimuki, Löyly, Suodatin, Väpättäjä, Piu-Pau) compensate automatically, so if it's still loud, check Auto Gain is on. Peikko always does. Maisteri and Kuri-Kalle are *meant* to be louder (Loudness/Gain). Takakontti adds bass on purpose: its presets are set to about the loudness that went in, and Level does the rest. Delay and reverb add their echo on top of the dry signal, so Echo/Reverb Level adds volume. Quick fix: turn on **Level Match**. If a compressor or drive preset does nearly nothing, or far too much, your track is quieter or louder than the preset expects: click **Set Level** while it plays.

**It sounds too harsh.**
First, you probably loaded the wrong preset family: check the name before the colon matches your source (a *Drums:* preset on a vocal, an *FX:* preset on a bus). Then turn down, in this order: Mix → Drive/Grease/Bits/Resonance (the effect's "danger" knob) → Input. On Suodatin, the check-engine lamp means Drive or Resonance is near the edge.

**There's latency / delay.**
Only these add latency, and ÄfÄX reports it to your DAW so it compensates automatically:

| Effect | Latency (from the code) |
|---|---|
| Peikko | 40 ms (1920 samples at 48 kHz), always: it has to hear a whole piece before it can play it |
| Viritys | 200 ms (9600 samples at 48 kHz), or 10 ms (480) with Live |
| Kuri-Kalle | Lookahead (default 2 ms ≈ 96 samples at 48 kHz), plus 24 samples when True Peak is on and 16 for Clip, which is always in the path. Punchy ≥ 1 ms, Safe ≥ 3 ms |
| Maisteri | Lookahead (default 1.5 ms = 72 samples at 48 kHz) + 24 samples true-peak detection. Linear EQ Phase adds about 21 ms (1023 samples at 48 kHz); Quality High (2x) adds a few samples more. The host compensates automatically. |
| Löyly | 1.5 ms (72 samples at 48 kHz), always; Quality High (2x) adds a few samples |
| Nakkimuki | Only with Quality High (2x): a few samples |
| PaineKompura | Lookahead knob, 0–10 ms (default 0 = no latency) |
| Shhh! | Lookahead knob, 0–5 ms (default 0 = no latency) |
| Portsari | Lookahead knob, 0–10 ms (default 2 ms = 96 samples at 48 kHz; 0 = no latency) |
| Väpättäjä | Only in Through-Zero style: equal to Manual (default 2.5 ms) |
| Räyhääjä | A few samples from the 2×/4× oversampling filters |
| All others | 0 |

If you play live through ÄfÄX, avoid those settings on the record-armed track.

**Does it sound different in FL Studio vs. Ableton?**
The DSP is identical in every host. Two real differences: FL shows effect names without umlauts, and the FL native plugin and the VST3 are separate plugins (a project keeps the one it was made with). Tempo-synced controls (Kaikuu Note, Sync on Väpättäjä/Piu-Pau/Monistaja/Suodatin) follow the host tempo. Motion's shapes, Murskaaja's Beat Glitch and its synced Wobble also follow the song position, so they repeat exactly. If a host reports none, ÄfÄX uses 120 BPM and counts from when it started.

**Mono or stereo? What happens to the stereo image?**
Both work: mono in = mono out, stereo in = stereo out. On mono, Width, Stereo Phase and Stereo Drift have nothing to widen, and Suodatin's Stereo and Mid/Side routings fall back to Single. Widening controls: Maisteri Width and Low/Mid/High Width (keeps bass mono below Mono Bass), Kaikuu Width/Ping-Pong/L/R Offset, Kaivo Width, Monistaja Width, Peikko Spread, Löyly Stereo Drift, Iikuu per-band Mid/Side/Left/Right. Shhh! can work on the middle or the sides only (Part). Nakkimuki's Mono Bass (on by default) keeps its low end centered, and Takakontti has a Mono Bass switch too (off by default).

**How heavy is it on CPU?**
Only the effects in the chain run, and the others hold no audio memory. Eight effects in one ÄfÄX need less CPU than eight ÄfÄX with one effect each, and an added effect takes about a quarter of the memory of another instance. An effect goes to sleep after five seconds of silence, once its tail has ended, and takes next to nothing until the sound comes back. Its sweeps go on meanwhile, so you can't hear that it slept. Effects that hiss, and those with Motion on, stay awake. At 48 kHz with 64-sample buffers, every effect's default settings measured under 2 % of one core on our test machine. The heavier ones are Kaivo (8-line reverb network), Maisteri (a full mastering chain, more with Linear EQ Phase), Peikko (more with Spread up), Räyhääjä at **Best (4×)** quality, Suodatin in Serial/Parallel routings with non-linear types (runs at 2× internally), and Monistaja with 8 voices. To reduce: Räyhääjä Quality → Good (2×), Nakkimuki and Löyly Quality → Eco, fewer Monistaja Voices, Suodatin Routing → Single, and put reverb on one send instead of on every track.

**My one-shot sweep does nothing.**
It waits for **Start**. Switch it on (or automate it) while the song plays. A project that was saved with Start on doesn't play the sweep when it opens: switch it off and on.

**A knob shows one value and the effect does something else.**
Amount is away from 100 %, or Motion is on. The mark on the knob shows the value in use. Set Amount to 100 % and Motion off to hear exactly what the knobs say.

**My sidechain preset does nothing special.**
"Sidechain:" presets need a key signal routed into ÄfÄX's sidechain input. The ones marked *(needs key input)* on Kaikuu, Kaivo and Shhh! do nothing until a key arrives. Effects with a key input: Iikuu (Make Room), PaineKompura, Portsari, Suodatin, MultiKompro, Shhh!, Kaikuu and Kaivo (Duck Source), and every effect while Motion's With is set to Sidechain.

**The latency grew when I added an effect.**
Latencies add up along the chain, and ÄfÄX reports the sum to your DAW, which lines up the other tracks. An effect that is switched off keeps its latency. Remove it to get rid of it.

**Where are my presets?**
`Documents/AfAX/Presets/<effect key>/*.afaxpreset`, e.g. `Documents/AfAX/Presets/diilei/` for Kaikuu. Your stars are in `Documents/AfAX/Presets/Favourites.txt`, and your own stacks in `Documents/AfAX/Stacks/`.

> **Try This:** Hear something weird? Click **Delta**. If what you hear in Delta is the problem (fizz, hiss, pumping), it's the effect. If not, it's upstream.



## 8. Technical Specs

| | |
|---|---|
| **Product** | ÄfÄX (file name AfAX), version {{VERSION}} |
| **Effects** | 24, up to eight at a time in one chain |
| **Parameters** | {{PARAMS}} ({{GLOBAL_PARAMS}} global + {{EFFECT_PARAMS}} effect), all automatable |
| **Factory presets** | {{PRESETS}}, and {{STACKS}} stacks |
| **Formats** | Windows x64: VST3, CLAP, FL Studio native · macOS (Universal: Apple Silicon + Intel, macOS 11+): VST3, AU, CLAP |
| **Channels** | Mono or stereo (in = out), plus an optional mono/stereo sidechain input |
| **Sample rates** | Any rate the host runs. The pitch tests run at 44.1, 48 and 96 kHz |
| **Latency** | 0 for most effects, added up along the chain. See the table in Section 7 |
| **Effect switching** | 30 ms crossfade; changes to the chain fade out and in over 8 ms each. Only effects in the chain allocate audio memory |
| **GUI** | 900×684 base, resizable 75–200 % |
| **State** | Parameters, Simple/Advanced view, preset name and versions 1–4 of every effect in the chain are saved with your project |
| **Built with** | JUCE 8 (C++20); CLAP via clap-juce-extensions |
| **License** | Freeware: free for personal and commercial use. You may share the unmodified official downloads. No selling, repackaging or rebranding. Source published for reference, not open source. See LICENSE.txt |
| **Code signing** | The installers are not signed with a paid certificate (see Installation) |
| **Credits** | Made by derpmunster |
| **Website** | [eetusalin.fi/projects/afax](https://eetusalin.fi/projects/afax/): downloads, install steps and the demo reel |

{{CONTROLS}}

> **Try This:** Load ÄfÄX, pick Suodatin, load **FX: Oil Change**. You've reached the end of the manual. Go make something greasy.
