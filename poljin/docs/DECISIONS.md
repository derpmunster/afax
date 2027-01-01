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
- **P7. Poljin has a workflow of its own**, `.github/workflows/poljin.yml`, which builds and tests, and publishes only by hand on `main`. ÄfÄX's `build.yml`
  is not changed. Releasing is added in phase 5, after Eetu's yes.
- **P8. The first new modes are Pakkanen's Green, Kaiku's Tape and Usva's Plate.** Spring waits until US 8,391,504 has been
  read, and so does any dispersion in Plate. Tape has no hysteresis model: biased tape follows a curve without a loop.
- **P9. Usva's Plate mixes a tenth of each side into the other**: a correlation of about 0.2, so that it loses less than 3 dB in mono.
- **P10. A solver in the audio thread always ends at the answer.** British Crunch costs 3.8 % of a core instead of 3.5 % for that.
- **P11. The amps' levels are evened out with fixed trims** in `Amps.cpp`, measured on 12 recordings. Only the pedals are
  promised to be sample for sample as in Takatalvi.
- **P12. The heat of a speaker takes at most 2 dB.** More of it made a slow limiter that let every first note overshoot.
- **P13. A pedal with a long memory implements `SlowTwin`** (`src/engine/SlowTwin.h`): when the order changes, its memory
  follows over 50 ms instead of in one block. Its `clear()` doesn't write over the whole memory at once.
- **P14. 4x12 vintage has new numbers in phase 2**: before, it was too near the 2x12 open (1.3 dB apart; now all pairs 3 dB).
- **P15. Cabinets are voiced by hand towards curves of their class**, and their levels were set on four recordings. No
  recording is in the data.
- **P16. An amp that clicks is not offered**, however well it follows ngspice (British Chime, British Lead).
- **P17. The song's key is a menu on Railo itself**, not a setting of the whole plugin: Follow, Hold, or one of the twelve keys. It
  stands where it is used and is saved with the board. Kantele gets the same menu. A key is right from the first note; Follow needs
  a few.
- **P18. P16 means no clicks at default gain.** So British Chime is offered, although it clicks on some notes with Gain at 0.8 and
  above, and British Lead is not. Chime's faults stand in STATUS.md.
- **P19. Bypass is stronger than the tuner.** The tuner makes the output silent, as a tuner pedal does, but a bypassed Poljin always
  lets the sound through. The tuner reads in both cases.
- **P20. `input_gain` belongs to the guitar.** The input step sets it, a project saves it, and no preset changes it.
- **P21. Poljin is also an app of its own** (Eetu, 2026-12-30), in `src/app`, in place of JUCE's own window for it. What differs: nothing is
  heard until it is turned on, as in JUCE, but the output is silenced and not the input, so that the bar, the tuner and Set input show the
  guitar before. The consent belongs to one pair of devices. If a guitar interface is unplugged and the system goes over to the laptop's
  microphone, it is silent. A mono guitar comes from one chosen input and goes to both sides.
- **P22. No ASIO without Eetu.** JUCE 8.0.15 has the headers, but their license is either GPLv3, which a closed app can't use, or
  Steinberg's own, which costs nothing and has to be signed before anything is given out, free or not. So the app uses WASAPI, which JUCE
  has in three modes; the one with the short delay comes first. With a signed agreement it is `JUCE_ASIO=1` and a line in
  `Devices::createAudioDeviceTypes`.
- **P23. Järvenjää, and later a Spring, stay outside of US 8,391,504**, whose claims were read on 2026-12-31 (in force until about
  November 2031). All three independent claims ask for a *spring* reverberation unit with *more than one identified propagation mode*
  (1: identify more than one mode of a spring and model them all with the dispersive delay; 16 and 21: a waveguide with parts for a
  first and a second mode of a spring). Järvenjää imitates no spring: it is one chain of all-pass filters that chirps, whose curve
  comes from the bending of an ice sheet, with a plain delay for repeats. So: one dispersive path only, no second one of another
  character beside it, no coupling between modes, nothing measured on a spring, no waveguide of two directions. A Spring in Usva
  would keep to the same: one path, tuned by ear. This is a careful reading and not legal advice.
- **P24. Quick knobs have a usual map for every board**, so that they work without setting anything up (CONTRACTS.md).
- **P25. Kaamos and Kantele hold in the pedal, not in the board:** what they hold ends when the pedal is switched off, with a fade.
- **P26. Gain changes the sound first and the volume second.** Fixed curves into and behind each amp (`GainLaw.h`) leave 8 to 12 LU over the
  range, and are neutral to the last bit at the default. Tapers are frozen at the first release.
- **P27. P16 is measured behind a cabinet**, at default gain on recorded guitar, because nobody hears the jack. British Lead stays hidden
  until a person has heard it: its clicks are at the jack too, and three attempts didn't take them away.
- **P28. A ready board, a version, an undo step and a project come in as one fade of 30 ms**, and what rings goes on ringing.
- **P29. Own Amp plays Linear, LSTM and WaveNet captures** in mono, held in the project up to 1 MB, else by path and hash. No ready board
  holds one.
- **P30. A project keeps everything it needs to sound the same later:** every value of versions, and the quick map in use, not only
  what differs from today's defaults.
- **P31. The parts of a loaded board come in one by one,** 32 samples apart and in the order of the sound, before the 100 ms unheard begin:
  the first samples of a part cost up to three times as much as the later ones. So the fade begins at most 17 parts, 11 ms at 48 kHz, later.
  Counted in samples, so blocks of any size give the same sound. A board that leaves keeps the amp and cabinet that it had.
- **P32. A capture may take about a third of a core.** Its weights times its sample rate are counted, with an extra for what isn't a weight
  (`Capture.cpp`, kMostASecond), and not timed, so that a project opens the same on every computer. The heaviest that are taken need 38 % of a
  core here: 16 wide at 192 kHz, 24 at 96 kHz, 32 at 48 kHz. The window reads a file on a thread of its own. A project's capture is read
  while the project opens, because a host may render at once afterwards.
- **P33. Quick maps of projects are read kindly, those of files strictly:** in a project, a target that isn't known is kept and does nothing, since only
  the first release can protect what later ones save. In a `.board` file it is an error.
- **P34. FL Studio's numbers are a written list** (`fl/ParameterIds.inc`) from here on, in today's order.
- **P35. Projects and files are checked before JUCE reads them:** no comments or declarations, 32 elements deep at most, board texts of 64 kB
  at most, WAV files of 64 channels at most.
- **P36. 1.0 is published before anybody has heard it all** (Eetu, 2026-12-31, on a card that said so), with the license text after ÄfÄX's and the
  Spring reverb of P23.
- **P37. The sound is approved** (Eetu, 2027-01-01, after listening rounds 2 and 3: "all approved"). What was in them keeps its sound.
