# Change the window

Read this to change controls, layout, drawings, colors or words on screen. The rules of the look and what each effect's instrument shows are in [themes.md](../themes.md).

- **Controls make themselves** from what an effect registers: label, group, Simple or Advanced ([parameters.md](parameters.md), step 3). Places come from `EditorView::layoutBody()` in `src/PluginEditor.cpp` and from `src/ui/ParamPanel.cpp`, the same for all effects.
- **Colors** only from the effect's eight in `src/effects/EffectRegistry.cpp`, through `Inks` in `src/ui/Theme.h`. A color set by hand in a drawing escapes the contrast test.
- **An instrument shows a real value.** What the effect holds now comes from `Reading::value()`, which knows Amount and Motion; what it does to the sound, the effect works out itself, with a test against the sound.
- **Nothing is drawn while nothing plays** (D87). Look 30 times a second, call `repaint()` only for what differs, and let anything that moves by itself stop after `somethingToShow()` says no. A test counts what every window draws in silence.
- **The window never talks to the audio thread with a lock.** Values come through atomics; a spectrum or waveform is only recorded while the window asks for it (`setAnalyserActive`, `ScopeTap`).
- Sizes: 900 x 684, of which the chain on top takes 84, scaled as one drawing. The project keeps the scale (D86).
- Words: US English, one line, the value of the control and not a joke; the joke is in the instrument and in the line for "bypassed".

## Check

```sh
build/tests/afax_tests "[look],[ui],[spelling]"         # contrast, cut-off words, overlaps, drawing in silence
cmake --build build --target afax_screenshots
xvfb-run -a build/afax_screenshots shots                # both views of all effects as PNG
xvfb-run -a build/afax_screenshots shots 2 "" riiverbi.mode=5     # one effect at twice the size, with this setting
```

After the size, `focus`, `motion`, `browser`, `windows` (menus and the save dialog) or `stack` shows those instead. Under a bare `xvfb-run`, `windows` stops with an X error, and `stack` does so after its four chains (tried on 2026-12-31; inferred: the menus need a window manager). Look at the pictures yourself: the tests know overlaps, not taste.

## A complete answer or change also covers

- Simple and Advanced, with the rows for Focus and Motion open and closed, bypassed, and in a chain.
- 75 to 200 %, a screen at 125 % (D86), FL Studio's frame, where the wrapper's own menu opens on a right-click.
- `docs/gallery` again, which the Quick Start uses too; the manual's words; the reel's frames if a control moved (`tools/DemoReel.cpp`).
- The owner's eyes for anything new.
