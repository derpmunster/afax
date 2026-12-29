#!/usr/bin/env python3
"""Loops with real players for the ÄfÄX demo reel: strums.wav, riff.wav, bassguitar.wav,
piano.wav, singer.wav and ballad.wav.

    python3 tools/reel/make_recorded_loops.py <loops folder> [<folder for the downloads>]

Each is four bars at 120 BPM (48 kHz, 32-bit float, stereo). Run it on the folder that
make_standin_loops.py filled.

  strums.wav  strummed rock chords (A, E, F#m, C#m): GuitarSet, "01_Rock3-117-Bb_comp", from the pickup
  riff.wav    a blues riff in A: Guitar-TECHS, player 3, piece 8, straight from the cable
  bassguitar.wav  a line on the kick drum (Am7, Fmaj7, Cmaj7, G6), written for the reel and played with
              single notes of the fingered bass in Frank Wen's FluidR3 soundfont, which has the MIT licence
  piano.wav   a soft phrase (Am7, Fmaj7, Cmaj7, G6), written for the reel and played with single notes
              of the University of Iowa's Steinway, which are free for any use
  singer.wav  two phrases of "Dona nobis pacem" (traditional) in E: VocalSet, female singer 2, bent out of
              tune here by up to 60 cents, slowly, so that there is something to put right
  ballad.wav  two other phrases of the same song by the same singer, with vibrato, as they were sung

The guitar sets and VocalSet are licensed under CC BY 4.0: whoever shows the film has to name the players. The
reel does that on its end card, in timings.json and in the cue sheet (`credits` in tools/DemoReel.cpp).

Needs numpy, scipy and ffmpeg, and for the bass guitar fluidsynth and fluid-soundfont-gm (apt). The
first run downloads about 120 MB.
"""
import functools, io, os, subprocess, sys, tempfile, urllib.request, zipfile
from concurrent.futures import ThreadPoolExecutor
from fractions import Fraction
import numpy as np
from scipy import signal
from scipy.io import wavfile

SR = 48000
BPM = 120.0
BEAT = 60.0 / BPM
BAR = 4 * BEAT
BARS = 4

GUITARSET = "https://zenodo.org/api/records/3371780/files/audio_mono-pickup_mix.zip/content"
GUITAR_TECHS = "https://zenodo.org/api/records/14963133/files/P3_music.zip/content"
VOCALSET = "https://zenodo.org/api/records/1193957/files/VocalSet.zip/content"
STEINWAY = "https://theremin.music.uiowa.edu/sound%20files/MIS/Piano_Other/piano/Piano.{}.aiff"
SOUNDFONT, FINGERED_BASS = "/usr/share/sounds/sf2/FluidR3_GM.sf2", 33

# ---------------------------------------------------------------- downloads
class RemoteFile(io.RawIOBase):
    """A file on a web server, read piece by piece, so that one take can leave a large zip alone."""
    def __init__(self, url):
        self.url, self.at = url, 0
        with self._get(0, 0) as r:
            self.size = int(r.headers["Content-Range"].split("/")[-1])

    def _get(self, first, last):
        return urllib.request.urlopen(urllib.request.Request(self.url, headers={"Range": f"bytes={first}-{last}"}), timeout=60)

    def readable(self): return True
    def seekable(self): return True
    def tell(self): return self.at

    def seek(self, offset, whence=io.SEEK_SET):
        self.at = offset + {io.SEEK_SET: 0, io.SEEK_CUR: self.at, io.SEEK_END: self.size}[whence]
        return self.at

    def readinto(self, buf):
        if self.at >= self.size:
            return 0
        with self._get(self.at, min(self.at + len(buf), self.size) - 1) as r:
            data = r.read()
        buf[:len(data)] = data
        self.at += len(data)
        return len(data)

def from_zip(url, member, folder):
    path = os.path.join(folder, os.path.basename(member))
    if not os.path.exists(path):
        with zipfile.ZipFile(io.BufferedReader(RemoteFile(url), 1 << 20)) as z:
            data = z.read(member)
        with open(path, "wb") as f:
            f.write(data)
    return path

def steinway_note(name, folder):
    """`name` is a loudness and a note, such as "mf.C4"."""
    path = os.path.join(folder, f"Piano.{name}.aiff")
    if not os.path.exists(path):
        with urllib.request.urlopen(STEINWAY.format(name), timeout=60) as r:
            data = r.read()
        with open(path, "wb") as f:
            f.write(data)
    return path

def load(path, channels, seconds=60):
    raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", path, "-t", str(seconds), "-ac", str(channels), "-ar", str(SR), "-f", "f32le", "-"],
                         check=True, capture_output=True).stdout
    return np.frombuffer(raw, np.float32).reshape(-1, channels).astype(np.float64)

# ---------------------------------------------------------------- guitars
def picks(x):
    """When the strings are struck, in seconds, and how hard."""
    hop = 48
    _, _, s = signal.stft(x, SR, nperseg=512, noverlap=512 - hop)
    loud = np.log1p(200 * np.abs(s[3:]))
    rise = np.maximum(0, loud[:, 4:] - loud[:, :-4]).sum(0)
    rise = np.maximum(0, rise - signal.medfilt(rise, 301))
    at, _ = signal.find_peaks(rise, height=np.percentile(rise, 99.5) * 0.3, distance=60)
    return (at + 2) * hop / SR, rise[at]

def retimed(x, bpm, start, cents):
    """Four bars of a take from `start` (s), moved to 120 BPM as a loop slicer does it. Every struck note
    begins where the new tempo wants it and plays at its own speed; only the end of the note before is cut
    short. Nothing is stretched, so the playing stays as it was. `cents` retunes it, like tape running faster."""
    longer = Fraction(2 ** (-cents / 1200)).limit_denominator(400)
    x = signal.resample_poly(x, longer.numerator, longer.denominator)
    bpm, start = bpm / float(longer), start * float(longer)
    times, force = picks(x)
    notes = []                                                               # a slide or a rolled chord stays in one piece
    for i in np.argsort(-force):
        if all(abs(times[i] - t) > 0.09 for t in notes):
            notes.append(times[i])
    cuts = sorted(t - 0.004 for t in notes if start - 0.02 <= t <= start + BARS * 240 / bpm + 0.3)
    size, fade = int(BARS * BAR * SR), int(0.006 * SR)
    out, up = np.zeros(size), np.sin(np.linspace(0, np.pi / 2, fade))
    for here, after in zip(cuts, cuts[1:]):
        at, end = (int(round((c - start) * bpm / BPM * SR)) for c in (here, after))
        piece = x[int(round(here * SR)):][:end - at + fade].copy()
        piece[:fade] *= up
        piece[-fade:] *= up[::-1]
        first = max(0, -at)
        piece = piece[first:first + max(0, size - at - first)]
        out[at + first:at + first + len(piece)] += piece
    return out

def shelf(x, hz, amount, kind):
    """Adds or takes away the part of the sound above ("highpass") or below ("lowpass") `hz`."""
    return x + amount * signal.sosfilt(signal.butter(1, hz, kind, fs=SR, output="sos"), x, axis=0)

def strums(folder):
    take = load(from_zip(GUITARSET, "01_Rock3-117-Bb_comp_mix.wav", folder), 1)[:, 0]
    return retimed(take, bpm=117, start=0.010, cents=-108)                   # from B flat down to A

def riff(folder):
    take = load(from_zip(GUITAR_TECHS, "P3_music/audio/directinput/directinput_08.wav", folder), 1)[:, 0]
    x = retimed(take, bpm=110, start=0.028, cents=10.9)
    # The hand lands on the strings in the last rest, louder than any note.
    a, b, edge = int(7.50 * SR), int(7.66 * SR), int(0.006 * SR)
    x *= np.interp(np.arange(len(x)), [a - edge, a, b, b + edge], [1, 0.03, 0.03, 1])
    return shelf(shelf(x, 260, -0.4, "lowpass"), 1500, 1.2, "highpass")      # the bright channel of an amplifier

# ---------------------------------------------------------------- bass guitar
# For every bar: beat, note, length in beats, force. Chord tones, on the kick drum and a hair behind it.
LINE = [
    [(0, "A1", .95, .95), (1.5, "A1", .38, .7), (2, "A1", .62, .9), (2.75, "C2", .2, .75), (3, "E2", .42, .85), (3.5, "G2", .4, .8)],
    [(0, "F1", .95, .85), (1.5, "F1", .38, .62), (2, "F1", .62, .8), (2.75, "A1", .2, .7), (3, "C2", .6, .85), (3.75, "E2", .2, .75)],
    [(0, "C2", .95, .95), (1.5, "C2", .38, .7), (2, "C2", .62, .9), (2.75, "B1", .2, .75), (3, "G1", .42, .8), (3.5, "B1", .4, .8)],
    [(0, "G1", .95, .85), (1.5, "G1", .38, .62), (2, "G1", .62, .8), (2.75, "B1", .2, .75), (3, "D2", .6, .88), (3.75, "E2", .2, .75)],
]

def sampled(notes, program):
    """Notes (MIDI number, velocity, seconds) of an instrument of the soundfont, one by one, each from
    the moment it is struck."""
    apart = 2.0
    track, now = bytes([0, 0xC0, program]), 0
    for i, (number, force, seconds) in enumerate(notes):
        for at, message in ((i * apart, [0x90, number, force]), (i * apart + seconds, [0x80, number, 0])):
            wait, now = round(at * 1920) - now, round(at * 1920)             # 960 to a beat: a MIDI file starts at 120 BPM
            track += (bytes([128 | wait >> 7]) if wait > 127 else b"") + bytes([wait & 127, *message])
    track += bytes([0, 0xFF, 0x2F, 0])
    with tempfile.TemporaryDirectory() as d:
        midi, wav = os.path.join(d, "notes.mid"), os.path.join(d, "notes.wav")
        with open(midi, "wb") as f:
            f.write(b"MThd" + bytes([0, 0, 0, 6, 0, 0, 0, 1, 3, 192]) + b"MTrk" + len(track).to_bytes(4, "big") + track)
        subprocess.run(["fluidsynth", "-niq", "-R", "0", "-C", "0", "-g", "0.6", "-r", str(SR), "-T", "wav", "-O", "float", "-F", wav, SOUNDFONT, midi], check=True, capture_output=True)
        x = np.pad(load(wav, 1)[:, 0], (0, int(apart * SR)))
    bright = np.abs(signal.sosfiltfilt(signal.butter(2, 400, "highpass", fs=SR, output="sos"), x))
    for i in range(len(notes)):                                              # the samples begin up to 50 ms before the string sounds
        at = int(i * apart * SR)
        edge = signal.fftconvolve(bright[at:at + SR // 8], np.ones(96) / 96, "same")
        struck = at + max(0, int(np.argmax(edge > 0.35 * edge.max())) - 48)
        y = x[struck:struck + int(1.6 * SR)].copy()
        y[:48] *= np.linspace(0, 1, 48)
        yield y

def bassguitar(folder):
    hand = np.random.default_rng(5)
    number = {"C": 12, "D": 14, "E": 16, "F": 17, "G": 19, "A": 21, "B": 23}
    line = [(bar * BAR + beat * BEAT, name, beats * BEAT, force) for bar, notes in enumerate(LINE) for beat, name, beats, force in notes]
    size = int(BARS * BAR * SR)
    out = np.zeros(size + 2 * SR)
    for (start, *_), y in zip(line, sampled([(number[name[0]] + 12 * int(name[1]), round(30 + 90 * force + hand.normal(0, 2)), seconds) for _, name, seconds, force in line], FINGERED_BASS)):
        at = int((start + hand.normal(0.008, 0.002)) * SR)
        out[at:at + len(y)] += y
    out[:2 * SR] += out[size:]                                               # the last note rings into the first bar
    return shelf(out[:size], 65, 1.1, "lowpass")                             # an amplifier with some weight

# ---------------------------------------------------------------- piano
# (beat in the bar, note, touch 0..1). The left hand breaks the chord, the right hand sings.
PHRASE = [
    [(0, "A2", .60), (.02, "E5", .74), (.5, "E3", .44), (1, "C4", .42), (1.5, "G5", .62), (1.52, "E4", .40),
     (2, "E5", .68), (2.5, "G4", .38), (3, "C5", .55), (3.5, "E4", .36)],
    [(0, "F2", .60), (.02, "C5", .70), (.03, "A4", .50), (.5, "C3", .44), (1, "A3", .42), (1.5, "E5", .66), (1.52, "C4", .40),
     (2, "C5", .60), (2.5, "E4", .38), (3, "A4", .56), (3.5, "C4", .36)],
    [(0, "C2", .58), (.02, "B4", .70), (.03, "G4", .48), (.5, "G3", .44), (1, "B3", .40), (1.5, "E5", .64), (1.52, "E4", .40),
     (2, "G5", .74), (2.5, "B4", .40), (3, "E5", .58), (3.5, "G4", .38)],
    [(0, "G2", .60), (.02, "D5", .72), (.035, "B4", .52), (.05, "G4", .46), (.5, "D3", .44), (1, "G3", .42), (1.5, "E5", .62), (1.52, "B3", .40),
     (2, "D5", .66)],
]

def layer(name, touch):
    """The melody uses the notes that were struck hard, which are brighter; the rest uses the softer ones."""
    return ("ff." if touch >= 0.5 and name[1] in "45" else "mf.") + name

def without_hiss(x, hiss):
    """Takes the room's hiss out of a note: whatever is no louder than the hiss before the note goes."""
    settings = dict(fs=SR, nperseg=2048, noverlap=1536)
    out = np.zeros_like(x)
    for ch in range(2):
        _, _, n = signal.stft(hiss[:, ch], **settings)
        _, _, s = signal.stft(x[:, ch], **settings)
        power = signal.convolve2d(np.abs(s) ** 2, np.ones((1, 3)) / 3, "same")
        keep = np.sqrt(np.maximum(0.0025, 1 - 2.5 * np.mean(np.abs(n) ** 2, axis=1, keepdims=True) / np.maximum(1e-20, power)))
        out[:, ch] = signal.istft(s * keep, **settings)[1][:len(x)]
    return out

def piano(folder):
    with ThreadPoolExecutor(8) as pool:
        list(pool.map(lambda name: steinway_note(name, folder), sorted({layer(name, touch) for notes in PHRASE for _, name, touch in notes})))
    hand = np.random.default_rng(4)

    @functools.lru_cache(None)
    def note(name):
        x = load(steinway_note(name, folder), 2, 9)
        level = np.abs(x.mean(1))
        struck = int(np.argmax(level > 0.04 * level.max()))
        hiss = x[int(0.03 * SR):max(int(0.03 * SR) + 4096, struck - int(0.05 * SR))]
        y = without_hiss(x[max(0, struck - 4096):], hiss)[min(struck, 4096) - int(0.003 * SR):]
        y[:96] *= np.linspace(0, 1, 96)[:, None]
        return y / np.sqrt(np.mean(y[:int(0.4 * SR)] ** 2))

    size = int(BARS * BAR * SR)
    out = np.zeros((size + int(BAR * SR), 2))
    for bar, notes in enumerate(PHRASE):
        for beat, name, touch in notes:
            sound = note(layer(name, touch))
            touch += hand.normal(0, 0.015)
            start = (4 * bar + beat) * BEAT + hand.normal(0, 0.006)
            b, a = signal.butter(1, 1500 * 2 ** (3.6 * touch), fs=SR)        # a softer touch is quieter and darker
            y = 0.4 * sound + 0.6 * signal.lfilter(b, a, sound, axis=0)
            lifted = int(((bar + 1) * BAR - start + 0.03) * SR)              # the pedal changes on every bar line
            k = np.arange(len(y))
            y *= np.where(k < lifted, 1, np.exp(-(k - lifted) / (0.09 * SR)))[:, None] * 10 ** ((touch - 1) * 26 / 20)
            at = int(start * SR)
            first, last = max(0, -at), min(len(y), len(out) - at)
            out[at + first:at + last] += y[first:last]
    out[:len(out) - size] += out[size:]                                      # the last chord rings into the first bar
    out = signal.sosfilt(signal.butter(2, 35, "highpass", fs=SR, output="sos"), out[:size], axis=0)
    return shelf(out, 1800, 0.7, "highpass")                                 # opens the lid

def vocalset(take, part, folder):
    """One take of VocalSet, whose zip is read piece by piece."""
    path = os.path.join(folder, take + ".wav")
    if not os.path.exists(path):
        with zipfile.ZipFile(io.BufferedReader(RemoteFile(VOCALSET), 1 << 20)) as z:
            member = next(n for n in z.namelist() if n.endswith(f"/{take}.wav") and "FULL/" in n and f"/{part}/" in n and "__MACOSX" not in n)
            data = z.read(member)
        with open(path, "wb") as f:
            f.write(data)
    return path

def singer(folder):
    """The two phrases start on bars 1 and 3. A semitone down from F, as a slightly slower tape would play it."""
    path = vocalset("f2_dona_straight", "excerpts", folder)
    x = load(path, 1, 10)[:, 0]
    wander = np.random.default_rng(4).uniform(-1, 1, 12)
    wander = 60 * np.where(np.abs(wander) < 0.45, np.sign(wander) * 0.45, wander)
    cents = np.interp(np.arange(int(12 * SR)) / SR, np.arange(12) * 1.25, wander) - 100
    place = np.cumsum(2 ** (cents / 1200))
    x = np.interp(place[place < len(x) - 1], np.arange(len(x)), x)
    out = np.zeros(int(BARS * BAR * SR))
    for start, end, at in ((0.28, 4.05, 0.0), (4.80, 7.80, 2 * BAR)):
        first, last = (int(np.searchsorted(place, t * SR)) for t in (start, end))
        piece = x[first:last][:int(2 * BAR * SR)].copy()
        up, down = int(0.02 * SR), int(0.12 * SR)
        piece[:up] *= np.linspace(0, 1, up)
        piece[-down:] *= np.cos(np.linspace(0, np.pi / 2, down))
        out[int(at * SR):][:len(piece)] += piece
    return out

def ballad(folder):
    """The two phrases start on bars 1 and 3."""
    x = load(vocalset("f2_dona_vibrato", "excerpts", folder), 1, 20)[:, 0]
    out = np.zeros(int(BARS * BAR * SR))
    for start, end, at in ((5.15, 9.10, 0.0), (15.04, 18.95, 2 * BAR)):
        piece = x[int(start * SR):int(end * SR)].copy()
        up, down = int(0.02 * SR), int(0.12 * SR)
        piece[:up] *= np.linspace(0, 1, up)
        piece[-down:] *= np.cos(np.linspace(0, np.pi / 2, down))
        out[int(at * SR):][:len(piece)] += piece
    return out

def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    out = sys.argv[1]
    sources = sys.argv[2] if len(sys.argv) > 2 else os.path.join(out, "sources")
    os.makedirs(sources, exist_ok=True)
    for make in (strums, riff, bassguitar, piano, singer, ballad):
        x = make(sources)
        x = np.stack([x, x], 1) if x.ndim == 1 else x
        wavfile.write(os.path.join(out, make.__name__ + ".wav"), SR, (x * 0.5 / np.abs(x).max()).astype(np.float32))
        print(make.__name__, f"{len(x) / SR:.2f} s")

if __name__ == "__main__":
    main()
