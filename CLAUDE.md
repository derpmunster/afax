# ÄfÄX

A free effect plugin with 24 effects, up to eight of them in a chain, and ready-made presets and stacks. VST3, CLAP, a native FL Studio plugin (Windows only) and Audio Unit (Mac). JUCE 8, C++20, CMake. No standalone app, no samples. In file names and IDs it is `AfAX`.

The owner is GitHub `derpmunster`, "Eetu" in older notes. Work goes on in `main`, by pull request. What is released and what is open: [docs/STATUS.md](docs/STATUS.md).

**Names:** files, classes, keys and parameter IDs keep the first name of an effect. Kaikuu is `diilei`, Räyhääjä is `dissari`: [the table](docs/architecture.md#names-on-screen-and-names-in-the-code).

## Read this for that task

| Task | Read |
| --- | --- |
| Find your way: parts, signal flow, threads, saved state, generated files | [docs/architecture.md](docs/architecture.md) |
| Add or change a control, its range or default | [docs/playbooks/parameters.md](docs/playbooks/parameters.md) |
| Add a model, style, type or other entry to a menu | [docs/playbooks/choice-lists.md](docs/playbooks/choice-lists.md) |
| Add, change or rename a factory preset | [docs/playbooks/presets.md](docs/playbooks/presets.md) |
| Add or change a ready-made stack | [docs/playbooks/stacks.md](docs/playbooks/stacks.md) |
| Add an effect | [docs/playbooks/effects.md](docs/playbooks/effects.md) |
| Fix or change how an effect sounds | [docs/playbooks/sound-fix.md](docs/playbooks/sound-fix.md) |
| Write sound code: rest, silence, sample rates, speed | [docs/EFFECT_DSP.md](docs/EFFECT_DSP.md) |
| Change the window, a faceplate or words on screen | [docs/playbooks/window.md](docs/playbooks/window.md), [docs/themes.md](docs/themes.md) |
| Change the FL Studio wrapper, what a project saves, a library, or an effect's name | [docs/playbooks/shell.md](docs/playbooks/shell.md) |
| Build, test, compare two versions, measure load | [docs/playbooks/measure.md](docs/playbooks/measure.md) |
| Manual, website text, demo reel | [docs/playbooks/manual-website-reel.md](docs/playbooks/manual-website-reel.md) |
| Release, installers | [docs/RELEASING.md](docs/RELEASING.md) |
| Something is wrong: moved automation, a click, a red job, an old project that sounds different | [docs/TRAPS.md](docs/TRAPS.md), by symptom |
| Why is it like this? | [docs/BINDING_DECISIONS.md](docs/BINDING_DECISIONS.md), one page; then the entry in [DECISIONS.md](DECISIONS.md) |
| Old plans, briefs, measurements | [docs/HISTORY.md](docs/HISTORY.md), an index. `PLAN.md`, `PROGRESS.md` and `docs/BUILD_PROMPT.md` are out of date |

## Rules that must hold

**A request against one of these rules,** the owner's too: say what would be lost, offer a safe way, and go on only after a second yes. (Owner, 2026-12-31.)

People's finished songs depend on 1 to 6. "No test" means that only you can catch the mistake.

1. **`fl/FlParamIds.inc`: append at the end, nothing else.** FL Studio stores automation by the line, and so does Motion's target. Guard: the test `[fl]` finds missing, doubled and removed IDs, **not two lines that changed places**.
2. **A released parameter never loses its ID, range or curve, and its default only on purpose.** Hosts store positions from 0 to 1; presets leave out what is at its default. New ones come last in their effect, neutral, with a higher version hint than any released (9 after 1.4.0), or Audio Unit hosts sort them in between. Guard: `[fl]` for the ID; no test for range, default or hint.
3. **Choice lists: never insert or reorder. Append only through `GrownChoice`, and only while there is room.** Kaikuu's Mode and Shhh!'s Detection are full. [How](docs/playbooks/choice-lists.md). Guard: a test for each list that has grown; none for a list that grows for the first time, or for the room.
4. **Effects: order and keys are frozen, new ones go last.** Projects store the number, IDs begin with the key. Guard: "Parameter-ID contract is frozen".
5. **Released preset names are frozen;** a renamed one goes into `renamedPresets`. Stacks and stars go by name. A stack is made of presets, so it changes with them. Guard: `[spelling]` for the pairs listed, `[stack]` for unknown names; no test for the sound.
6. **A finished song keeps its sound.** Only clear faults are mended for everybody. **`isFromV1()` does not protect songs from 1.1 to 1.4:** [read this first](docs/playbooks/sound-fix.md). Guard: `EveryRateTests.cpp` and `V100Tests.cpp` for the older two generations.
7. **Identity never changes:** the `AppId` in `installer/windows/AfAX.iss`, the package IDs in `installer/mac/build-pkg.sh`, `com.afaxaudio.afax`, the codes `Afax` and `AfX1`, all file names `AfAX*`. Updates and projects find it by them. No test.
8. **The audio thread takes no memory, no lock and no file,** and throws nothing. While a song plays, only the message thread prepares and frees; an offline render does it inline. Guard, for the chain: "The audio thread takes nothing from the heap while the chain changes".
9. **Every effect rests in silence unheard, gives nothing out of silence, keeps the pitch, and sounds the same at every sample rate and buffer size.** [How](docs/EFFECT_DSP.md). Guards: `[rest]`, `[silence]` and `[pitch]` for every effect, `[rates]` for those that once failed.
10. **Every knob is smoothed, every control has one sentence of help.** Guards: `[motion]` (knobs only, not menus and switches), "Every control has a plain one-sentence tooltip".
11. **The window draws nothing while nothing plays.** Guard: "An open window draws nothing while nothing plays".
12. **US English in everything people read; no makers' names, clubs or logos** (owner). IDs and saved names keep their old spelling. Guards: `[spelling]`; clubs in themes `[brand]`; makers: no test.
13. **People are sent to eetusalin.fi/projects/afax, not to GitHub** (owner, 2026-12-29). Direct download links are fine. No test.
14. **Generated files are never edited by hand** ([list](docs/architecture.md#generated-files-change-the-source-not-the-file)). Sound recordings and the FL SDK are never committed.
15. **The repository is public:** no secrets, private links or personal details. `LICENSE.txt` is the owner's: tell, don't edit.
16. **Nothing is released without the owner's yes, and only the owner's ears approve a sound.** Passing tests and checks do not.
17. **Never run `installer/windows/test-installer.ps1` or `installer/mac/test-installer.sh` on a computer in use:** they change Program Files and `/Library`.

## Build and test (Linux)

```sh
tools/ci/install-linux.sh                                             # once, needs sudo
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DAFAX_LTO=OFF     # 3 minutes the first time
cmake --build build --target afax_tests                               # about 20 minutes the first time on two cores
ctest --test-dir build --output-on-failure                            # 5 minutes, "100% tests passed"
build/tests/afax_tests "[fl],[contract],[presets],[state]"            # some groups: "All tests passed"
```

Only the test about Maisteri's CPU may fail on a busy machine: run it alone. Every pull request and push to `main` builds and tests Windows, Mac and Linux on GitHub in about 33 minutes, and a push to `main` replaces the `dev` release. `[skip ci]` in the message prevents that: use it for documents only. The FL Studio plugin and the installers are tested only there.

**No test compares the sound with the last release.** After a change to sound code or presets do it with [`afax_audit`](docs/playbooks/measure.md#is-it-still-the-same-sound).

## Update with your change, in the same commit

| Change | Document |
| --- | --- |
| Anything a user notices | `docs/manual/AFAX_Manual.md`; the release notes when the version is prepared, until then a line at the end of `docs/ROADMAP.md` |
| A count of effects, presets or stacks | `README.md`, and [these](docs/playbooks/effects.md#texts-counts-and-pictures) for an effect |
| A part, a saved property, a list that has grown | `docs/architecture.md`; the table in `docs/playbooks/choice-lists.md` |
| Something decided | `DECISIONS.md`, entry and index; the old entry marked; `docs/BINDING_DECISIONS.md` if it binds other work |
| A mistake that cost time | `docs/TRAPS.md` |
| Released, merged, answered by the owner | `docs/STATUS.md` |

Then run `python3 tools/check_docs.py`.

## Relatives

Code is shared by copying, and fixes are carried over by hand (owner, 2026-12-31). Name in your report what a relative may need too.

- **Poljin** (guitar pedals, a separate product) lives in `poljin/`, with its own license, workflow and releases (`poljin-v…`, never "latest"); start at its `poljin/docs/STATUS.md`. Its FL wrapper and Windows installer are close to ours: a fix may concern it.
- **Julienne and Tahdistin** (`derpmunster/julienne`): FL wrappers, Windows installer and dev release adapted from ours.
- **NiilBongo:** 196 stacks are made for its kits and go by its track names. The reel plays one.
- **TapparSAW:** Suodatin's first eleven types follow its filters, with other levels on purpose. No shared files.
