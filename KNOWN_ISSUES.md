# Known issues

- DSP is v1 for every effect: it works and is tested for stability, but has not had listening tests or golden-metric renders yet.
- Not built yet: Iikuu linear-phase mode, Maisteri reference matching, help strip, Focus mode, Quick macros, preset tagging/search.
- Presets show the loaded name even after you change a control (no "modified" mark yet).
- Undo covers parameter edits only; view mode and line contents are not undoable.
- In real time, a switch waits for the processor's 20 Hz service timer (≤ 50 ms + prepare time) before crossfading. Offline renders switch immediately.
- Latency changes when switching between effects with different latency (e.g. Limitteri lookahead, Dissari oversampling). Hosts re-sync on the next transport start.
- Lifecycle concurrency is stress-tested but not yet run under ThreadSanitizer; add a TSan CI job.
- Only one effect switch is crossfaded at a time; a second switch during a fade waits until the first finishes.
- CI on GitHub has not run yet: GitHub Actions is blocked by the account's billing/spending limit.
- Code signing and installers not set up (Phase 9).
