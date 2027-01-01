# Manual, website text and demo reel

Read this when a feature needs its words, or when a reel is wanted. Putting out a version: [RELEASING.md](../RELEASING.md).

**People are sent to [eetusalin.fi/projects/afax](https://eetusalin.fi/projects/afax/), never to GitHub** (owner, 2026-12-29 and 12-31; D176). That goes for manual, Quick Start, installers, README files in the zips, release notes and the reel. A link that downloads a file at once, such as `releases/latest/download/<file>`, is fine. One to this repository, its releases page or its issues is not: the only one is under Source on the website's project page. No test looks for it: `git grep -n "github.com" -- docs/manual installer src docs/releases`.

## Manual

- `docs/manual/AFAX_Manual.md` is written by hand; words in `{{...}}`, the sentence for every control and the whole Preset Reference come from the plugin. The PDFs are made on GitHub for every build and ship in installers and zips. They aren't in the repository.
- Try it here, without the PDFs (needs Python's `markdown`):
  ```sh
  cmake --build build --target afax_manual_dump && build/afax_manual_dump > /tmp/manual-data.json
  python3 tools/manual/build_manual.py /tmp/manual-data.json 1.4.0 docs/manual /tmp/manual-out      # "Manual v1.4.0: ... presets, ... parameters"
  ```
  It stops on a `{{word}}` that it doesn't know. `node tools/manual/pdf.js /tmp/manual-out 1.4.0` makes the PDFs, with Playwright.
- The Quick Start is one page. Look at the PDF after every change to it.
- What the manual promises has to be so in **every** format: the native plugin is for FL Studio on Windows only, AU for the Mac only.

## Website

The site is in another repository. What this one has for it is `docs/manual/afax-manual-snippet.html`, a section to paste, with the number and list of effects and the number of pages. In your report to the owner, name what the site has to follow: files, sizes, new features, the reel.

## Demo reel

**Agents make it by script, and the owner approves it** (D175). Ask before you make one: a version can go out with the reel it has. `docs/prompts/DEMO_REEL.md` is the brief, with the rules, the script of every scene and what to measure; keep it up to date with the reel. Decisions: D66, D67, D69, D100, D115, D173.

1. Fill a folder with loops: `make_standin_loops.py` (with Festival, or the voices are missing and the reel stops), then `make_recorded_loops.py` (downloads 120 MB; needs fluidsynth for the bass guitar), then `make_kit_loops.py <NiilBongo checkout> <folder>`, all in `tools/reel/`. The last script's header still names TapparSAW's repository. NiilBongo has its own now, and a checkout with `niilbongo/engine` is all the script needs.
2. `cmake --build build --target afax_demo_reel`, then
   ```sh
   xvfb-run -a build/afax_demo_reel out --loops loops --audio-only      # sound only, quick
   xvfb-run -a build/afax_demo_reel out --loops loops --stills          # one picture for every second
   xvfb-run -a build/afax_demo_reel out --loops loops                   # the film, needs ffmpeg
   ```
   `--only 3,7` renders just those scenes.
3. Measure what the brief lists. The players of the recordings stay named on the end card and in the release notes: their license asks for it.
4. The owner watches it. **Only then** the MP4, `timings.json`, `timings.txt` and `chapters.vtt` go into `release-assets/`. Everything in that folder is put on the next numbered release, and on the present one when its release is run again.
5. The MP4 stays on GitHub's releases: it is too large for the site.

## A complete answer or change also covers

- Windows **and** Mac, all formats, Simple and Advanced.
- Counts: they are listed in [effects.md](effects.md#texts-counts-and-pictures).
- What is new against what is only in `main`: people read the manual of the version they have.
- What the owner has to do on the website, by name.
