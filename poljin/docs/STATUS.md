# Status

Read this first, then `docs/prompts/POLJIN.md`, CONTRACTS.md and DECISIONS.md.

**Phase 1, one whole sound, is built and reviewed.** It waits for Eetu at listening point 1. The engine, the plugin (VST3, CLAP,
AU, native FL Studio), a window with every control, the new modes Green, Tape and Plate, the amps American Clean and
British Crunch, the cabinets 2x12 open and 4x12 vintage with three kinds of microphone and a second one.

Stand-ins, not offered in the window: British Chime, British Lead, Bass; 1x12, 2x12 closed, 4x10, 8x10. Takatalvi's own:
Modern, Industrial (Presence and Sag do nothing in them), 4x12 modern and the small box (no microphone kinds).
Quick knobs and the tuner have parameters that do nothing yet.

**Nobody has listened to anything yet** outside the clips that wait for Eetu.

## Known faults and what is owed
- Aliasing of the amps at full drive misses -70 dB, British Crunch most. A board of six with it costs about 9 %.
- Amps and cabinets don't give the same samples again after `reset()`.
- Reordering Takatalvi's own Clean and Room at 192 kHz still copies all their memory in one block.
- A drive needs up to half a second to find its level after a change of mode (Takatalvi's own loudness matching).

## Next
Phase 2 is running (lanes Drive, Cabinet, Unique; then Dynamics and Space): those faults, the other modes, amps, cabinets, tuner,
input step, and Höyry in three versions.
