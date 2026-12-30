# Measured numbers

Machine: the cloud container, Linux, GCC, Release. "Machine" means nobody has listened.

| Date | What | Result | Command |
|---|---|---|---|
| 2026-12-30 | Takatalvi's modes of all 14 pedals against 38f3e2b | the same samples | `poljin_tests engine` |
| 2026-12-30 | Latency, every amp | 20 samples at 44.1 and 48 kHz, 9 at 96 kHz | `poljin_tests engine` |
| 2026-12-30 | Level of each pedal at its default, synthetic guitar | within 1.2 dB, except Avanto +2.2 to +2.4 dB | `poljin_tests engine` |
| 2026-12-30 | Blocks of 16, 64, 512 and 1024 | the same samples | `poljin_tests engine` |
| 2026-12-30 | Random boards and knobs, 44.1 to 192 kHz | 0 allocations, 0 bad samples | `poljin_tests engine` |
| 2026-12-30 | 200 s of reordering while playing | 0 clicks | `poljin_tests board` |
| 2026-12-30 | Saved and opened again | the same samples | `poljin_plugin_tests` |
| 2026-12-30 | Bypass | a wire of the same delay, 0 samples differ | `poljin_plugin_tests` |
| 2026-12-30 | pluginval 10, VST3, Linux | passes | see `.github/workflows/poljin.yml` |
| 2026-12-30 | Green against ngspice, five drive settings | response within 0.76 dB, harmonics 0.1 dB | `poljin_tests drive`, "ngspice" |
| 2026-12-30 | American Clean against ngspice | response 1.4 dB, harmonics 1.5 dB; at Master 1 up to 12.4 dB off | same |
| 2026-12-30 | British Crunch against ngspice | response 0.9 dB, harmonics up to 4.1 dB (target 3) | same |
| 2026-12-30 | Aliasing, Gain 1, 1 to 5 kHz (target -70) | Green -71; Clean -65 (Master 1: -59); Crunch -56 (Master 1: -45) | "aliasing" |
| 2026-12-30 | Offered amps at their defaults, 12 recordings | within 0.17 LU of each other, about -16 LUFS | "as loud", with `POLJIN_DI` |
| 2026-12-30 | Cost: Clean, Crunch, Modern, Industrial | 3.1, 3.8, 2.3, 3.1 %; resting 0.03 % | `poljin_render --cost` |
| 2026-12-30 | Cost: cabinet with one or two microphones, Green, Tape, Plate | 1.0 to 1.2, 1.4, 0.9, 0.3, 1.0 % | "cost" in each group |
| 2026-12-30 | Cabinet, 40 dB decay; false tones | 13 ms; -104 dB | `poljin_tests cabinet` |
| 2026-12-30 | Longest work after a reorder, Tape and Plate, 192 kHz | 31 to 44 % of a 64-sample block | `poljin_tests engine`, "longest block" |
| 2026-12-30 | Windows, Mac (universal, with AU), Linux; Windows installer | all tests and pluginval 10 pass at cbbe4dd | run 52801354271 |
| 2026-12-30 | New drive modes against ngspice: response, harmonics | 0.4 to 1.4 dB (Wall 2.4); 0.5 to 2.2 dB (Round 4.0) | `poljin_tests drive`, "other modes" |
| 2026-12-30 | Their aliasing, worst of 1 to 5 kHz | Boost -72, Rodent -68, Wall -63, Gold and Round -60, Box -58, Blues -55, Octave -40 dB | "aliasing of the other" |
| 2026-12-30 | Eight cabinets: nearest pair; level; one microphone | 3.1 dB apart; within 0.01 LU; 1.0 % | `poljin_tests cabinet` |
| 2026-12-30 | Höyry A, B, C (B was picked): steam near the harmonics against between | 14, 13, 11 to 24 dB | `poljin_tests unique`, "harmonics" |
| 2026-12-30 | Höyry A, B, C (B was picked): cost | 1.0, 1.2, 0.8 % | "cost" |

ÄfÄX: no file of it has changed since 3b99c06, so its renders are the same by definition.
