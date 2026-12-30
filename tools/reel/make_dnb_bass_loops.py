#!/usr/bin/env python3
"""Drum and bass basses at 174 BPM, for setting and testing the drum and bass bass stacks:

    python3 tools/reel/make_dnb_bass_loops.py dnb
    python3 tools/reel/make_dnb_bass_loops.py loops            # bass_dnb.wav is what afax_preset_check --stacks plays
    afax_preset_check dnb --wide --bpm 174 "Drum and Bass"

Eight bars each, 48 kHz: what a synth gives before any effects, from a bare sine to a finished growl.
Everything is made here from sines and saws, so the files are free to use."""
import os, sys
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

SR, BPM = 48000, 174.0
BEAT = 60.0 / BPM
LENGTH = int(round(32 * BEAT * SR))
out = sys.argv[1]
os.makedirs(out, exist_ok=True)
hz = lambda midi: 440.0 * 2.0 ** ((midi - 69) / 12.0)

def notes(line, bars):
    """(beat, length, midi) over `bars` bars, repeated to eight: pitch, gate and time since the start of the note."""
    pitch, gate, age = np.zeros(LENGTH), np.zeros(LENGTH), np.zeros(LENGTH)
    for start in range(0, 32, 4 * bars):
        for beat, length, midi in line:
            a, b = (int((start + beat + x) * BEAT * SR) for x in (0, length))
            b = min(b, LENGTH)
            t = np.arange(b - a) / SR
            pitch[a:] = midi
            age[a:b] = t
            gate[a:b] = np.minimum(1, t / .003) * np.minimum(1, (t[-1] - t) / .008)
    return pitch, gate, age

phase = lambda f: np.cumsum(f) / SR
sine = lambda p: np.sin(2 * np.pi * p)

def saw(f, start=0.0):
    """Adds up overtones, so nothing folds back; they stop at 9 kHz."""
    p, y = phase(f) + start, np.zeros(LENGTH)
    for k in range(1, int(9000 / f.min()) + 1):
        y += np.where(f * k < 9000, np.sin(2 * np.pi * k * p) / k, 0)
    return y * .6

def lowpass(x, cutoff):
    """A 12 dB filter whose cutoff follows a curve, in steps of 64 samples with a fade between two of them."""
    grid = np.geomspace(80, 12000, 24)
    bank = np.array([sosfilt(butter(2, c, fs=SR, output="sos"), x) for c in grid])
    at = np.clip(np.interp(np.log(np.clip(cutoff, 80, 12000)), np.log(grid), np.arange(24)), 0, 22.999)
    low, i = at.astype(int), np.arange(LENGTH)
    return bank[low, i] * (1 - at + low) + bank[low + 1, i] * (at - low)

def write(name, left, right=None):
    x = np.stack([left, left if right is None else right], 1)
    wavfile.write(os.path.join(out, name + ".wav"), SR, (x * .7 / np.abs(x).max()).astype(np.float32))

roller = [(0, .7, 29), (1.5, .4, 29), (2, .7, 32), (3, .4, 29), (3.5, .45, 27), (4, .7, 29), (5.5, .4, 29), (6, .7, 34), (7, .9, 32)]
held = [(0, 7.8, 29), (8, 3.8, 32), (12, 3.9, 27)]
riff = [(0, .45, 41), (.5, .45, 41), (1.5, .45, 44), (2, .9, 41), (3, .45, 39), (3.5, .45, 48), (4, .45, 41), (5, .9, 46), (6, .45, 44), (6.5, .45, 41), (7, .9, 36)]

p, g, t = notes(roller, 2)
write("bass_dnbsub", g * sine(phase(hz(p))))
write("bass_dnbroller", g * (sine(phase(hz(p))) + .45 * sine(2 * phase(hz(p)) + .55 * np.exp(-t / .12) * sine(phase(hz(p)))) + .1 * saw(hz(p) * 2)))

p, g, t = notes(held, 4)
f = hz(p)
a, b, c = saw(f * 2 ** (22 / 1200)), saw(f * 2 ** (-22 / 1200), .3), saw(f * 2 ** (7 / 1200), .6)
write("bass_dnb", g * lowpass(a + b, np.full(LENGTH, 1600.0)))
write("bass_dnbreesewide", g * (sine(phase(f)) + .7 * lowpass(a + .6 * c, np.full(LENGTH, 3500.0))), g * (sine(phase(f)) + .7 * lowpass(b + .6 * c, np.full(LENGTH, 3500.0))))

p, g, t = notes([(0, 3.4, 29), (4, 1.4, 32), (6, 1.4, 27), (8, 3.4, 29), (12, 3.6, 34)], 4)
f = hz(p) * 2 ** (-np.exp(-t / .05) / 12 * 3)
write("bass_dnbfoghorn", g * (.8 * sine(phase(f)) + sine(phase(f * 2) + (.9 * np.minimum(1, t / .25)) * sine(phase(f * 2)))))

p, g, t = notes(riff, 2)
f = hz(p)
write("bass_dnbjumpup", g * (sine(phase(f / 2)) * .9 + lowpass(np.sign(sine(phase(f))) * .5 + saw(f) * .5, 300 + 3000 * np.exp(-t / .09))))
wave = .5 - .5 * np.cos(2 * np.pi * 2 * np.arange(LENGTH) / SR / BEAT)
write("bass_dnbgrowl", g * (.8 * sine(phase(f / 2)) + .7 * sine(phase(f) + (.2 + .7 * wave) * sine(phase(f * 1.5)) + .25 * wave * sine(phase(f * 3)))))
print(len([n for n in os.listdir(out) if n.endswith(".wav")]), "loops")
