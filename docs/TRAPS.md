# Traps

What went wrong before, or would, how it shows, and what to do instead. Search for your symptom.

## Songs that people have saved

**T1. FL Studio automation, or Motion, sits on the wrong control after an update.** Two lines of `fl/FlParamIds.inc` changed places, or one was put in the middle. FL and `motion_target` go by the line. The test `[fl]` finds a line that is missing, doubled or gone, but **not two that were swapped**, since it compares the list with itself (tried on 2026-12-31: `[fl]`, `[motion]` and `[state]` pass). Guard: `git diff v1.4.0 -- fl/FlParamIds.inc` shows only added lines at the end.

**T2. Automation of a list picks another entry.** The list grew without `GrownChoice`, or past its room: [choice-lists.md](playbooks/choice-lists.md). Each list that has grown has a test, but mostly for the entries of the first release.

**T3. A control works, but another one answers,** in a new version of an effect. The order of `enum P` and of the calls in `addParameters()` differ. Nothing checks it.

**T4. In Logic or GarageBand, automation is on another parameter.** The new parameters had no higher version hint. Which comes next: [parameters.md](playbooks/parameters.md#add-one), step 2. Read in JUCE's source (`GetParameterList`), not tried in a host. No test.

**T5. An effect in a chain opens with the new sound, the same effect alone with the old one.** `legacyDefaults` is asked for projects, users' presets and versions 1 to 4, but not in `AfaxProcessor::fromSound()`, which opens added effects and saved stacks. So Viritys as an added effect in a project from 1.3 opens with Strict Key off, where the main one has it on (tried on 2026-12-31 with a state that lacks it). A fault in the code, open, and in the released 1.4.0. Mend it before you add to `legacyDefaults`.

**T6. A fix changes songs from 1.1 to 1.4.** `isFromV1()` protects only what 1.0 and older saved. The way out: [sound-fix.md](playbooks/sound-fix.md).

**T7. A stack changed, and nobody touched it.** One of its presets did. `git grep` the preset's name in `src/StackPresets.cpp`, and compare with `renderstacks`.

**T8. Raising `stateVersion` does nothing.** It is written and never read. Old projects are told by the properties and parameters they lack.

## Clicks, noise and sound that differs

**T9. A click when playback starts, or when a control is turned in silence.** A filter that stood still still holds the end of the last sound, or a curve with a bias starts off its resting point: `dsp::Switch`, `leanTo()` ([EFFECT_DSP](EFFECT_DSP.md#nothing-out-of-silence-d102)). Guard: `[silence]`.

**T10. A rare click, once in ten thousand passes.** A home-made curve was wrong for two numbers in 1.7 billion (`2ada8ed`). Run `[everynumber]` after a change to a curve; it is not a part of the normal run.

**T11. Other sound at 96 kHz or with small buffers.** Something happens once per sample or once per block ([EFFECT_DSP](EFFECT_DSP.md#the-same-sound-at-every-sample-rate-d83)). `afax_audit rates` and `blocks` show it. Guard: `[rates]`, for the effects that had it.

**T12. A preset is far too loud on real recordings,** though the check passed. It was set on generated loops (D57), or Auto Gain went by power, which a kick fools (D88). Use `--wide`.

**T13. The same music sounds a little different when it starts elsewhere or after a pause.** Peikko picks its cuts by what came before (D83), and Nakkimuki's Sub Note its first half wave (D101). Maisteri's linear EQ is worked out on another thread, so it begins at another moment each time. That is no fault. Compare from the same start, and Maisteri with EQ Phase on Natural.

## Tests

**T14. A test passes on Linux and fails on the Mac with garbage.** `juce::AudioBuffer` isn't cleared, and Linux happens to hand out zeros. Use `silence()` and `Rig` from `tests/TestRig.h`, which clear it (`13c8595`).

**T15. The test program ends with SIGPIPE.** A processor outlived the last `juce::ScopedJuceInitialiser_GUI`, and its timer wrote to a closed queue. Keep one alive for the whole test (`e3cc589`).

**T16. "No test cases matched" (or "No tests ran") on Windows only.** Umlauts in the test's name. Plain letters (`cfb4e63`).

**T17. The Mac's pluginval crashes in Automation.** AU hosts prepare and release from other threads. Work on the active effect from the message thread goes through `EffectHost::withPreparedActive` (`70908f3`).

**T18. A test about CPU fails now and then.** Other work on the machine. Run it alone.

## GitHub and releases

**T19. The Linux job is red though all tests passed.** pluginval itself crashes while it shuts down (exit 139, `juce::RunLoop` in the trace). Seen in pull requests 1, 16, 25, 32 and 35. Read the log to be sure, and run the job again. On `main` it also stops the dev release.

**T20. A release run was canceled.** A push to `main` that starts a run cancels the one in progress there, a release too. Merge nothing until it is done.

**T21. A build says 1.4.0 and isn't.** The number stays the last release's until the next one is prepared. Tell builds apart by the commit in the dev release's text.

**T22. A document's change ran 33 minutes of builds and replaced the dev release.** The commit lacked `[skip ci]`. When a pull request is merged, the merge commit is what is pushed, so its message needs it too (inferred from GitHub's rule).

**T23. The Windows installer shows broken umlauts.** `installer/windows/AfAX.iss` lost its byte order mark.

**T24. Two branches that each added an effect** collide in every list, count, picture and decision number: [effects.md](playbooks/effects.md).
