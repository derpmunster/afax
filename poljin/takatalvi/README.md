# From Takatalvi

The 14 pedals, four amps, two bass rigs and the cabinets of Eetu's Takatalvi, copied from the commit in `COMMIT`.
`tools/sync-takatalvi.sh` makes this folder; nothing in it is edited by hand, and a test compares it with
`SHA256SUMS`. New sounds live in Poljin's own folders and are joined to these in `src/engine/Pedals.cpp`,
`src/drive/` and `src/cabinet/`.

To take in later changes (only until Poljin's first release): run the script with a newer commit, run the tests, and
write what changed in `docs/DECISIONS.md`.

Never push anything to Takatalvi's repository from here.
