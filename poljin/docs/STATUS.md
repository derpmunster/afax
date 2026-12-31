# Status

Read this first, then `docs/prompts/POLJIN.md`, CONTRACTS.md and DECISIONS.md.

**All five phases are done.** 18 pedals, six amps and the user's own capture, eight cabinets and
the user's own, 111 ready boards, quick knobs, four versions, tuner, input step, plugin and app, manual, both installers.

With Eetu since 2026-12-31: a Windows test installer (cd16aa3) and listening round 3, https://claude.ai/artifact/29N7NyCY7rsEPDLAWJydbW.
Round 2: https://claude.ai/artifact/E5qGwZt7sQprEfJHe3frHn. **No answer yet, so nobody has said how anything sounds,** but for Höyry (version
B, a whisper) and the look (painted pedals on wood).

Five independent reviews are done. What they found is fixed, but for what stands below.

**1.0.0 was released on 2026-12-31** on Eetu's yes ("Publish 1.0 now", with the license text and the Spring reverb), as
`poljin-v1.0.0`. IDs, numbers and names are frozen (CONTRACTS.md, "Fixed for good").

## Waits for Eetu
- The sound: rounds 2 and 3.
- ASIO in the app (P22), and the page on eetusalin.fi.

## A new version
1. The new number in `poljin/CMakeLists.txt`, and `poljin/docs/releases/poljin-v<number>.md`.
2. Merge into `main`, after Eetu's yes for that version.
3. Wait until the push has started its own run, or that one cancels yours. Then start `poljin.yml` by hand on `main` with the release `poljin-v<number>`. It builds and tests all, then publishes. It never marks a
   release as "latest": ÄfÄX's links follow the latest one. Poljin's links name their version.

## Known faults
- British Lead is hidden: it clicks as a note dies.
- British Chime clicks on 27 of 43 notes with Gain at 0.8 or more, misses the reference by 25 dB in some harmonics at full Master, and
  costs 4.5 % of a core. Its phase inverter differs from the published circuit (see the links in its code).
- Aliasing at full drive misses -70 dB in the amps, Gold, Blues, Rodent, Box, Round, Wall, and most in Octave (-47).
- Cost: Wall 2.5 %, Rodent 2.4 to 2.6 %, Round 2.6 %, Blues 1.75 %. Target 1 %. A cabinet that rests costs 1 %.
- Levels: American Clean at its defaults peaks up to +7 dBFS on the most dynamic recording. The ready boards stay under -1 dBFS on the
  twelve P3 takes, but not in the second half of P3_11, where the guitar itself is at +6 dBFS. Quick Body moves one board by 10.7 LU.
- Fast automation from end to end clicks on Halla Torn's Fuzz (it chokes and opens again) and Gain of Ahjo Forge and Saw. Takatalvi's own.
- Through a clean amp, Forge and Torn at their defaults are 11 to 14 LU louder than the amp alone. Also Takatalvi's own.
- Turning a drive knob fast can move the level by up to 3 dB for a moment, Octave by 5 when it is newly chosen. After a change of mode a
  drive needs up to half a second to find its level.
- Bend clicks on about 12 strokes in 17 recordings, mostly pinch harmonics, and isn't clean on full chords.
- Kaamos Rise jumps by over 6 dB in the highs on 2 % of picks, 5 % with Rise at 0.1. Hold needs 320 to 330 ms to take a chord.
- Kantele needs some seconds to learn the guitar's tuning.
- Moving a pedal among twelve overruns one block at 96 kHz and 32 samples (372 to 425 us of 333).
- Own amp is mono, and captures come out about 4 dB quieter than American Clean.

## Not tried by a person
The app with a true guitar, Poljin in FL Studio, anything on a Mac. Tests on GitHub install it, load it and remove it on Windows and Mac.
