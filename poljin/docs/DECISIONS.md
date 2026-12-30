# Decisions

- **P1. Takatalvi's code is an unedited copy, and Poljin wraps it.** `takatalvi/` holds commit 38f3e2b as it came, checked by
  hashes. New modes stand beside the originals in `Voiced`. So the originals stay the same to the last bit, and a newer
  commit can be taken in with one script until the first release.
- **P2. Menus have 16 places from the first release** (`kMenuPlaces`), used or not. A mode that is added later doesn't move
  the others in a host's automation.
- **P3. Latency is 20 samples at 48 kHz, not about 116.** Takatalvi's own documents and the prompt give 116. Measured
  with an impulse and by its `latencySamples()` it is 20 at 44.1 and 48 kHz and 9 at 96 kHz. The target of 64 is met
  with the original amps, so they stay sample for sample and need no faster filters.
- **P4. No MIDI input.** With it the Audio Unit becomes another type, and JUCE's VST3 adds about 2,000 hidden parameters.
  Hosts link a pedal or a footswitch to any parameter themselves, and every control in Poljin is a parameter.
- **P5. Amp and cabinet stand together** on the board. A pedal between them is rare (an effects loop comes after the
  cabinet to the same ear), and one place for the pair keeps dragging simple.
- **P6. FL Studio's parameter numbers follow the tables until the first release.** Then they are frozen in a written list,
  as in ÄfÄX (`fl/ParameterOrder.h`).
- **P7. Poljin has a workflow of its own**, `.github/workflows/poljin.yml`, which only builds and tests. ÄfÄX's `build.yml`
  is not changed. Releasing is added in phase 5, after Eetu's yes.
