# Known issues

- Not built yet: Iikuu linear-phase mode. Planned work is in docs/ROADMAP.md.
- In real time, a switch waits for the processor's 20 Hz service timer (≤ 50 ms + prepare time) before crossfading. Offline renders switch immediately.
- Latency changes when switching between effects with different latency (e.g. Kuri-Kalle lookahead, Räyhääjä oversampling). Hosts re-sync on the next transport start.
- Lifecycle concurrency is stress-tested but not yet run under ThreadSanitizer; add a TSan CI job.
- Only one effect switch is crossfaded at a time; a second switch during a fade waits until the first finishes.
- The native FL plugin shows effect names without umlauts in FL's own parameter lists (for example "Vapattaja").
- Presets show the loaded name even after you change a control (no "modified" mark yet).
- Undo covers parameter edits only; view mode and line contents are not undoable.
- Factory presets were set by the numbers, on generated loops and on real recordings. Most of them have not been judged by ear yet.
- The installers are not signed with a paid certificate, so Windows and macOS warn about them. The manual says what to click.
- Nobody has tried the Mac installer by hand yet; GitHub tests it on every build.
