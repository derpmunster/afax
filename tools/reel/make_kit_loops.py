#!/usr/bin/env python3
"""Plays NiilBongo's Synthwave multitrack kit for the demo reel (tools/DemoReel.cpp, D115).

  make_kit_loops.py <TapparSAW checkout> <loops folder>

The checkout needs niilbongo/engine (branch claude/project-thread-ecg3ys on 2026-12-27) and g++. Writes
kit1.wav to kit8.wav, one for each track of the kit, 12 bars at 120 BPM: in bars 1 to 8 each track
plays alone, the same two beats twice, so that the second time can go through the track's stack; bars
9 to 12 are a groove of the whole kit. The kit opens dry: its room comes from ÄfÄX.
"""
import pathlib, subprocess, sys, tempfile

SYNTHWAVE = 7       # the kit's number among NiilBongo's factory kits
STEP = 0.125        # a sixteenth at 120 BPM
LOUD = {"X": 1.0, "x": 0.8, "o": 0.6, ".": 0.4}

# Two beats for each track by itself: pad number and steps.
ALONE = [
    {0: "X---X---", 26: "------x-"},                                  # kicks and subs
    {2: "X-------", 16: "----X---", 25: "------x-"},                  # snares, one of them gated
    {3: "X-----X-", 20: "---X----"},                                  # claps
    {14: "X-------", 12: "--X-----", 18: "----X---", 17: "------X-"}, # toms, downwards
    {6: "x.o.x.o.", 10: "--X---X-"},                                  # hats
    {13: "X-------", 15: "--x-x-x-"},                                 # a crash, then the ride
    {21: "x.o.x.o.", 22: "--x--x--", 29: "x--x--x-"},                 # tambourine, cowbell, clave
    {28: "X-------", 24: "----X---"},                                 # an orchestra hit and a laser
]
# Four bars of the whole kit.
GROOVE = [
    {0: "X-------X-x-----", 2: "----X-------X---", 16: "----x-------x---", 3: "----x-------x---", 6: "x.o.x.o.x.o.x.o.", 13: "X---------------", 21: "--x---x---x---x-", 28: "X---------------"},
    {0: "X-----x-X-------", 2: "----X-------X---", 16: "----x-------x---", 3: "----x-------x---", 6: "x.o.x.o.x.o.x...", 10: "--------------x-", 21: "--x---x---x---x-", 22: "---x--x---------", 24: "----------x-----"},
    {0: "X-------X-x-----", 2: "----X-------X---", 16: "----x-------x---", 3: "----x-------x---", 6: "x.o.x.o.x.o.x.o.", 15: "x---x---x---x---", 21: "--x---x---x---x-", 28: "--------x-------"},
    {0: "X-----x-X-------", 2: "----X-------X---", 16: "----x-------x---", 3: "----x-----------", 6: "x.o.x.o.--------", 21: "--x---x---------", 22: "---x--x---------", 14: "--------X-------", 12: "---------X------", 18: "----------X-----", 17: "-------------XX-"},
]


def main():
    source, folder = map(pathlib.Path, sys.argv[1:3])
    events = []
    for bar, pads in enumerate([{p: steps * 2 for p, steps in alone.items()} for alone in ALONE] + GROOVE):
        for pad, steps in pads.items():
            assert len(steps) == 16
            events += [((bar * 16 + i) * STEP, pad, LOUD[c]) for i, c in enumerate(steps) if c in LOUD]
    folder.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as build:
        tool = f"{build}/kit_tracks"
        subprocess.run(["g++", "-std=c++17", "-O2", "-pthread", f"-I{source.resolve()}", str(pathlib.Path(__file__).with_name("kit_tracks.cpp")), "-o", tool], check=True)
        subprocess.run([tool, str(SYNTHWAVE), str(folder)], input="".join("%.5f %d %.2f\n" % e for e in sorted(events)), text=True, check=True)


if __name__ == "__main__":
    main()
