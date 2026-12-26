#!/usr/bin/env python3
"""Drum loops from real recordings, for testing the drum stacks (afax_preset_check <folder> --stacks).

    apt-get download hydrogen-drumkits sonic-pi-samples      # Ubuntu packages, about 190 MB
    for d in *.deb; do dpkg-deb -x $d kits; done
    python3 tools/reel/make_drum_loops.py kits loops

Writes whole kits on one track, drums_cinematic (booms, big toms and cymbals), drums_live and
drums_machine, and kick, snare, hats,
cymbals and perc, each as _live (an acoustic kit, for pop, rock, metal, funk, jazz
and reggae) and _machine (samples and drum machines, for the rest). 120 BPM, four bars, 48 kHz stereo.
The recordings are GPL (Hydrogen) and CC0 (Sonic Pi). They are only listened to by the test: nothing here
ends up in ÄfÄX or in a demo reel."""
import os, subprocess, sys
import numpy as np
from scipy.io import wavfile

SR, BEAT, LENGTH = 48000, 24000, 16 * 24000
kits, out = sys.argv[1], sys.argv[2]
H, S = os.path.join(kits, "usr/share/hydrogen/data/drumkits/"), os.path.join(kits, "usr/share/sonic-pi/samples/")

def read(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-ac", "2", "-ar", str(SR), "-f", "f32le", "-"], check=True, capture_output=True).stdout
    x = np.frombuffer(raw, np.float32).reshape(-1, 2).copy()
    return x / np.abs(x).max()

def loop(name, hits, bars=1):
    """hits: (beat, file, gain) over `bars` bars, repeated. Tails run on into the start, as in a seamless loop."""
    buf, sounds = np.zeros((LENGTH, 2)), {}
    for start in range(0, 16, 4 * bars):
        for beat, path, gain in hits:
            x = sounds.setdefault(path, read(path) if path not in sounds else None)
            at = (np.arange(len(x)) + int((start + beat) * BEAT)) % LENGTH
            np.add.at(buf, at, gain * x)
    buf *= 0.7 / np.abs(buf).max()
    wavfile.write(os.path.join(out, name + ".wav"), SR, buf.astype(np.float32))
    print(f"{name}: peak against RMS {-20 * np.log10(np.sqrt((buf ** 2).mean()) / 0.7):.1f} dB")

F = H + "ForzeeStereo/"
E = H + "ElectricEmpireKit/"
loop("kick_live", [(0, F + "Kick-4.wav", 1), (1.5, F + "Kick-2.wav", .6), (2, F + "Kick-4.wav", .95), (3.5, F + "Kick-3.wav", .7)])
loop("kick_machine", [(0, S + "bd_haus.flac", 1), (1, S + "bd_haus.flac", 1), (2, S + "bd_808.flac", 1), (3, S + "bd_tek.flac", .9)])
loop("snare_live", [(1, F + "Snare-4.wav", 1), (2.75, F + "Snare-0.wav", .25), (3, F + "Snare-3.wav", .9)])
loop("snare_machine", [(1, S + "sn_dolf.flac", 1), (3, S + "elec_snare.flac", .9), (3.75, S + "elec_hi_snare.flac", .3)])
loop("hats_live", [(i / 2, F + ("HiHatClosed-3.wav" if i % 2 == 0 else "HiHatClosed-1.wav"), 1 if i % 2 == 0 else .55) for i in range(7)] + [(3.5, F + "HiHatOpen-2.wav", .8)])
loop("hats_machine", [(i / 4, S + "drum_cymbal_closed.flac", (1, .4, .7, .4)[i % 4]) for i in range(14)] + [(3.5, S + "drum_cymbal_open.flac", .6)])
loop("cymbals_live", [(0, F + "Crash18-3.wav", 1)] + [(i, F + ("RideBow-3.wav" if i % 2 == 0 else "RideBow-1.wav"), .55) for i in range(1, 8)] + [(6.5, F + "RideBell-2.wav", .4)], 2)
loop("cymbals_machine", [(0, S + "drum_cymbal_hard.flac", 1), (4, S + "elec_cymbal.flac", .8), (6, S + "drum_splash_hard.flac", .7)], 2)
loop("perc_live", [(0, E + "EE_Conga_1.flac", 1), (.75, E + "EE_Conga_2.flac", .7), (1, F + "Tambourine-3.wav", .5), (1.5, E + "EE_Conga_1.flac", .8), (2, E + "EE_Conga_2.flac", .9),
                   (2.5, F + "AgogoHigh-2.wav", .4), (3, F + "Tambourine-4.wav", .6), (3.25, E + "EE_Conga_2.flac", .6), (3.5, E + "EE_Conga_1.flac", .9)])
loop("perc_machine", [(0, S + "elec_wood.flac", 1), (.5, S + "elec_tick.flac", .6), (.75, S + "elec_blip.flac", .5), (1.25, S + "tabla_na.flac", .8), (2, S + "elec_wood.flac", .8),
                      (2.25, S + "perc_snap.flac", .7), (2.75, S + "drum_cowbell.flac", .4), (3, S + "tabla_ghe2.flac", .9), (3.5, S + "elec_pop.flac", .6)])
T = [F + f"Tom{n}-4.wav" for n in ("Low", "Mid", "High")]
loop("drums_cinematic", [(0, S + "misc_cineboom.flac", .8), (0, S + "drum_bass_hard.flac", 1), (0, F + "Crash18-3.wav", .4), (8, F + "TomLow-4.wav", .9), (8, F + "Kick-4.wav", .6), (8, S + "drum_bass_hard.flac", 1)]
     + [(bar + beat, T[t], gain) for bar in (0, 4, 8) for beat, t, gain in ((1.5, 0, .7), (2, 0, .9), (2.75, 1, .5), (3, 0, .8), (3.5, 1, .6))]
     + [(12 + i / 4, T[(0, 0, 1, 1, 0, 1, 2, 2)[i % 8]], .45 + .035 * i) for i in range(16)]
     + [(bar + 2, F + "Snare-4.wav", .5) for bar in (0, 4, 8)], 4)
HAT, OPEN = [F + f"HiHatClosed-{n}.wav" for n in (3, 1)], F + "HiHatOpen-2.wav"
loop("drums_live", [(0, F + "Kick-4.wav", 1), (1.5, F + "Kick-3.wav", .7), (2, F + "Kick-4.wav", .9), (1, F + "Snare-4.wav", .9), (3, F + "Snare-4.wav", .85), (2.75, F + "Snare-0.wav", .2)]
     + [(i / 2, HAT[i % 2], .35 - .12 * (i % 2)) for i in range(7)] + [(3.5, OPEN, .3)])
loop("drums_machine", [(0, S + "bd_haus.flac", 1), (1.75, S + "bd_808.flac", .8), (2.5, S + "bd_haus.flac", .8), (1, S + "sn_dolf.flac", .7), (3, S + "sn_dolf.flac", .7)]
     + [(i / 4, S + "drum_cymbal_closed.flac", (.3, .12, .22, .12)[i % 4]) for i in range(14)] + [(3.5, S + "drum_cymbal_open.flac", .2)])
