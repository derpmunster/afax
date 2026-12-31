# Known issues

- Not built yet: a linear-phase mode for Iikuu. It is an idea for later, not planned for a version.
- In real time, a switch waits for the processor's 20 Hz service timer (≤ 50 ms + prepare time) before crossfading. Offline renders switch immediately.
- Latency changes when switching between effects with different latency (e.g. Kuri-Kalle lookahead, Räyhääjä oversampling). Hosts re-sync on the next transport start.
- ThreadSanitizer and AddressSanitizer are run by hand, not on GitHub.
- Only one effect switch is crossfaded at a time; a second switch during a fade waits until the first finishes.
- The native FL plugin shows effect names without umlauts in FL's own parameter lists (for example "Vapattaja").
- Presets show the loaded name even after you change a control (no "modified" mark yet).
- Undo covers parameter edits and changes to the chain; view mode and line contents are not undoable.
- The controls of added effects can only be automated through the 32 Stack Controls. Some hosts show their new names only after the project is opened again; the control works at once.
- Viritys as an added effect in a project saved before 1.4 opens with Strict Key off, so a note outside the key may come through where none did. As the only or main effect it opens with Strict Key on, as it should.
- Whole chains can't be compared with versions 1-4 yet, only the settings of each effect.
- Only some of the ready-made stacks have been judged by ear. They were set by the numbers.
- Factory presets were set by the numbers, on generated loops and on real recordings. Most of them have not been judged by ear yet.
- The installers are not signed with a paid certificate, so Windows and macOS warn about them. The manual says what to click.
- Nobody has tried the Mac installer by hand yet; GitHub tests it on every build.
