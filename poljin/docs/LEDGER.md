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

ÄfÄX: no file of it has changed since 3b99c06, so its renders are the same by definition.
