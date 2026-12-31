# Poljin's manual

| File | What it is |
|---|---|
| `QUICKSTART.md` | Quick Start, two pages |
| `MANUAL.md` | The manual without the texts of the pedals |
| `PEDALS.md` | Each pedal: what it is, each knob, each mode, one tip |
| `PARTS.md` | Each amp, cabinet, microphone and quick knob |
| `BOARDS.md` | The first page of the Boards Reference and a line for each category |

The boards, all numbers, names, defaults and menus, and the pictures come from the program. Words in `{{double brackets}}` are filled in.
`<!-- notes -->` never reach the pages: among them is the gap for Poljin's own license, which needs Eetu's yes.

The way it is built is ÄfÄX's (`docs/manual/`, `tools/manual/`). The job `manual` in `.github/workflows/poljin.yml` does the same:

```
cmake --build build --target poljin_manual_dump
xvfb-run -a build/tools/manual/poljin_manual_dump manual-data
python3 poljin/tools/manual/build_manual.py manual-data manual-out     # needs the package "markdown"
node poljin/tools/manual/pdf.js manual-out                             # needs Playwright and its Chromium
```

The build stops if a pedal, knob, mode, amp, cabinet, microphone, quick knob, category or board has no text, if a text belongs to
nothing that Poljin has, if a part in `docs/LICENSES.md` isn't in the credits, or if a page links to GitHub.
Once `installer/macos/` is there, the pages tell Mac users to open the installer and no longer how to copy the files by hand
(`<!-- if mac-installer -->`): read those lines again then, and add a table of where it puts things.
