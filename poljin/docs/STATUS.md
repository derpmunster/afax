# Status

Read this first, then `docs/prompts/POLJIN.md`, CONTRACTS.md and DECISIONS.md.

**Phases 1 and 2 are built.** Listening point 2 is with Eetu since 2026-12-31 00:40Z: https://claude.ai/artifact/E5qGwZt7sQprEfJHe3frHn (made
of 8d7278d). Phases 3 and 4 have begun.

In: 15 pedals, all modes of phase 2. Paine Country, Opto, FET; Pakkanen Green, Gold, Blues, Boost; Ahjo Rodent, Box; Halla Round,
Wall, Octave; Railo Harmony and Bend with a key menu; Tuisku Harmonic; Revontuli Chorus, Lamp, Rotary; Kaiku Tape, Bucket, Drum;
Usva Plate, Hall, Hall 1978; Höyry (Eetu picked version B, a whisper). Amps American Clean, British Crunch, British Chime, Bass,
and Takatalvi's Modern and Industrial, in which Presence and Sag now work. All eight cabinets. A tuner and an input
step. An app of its own beside the plugin (`src/app`, P21), untested on Windows and Mac and with a true guitar.

Not offered: British Lead, which still clicks as a note dies. Quick knobs have parameters that do nothing yet.

**Nobody has listened to anything yet** outside the clips that wait for Eetu. The 4x12 vintage has changed since those clips.
Two independent reviews of phase 2 are done and their findings fixed, but for what stands below. The fixes themselves, the window's tuner
and the app have not been reviewed.

## Known faults and what is owed
- British Chime clicks on 27 of 43 notes with Gain at 0.8 or more, misses the reference by 25 dB in some harmonics at full Master, and
  costs 4.5 % of a core. Its phase inverter differs from the published circuit (see the links in its code).
- Aliasing at full drive misses -70 dB in the amps, Gold, Blues, Rodent, Box, Round, Wall, and most in Octave (-47).
- Cost: Wall 2.5 %, Rodent 2.4 to 2.6 %, Round 2.6 %, Blues 1.75 %. Target 1 %.
- Blues keeps part values of its own: with the published ones it aliases at -37 dB. The rest were checked against drawings.
- Amps are level at -18 dBFS on average (0.3 LU), but single takes differ by up to 2.4 LU, since clean amps keep the peaks.
- Through a clean amp, Forge and Torn at their defaults are 11 to 14 LU louder than the amp alone. They are Takatalvi's own, level at the pedal.
- Turning a drive knob fast can move the level by up to 3 dB for a moment, Octave by 5 when it is newly chosen.
- Bend clicks on about 12 strokes in 17 recordings, mostly pinch harmonics. Rotary's mids are louder since the review.
- Bend on full chords isn't clean. Chorus with Blend at 1 loses 4.1 dB in mono. Usva Hall is dense only after a third of a second.
- Reordering Takatalvi's own Clean and Room at 192 kHz still copies all their memory in one block.
- A drive needs up to half a second to find its level after a change of mode (Takatalvi's own loudness matching).
- The app has no tempo of its own: what runs in time with the song runs at 120. It has no icon yet.

## Next
The painted look in the real window; the quick knobs; Kaamos and Kantele; Järvenjää after US 8,391,504 has been read; then ready boards,
own amp, manual, and a review of all of it.
