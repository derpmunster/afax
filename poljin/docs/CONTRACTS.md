# Contracts

Only the orchestrator changes this file, and tells every running lane. The whole task is `docs/prompts/POLJIN.md`.

## Files and owners

| Lane | Owns | May also touch |
|---|---|---|
| Engine | `src/engine/`, `src/plugin/`, `fl/` | |
| Drive | `src/drive/`, `tests/DriveTests.cpp`, `tools/reference/` | Rows of Pakkanen, Ahjo, Halla in `src/engine/Pedals.cpp` |
| Cabinet | `src/cabinet/`, `tests/CabinetTests.cpp` | |
| Dynamics | `src/dynamics/`, `tests/DynamicsTests.cpp` | Rows of Routa, Paine, Isku, Railo, Napa |
| Space | `src/space/`, `tests/SpaceTests.cpp` | Rows of Avanto, Tuisku, Revontuli, Kide, Kaiku, Usva |
| App | `src/app/` | `installer/`, the workflow |
| Unique | `src/unique/`, `tests/UniqueTests.cpp` | Its new rows |
| Window | `src/ui/`, `tests/plugin/PluginTests.cpp` | |
| Presets | `content/`, `tools/boards/` | |
| Own amp | `src/ownamp/`, `cmake/OwnAmp.cmake`, `tests/OwnampTests.cpp` | |
| Orchestrator | Everything else: `docs/`, CMake files, `tests/*.h`, `tools/`, merges | |

`takatalvi/` is a copy that nobody edits; the test `poljin_originals` checks it. Code with an idea from one of its
files goes into Poljin's own file with the source named in the first line. ÄfÄX's own files (everything outside
`poljin/`) are read only for a lane. If DSP there is locked inside an effect class, write Poljin's own version in plain
C++ and name the source.

CMake picks up new `.cpp` files in a lane's folder and new `tests/*Tests.cpp` by itself. A lane's tests use its own
group name, `TEST ("drive", "…")` in `DriveTests.cpp`, and ctest finds it by the file's name.

## The sound code

- C++20, no JUCE under `src/` except in `src/plugin/` and `src/ui/`. Namespace `poljin`; Takatalvi's is `tkt`.
- Everything that makes sound is a `Processor` (`takatalvi/include/tkt/Processor.h`): `prepare`, `reset`, `setParam (index,
  0..1)`, `process (l, r, n, context)`, `latencySamples`, `copyStateFrom`.
- On the audio thread: no allocation, no lock, no file, no exception, no logging. Everything is allocated in `prepare`.
  `process` handles any `n` from 0 to `maxBlock`, any rate from 44.1 to 192 kHz, silence, and full-scale noise. It never
  gives NaN or infinity, whatever is turned.
- The output doesn't depend on how the host cuts the blocks: parameters are smoothed by time, not by block.
- Renders are the same on every machine to the last bit within one compiler: no `-ffast-math`, no contraction.
- Smooth every knob (no zipper), and make a mode change through `Voiced`, which fades.
- `copyStateFrom` copies everything that sounds. The board uses it when it changes the order while playing.

## Pedals

- The table in `src/engine/Pedals.cpp` is the only list. Knobs go from 0 to 1. At most six, with the same meaning in all
  modes of a pedal. No new knob on a pedal that has a Takatalvi twin.
- Circuit 0 of each pedal is Takatalvi's own, bit for bit, and has the first places of the menu. New modes go after them
  as circuits of their own: `v.at (place, 0, v.add ({ makeGreenDrive() }))`. Menus have 16 places for good and only grow
  at the end.
- Latency is 0. Oversampling uses minimum-phase filters.
- At default knobs the level is within 1 dB of the input for a guitar near -18 dBFS rms.
- With two menus on a pedal, a place's name has at most about 8 letters.
- A pedal with a long memory implements `SlowTwin` (P13).
- `tail = true` pedals (Kaiku, Usva) ring out. `hurry (true)` asks one to end soon.

## Amps and cabinets

- `src/drive/Amps.h` and `src/cabinet/Cabinets.h` hold the lists. Order permanent; `ready = false` means another one
  stands in and the window doesn't offer it.
- All amps are equally late, now 20 samples at 48 kHz (P3). An amp gives what leaves its speaker jack; a cabinet takes that.
- Knobs in the order of `AmpKnob` and `CabinetKnob`. 0.5 (or the default in `src/engine/Params.cpp`) is neutral.
- With default knobs, an amp with a cabinet is within 1 dB of the other amps with the same cabinet.

## Parameters

- IDs: `ped_<type>_<copy>_<knob>`, `ped_<type>_<copy>_mode`, `ped_<type>_<copy>_on`, and the list in
  `src/engine/Params.cpp`. All exist from the start. Permanent from the first public release, with their order for FL Studio.
- The order of the board is not a parameter: it is saved as text (`routa.1 pakkanen.1 | kaiku.1`, the bar is the amp).

## Quick knobs

- `src/engine/Quick.h`. The parameters `quick_drive` to `quick_space` rest at 0.5 and then change nothing, to the last bit.
- A knob's value in the sound is `clamp (own + sum of amount * 2 * (quick - 0.5), 0, 1)`. The own value, its parameter and what the
  window shows on the pedal never change. It works under automation of both.
- A board without a map of its own uses `usualQuick (order)`, which follows the board as pedals come and go. A ready board or a project
  may bring a map, saved as text beside the board's order; then that one counts until the user goes back to the usual one.
- The window shows five knobs, and says by hovering what each moves. One that moves nothing is dim and says so.
- No quick knob moves a level knob, `input_gain` or `output_gain`.

## Ready boards

- One text file each in `content/boards/*.board`, format and parser in `src/engine` and `src/plugin/Boards.h`. It names only what
  differs from the defaults. It never holds `input_gain`, `tuner` or `bypass`.
- A user's own board and the versions in a project name everything that is heard, also what stands at its default (P30). They may have three more
  lines: `usual = ` holds what the usual quick map was when it was saved, and counts as the board's own map if the usual one has changed
  since; `own amp = ` and `own cabinet = ` hold the names of the user's recordings that were chosen, never the recordings.
- The app's file (`.poljin`, **Save file**) isn't a board: it is all of Poljin, as a host keeps it in a project.
- Loudness at an input of -18 dBFS rms: within 1.5 LU of the others of its kind (clean, crunch, high gain, ambient), peaks under -1 dBFS.
- Names in US English, by style and job. No brand, model, artist, band or song.

## Fixed for good

From the first public release: parameter IDs, places in menus, `fl/ParameterIds.inc` (FL Studio's numbers: add at the end only), the
plugin's IDs, the identifiers of both installers, and the lines of projects and boards.

A project may come from a newer Poljin. What isn't known here (pedals, knobs, targets of quick knobs, whole versions) isn't heard, is
told to the user once, and is saved again unchanged. The one exception: a sixth quick knob would be lost.

## Threads

- Window to sound: parameters, and the board through its mailbox (`Board::set`, any thread but the audio thread's).
- Sound to window: atomics only. The window never waits for the sound and never reads its memory.
- What needs memory (a new pedal, an amp, an own cabinet) is built on the message thread (`EngineKeeper`) and handed over.

## Numbers to reach

The table "Targets" in the prompt, with the corrections in DECISIONS.md. Every number in a report has its command.
