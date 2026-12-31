# ÄfÄX 1.0 prompt: up to 8 effects in one instance

> **Carried out in v1.0.0, history.** What was built: D71 to D75 in [DECISIONS.md](../../DECISIONS.md), and [architecture.md](../architecture.md#stack).

Approved by Eetu on 2026-12-23 ("Run the prompt in its thread", and "Put stacking into 1.0"). The same text is in the Claude Doc (the owner has it). What was decided while building it: `DECISIONS.md` D71 to D75.

## The job

You are a senior software engineer who has shipped effect racks for producers. Let one ÄfÄX hold a chain of up to 8 effects that is easy to build, easy to reorder and light on the computer. It ships in 1.0.0, together with the installers.

Three rules decide every trade-off, in this order:

1. **The sound is never compromised.** A chain of effects in one ÄfÄX sounds the same as the same effects in separate ÄfÄXes. No lower quality, no shortcuts to save CPU.
2. **It never fails on stage.** Nothing allocates, locks or waits on the audio thread. Changing the chain while the song plays causes no click and no crash.
3. **You pay only for what you use.** An empty slot costs nothing.

### What existed before

One instance ran one of 17 effects. All 436 parameters were registered with the host, and `EffectHost` prepared only the chosen effect. Around it sat Input, Mix, Output, Amount, Motion, Focus, Set Level, Compare and Undo. Measured on the 1.0 branch at 48 kHz:

| Measured | Result | What it means for the design |
|---|---|---|
| An instance before any audio | 852 KB, 4 ms | Eight full copies would waste about 6 MB, so extra slots must be slimmer |
| Heaviest memory | Kaivo 4.4 MB, Peikko 2.4 MB, Kaikuu 2.1 MB, Murskaaja 2.0 MB | Only effects in the chain may hold memory |
| CPU, default settings, 64-sample buffers | 0.1 to 1.9 % of one core each; Kaivo is the heaviest | Eight effects should cost their sum and next to nothing more |
| CPU while silent | Almost the same as while playing | Letting silent effects rest is the biggest saving there is |
| Latency | 0 for most, 1920 samples for Peikko, up to 1291 for Maisteri | It adds up along the chain, and the dry sound, the sidechain and the song position must follow |

## Engine

**The main effect** is the engine as it was, with its parameters. **Every added effect** is a slim copy of the same engine that holds one effect only. The same code runs both, so an added effect sounds right by construction and keeps its own Input, Mix, Output, Amount, Motion, Focus, Set Level, versions 1–4 and presets. The same effect may be used more than once.

- **Changing the chain:** the message thread builds and prepares the new chain, then hands it over through one atomic slot. The audio thread takes it at a block edge and hands the old one back. Only the message thread frees memory.
- **No clicks:** adding, removing or moving an effect fades the inputs of the affected effects and the output down over 8 ms, switches at silence and fades up again. Effects before the change keep running. Switching an effect on or off is a smooth ramp with no gap.
- **Latency:** report the sum to the host. An effect that is off keeps its delay, so switching it never shifts the track. Reordering doesn't change the sum.
- **Timing inside the chain:** effect number 5 hears the song late by the latency of the four before it. Delay the sidechain and shift the song position by the same amount.
- **Resting:** an effect stops working once its input, its key and its output have been silent for 5 seconds and for longer than its tail. It wakes in the same block as the first sound. Only effects whose sound doesn't depend on a running clock may rest. Never a sequencer, an LFO effect, a noise maker or anything with Motion on.
- **No threads of our own.** The DAW already spreads tracks over the cores; a plugin that adds threads makes that worse.

| Budget | Limit |
|---|---|
| One effect in the chain | Same CPU as before, within 3 % |
| Eight effects | At most 5 % more than the sum of the eight alone |
| A resting effect | Under 0.05 % of one core |
| An added effect, without its audio memory | Under 250 KB |
| Changing the chain | No allocation, lock or system call on the audio thread |

## Old projects, automation and saving

- **Old projects load as a chain of one and sound the same**, sample for sample. No parameter ID, order or range changes; new parameters go at the end, also in `fl/FlParamIds.inc`.
- **The main effect's controls stay automatable** exactly as they are.
- **Controls of added effects** use 32 new host parameters, *Stack Control 1–32*. Right-click a control and choose *Automate this control*: it takes the next free one, which then shows the control's name and value in the DAW. Registering every control of eight slots instead would mean about 3,500 parameters in every project.
- **Automation follows the effect, not its place**, so dragging never breaks it.
- **Bypass, Delta and Level Match** work on the whole chain. Every effect also has its own on/off switch.
- **Undo** covers adding, removing, moving, replacing and loading a stack, in one history with the knobs.
- **The chain is saved in the project.** A damaged or unknown entry is skipped, never a crash. An older test version of 1.0 that opens the project plays the main effect.

## The chain in the window

A strip along the top shows the chain from left to right, always visible. Below it is the window as it was, for the chosen effect. Nothing that people have learned moves.

| To do this | You do this |
|---|---|
| Add an effect | Click **+** and pick from the 17 |
| Work on an effect | Click its tile |
| Change the order | Drag the tile; a line shows where it lands. Or Ctrl/Cmd + arrow keys |
| Switch one off | Click the square on its tile |
| Replace, duplicate or remove | Right-click the tile; Delete removes too |
| Load or save a whole stack | **Stacks** at the end of the strip |

- Each tile has the effect's own colour, icon and name, and a small level line, so you see where the sound stops or gets too loud.
- At 8 effects **+** goes grey and its tooltip says why.
- The header menu replaces the chosen effect in place.
- Follow `docs/themes.md`: flat colour, one typeface, no decoration, readable at 75 %.

## Stack presets

About 55 ready stacks, in a menu by genre and job. Each uses only as many effects as the job needs, mostly 2 to 4. They are built from the existing factory presets, so they start from sounds that are already tuned.

| For | Examples |
|---|---|
| Vocals and voice | *Quick Polish* (EQ, compressor) · *Clean and Upfront* (EQ, de-esser, compressor, delay, reverb) · *Podcast, Ready to Publish* · *Radio Vocal, Full Chain* (all 8) |
| Drums and bass | *Punch and Glue* · *Dusty Break* · *Chest and Click* (2) · *808, Big and Safe* |
| Guitar, keys, synth, strings | *Eighties Clean* · *Lead in the Arena* · *Piano in the Clouds* · *Supersaw, Wide and Finished* · *Section in a Hall* |
| Mix, master, fix, send | *Two-Step Glue* (2) · *Streaming* · *Loud Club* (2) · *Delay Into Reverb* (2) |
| Electronic | House, techno, trance, drum and bass, dubstep, synthwave |
| Other genres | Hip-hop, lo-fi, pop, rock, metal, shoegaze, reggae, funk, jazz, soul, country, psychedelic, cinematic, ambient |

- Long, ethereal reverb with delay in front of it gets several stacks of its own.
- Loaded on the sound it is made for, a stack stays within 1.5 dB of the input. Sends, effects, distortion and mastering may differ, because that is their job.
- Your own stacks are saved in `Documents/AfAX/Stacks` as `.afaxstack` files.

## Tests

- **Same sound as before:** every default and every factory preset, old against new, sample for sample with one effect.
- **Same sound as separate plugins:** chains of 2 to 8 against the same instances in a row.
- **Stress:** random adding, removing, moving, loading and undoing while audio runs, at several buffer sizes and sample rates, under the address and thread sanitizers. No click, NaN or allocation on the audio thread.
- **Resting:** a rested and a never-rested chain give the same sound after the pause.
- **Saving:** every stack survives save and load, damaged data included, and projects from 0.8.0 load unchanged.
- **Window:** no cut-off text or overlap with 1 and 8 effects.
- **Budgets** above, measured and written down.
- All older tests, pluginval, and the FL Studio stand-in host on GitHub.

## Order of work

1. Engine, latency and the old-sound test.
2. Saving, undo and Stack Controls.
3. The strip.
4. Stack presets, checked for level.
5. Manual, Quick Start, release notes and `DECISIONS.md` from D71.
6. A Windows test installer for Eetu.

**Done when** a producer who never reads instructions can build a chain of three, reorder it while the song plays, save the project and open it again with the same sound. Publishing 1.0.0 waits for Eetu's go.

**Later, not now:** parallel lanes, a Mix for the whole stack, and comparing whole stacks with versions 1–4.

**Ask Eetu only when** an old project would sound different or something can't be undone. Otherwise choose, note why and carry on. Say plainly what a machine tested, what a person tested and what nobody has.
