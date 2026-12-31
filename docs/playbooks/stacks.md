# Add or change a ready-made stack

Read this before you touch `src/StackPresets.cpp`. A stack is two to eight factory presets in a row, by name, with changes.

A project keeps the effects and settings of a stack, not its name. So a stack can be changed or renamed without harm to songs.

## Add one

1. A row in `src/StackPresets.cpp`, beside its relatives:
   ```cpp
   { "Drum and Bass: Bass, Warm Roller", "bass_dnb",
     {
       { E::loyly, "Bass: Tape Saturated", { { "grain", 0.0f } } },
       { E::nakkimuki, "Bass: Reese Grease", { { "fat", 45.0f }, { "out_gain", -0.4f } } } } },
   ```
   The second text is the loop it is made for. Changes use the names that presets use, and also `in_gain`, `out_gain`, `focus` and the like. A step loads its preset first, with Input, Output, Set Level and Focus at their defaults.
2. **The name** is `Category: Name`. Only the categories in `stackGroups` (`src/ui/ChainBar.cpp`) have a place in the menu; another one, such as Latin or Blues, needs a place there first, or a test stops.
3. **Exactly one stack per drum and genre** may be called `Kick: Rock, ...`, `Snare: Techno, ...` and so on, for the twelve genres in `tests/StackTests.cpp`. Give a second one a name without the genre, such as `Kick: Beater in Front`.
4. **Level:** `out_gain` on the last step makes the whole as loud as what goes in. A stack that may differ says why in its last field, `freeLevel`.
5. **Raise the counts:** `names.size() >= ...` in `tests/StackTests.cpp` (a minimum) and `README.md`.

**What the owner likes:** drums one by one rather than whole kits (D90); a whole kit on one track only as `Drums: <genre>, Whole Kit` (D110); vocal stacks for every day without tuning and without a change of the voice's size (D116); in bass stacks everything that moves or spreads stays above 110 to 150 Hz, by Focus or Clean Low (D174); room from a tail that is dense from the start, never Kaivo's Arena, on drums (D110).

**NiilBongo's kits** (D111) are 196 stacks named `Drums: NiilBongo <kit> <track>, <name>`, one for each track that plays, in the order of the kit's tracks and **without other stacks between them**: the menu starts a new kit whenever the name changes. Track names and numbers are in NiilBongo's `niilbongo/engine/Tracks.h`. Its six newest kits have none: OPEN (Q2). `tests/StackTests.cpp` lists the kits.

## Check

```sh
build/tests/afax_tests "[stack]"                                   # All tests passed
build/afax_preset_check loops --stacks "Drum and Bass: Bass"       # those that begin so, each on its loop. The total counts all stacks, so add --all to see that yours was played
build/afax_preset_check wide --wide "Drum and Bass"                # on every loop of its kind; --bpm 174 if it moves in time
build/afax_preset_check in.wav --play out.wav "Drum and Bass: Bass, Warm Roller"      # a clip from a 48 kHz file, written 6 dB down
```

[Loops](measure.md#loops): without the loop a stack names, the tool stops with "missing ...wav".

## A complete answer or change also covers

- CPU: `afax_audit cost stacks`; a typical one takes about 1 % of a core (D81).
- Soft and loud input (`--wide` does three levels), mono, and what is left below 90 Hz.
- The manual's paragraph about stacks and the release notes; a decision, if it is a new family of them.
- Clips for the owner, dry and wet, equally loud. The 14 of D174 wait for that: OPEN (Q1).
