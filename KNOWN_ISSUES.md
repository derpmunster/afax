# Known issues

- All 13 effects are pass-through placeholders (by design in Phase 0).
- Latency: all effects report 0. Dry-path delay compensation and latency changes on effect switch are not implemented yet (Phase 1).
- Bypass/Delta/Mix must delay the dry path once effects report latency.
- In real time, a switch waits for the processor's 20 Hz service timer (≤ 50 ms + prepare time) before crossfading. Offline renders switch immediately.
- Lifecycle concurrency is stress-tested but not yet run under ThreadSanitizer; add a TSan CI job.
- Only one effect switch is crossfaded at a time; a second switch during a fade waits until the first finishes.
- Code signing and installers not set up (Phase 9).
