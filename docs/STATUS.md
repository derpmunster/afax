# Status

What is released, what is open and what waits for the owner. As of 2026-12-31.

## Where things stand

- **Latest release:** `gh api repos/derpmunster/afax/releases/latest --jq .tag_name` (v1.4.0, 29 December 2026).
- **Work goes on in `main`**, by way of branches and pull requests. The version is in `CMakeLists.txt` and is raised only when a release is prepared. **So `main` says 1.4.0 and has more than 1.4.0:** `git fetch --tags && git log --no-merges $(git describe --tags --match 'v*' --abbrev=0)..origin/main -- . ':!poljin'`.
- **In `main` and not in a release:** the fourteen drum-and-bass bass stacks (D174). The reel v17 came after the release too, and was added to it.
- **`dev`** on GitHub's releases page is the last build of `main`, replaced by every push without `[skip ci]`.
- **How many** effects, presets, stacks and parameters: build `afax_manual_dump`, then see [the manual's playbook](playbooks/manual-website-reel.md#manual).
- **Poljin** in `poljin/` is a separate product, not a part of ÄfÄX. Where it stands: `poljin/docs/STATUS.md`. Keep its pull requests apart from ÄfÄX work.
- **Old branches:** of those not merged (`git branch -r --no-merged origin/main`), two have something `main` lacks: `claude/project-thread-z09tg5`, Peikko's Scatter by whole notes, unfinished (D104), and `claude/reel-real-players-179798432910987`, reel v11, replaced by v12 to v17.

## Waits for the owner

| | Question | Recommendation | Blocks |
| --- | --- | --- | --- |
| Q1 | Are the fourteen bass stacks approved? Their pull request (45) said to merge only after a listen; it was merged on 30 December, and no approval is written down | Take them as not approved until the owner says so | The next release |
| Q2 | Do NiilBongo's six newer kits (Cinematic Synthetic, Fantasy, Hybrid, Chiptune, Cyberpunk Voices, Tribal Voices) get stacks too? D111 says every kit | Yes, when there is time. Until then don't say "every kit" anywhere | Wording only |

For the owner to know: `LICENSE.txt` still names a standalone app, which was dropped in 1.0 (D70). The license is the owner's own text: tell, don't edit.

## Known faults, not mended

- **Strict Key in chains:** Viritys as an added effect in a project from 1.3 opens with Strict Key off and may let other notes through ([T5](TRAPS.md)). It is in the released 1.4.0.
- **Manual and Quick Start, for the next version:** Simple has 5 to 12 controls, not "5 to 7"; NiilBongo's six newer kits have no stacks, though it says every kit; `inventory.md` doesn't exist; the Quick Start's list of latencies lacks Nakkimuki's Quality.
- What users can run into: [KNOWN_ISSUES.md](../KNOWN_ISSUES.md).

## Risks that no test guards

- Swapped lines in `fl/FlParamIds.inc`, version hints, room in choice lists, the installers' and plugin's IDs ([CLAUDE.md](../CLAUDE.md#rules-that-must-hold)).
- The next change of sound has no gate for songs from 1.1 to 1.4 ([sound-fix.md](playbooks/sound-fix.md)).
- No test opens a file that an old version saved.
- GitHub downloads the newest pluginval at every run, so a run can turn red without a change here.

## Never tried by a person

- The Mac installer, and ÄfÄX in a music program on a Mac.
- The models of old gear against the real units.
- Most factory presets and stacks: they were set by measurement. Clips still to be heard are named in D85, D88 and D89.

## Ideas for later

Parallel chains, one Mix for a whole chain, comparing whole chains with versions 1 to 4, Iikuu with linear phase, recordings of the owner's own in the wide test. Nothing here is promised.
