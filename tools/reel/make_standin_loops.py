#!/usr/bin/env python3
"""Stand-in source loops for the ÄfÄX demo reel, until real recordings replace them. The reel's
guitars and piano are recordings already: make_recorded_loops.py adds them to the same folder.

Writes drums.wav, vocal.wav, vocalchop.wav, sibilant.wav, pad.wav, keys.wav, bass.wav, synth.wav,
organ.wav and fullmix.wav, plus kick.wav, snare.wav, hats.wav and guitar.wav for the preset test (48 kHz,
32-bit float, stereo) at 120 BPM in A minor (Am7, Fmaj7, Cmaj7, G6) into the folder given on the
command line. Every pitched note is a chord tone of its bar.

Needs numpy and scipy. The vocal uses Festival's text2wave with the cmu_us_slt_arctic_hts
voice (apt: festival festvox-us-slt-hts); without it the vocal loops are skipped.
"""
import os, subprocess, sys, tempfile
import numpy as np
from scipy import signal
from scipy.io import wavfile
from scipy.ndimage import maximum_filter1d

SR = 48000
BPM = 120.0
BEAT = 60.0 / BPM
BAR = 4 * BEAT
rng = np.random.default_rng(7)

def n(seconds): return int(round(seconds * SR))
def hz(midi): return 440.0 * 2 ** ((midi - 69) / 12)

# Am7, Fmaj7, Cmaj7, G6: (bass root, chord tones low to high)
CHORDS = [(45, [57, 60, 64, 67]), (41, [57, 60, 64, 65]), (48, [55, 59, 60, 64]), (43, [55, 59, 62, 64])]

def stereo(length): return np.zeros((n(length), 2))

def add(buf, start, mono, pan=0.0, gain=1.0):
    a = (pan + 1) * np.pi / 4
    s = n(start) if isinstance(start, float) else start
    e = min(len(buf), s + len(mono))
    if e <= s: return
    buf[s:e, 0] += mono[:e - s] * np.cos(a) * np.sqrt(2) * gain
    buf[s:e, 1] += mono[:e - s] * np.sin(a) * np.sqrt(2) * gain

def env(length, attack, decay):
    t = np.arange(n(length)) / SR
    return np.minimum(1, t / max(attack, 1e-4)) * np.exp(-t / decay)

def normalise(buf, peak_db=-6.0):
    return buf * (10 ** (peak_db / 20) / max(1e-9, np.abs(buf).max()))

# ---------------------------------------------------------------- drums
def kick():
    t = np.arange(n(0.45)) / SR
    f = 46 + 110 * np.exp(-t / 0.035)
    body = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.28)
    click = rng.standard_normal(len(t)) * np.exp(-t / 0.002) * 0.4
    return np.tanh(1.6 * (body + click))

def snare():
    t = np.arange(n(0.3)) / SR
    noise = signal.sosfilt(signal.butter(2, [1500, 7500], 'bandpass', fs=SR, output='sos'), rng.standard_normal(len(t)))
    tone = np.sin(2 * np.pi * 185 * t) * np.exp(-t / 0.06) + 0.5 * np.sin(2 * np.pi * 330 * t) * np.exp(-t / 0.04)
    return 0.9 * noise * np.exp(-t / 0.13) * 3 + 0.8 * tone

def hat(open_hat=False):
    length = 0.32 if open_hat else 0.06
    t = np.arange(n(length)) / SR
    x = signal.sosfilt(signal.butter(4, 7000, 'highpass', fs=SR, output='sos'), rng.standard_normal(len(t)))
    return x * np.exp(-t / (0.11 if open_hat else 0.018))

def drums(bars=4):
    buf = stereo(bars * BAR + 1)
    k, s = kick(), snare()
    for b in range(bars):
        t0 = b * BAR
        for pos in [0, 1.5, 2.0] + ([3.75] if b % 2 else [2.75]):           # boom-bap kick pattern
            add(buf, t0 + pos * BEAT, k, 0.0, 1.0 if pos in (0, 2.0) else 0.8)
        for pos in (1.0, 3.0):
            add(buf, t0 + pos * BEAT, s, 0.05, 0.85)
        for pos in (1.75, 3.25) if b % 2 else (2.25,):                       # ghost notes
            add(buf, t0 + pos * BEAT, s, 0.05, 0.18)
        for i in range(8):                                                   # swung 8th hats
            pos = i * 0.5 + (0.06 if i % 2 else 0.0)
            is_open = i == 7 and b % 2 == 1
            add(buf, t0 + pos * BEAT, hat(is_open), 0.35, (0.55 if i % 2 == 0 else 0.35) * rng.uniform(0.85, 1.0))
    return normalise(buf[:n(bars * BAR)])

# ---------------------------------------------------------------- bass, keys, pad
def bass(bars=4):
    buf = stereo(bars * BAR + 1)
    for b in range(bars):
        root = CHORDS[b % 4][0]
        for pos, length, octave in ((0, 1.4, 0), (1.5, 0.45, 0), (2.0, 1.2, 0), (3.5, 0.4, 12)):
            t = np.arange(n(length * BEAT)) / SR
            f = hz(root + octave)
            x = np.sin(2 * np.pi * f * t) + 0.25 * np.sin(4 * np.pi * f * t)
            x *= np.minimum(1, t / 0.004) * np.minimum(1, (t[-1] - t) / 0.02 + 1e-9) * np.exp(-t / 0.9)
            add(buf, b * BAR + pos * BEAT, np.tanh(1.3 * x))
    return normalise(buf[:n(bars * BAR)])

def epiano_note(midi, length):
    t = np.arange(n(length)) / SR
    f = hz(midi)
    index = 1.4 * np.exp(-t / 0.25)
    x = np.sin(2 * np.pi * f * t + index * np.sin(2 * np.pi * f * t)) + 0.15 * np.sin(2 * np.pi * 2 * f * t) * np.exp(-t / 0.3)
    return x * np.minimum(1, t / 0.003) * np.exp(-t / 1.1) * np.minimum(1, (t[-1] - t) / 0.05 + 1e-9)

def keys(bars=4):
    buf = stereo(bars * BAR + 1)
    for b in range(bars):
        notes = CHORDS[b % 4][1]
        for pos, length in ((0, 1.4), (1.5, 0.9), (3.0, 0.9)):
            for j, m in enumerate(notes):
                add(buf, b * BAR + pos * BEAT + j * 0.008, epiano_note(m, length * BEAT), (j - 1.5) * 0.25, 0.3)
    return normalise(buf[:n(bars * BAR)])

def pad(bars=4):
    buf = stereo(bars * BAR + 1)
    sos = signal.butter(2, 1800, 'lowpass', fs=SR, output='sos')
    for b in range(bars):
        notes = CHORDS[b % 4][1] + [CHORDS[b % 4][0] + 12]
        length = BAR + 0.25
        t = np.arange(n(length)) / SR
        shape = np.minimum(1, t / 0.35) * np.minimum(1, (length - t) / 0.3)
        for j, m in enumerate(notes):
            for d, pan in ((-3, -0.4), (0, 0.0), (3, 0.4)):                  # three saws, +-3 cents
                f = hz(m + d / 100)
                ph = (f * t + rng.uniform()) % 1.0
                add(buf, b * BAR, (2 * ph - 1) * shape * 0.12, pan + (j - 2) * 0.05)
    buf = signal.sosfilt(sos, buf, axis=0)
    return normalise(buf[:n(bars * BAR)])

# ---------------------------------------------------------------- organ
# A tonewheel organ: one shaft turns 20 times a second and drives twelve pairs of gears, C to B.
GEARS = [85/104, 71/82, 67/73, 105/108, 103/100, 84/77, 74/64, 98/80, 96/74, 88/64, 67/46, 108/70]
DRAWBARS = (-12, 7, 0, 12, 19, 24, 28, 31, 36)                                # semitones away from the key
UPPER, LOWER = (8, 8, 8, 7, 6, 6, 5, 5, 6), (8, 8, 6, 3, 0, 0, 0, 0, 0)       # how far each one is pulled out

# For every bar: the left hand's fifth, then what the right hand plays and when (beat, length).
LONG, RUN = ((0, 1.36), (1.5, 1.3), (3, 0.88)), ((0, 1.36), (1.5, 0.88), (2.5, 0.42), (3, 0.42), (3.5, 0.42))
COMPING = [((45, 52), LONG, ((60, 64, 69), (60, 64, 67), (60, 64, 69))),
           ((41, 48), RUN, ((60, 65, 69), (60, 64, 69), (60, 65, 69), (60, 64, 69), (60, 65, 69))),
           ((48, 55), LONG, ((60, 64, 67), (59, 64, 67), (60, 64, 67))),
           ((43, 50), RUN, ((59, 62, 67), (59, 64, 67), (59, 62, 67), (59, 64, 67), (59, 62, 67)))]

def organ(bars=4):
    """A rock organ through a small valve amplifier that growls: the left hand holds, the right hand
    plays the rhythm. It has overtones close together up to 8 kHz, so a flanger has something to cut."""
    hand = np.random.default_rng(5)
    rate = 4 * SR                                                              # so that the amplifier doesn't alias
    size = int((bars * BAR + 1) * rate)
    wheels = {}                                                                # by midi number: how loud, over time

    def press(midi, start, end, pulled):
        for step, out in zip(DRAWBARS, pulled):
            wheel = midi + step
            while wheel > 114:                                                 # there are no smaller wheels: an octave lower
                wheel -= 12
            # A key closes nine contacts, one after another within 2 ms: that is the click.
            a, b = (int(max(0, x + hand.uniform(0, 0.002)) * rate) for x in (start, end))
            if out:
                wheels.setdefault(wheel, np.zeros(size))[a:b] += 10 ** (-3 * (8 - out) / 20)

    for b in range(bars):
        left, rhythm, chords = COMPING[b % 4]
        for m in left:
            press(m, b * BAR + hand.uniform(0, 0.005), (b + 1) * BAR - 0.05 + hand.uniform(-0.015, 0.015), LOWER)
        for (pos, length), chord in zip(rhythm, chords):
            at = b * BAR + pos * BEAT + hand.normal(0, 0.002)
            for m in chord:
                press(m, at + hand.uniform(0, 0.005), at + length * BEAT + hand.uniform(-0.012, 0.012), UPPER)

    t = np.arange(size) / rate
    x = np.zeros(size)
    k = np.exp(-1 / (0.0004 * rate))
    for m, loud in wheels.items():
        x += signal.lfilter([1 - k], [1, -k], loud) * np.sin(2 * np.pi * (20 * GEARS[m % 12] * 2.0 ** (m // 12 - 1) * t + hand.uniform()))
    x /= np.sqrt(np.mean(x[: int(bars * BAR * rate)] ** 2))

    def one_pole(kind, f, x): return signal.sosfilt(signal.butter(1, f, kind, fs=rate, output='sos'), x)
    x = np.tanh(1.5 * one_pole('highpass', 90, x) + 0.25) - np.tanh(0.25)     # not the same up and down, as valves do
    x = one_pole('lowpass', 12000, one_pole('highpass', 60, x))
    x = signal.resample_poly(x + 0.8 * one_pole('highpass', 3000, x), 1, 4)   # a bright loudspeaker

    # The room around it, not the same on both sides.
    decay = np.exp(-np.arange(n(0.5)) / SR / 0.09)[:, None]
    room = np.random.default_rng(9).standard_normal((n(0.5), 2)) * decay
    room = signal.sosfilt(signal.butter(1, [200, 5000], 'bandpass', fs=SR, output='sos'), room, axis=0)
    room *= 0.3 / np.sqrt((room ** 2).sum(axis=0))
    room = np.concatenate([np.zeros((n(0.009), 2)), room])
    room[0] = 1.0
    return normalise(signal.fftconvolve(x[:, None], room, axes=0)[: n(bars * BAR)])

# ---------------------------------------------------------------- vocal
def tts(text):
    with tempfile.TemporaryDirectory() as d:
        txt, wav = os.path.join(d, "l.txt"), os.path.join(d, "l.wav")
        open(txt, "w").write(text)
        subprocess.run(["text2wave", "-eval", "(voice_cmu_us_slt_arctic_hts)", txt, "-o", wav], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        rate, x = wavfile.read(wav)
    x = x.astype(np.float64) / 32768.0
    return signal.resample_poly(x, SR, rate)

def vocal(bars=2):
    buf = stereo(bars * BAR)
    line = tts("Turn it up. Make it sound like nothing else.")
    add(buf, 0.05, line[: n(bars * BAR - 0.1)])
    return normalise(buf), line

def vocal_chop(line, bars=2):
    # Slice the phrase at its loudest syllables and replay them on a 16th-note pattern.
    hop = n(0.01)
    energy = np.array([np.sum(line[i:i + hop] ** 2) for i in range(0, len(line) - hop, hop)])
    peaks = signal.find_peaks(energy, distance=12, height=energy.max() * 0.15)[0]
    starts = [max(0, p * hop - n(0.03)) for p in peaks][:6]
    pattern = [0, 3, 6, 8, 10, 12, 14]                                        # 16th steps per bar
    buf = stereo(bars * BAR)
    for b in range(bars):
        for k, step in enumerate(pattern):
            s = starts[(k + b) % len(starts)]
            length = n(0.11 if step not in (6, 14) else 0.2)
            piece = line[s:s + length] * np.hanning(length)[: len(line[s:s + length])]
            add(buf, b * BAR + step * BEAT / 4, piece, 0.0)
    return normalise(buf)

# ---------------------------------------------------------------- single instruments for the preset test
def hits(sound, positions, bars=4):
    buf = stereo(bars * BAR + 1)
    for b in range(bars):
        for pos, gain in positions:
            add(buf, b * BAR + pos * BEAT, sound, 0.0, gain)
    return normalise(buf[:n(bars * BAR)])

def string(midi, length, noise):
    """A plucked string: noise in a tuned loop that loses highs on every pass."""
    period = SR / hz(midi)
    size = int(period)
    line = signal.lfilter([0.5, 0.5], [1.0], noise.standard_normal(size))
    out = np.zeros(n(length))
    for i in range(len(out)):
        k = i % size
        out[i] = line[k]
        line[k] = 0.996 * (0.5 * line[k] + 0.5 * line[(k + 1) % size])
    return out * np.minimum(1, (len(out) - np.arange(len(out))) / n(0.03))

def guitar(bars=4):
    noise = np.random.default_rng(11)
    buf = stereo(bars * BAR + 1)
    for b in range(bars):
        root, chord = CHORDS[b % 4]
        notes = [string(m, 0.9, noise) for m in [root] + chord]
        for pos, gain in ((0, 1.0), (1.0, 0.7), (1.5, 0.5), (2.5, 0.8), (3.0, 0.6), (3.5, 0.5)):
            for j, x in enumerate(notes):
                add(buf, b * BAR + pos * BEAT + j * 0.009, x, -0.1, gain)
    body = signal.sosfilt(signal.butter(1, [90, 5000], 'bandpass', fs=SR, output='sos'), buf, axis=0)
    return normalise(body[:n(bars * BAR)])

def synth(bars=4):
    """A bright, wide saw chord that breathes in eighths, with enough overtones for a filter to show
    what it does. Made at four times the rate, so that the saws don't alias."""
    phases = np.random.default_rng(21)
    buf = stereo(bars * BAR + 1)
    for b in range(bars):
        root, chord = CHORDS[b % 4]
        t = np.arange(n(BAR + 0.12) * 4) / (4 * SR)
        shape = np.minimum(1, t / 0.006) * np.minimum(1, (t[-1] - t) / 0.12)
        breath = 0.4 + 0.6 * np.minimum(1, (t % (BEAT / 2)) / (BEAT / 2) * 1.6)
        left, right = np.zeros_like(t), np.zeros_like(t)
        for j, m in enumerate([root + 12] + chord + [chord[0] + 12]):
            for cents, pan in ((-9, -0.8), (-4, 0.5), (0, 0.0), (4, -0.5), (9, 0.8)):
                saw = 2 * ((hz(m + cents / 100) * t + phases.uniform()) % 1.0) - 1
                a = (pan + 1) * np.pi / 4
                left += saw * np.cos(a) * 0.1
                right += saw * np.sin(a) * 0.1
        x = np.stack([left, right], 1) * (shape * breath)[:, None]
        x = signal.resample_poly(x, 1, 4, axis=0)
        s = n(b * BAR)
        buf[s:s + len(x)] += x[:len(buf) - s]
    buf = signal.sosfilt(signal.butter(1, 7000, 'lowpass', fs=SR, output='sos'), buf, axis=0)
    return normalise(buf[:n(bars * BAR)])

def hold_peaks(buf, by_db):
    """What a compressor on the way in does: the loudest moments come out `by_db` lower, the rest stays."""
    level = np.abs(buf).max(axis=1)
    around = maximum_filter1d(level, n(0.012))
    gain = np.minimum(1.0, level.max() * 10 ** (-by_db / 20) / np.maximum(around, 1e-9))
    hann = np.hanning(n(0.012))
    return buf * np.convolve(gain, hann / hann.sum(), mode="same")[:, None]

def sibilant(bars=2):
    """A line full of S sounds, sung too close to a bright microphone, for the de-esser."""
    buf = stereo(bars * BAR)
    line = tts("Soft stars, sweet skies. Sing this song with us.")
    add(buf, 0.05, line[: n(bars * BAR - 0.1)])
    buf += 1.8 * signal.sosfilt(signal.butter(2, 4500, 'highpass', fs=SR, output='sos'), buf, axis=0)
    return normalise(hold_peaks(buf, 4.0))

def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "reel-loops"
    os.makedirs(out, exist_ok=True)
    loops = {"drums": drums(), "bass": bass(), "keys": keys(), "pad": pad(), "synth": synth(), "organ": organ()}
    try:
        loops["vocal"], line = vocal()
        loops["vocalchop"] = vocal_chop(line)
        loops["sibilant"] = sibilant()
    except (OSError, subprocess.CalledProcessError) as e:
        print("vocal skipped:", e)
    chop4 = np.concatenate([loops.get("vocalchop", np.zeros((n(2 * BAR), 2)))] * 2)
    mix = (loops["drums"] * 1.0 + loops["bass"] * 0.8 + loops["keys"] * 0.55 + loops["pad"] * 0.3 + chop4 * 0.45)
    loops["fullmix"] = normalise(np.tanh(mix * 1.2) / 1.2)
    loops["kick"] = hits(kick(), ((0, 1.0), (1, 0.95), (2, 1.0), (3, 0.95)))
    loops["snare"] = hits(snare(), ((1, 1.0), (2.75, 0.3), (3, 0.95)))
    loops["hats"] = hits(hat(), [(i * 0.5, 1.0 if i % 2 == 0 else 0.6) for i in range(8)])
    loops["guitar"] = guitar()
    for name, x in loops.items():
        wavfile.write(os.path.join(out, name + ".wav"), SR, x.astype(np.float32))
        print(name, f"{len(x) / SR:.2f} s")

if __name__ == "__main__":
    main()
