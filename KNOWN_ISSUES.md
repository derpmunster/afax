# Known issues

- All 13 effects are pass-through placeholders (by design in Phase 0).
- Latency: all effects report 0. Dry-path delay compensation and latency changes on effect switch are not implemented yet (Phase 1).
- `processBlockBypassed` passes audio straight through; once effects have latency it must delay to match.
- Effect switching is polled by the editor at 30 Hz to re-theme; fine for now, could move to a parameter listener + AsyncUpdater.
- Only one effect switch is crossfaded at a time; a second switch during a fade waits until the first finishes.
- Code signing and installers not set up (Phase 9).
