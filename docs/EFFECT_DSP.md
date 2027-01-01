# Writing sound code for an effect

What every effect has to do beside sounding good: rest unheard, stay silent in silence, sound the same at every sample rate and buffer size, and leave finished songs alone. Read it before you change `process()` of an effect or anything in `src/dsp/`. The parts around the effect are in [architecture.md](architecture.md).

## The audio thread

`process()` and `rest()` take no memory, no lock and no file, and throw nothing. Allocate in `prepare()`, free in `release()`, keep the constructor cheap: all 24 effects are built with the plugin, and only the chosen one is prepared (D4). `juce::AudioBuffer` isn't cleared when it is made: clear it yourself.

**Latency** is at most 0.2 seconds (`AfaxProcessor::maxLatencySeconds`, the length of the delay for the dry sound), and is right when `prepare()` returns (D75). It is not to move under a playing song, so no new control of the sound may change it: that is why Kuri-Kalle's Clip is always in the path (D48). What changes it today: Lookahead, Quality, Kuri-Kalle's Style (Punchy and Safe have a least lookahead), Maisteri's EQ phase, Viritys' Live, and Väpättäjä's Through-Zero style, where Manual is the latency. Motion leaves Lookahead alone: `isFixed` in `src/Movement.cpp` goes by the end of the ID, so another knob that sets the latency has to be added there.

**Every continuous control is smoothed.** Motion moves each of them, and a test listens for it.

**Pitch stays** within 1.5 cents, unless bending it is the point (D18).

## Resting (D101)
Nobody may hear that an effect has rested. What it remembers of the sound has faded by then, but whatever moves by itself has to go on, or a sweep comes back at another place:
- **`rest()`** takes the place of `process()` and moves phases, random numbers, countdowns and meters on, without any sound. Use the same steps as `process()`, sample by sample where it does so: one large step is rounded differently, and after a minute that can be heard. `process()` and `rest()` should share the function that takes the step.
- **`canRest()`** says no as long as something hasn't settled, such as the gain of a compressor, or while the effect holds a sound (Peikko's Freeze). An effect that hisses stays awake without it. `getTailSeconds()` has to be at least as long as the longest gap between two echoes.
- **Save no work for the moment of waking.** Fifty tracks that come in on the same beat would all need their time at once.
- **A smoother may never arrive**, because its last steps are smaller than what a float can hold. Ask whether it still moves, not whether it is there (`GainPath::hasLetGo()`).
- **Quiet means quiet by itself.** The effect's own output has to be silent, before Mix, Bypass and Focus Listen (`Rest::quiet`). Where a control inside the effect can hide a sound that still goes round, `canRest()` has to say so (Kaikuu's Level).

Check it with `afax_audit rest <key>`, which plays music, a pause and the music again, with and without the rest, for every preset. `AFAX_STRESS_FROM=1 AFAX_STRESS_ROUNDS=500 AFAX_STRESS_ONLY=<key> afax_tests "[tours]"` does it with controls, tempo and song position that change in the pause.

## Nothing out of silence (D102)
- **A part that isn't always used** keeps the end of the last sound it heard. Clear it before it starts again, with a `dsp::Switch`: `if (toneOn.starts (tilted)) lowShelf.reset();`. Ask it in every block, also while the part is off: it only knows what it was told last. A lookahead line goes on listening instead. Don't clear what the old and the new setting both use, or it clicks in the music.
- **A curve with a bias** gets `leanTo (bias)` before every block, and what silence gives on it is taken off exactly, by the same formula and not by a rounded figure.

`afax_tests "[silence]"` starts every preset in silence, and turns every control while nothing plays. `AFAX_STRESS_FROM=1 AFAX_STRESS_ROUNDS=100 AFAX_STRESS_ONLY=<key>` makes it a long search, and a session that fails prints all it did.

## Four samples at once (D81)
`dsp::Four` is four floats that go through the same arithmetic together. Three ways to use it, from the usual one to the rare one:
- **Left and right side by side.** `LeftRight` reads and writes a stereo sample as a `Four`, and filters have a `Both` cursor that takes their state along for a run. A mono sound is the same twice.
- **Runs.** `inRuns()` cuts a block into runs of up to 32 samples. Each step of an effect does the whole run before the next step starts, so a step without feedback can take several samples at a time: `DelayLine::delay()` and `read()`, `Compressor::process (run)`, `Adaa::process (run)`, `TruePeakDetector::process()`.
- **Four things side by side**: voices, bands, delay lines, all-passes.

What waits for the sample before it (a filter, an envelope, feedback) doesn't get faster from fewer operations but from a shorter way from one sample to the next.

**Is it still the same sound?** Make two builds with `-DCMAKE_CXX_FLAGS=-DAFAX_LIBRARY_CURVES=1`, before and after, and compare what `afax_audit render`, `renderstacks` and `wander` write. They have to be the same to the last bit, unless the order of the sums has changed; then the difference has to stay near -110 dB.

**Is a new curve right?** One made of parts can be wrong for a handful of numbers and right for the other billions, and a wrong one is a click. After a change to a curve, run `afax_tests "[everynumber]"`, which tries every float there is (two minutes, not part of a normal run).

## The same sound at every sample rate (D83)
What an effect does from one sample to the next changes with the sample rate, unless it is told not to: an all-pass, a loop that is a sample longer than its delay, noise, a dice that is thrown for every sample.
- **Taking turns.** `dsp::InTurns<Part>` holds one, two or four of such a part, one for every 44.1 or 48 kHz of the sample rate (`turnsAt (sr)`). They take the samples in turns, so each of them lives at 44.1 or 48 kHz. Give filters the rate `sr / getCount()`. What happens by chance or by a clock happens on the first one's turn (`isFirst()`), for all of them. Noise needs `sqrt (getCount())` more level to be as loud below 20 kHz.
- **Nothing once a block.** What is worked out once a block depends on the buffer size, so work it out every so many samples instead (Shhh!, D84).
- **Measure it**: `afax_audit rates <key>` and `afax_audit blocks <key>`.

## Whose sound (D83)
A fix that changes how something sounds must not change a song that is finished. `Effect::Sound` says from when the sound of an effect is: `beforeV1`, `v1` or `latest`. Projects, versions, presets and stacks keep the one they were saved with. Factory presets, factory stacks and new instances have the latest. An effect that has such a fix says so with `changedSinceV1()`, asks `isFromV1()` where the two differ, and undo takes the sound back along with the settings. Check with `afax_audit sound=1 render` against 1.0's own.
