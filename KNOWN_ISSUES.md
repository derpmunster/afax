# Known issues

- DSP is v1 for every effect: it works and is tested for stability, but has not had listening tests or golden-metric renders yet.
- Not built yet: Iikuu spectrum analyser and linear-phase mode, Mästeri reference matching, presets, A/B snapshots, gain-matched bypass, undo/redo, help strip.
- In real time, a switch waits for the processor's 20 Hz service timer (≤ 50 ms + prepare time) before crossfading. Offline renders switch immediately.
- Latency changes when switching between effects with different latency (e.g. Limitteri lookahead, Dissari oversampling). Hosts re-sync on the next transport start.
- Lifecycle concurrency is stress-tested but not yet run under ThreadSanitizer; add a TSan CI job.
- Only one effect switch is crossfaded at a time; a second switch during a fade waits until the first finishes.
- CI on GitHub has not run yet: GitHub Actions is blocked by the account's billing/spending limit.
- Code signing and installers not set up (Phase 9).
