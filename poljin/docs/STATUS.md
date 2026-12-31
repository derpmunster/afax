# Status

Read this first, then `docs/prompts/POLJIN.md`, CONTRACTS.md and DECISIONS.md.

**Phases 1 to 4 are built, and phase 5 is nearly done.** 18 pedals, seven amps to choose from and the user's own capture, eight cabinets and
the user's own, 111 ready boards, quick knobs, four versions, tuner, input step, plugin and app, manual, both installers.

With Eetu since 2026-12-31: a Windows test installer (cd16aa3) and listening round 3, https://claude.ai/artifact/29N7NyCY7rsEPDLAWJydbW.
Round 2: https://claude.ai/artifact/E5qGwZt7sQprEfJHe3frHn. **No answer yet, so nobody has said how anything sounds,** but for Höyry (version
B, a whisper) and the look (painted pedals on wood).

Five independent reviews are done. What they found is fixed, but for what stands below.

## Waits for Eetu
- The sound: rounds 2 and 3.
- Poljin's own license text (a draft exists), then a license page in both installers.
- Whether the Spring reverb ships (P23), and ASIO in the app (P22).
- Merging into `main`, and publishing. There is no release job yet. A release of Poljin must never be marked "latest": ÄfÄX's links use that.

## Known faults
- British Lead is hidden: it clicks as a note dies.
- British Chime clicks on 27 of 43 notes with Gain at 0.8 or more, misses the reference by 25 dB in some harmonics at full Master, and
  costs 4.5 % of a core. Its phase inverter differs from the published circuit (see the links in its code).
- Aliasing at full drive misses -70 dB in the amps, Gold, Blues, Rodent, Box, Round, Wall, and most in Octave (-47).
- Cost: Wall 2.5 %, Rodent 2.4 to 2.6 %, Round 2.6 %, Blues 1.75 %. Target 1 %. A cabinet that rests costs 1 %.
- Levels: American Clean at its defaults peaks up to +7 dBFS on the most dynamic recording, and seven boards pass 0 dBFS on some takes
  that aren't their own, Truck Stop most (+1.8). Quick Body moves one board by 10.9 LU.
- Fast automation from end to end clicks on Halla Torn's Fuzz (it chokes and opens again) and Gain of Ahjo Forge and Saw. Takatalvi's own.
- Through a clean amp, Forge and Torn at their defaults are 11 to 14 LU louder than the amp alone. Also Takatalvi's own.
- Turning a drive knob fast can move the level by up to 3 dB for a moment, Octave by 5 when it is newly chosen. After a change of mode a
  drive needs up to half a second to find its level.
- Bend clicks on about 12 strokes in 17 recordings, mostly pinch harmonics, and isn't clean on full chords.
- Kaamos Rise jumps by over 6 dB in the highs on 2 % of picks, 5 % with Rise at 0.1. Hold needs 320 to 330 ms to take a chord.
- Kantele needs some seconds to learn the guitar's tuning.
- Moving a pedal among twelve overruns one block at 96 kHz and 32 samples (372 to 425 us of 333).
- Own amp is mono, and captures come out about 4 dB quieter than American Clean.
- The app has no tempo of its own: what runs in time with the song runs at 120.

## Not tried by a person
The app with a true guitar, Poljin in FL Studio, anything on a Mac. Tests on GitHub install it, load it and remove it on Windows and Mac.
