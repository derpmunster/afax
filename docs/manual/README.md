# ÄfÄX manual

Sources for the user manual that ships in every release zip (folder `Manual/`):

| File | What it is |
|---|---|
| `AFAX_Manual.md` | The manual (about 15 A4 pages). Hand-written. `{{VERSION}}`, `{{PRESETS}}` and the other `{{...}}` placeholders are filled in at build time. |
| `AFAX_QuickStart.html` | The 1-page Quick Start (A4 landscape). |
| `afax-manual-snippet.html` | The manual section for eetusalin.fi/projects/afax. Not shipped in the zips. |

The **Preset Reference** isn't stored here. It's generated on every build from the factory preset table in `src/Presets.cpp`, so it always matches the code.

## How the PDFs are made

The Linux CI job does this, and the release job adds the PDFs to the Windows and Mac zips:

1. `cmake --build build --target afax_manual_dump`, then `./build/afax_manual_dump > manual-data.json`. This prints every parameter and factory preset as JSON, read from the real processor.
2. `python3 tools/manual/build_manual.py manual-data.json <version> docs/manual manual-out` fills in the placeholders, writes the Preset Reference and turns everything into HTML (styles in `tools/manual/manual.css`). It needs the `markdown` package.
3. `node tools/manual/pdf.js manual-out <version>` renders the A4 PDFs with Playwright's Chromium.

When you add an effect, a control or presets, update the effect's section in `AFAX_Manual.md`. The preset counts and the Preset Reference update themselves.
