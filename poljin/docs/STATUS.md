# Status

Read this first, then `docs/prompts/POLJIN.md`, CONTRACTS.md and DECISIONS.md.

**Phase 1 waits for Eetu at listening point 1** (clips, looks, Windows test installer of cbbe4dd). **Phase 2 is running.**

In: 15 pedals, all modes of phase 2. Paine Country, Opto, FET; Pakkanen Green, Gold, Blues, Boost; Ahjo Rodent, Box; Halla Round,
Wall, Octave; Railo Harmony and Bend with a key menu; Tuisku Harmonic; Revontuli Chorus, Lamp, Rotary; Kaiku Tape, Bucket, Drum;
Usva Plate, Hall, Hall 1978; Höyry (Eetu picked version B, a whisper). Amps American Clean, British Crunch, British Chime, Bass,
and Takatalvi's Modern and Industrial, in which Presence and Sag now work. All eight cabinets. A tuner and an input
step. An app of its own beside the plugin (`src/app`, P21), untested on Windows and Mac and with a true guitar.

Not offered: British Lead, which still clicks as a note dies. Quick knobs have parameters that do nothing yet.

**Nobody has listened to anything yet** outside the clips that wait for Eetu. The 4x12 vintage has changed since those clips.
The last three lanes (space, dynamics, drive) are joined and wait for an independent review.

## Known faults and what is owed
- British Chime clicks on 27 of 43 notes with Gain at 0.8 or more, misses the reference by 25 dB in some harmonics at full Master, and
  costs 4.5 % of a core.
- Aliasing at full drive misses -70 dB in the amps, Gold, Blues, Rodent, Box, Round, Wall, and most in Octave (-47).
- Cost: Wall 2.5 %, Rodent 2.4 to 2.6 %, Round 2.6 %, Blues 1.75 %. Target 1 %.
- Part values of the new drive circuits, above all Blues, are from memory of published drawings and need checking against a source.
- Bend on full chords isn't clean. Chorus with Blend at 1 loses 4.1 dB in mono. Usva Hall is dense only after a third of a second.
- Reordering Takatalvi's own Clean and Room at 192 kHz still copies all their memory in one block.
- A drive needs up to half a second to find its level after a change of mode (Takatalvi's own loudness matching).
- The app has no tempo of its own: what runs in time with the song runs at 120. It has no icon yet.

## Next
Tuner, input step and Railo's words in the window; the review and its fixes; then listening point 2 (a clip for each family of
pedals, the amps through cabinets).
