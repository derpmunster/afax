# Build, test and measure

Read this to build, to run tests, to prove that a sound has not changed, or to measure load. Times are from a Linux container with two shared cores.

## Build and test

```sh
tools/ci/install-linux.sh                                          # once; asks for sudo
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DAFAX_LTO=OFF  # 3 minutes the first time, it fetches JUCE 8.0.15
cmake --build build --target afax_tests                            # about 20 minutes the first time, 1 to 3 after a change to one effect
ctest --test-dir build --output-on-failure                         # 5 minutes; "100% tests passed"
build/tests/afax_tests "[stack]"                                   # one group; "Name of a test*" works too; --list-tests, --list-tags
```

- `-DAFAX_BUILD_CLAP=OFF` leaves the CLAP out and is quicker. `cmake --build build` without a target also builds the VST3 and `afax_screenshots`.
- "Maisteri costs no more than a few reverbs' worth of CPU" compares two running times. It can fail while the machine is busy: run it alone before you look for a fault.
- A name or tag that no test has runs nothing. Then it says "No tests ran" and returns 2: look for "All tests passed".
- **The native FL Studio plugin builds and is tested only on Windows** (`tests/FlHost.cpp`), AU only on a Mac, the installers on both. That happens on GitHub for every pull request and every push to `main`, in about 33 minutes. `[skip ci]` in the message leaves it out: use it for documents only.
- Long searches: `AFAX_STRESS_FROM=1 AFAX_STRESS_ROUNDS=500 build/tests/afax_tests "[stress]"`. With "[tours]" (rest) or "[silence]", `AFAX_STRESS_ONLY=<key>` keeps to one effect. `AFAX_STRESS_TRACE=1` prints what is done.

## Loops

The tools listen to WAV files that you make first. **Recordings never go into the repository.**

| Folder | Made by | For |
| --- | --- | --- |
| `loops` | `python3 tools/reel/make_standin_loops.py loops` (numpy, scipy; 7 seconds) | `afax_preset_check loops`, `afax_audit --loop loops/fullmix.wav` |
| the same | `tools/reel/make_drum_loops.py <kits> loops` and `tools/reel/make_dnb_bass_loops.py loops` as well | `--stacks` |
| `wide` | `python3 tools/reel/make_wide_loops.py <kits> wide` | `--wide` |

- The voice needs Festival with a certain voice (named in the script's header). Without it there is no `vocal.wav`, and the preset check stops with "missing vocal.wav", whatever effect you asked for. Any recording of a voice under that name will do.
- `<kits>` are sounds from Ubuntu packages, about 190 MB; the headers of the scripts have the commands. In `wide`, a file of your own joins in if its name begins with the kind, as in `drums_mine.wav`.

## Is it still the same sound?

Nothing in the tests compares today's sound with the last release. Do it yourself after any change to `src/dsp/`, `src/effects/`, a preset table or the code around the effects. Build `afax_audit` from both versions, on one machine with one compiler:

```sh
git worktree add /tmp/before v1.4.0          # or the commit you started from
cmake -S /tmp/before -B /tmp/before/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DAFAX_LTO=OFF && cmake --build /tmp/before/build --target afax_audit
cmake --build build --target afax_audit
play () {      # <build folder> <name>: every default and preset, one second each, and every stack; a minute or two and 900 MB in /tmp
  $1/afax_audit --loop loops/fullmix.wav render /tmp/$2.presets > /tmp/$2.presets.txt
  $1/afax_audit --loop loops/fullmix.wav renderstacks /tmp/$2.stacks > /tmp/$2.stacks.txt
}
play /tmp/before/build old; play build new
python3 - /tmp/old /tmp/new <<'EOF'
import sys, numpy as np
def load(name):
    names = open(name + ".txt", encoding="utf-8").read().splitlines()
    sound = np.memmap(name, np.float32).reshape(len(names), -1)
    return dict(zip(names, sound))
for kind in ".presets", ".stacks":
    a, b = (load(p + kind) for p in sys.argv[1:])
    moved = [n for n in a if n in b and not np.array_equal(a[n], b[n])]
    print(kind[1:], len(a), "before,", len(moved), "differ,", len(set(a) - set(b)), "gone,", len(set(b) - set(a)), "new", *moved[:20], sep="\n  " if moved else " ")
EOF
git worktree remove --force /tmp/before
```

- `only=<key>` after the file limits `render` to one effect, `rate=96000` changes the sample rate. Do 44,100 and 96,000 too when the change touches an effect.
- `wander <file> <key> 1 20` plays random sessions with moving controls, buffer sizes and keys. The tours are the same from build to build, as long as the effect's controls and presets are the same.
- `sound=1` in front of `render` plays every effect as a project from 1.0 does.
- For faster arithmetic, build both with `-DCMAKE_CXX_FLAGS=-DAFAX_LIBRARY_CURVES=1`: the plugin's own curves differ from the library's in the last digits (D81).
- **What it can't see:** how a project is opened (`setStateInformation`), chains saved by older versions, automation, Focus and Set Level, the sidechain, the window. For those there are tests, and for old projects only tests that write an old state by hand.

## Load and behavior

| Question | Command (each after `afax_audit --loop loops/fullmix.wav`) |
| --- | --- |
| CPU and memory of every default, preset or stack | `cost <key>`, `cost stacks`, `cost rate=96000 block=64 <key>` (seconds for one effect) |
| The same sound at 44.1 and 96 kHz, and with other buffers? | `rates <key>`, `blocks <key>` (about a minute for an effect) |
| Does resting go unheard? | `rest <key>` |
| Aliasing, zipper noise, latency, tail | `fx <key>` |
| One setting | `probe <key> <control> <value>` |

`part=1/4` with `rates` and `rest` does a quarter of the list. Compare load only on one machine, right after each other. What the figures were in 1.0 and since: D81, D101.

## A complete answer or change also covers

- All groups of tests, not only the effect's own: `[silence]`, `[rest]`, `[tours]`, `[motion]`, `[pitch]`, `[rates]` go over every effect.
- Presets **and** stacks, at more than one sample rate.
- What only GitHub can show: Windows with FL Studio's host, the Mac, pluginval, the installers.
- What no tool can: whether it sounds good. Say so, and make clips for the owner.
