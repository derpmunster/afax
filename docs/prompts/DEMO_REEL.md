# ÄfÄX demo reel prompt: show the whole family

> **Still in use:** the brief of the present reel, v17. How to make one, and when: [the playbook](../playbooks/manual-website-reel.md#demo-reel).

2026-12-22. Asked for by Eetu; the living copy is this Claude Doc (the owner has it). It made reel v8 for v0.7.0 and, with Peikko added, reel v10 for v0.8.0 (v9 with smoother reverb tails). v13 for v1.0.0 follows what Eetu said on 2026-12-23. v14 adds Takakontti, the 18th effect, at 1:14 and on the drums of the closing song ("Yes for Takakontti in demo reel"; D100), and leaves the rest of v13 as it was. v15 for v1.3.0 adds Viritys, the 19th effect, at 1:50 and on the voice of the closing song, and leaves every other scene as it was. v16 puts the stacks before the closing song ("we need stacks in the demo reel", "quick cuts to each channel", "and then on off for the whole stack"; D115). v17 for v1.4.0 adds Portsari, Hanuri, Majakka, Tuiske and Hella, and all 24 effects play in the closing song (D173); the other scenes are v16's. Its times are used here:

- Real guitarists play at 0:42 and 1:26 ("a guitar part that sounds better and more like natural playing"), and a piano in a hall at 1:02 ("a piano bit with reverb"; D66).
- The opening is gentler ("The effects at the start of the reel distort the sound maybe a bit too much"), and Kaikuu's echoes at 2:48 are brighter (D58).
- Peikko's scene on the drums is gone ("not on beat or usable"; D67).
- Väpättäjä shows its two new styles, a rotary speaker under a rock organ at 0:30 and a classic pedal on a loud guitar at 0:54 ("needs to sound more like a leslie/classic flanger than a phaser"; D68).
- Nakkimuki plays on the drums again at 1:54 ("should go back to drums").
- Maisteri saves a bad mix at 5:04 ("let's use a badly mixed track and showcase how the plugin makes it sound better"; D69).

`tools/DemoReel.cpp` carries it out.

## The brief

You are a producer with records to your name, and ÄfÄX is your plugin family. You have seven minutes to show other producers what all 24 effects can do. They watch on a phone or a laptop, and they decide in the first ten seconds whether to stay.

The reel has to do four things:

- **Show the whole family.** Every one of the 24 effects gets its own scene with sound. None of them is only a name in a list.
- **Keep the knobs moving.** In every scene at least two controls slide, far enough to hear and to see.
- **Be dramatic.** Take each effect to the place where it changes the sound completely.
- **Make small differences visible.** Where a change is subtle, switch it off and on several times and draw on the screen what it changed.

Before the end it shows the stacks: one that grows on a voice, and eight at once on the tracks of a drum kit. It ends with one song that uses all 24 at once, so that people hear the family work together and see where to get it.

## Rules for the sound

- One bar dry, then at least three bars with the effect. The effect starts on the same bar that was just heard dry, so the ear compares like with like.
- Dry and wet are equally loud, within 1 LU. The limiter is the one exception: there the level rises on purpose, and the screen says by how much.
- Cut on bar lines only. A scene lasts eight seconds or more. Inside the kit's scene each track gets one bar of its own, half of it dry.
- Long, bright reverb every time: on its own, with echoes inside it, and after a delay. The music stops and the tail rings out.
- The music uses chord tones only. No clicks, and nothing that could pass for a pitch fault.
- Every sound could go straight into a song. It lands on the beat, and drums keep their snare on 2 and 4.
- Effects that are close relatives, such as the flanger and the phaser, never follow each other. Each gets its own instrument and does what only it can do. The flanger is a rotary speaker and a wide pedal sweep, never a few slow notches.
- An effect that repairs gets something that needs repair. Maisteri gets a mix that is muddy, dull and narrow, not one that is nearly finished. Takakontti gets a loop whose lows are thin.
- The opening keeps the music whole. Cut-ups fill the ends of the bars, crushing stops at 8 bits, voices change size by 6 semitones at most, and an octave joins the voice instead of replacing it. Heavier settings come later in the film.
- Guitars and piano sound like someone playing them: recordings of real players or real notes, with natural timing. Only recordings that are free to use, with their players named on the end card where the licence asks for it.

## Rules for the picture

- The plugin window is the star. A frame marks each control while it moves, and the same control is shown large beside the window with its name and value.
- Under the window runs a picture of the real sound, before and after on top of each other, drawn from that scene's own audio:
  - the **waveform** for the compressor, the limiter, the gate and cut-up beats
  - the **spectrum over time** for the filter, flanger, phaser, distortion, tape, crushing, de-esser, vocal air, pitch echoes and reverb
  - the **sung note**, on a line for every semitone, for pitch correction
  - the **stereo field** for chorus, tremolo and ping-pong echoes
  - **what was added and taken away**, from low to high, for the two EQs, fattener, bass booster and multiband
  - **the balance of the mix**, from low to high, for mastering: against the range where finished songs lie, red where it falls outside
- A subtle effect goes off and on at least twice. The picture marks the change, and one measured number says how big it is.
- Few words: a title and one or two short lines. Every number on the screen is measured, none is invented.
- The look follows the plugin: flat colours and its own typeface, no glows and no gradients.

## Shot list

Thirty scenes and one song, 207 bars at 120 BPM, 6 minutes 54 seconds. Each scene opens dry, except the hook.

| Start | Effect | Plays | What moves | What it shows |
| --- | --- | --- | --- | --- |
| 0:00 | Murskaaja | Drums and vocal chops | Beat glitch from Stutter to Reverse, Gate and Tape Stop; Bits fall to 8 and Rate to 12 kHz | The hook: cut up in time with the song |
| 0:08 | Peikko | One voice, then silence | Formant 6 up and 6 down, then Pitch an octave down and up beside the voice; Freeze, Spread and Formant on the held note | A gnome and a troll sing the same tune, then turn to stone |
| 0:22 | Suodatin | Drums, bass, synth | Cutoff 18 kHz to 220 Hz, Resonance, Drive; Motion takes over; then the Vowel type | One filter, three ways to move |
| 0:30 | Väpättäjä | A rock organ | Rotor from Slow to Fast and back, Depth, Stereo Phase | A rotary speaker spins up, and takes a moment to do it |
| 0:42 | Räyhääjä | A blues riff, straight from the cable | Drive 2 to 44 dB, Tone, Clean Low; three characters | A dry cable becomes a full roar |
| 0:54 | Väpättäjä | The same guitar, through Räyhääjä | The Stompbox style sweeps once in two bars; Depth, Feedback, Stereo Phase | The wide sweep of a classic pedal |
| 1:02 | Löyly | A piano in Kaivo's hall | Warmth, Worn, Wobble, Grain; Tape, then Vinyl | Warm tape, a worn cassette, a dusty record |
| 1:14 | Takakontti | Drums and a bass guitar with thin lows | Presence to 100 %, then Boost to 12 dB while Frequency goes down to 45 Hz | First the overtones that a phone can play, then the lows, measured; off for two beats, and on again |
| 1:26 | Piu-Pau | A strummed guitar | Feedback, Rate up to 6 Hz, Centre, Sharp | Liquid first, then a ray gun |
| 1:34 | Portsari | NiilBongo's kicks and snares in Kaivo's hall | Range to 60 dB, Release 900 to 35 ms, then Hold 230 to 45 ms | The hall stops dead after every hit, measured; off for two beats, and on again |
| 1:46 | Monistaja | One dry voice | Level, Voices 1 to 8, Width, Depth | One singer becomes a choir, with the width measured |
| 1:54 | Nakkimuki | Drums | Fat, then Grease, then Lard | Heavier with every turn, at the same loudness, measured |
| 2:02 | Hanuri | A dry piano, then silence | Voices and Detune to 24 cents; then Pitch an octave up, Sync and Feedback | Two voices left and right, then echoes that climb an octave each time |
| 2:16 | Viritys | One singer, bent out of tune | Correct 0 to 100 %, then Speed 60 to 0 ms, then Flutter and Mumble | Every note moves to its line, first gently, then in hard steps, measured in cents |
| 2:32 | Murskaaja with Focus | Drums, keys, chops | Bits and Rate; then both edges of Focus | Crush only the highs, everything, only the lows |
| 2:40 | Kaikuu | Vocal chops, then silence | Echo Level, Feedback to 108 %, Filter Freq, Smear | Tape echoes that go on after the music |
| 2:52 | Kaivo | Warm pad, then silence | Reverb Level, Size, Bloom, Shimmer | A bright 48 second reverb, left to ring |
| 3:06 | Kaivo | One voice, then silence | Echo In, Decay, Shimmer | Echoes inside the reverb |
| 3:20 | Kaikuu into Kaivo | Keys, then silence | Smear, both levels, Bloom; Motion on Shimmer | A delay into a long reverb |
| 3:34 | Majakka | A strummed guitar in Kaivo's Hall 1978, then only the hall | Depth, Speed 2 to 8 Hz and down to 0.8, Shape; Harmonic, Tube in 3-3-2, Pan | A swirl, a chop, then from side to side while the hall rings |
| 3:52 | Iikuu | A raw mix | Low Cut and High Cut to a telephone and back, then Low Mid and High | Less mud, more air, off and on twice |
| 4:04 | Tuiske | One singer, close and dry | Air to 100 %, Presence, then Crush and Body | Breath and air rise, off and on twice, then the whole blizzard |
| 4:20 | PaineKompura | Drums | Threshold, Ratio, Gain, Release | Lower peaks at the same loudness, off and on twice |
| 4:32 | Shhh! | A voice full of S sounds | Threshold, Max Reduction | Only the S gets quieter; Delta plays what was taken |
| 4:44 | Hella | Drums and bass guitar | Low, High and Drive on the console; then the tubes, with Low and Low Cut together | Hot iron first, then deep without mud, off and on twice |
| 4:56 | MultiKompro | Keys, pad, chops | Amount from 0 to 150 % | One knob turns a whole setting |
| 5:04 | Maisteri | A badly mixed song: muddy, dull and narrow | The gain of band 2 takes the mud out; then Tone and Air, Width, Glue and Loudness | The mix moves to where finished songs lie, step by step; then off and on |
| 5:20 | Kuri-Kalle | A raw mix | Gain and Clip, then Output | The only scene that gets louder, and says by how much |
| 5:28 | A stack of five | One singer, out of tune, then silence | One more effect comes on in every bar: Viritys, PaineKompura, Räyhääjä, Kaikuu, Kaivo | The window with its chain; a dry voice becomes a cloud |
| 5:46 | Eight stacks | NiilBongo's Synthwave multitrack kit | Two bars of the dry kit; a bar for each track, half dry and half through its stack; then all eight on, off, on, off, on | A stack for every track, and what they do together |
| 6:18 | All 24 | One song | Two or three more effects come on in every bar for nine bars, Takakontti on the drums, Viritys and Peikko on the voice first; a held voice, then four bars of everything | The whole family at work at once |
| 6:46 | End card | The last reverb rings out |  | Every effect by name and type, the number of presets, the address |

## The music

Three scripts fill the folder of loops that the reel plays, all at 120 BPM in A:

- `tools/reel/make_standin_loops.py` makes the drums, bass, synth, keys, pad, voices and a rock organ: one sine for each wheel of the real instrument, a click for each key, and a small amplifier that growls.
- `tools/reel/make_recorded_loops.py` fetches the recordings and cuts them to four bars: strumming from [GuitarSet](https://zenodo.org/records/3371780), a blues riff from [Guitar-TECHS](https://zenodo.org/records/14963133) (both [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), so the end card names them), and a piano phrase played with the [University of Iowa's Steinway](https://theremin.music.uiowa.edu/MISpiano.html) (free for any use), and a singer from [VocalSet](https://zenodo.org/records/1193957) (CC BY 4.0), whom it bends out of tune for Viritys and leaves as sung for Tuiske. It also plays the bass guitar, a line written for the reel, with Frank Wen's FluidR3 soundfont (MIT licence). Every struck note starts in time and keeps its own speed. Nothing is stretched.
- `tools/reel/make_kit_loops.py` plays the Synthwave kit of NiilBongo, Eetu's drum synth, with each of its eight tracks in a file of its own. It needs a checkout of the NiilBongo repository (`niilbongo/engine`; until 2026-12-31 it was in TapparSAW's).

`tools/DemoReel.cpp` mixes them. For Maisteri it makes a bad mix on purpose: 6 dB too much around 270 Hz, the highs 7 dB down, and a third of the width. For Takakontti it turns the drums and the bass guitar down by 11 dB below 150 Hz, as a laptop would play them.

## Checks and deliverables

Measure these on the finished sound, scene by scene, before the film is encoded:

- **Loudness.** With the effect on, the music is as loud as with it off, within 1 LU (BS.1770-4). The limiter is the exception, and the screen says by how much.
- **Peaks.** Nothing above -1 dBFS. The whole reel gets one gain, and no limiter other than Kuri-Kalle.
- **Clicks.** No short burst above 9 kHz that the untouched sound doesn't have, except where crushing or stuttering is the effect.
- **Tails.** After the music stops, the reverbs and echoes stay audible for at least three seconds. A reverb fades evenly, by no more than 2 dB from one quarter of a second to the next, until the last bar. The level match stands still once the music has ended.
- **Numbers.** Every number on screen comes from the reel's own sound, and shows once the controls have arrived.
- **Pictures.** Look at one frame per second of every scene: no cut-off words, no covered controls, a frame around everything that moves.

Deliver:

- The film: 1920 by 1080, 30 frames a second, MP4.
- The sound alone, as MP3.
- The timings: `timings.json`, `chapters.vtt` and `timings.txt`.
- A cue sheet with every setting, and the presets as files that load in the plugin.
- The film and the timings in `release-assets/`, so that the next release carries them.
