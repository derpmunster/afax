# ÄfÄX demo reel prompt: show the whole family

2026-12-22. Asked for by Eetu; the living copy is [this Claude Doc](https://claude.ai/artifact/75ZzPGjhDCB47PCCNyMcks). It made reel v8 for v0.7.0 and, with Peikko added, reel v10 for v0.8.0 (v9 with smoother reverb tails). v12 for v1.0.0 has real guitarists at 0:42 and 1:06, a piano in a hall at 0:54 (Eetu, 2026-12-23: "a guitar part that sounds better and more like natural playing", "a piano bit with reverb"; D66), a rock organ under Väpättäjä at 0:30 ("it sounds too much like a phaser"; D67), a gentler opening ("The effects at the start of the reel distort the sound maybe a bit too much") and brighter Kaikuu echoes at 1:46 (D58). Peikko's scene on the drums is gone ("not on beat or usable"; D67). `tools/DemoReel.cpp` carries it out.

## The brief

You are a producer with records to your name, and ÄfÄX is your plugin family. You have about four minutes to show other producers what all 17 effects can do. They watch on a phone or a laptop, and they decide in the first ten seconds whether to stay.

The reel has to do four things:

- **Show the whole family.** Every one of the 17 effects gets its own scene with sound. None of them is only a name in a list.
- **Keep the knobs moving.** In every scene at least two controls slide, far enough to hear and to see.
- **Be dramatic.** Take each effect to the place where it changes the sound completely.
- **Make small differences visible.** Where a change is subtle, switch it off and on several times and draw on the screen what it changed.

It ends with one song that uses all 17 at once, so that people hear the family work together and see where to get it.

## Rules for the sound

- One bar dry, then at least three bars with the effect. The effect starts on the same bar that was just heard dry, so the ear compares like with like.
- Dry and wet are equally loud, within 1 LU. The limiter is the one exception: there the level rises on purpose, and the screen says by how much.
- Cut on bar lines only. A scene lasts eight seconds or more.
- Long, bright reverb every time: on its own, with echoes inside it, and after a delay. The music stops and the tail rings out.
- The music uses chord tones only. No clicks, and nothing that could pass for a pitch fault.
- Every sound could go straight into a song. It lands on the beat, and drums keep their snare on 2 and 4.
- Effects that are close relatives, such as the flanger and the phaser, never follow each other. Each gets its own instrument and does what only it can do.
- The opening keeps the music whole. Cut-ups fill the ends of the bars, crushing stops at 8 bits, voices change size by 6 semitones at most, and an octave joins the voice instead of replacing it. Heavier settings come later in the film.
- Guitars and piano sound like someone playing them: recordings of real players or real notes, with natural timing. Only recordings that are free to use, with their players named on the end card where the licence asks for it.

## Rules for the picture

- The plugin window is the star. A frame marks each control while it moves, and the same control is shown large beside the window with its name and value.
- Under the window runs a picture of the real sound, before and after on top of each other, drawn from that scene's own audio:
  - the **waveform** for the compressor, the limiter and cut-up beats
  - the **spectrum over time** for the filter, flanger, phaser, distortion, tape, crushing, de-esser and reverb
  - the **stereo field** for chorus and ping-pong echoes
  - **what was added and taken away**, from low to high, for the EQ, fattener, multiband and mastering
- A subtle effect goes off and on at least twice. The picture marks the change, and one measured number says how big it is.
- Few words: a title and one or two short lines. Every number on the screen is measured, none is invented.
- The look follows the plugin: flat colours and its own typeface, no glows and no gradients.

## Shot list

Twenty scenes and one song, 126 bars at 120 BPM, 4 minutes 12 seconds. Each scene opens dry, except the hook.

| Start | Effect | Plays | What moves | What it shows |
| --- | --- | --- | --- | --- |
| 0:00 | Murskaaja | Drums and vocal chops | Beat glitch from Stutter to Reverse, Gate and Tape Stop; Bits fall to 8 and Rate to 12 kHz | The hook: cut up in time with the song |
| 0:08 | Peikko | One voice, then silence | Formant 6 up and 6 down, then Pitch an octave down and up beside the voice; Freeze, Spread and Formant on the held note | A gnome and a troll sing the same tune, then turn to stone |
| 0:22 | Suodatin | Drums, bass, synth | Cutoff 18 kHz to 220 Hz, Resonance, Drive; Motion takes over; then the Vowel type | One filter, three ways to move |
| 0:30 | Väpättäjä | A rock organ | Manual from 10 to 0.25 ms and back, twice, at a steady speed; Feedback to 92 %; Depth and Stereo Phase for the second pass | A jet flies over twice, each time right on the first beat of a bar |
| 0:42 | Räyhääjä | A blues riff, straight from the cable | Drive 2 to 44 dB, Tone, Clean Low; three characters | A dry cable becomes a full roar |
| 0:54 | Löyly | A piano in Kaivo's hall | Warmth, Worn, Wobble, Grain; Tape, then Vinyl | Warm tape, a worn cassette, a dusty record |
| 1:06 | Piu-Pau | A strummed guitar | Feedback, Rate up to 6 Hz, Centre, Sharp | Liquid first, then a ray gun |
| 1:14 | Monistaja | One dry voice | Level, Voices 1 to 8, Width, Depth | One singer becomes a choir, with the width measured |
| 1:22 | Nakkimuki | A thin bass | Fat, Grease, Lard, then Sub Note | The bottom it never had, at the same loudness, measured |
| 1:30 | Murskaaja with Focus | Drums, keys, chops | Bits and Rate; then both edges of Focus | Crush only the highs, everything, only the lows |
| 1:38 | Kaikuu | Vocal chops, then silence | Echo Level, Feedback to 108 %, Filter Freq, Smear | Tape echoes that go on after the music |
| 1:50 | Kaivo | Warm pad, then silence | Reverb Level, Size, Bloom, Shimmer | A bright 48 second reverb, left to ring |
| 2:04 | Kaivo | One voice, then silence | Echo In, Decay, Shimmer | Echoes inside the reverb |
| 2:18 | Kaikuu into Kaivo | Keys, then silence | Smear, both levels, Bloom; Motion on Shimmer | A delay into a long reverb |
| 2:32 | Iikuu | A raw mix | Low Cut and High Cut to a telephone and back, then Low Mid and High | Less mud, more air, off and on twice |
| 2:44 | PaineKompura | Drums | Threshold, Ratio, Gain, Release | Lower peaks at the same loudness, off and on twice |
| 2:56 | Shhh! | A voice full of S sounds | Threshold, Max Reduction | Only the S gets quieter; Delta plays what was taken |
| 3:08 | MultiKompro | Keys, pad, chops | Amount from 0 to 150 % | One knob turns a whole setting |
| 3:16 | Maisteri | A raw mix | Tone, Low Mid, Air, Width, Glue, Loudness | A rough mix becomes a record, off and on twice |
| 3:28 | Kuri-Kalle | A raw mix | Gain and Clip, then Output | The only scene that gets louder, and says by how much |
| 3:36 | All seventeen | One song | Peikko starts, then two more effects come on in every bar for eight bars; a held voice, then four bars of everything | The whole family at work at once |
| 4:04 | End card | The last reverb rings out |  | Every effect by name and type, the number of presets, the address |

## The music

Two scripts fill the folder of loops that the reel plays, all at 120 BPM in A:

- `tools/reel/make_standin_loops.py` makes the drums, bass, synth, keys, pad, voices and a rock organ: one sine for each wheel of the real instrument, a click for each key, and a small amplifier that growls.
- `tools/reel/make_recorded_loops.py` fetches the recordings and cuts them to four bars: strumming from [GuitarSet](https://zenodo.org/records/3371780), a blues riff from [Guitar-TECHS](https://zenodo.org/records/14963133) (both [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), so the end card names them), and a piano phrase played with the [University of Iowa's Steinway](https://theremin.music.uiowa.edu/MISpiano.html) (free for any use). Every struck note starts in time and keeps its own speed. Nothing is stretched.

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
