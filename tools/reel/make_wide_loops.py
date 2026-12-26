#!/usr/bin/env python3
"""Many different recordings of every kind of sound, for the wide test of the ready-made stacks:

    apt-get download hydrogen-drumkits sonic-pi-samples klettres-data; for d in *.deb; do dpkg-deb -x $d kits; done
    apt-get install fluidsynth musescore-general-soundfont-small
    python3 tools/reel/make_wide_loops.py kits wide
    afax_preset_check wide --wide

Every file is <kind>_<what>.wav, eight seconds at 48 kHz. Your own loops can go into the same folder under
such names, e.g. drums_niilbongo.wav; any length up to a minute. The recordings are GPL, CC0 and MIT. They
are only measured: nothing here ends up in ÄfÄX or in a demo reel."""
import glob, os, subprocess, sys, tempfile
import numpy as np
from scipy.io import wavfile

SR, BEAT, LENGTH = 48000, 24000, 16 * 24000
kits, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
H, S, V = (os.path.join(kits, "usr/share", p) for p in ("hydrogen/data/drumkits/", "sonic-pi/samples/", "klettres/"))
FONT = "/usr/share/sounds/sf3/MuseScore_General_Lite.sf3"
cache = {}

def read(path, tempo=1.0):
    if (path, tempo) not in cache:
        speed = [] if tempo == 1.0 else ["-af", f"atempo={tempo:.6f}"]
        raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, *speed, "-ac", "2", "-ar", str(SR), "-f", "f32le", "-"], check=True, capture_output=True).stdout
        x = np.frombuffer(raw, np.float32).reshape(-1, 2)
        cache[path, tempo] = x / max(np.abs(x).max(), 1e-9)
    return cache[path, tempo]

def write(name, buf):
    wavfile.write(os.path.join(out, name + ".wav"), SR, (buf * 0.7 / np.abs(buf).max()).astype(np.float32))

def lay(hits, beats):
    """hits: (beat, file, gain), repeated every `beats` beats."""
    buf = np.zeros((LENGTH, 2))
    for start in np.arange(0, 16, beats):
        for beat, path, gain in hits:
            if start + beat < 16:
                x = read(path)[:LENGTH]
                first = int((start + beat) * BEAT)
                n = min(len(x), LENGTH - first)
                buf[first:first + n] += gain * x[:n]
                buf[:len(x) - n] += gain * x[n:] # the tail goes on at the start of the loop
    return buf

def hits(name, pattern, beats=4):
    write(name, lay(pattern, beats))

def sample(name, path, beats):
    """A recorded loop, brought to 120 BPM."""
    seconds = len(read(path)) / SR
    x = read(path, seconds / (beats * 0.5))
    write(name, np.tile(x, (int(np.ceil(LENGTH / len(x))), 1))[:LENGTH])

P, M2, M3, C = H + "The Black Pearl 1.0/", H + "Millo_MultiLayered2/", H + "Millo_MultiLayered3/", H + "ColomboAcousticDrumkit/"
E, A, G, HE = H + "ElectricEmpireKit/", H + "circAfrique v4/", H + "Gimme A Hand 1.0/", H + "HardElectro1/"
B, VB, F = H + "BJA_Pacific/", H + "VariBreaks/", H + "ForzeeStereo/"

four = lambda f: [(i, f, 1) for i in range(4)]
rock = lambda f, soft: [(0, f, 1), (1.5, soft, .6), (2, f, .95), (2.5, f, .8)]
hits("kick_pearl", rock(P + "PearlKick-Hardest.wav", P + "PearlKick-Soft.wav"))
hits("kick_millo", rock(M3 + "bd_04.flac", M3 + "bd_02.flac"))
hits("kick_colombo", rock(C + "bassdrum-4mics-br-stereo-normal3.flac", C + "bassdrum-4mics-br-stereo-soft2.flac"))
hits("kick_double", [(i / 4, F + "Kick-4.wav", 1 - .1 * (i % 2)) for i in range(16)])
hits("kick_808", [(0, S + "bd_808.flac", 1), (1.75, S + "bd_808.flac", .8), (2.5, S + "bd_808.flac", 1)])
hits("kick_house", four(HE + "HardHse_K_02.flac"))
hits("kick_techno", four(E + "EE_Kick_Dist.flac"))
hits("kick_thin", four(S + "elec_soft_kick.flac"))

back = lambda f, soft: [(1, f, 1), (2.75, soft, .3), (3, f, .95)]
hits("snare_pearl", back(P + "PearlSnare-Hardest.wav", P + "PearlSnare-Softest.wav"))
hits("snare_rimshot", back(P + "PearlSnareRimshot-Hardest.wav", P + "PearlSnare-Soft.wav"))
hits("snare_colombo", back(C + "snare-opaque-2mics_normal-shot1.flac", C + "stick-rim-9.flac"))
hits("snare_ghosts", [(i / 4, B + ("SN_08.aiff" if i % 8 == 4 else "SN_02.aiff"), 1 if i % 8 == 4 else .25) for i in range(16)])
hits("snare_ring", back(E + "EE_Snare_Ring.flac", E + "EE_Snare_Low.flac"))
hits("snare_break", back(VB + "VP Snare 1.flac", VB + "VP Snare 2.flac"))
hits("snare_hard", back(HE + "PowR_SN_1.flac", HE + "PowR_SN_1.flac"))
hits("snare_claps", back(G + "HandClap-Hardest.wav", G + "HandClap-Soft.wav"))
hits("snare_machineclap", back(HE + "Amp_Clap_1.flac", HE + "Clap_1.flac"))

eighths = lambda f, soft, open_: [(i / 2, f if i % 2 == 0 else soft, 1 if i % 2 == 0 else .6) for i in range(7)] + [(3.5, open_, .8)]
hits("hats_pearl", eighths(P + "SabianHatClosed-Hard.wav", P + "SabianHatClosed-Soft.wav", P + "SabianHatOpen-Med.wav"))
hits("hats_millo", eighths(M2 + "hhclosed_05.flac", M2 + "hhclosed_02.flac", M2 + "hhopen_02.flac"))
hits("hats_washy", [(i, P + "SabianHatSemiOpen-Hardest.wav", 1) for i in range(4)])
hits("hats_dirty", eighths(E + "EE_Hat_Cl_Dirty.flac", E + "EE_Hat_Cl_Bs.flac", E + "EE_Hat_Op_Dirty.flac"))
hits("hats_offbeat", [(i + .5, HE + "Hard_Hse_OHH_1.flac", 1) for i in range(4)])
hits("hats_rolls", [(i / 4, HE + "Hard_CHH_01.flac", .9) for i in range(12)] + [(3 + i / 8, HE + "Hard_CHH_01.flac", .5 + i / 16) for i in range(8)])
hits("hats_break", eighths(VB + "VP Hat 1 Cl.flac", VB + "VP Hat 2 Cl.flac", VB + "VP Hat 1 Op.flac"))
hits("hats_shaker", [(i / 4, G + "Maraca-Hard.wav", (1, .5, .7, .5)[i % 4]) for i in range(16)])

ride = lambda f: [(i / 2, f, 1 if i % 2 == 0 else .7) for i in range(8)]
hits("cymbals_pearlride", ride(P + "PaisteRide-Hard.wav"))
hits("cymbals_bell", ride(P + "PaisteBell-Hard.wav"))
hits("cymbals_crash", [(0, P + "SabianCrash-Hardest.wav", 1)], 8)
hits("cymbals_crashes", [(i, M2 + ("crash_05.flac" if i % 2 == 0 else "crash_03.flac"), 1) for i in range(4)])
hits("cymbals_colombo", [(0, C + "crash16i__crash1.flac", 1), (1, C + "crash20i__ride4.flac", .5), (2, C + "crash20i__ride4.flac", .5), (3, C + "crash20i__ride-cup1.flac", .5)])
hits("cymbals_splashchina", [(0, P + "ZildjianSplash-Hard.wav", .8), (2, F + "China-3.wav", 1)])
hits("cymbals_overheads", [(0, P + "SabianCrash-Hard.wav", 1), (1, P + "PearlSnare-Hard.wav", .35), (3, P + "PearlSnare-Hard.wav", .35), (2, P + "PearlKick-Hard.wav", .25)] + [(i / 2, P + "SabianHatClosed-Med.wav", .4) for i in range(8)])
hits("cymbals_electronic", [(0, S + "elec_cymbal.flac", 1), (2, S + "drum_cymbal_open.flac", .7)])

hits("perc_bongos", [(i / 4, G + ("BongoHi-Hard.wav" if i % 3 else "BongoLo-Hardest.wav"), (1, .5, .7, .5)[i % 4]) for i in range(16)])
hits("perc_cajon", [(0, G + "CajonThumps-Hardest.wav", 1), (1, G + "CajonSlaps-Hard.wav", .9), (1.75, G + "CajonThumps-Med.wav", .6), (2.5, G + "CajonThumps-Hard.wav", .9), (3, G + "CajonSlaps-Hardest.wav", 1)])
hits("perc_djembe", [(0, A + "Djembe1 Bass.wav", 1), (.75, A + "Djembe1 Tone.wav", .7), (1, A + "Djembe1 Slap.wav", .9), (1.5, A + "Djembe2 Tone.wav", .7), (2, A + "Djembe2 Bass.wav", 1), (3, A + "Djembe2 Slap.wav", .9), (3.5, A + "Djembe1 Tone.wav", .7)])
hits("perc_bells", [(i / 2, A + ("Dununba1 Bell.wav" if i % 3 else "Sangban1 Bell Hit.wav"), .9) for i in range(8)])
hits("perc_shaker", [(i / 4, G + ("Tambourine-Hard.wav" if i % 4 == 2 else "Maraca-Med.wav"), .8) for i in range(16)])
hits("perc_wood", [(b, G + f, 1) for b, f in ((0, "Clave-Hard.wav"), (.75, "Clave-Hard.wav"), (1.5, "Clave-Hard.wav"), (2.5, "WoodBlock-Hard.wav"), (3, "WoodBlock-Med.wav"))])
hits("perc_toms", [(0, F + "TomHigh-3.wav", 1), (.5, F + "TomHigh-2.wav", .8), (1, F + "TomMid-3.wav", 1), (2, F + "TomLow-4.wav", 1), (3, F + "TomLow-3.wav", .9)])
sample("perc_tablaloop", S + "loop_tabla.flac", 20)
sample("perc_loop", S + "loop_perc1.flac", 4)

sample("drums_amen", S + "loop_amen.flac", 4)
sample("drums_breakbeat", S + "loop_breakbeat.flac", 4)
sample("drums_electronic", S + "loop_mehackit1.flac", 4)
sample("drums_compus", S + "loop_compus.flac", 16)
def kit(name, k, s, h, extra=()):
    hits(name, [(0, k, 1), (1.5, k, .7), (2, k, .9), (1, s, .9), (3, s, .95)] + [(i / 2, h, .35) for i in range(8)] + list(extra))
kit("drums_rock", P + "PearlKick-Hardest.wav", P + "PearlSnare-Hardest.wav", P + "SabianHatSemiOpen-Hard.wav", [(0, P + "SabianCrash-Med.wav", .4)])
kit("drums_funk", M3 + "bd_04.flac", M3 + "sd_06.flac", M3 + "hh_03.flac", [(1.75, M3 + "sd_02.flac", .25), (2.25, M3 + "sd_02.flac", .25)])
kit("drums_house", HE + "HardHse_K_02.flac", HE + "Amp_Clap_1.flac", HE + "CHH_1.flac", [(3, HE + "HardHse_K_02.flac", 1)])
kit("drums_bongos", B + "BD_07.aiff", B + "SN_06.aiff", B + "HH_05.aiff", [(i / 4, G + ("BongoHi-Med.wav" if i % 3 else "BongoLo-Hard.wav"), .5) for i in range(16)])

# Notes, from a soundfont: (start in beats, length, MIDI note). 
def midi(tracks):
    def number(v):
        b = [v & 127]
        while v := v >> 7: b.insert(0, (v & 127) | 128)
        return bytes(b)
    data = b"MThd" + (6).to_bytes(4, "big") + (1).to_bytes(2, "big") + len(tracks).to_bytes(2, "big") + (480).to_bytes(2, "big")
    for channel, (program, notes) in enumerate(tracks):
        events = []
        for start, length, note, velocity in notes:
            events += [(int(start * 480), 1, note, velocity), (int((start + length) * 480) - 1, 0, note, 0)]
        body, now = bytes([0, 0xC0 | channel, program]), 0
        for at, on, note, velocity in sorted(events):
            body += number(at - now) + bytes([(0x90 if on else 0x80) | channel, note, velocity])
            now = at
        body += b"\0\xff\x2f\0"
        data += b"MTrk" + len(body).to_bytes(4, "big") + body
    return data

def play(*tracks):
    with tempfile.TemporaryDirectory() as t:
        open(t + "/a.mid", "wb").write(midi(tracks))
        subprocess.run(["fluidsynth", "-ni", "-q", "-R", "0", "-C", "0", "-g", "0.6", "-r", str(SR), "-F", t + "/a.wav", FONT, t + "/a.mid"], check=True, capture_output=True)
        x = read(t + "/a.wav").copy()
        cache.clear()
    buf = np.zeros((LENGTH, 2))
    for start in range(0, len(x), LENGTH):
        part = x[start:start + LENGTH]
        buf[:len(part)] += part
    return buf / np.abs(buf).max()

CHORDS = ((57, 60, 64, 69), (53, 57, 60, 65), (48, 55, 60, 64), (55, 59, 62, 67))
line = lambda step, octave=-12: [(4 * c + i * step, step * .9, CHORDS[c][0] + octave + (12 if i % 4 == 3 else 0), 100 - 12 * (i % 2)) for c in range(4) for i in range(int(4 / step))]
held = lambda octave=0, v=90: [(4 * c, 3.95, n + octave, v) for c in range(4) for n in CHORDS[c]]
strums = lambda v=100: [(4 * c + b + k * .02, .45, n, v - 10 * k) for c in range(4) for b in (0, 1, 1.5, 2.5, 3) for k, n in enumerate(CHORDS[c])]
picked = lambda octave=0: [(4 * c + i / 2, 1.5, CHORDS[c][(0, 2, 1, 3)[i % 4]] + octave, 85 + 10 * (i % 2)) for c in range(4) for i in range(8)]
sounds = {
    "bass_finger": (33, line(.5)), "bass_pick": (34, line(.5)), "bass_slap": (36, line(.5)), "bass_synth": (38, line(.25, -24)), "bass_upright": (32, line(1)),
    "guitar_steel": (25, strums()), "guitar_nylon": (24, picked()), "guitar_clean": (27, picked()), "guitar_overdriven": (29, [n for n in held(-12) if n[2] < 50]), "guitar_muted": (28, line(.25, 0)),
    "keys_piano": (0, picked(12) + held(-12, 70)), "keys_rhodes": (4, held()), "keys_organ": (16, held()), "keys_clavinet": (7, line(.25, 0)), "keys_highpiano": (0, picked(24)),
    "pad_strings": (48, held()), "pad_warm": (89, held()), "pad_choir": (52, held()), "pad_saw": (81, held()), "pad_brass": (61, strums(110)),
}
for name, (program, notes) in sounds.items():
    write(name, play((program, notes)))

# Film drums, as a whole kit on one track: a taiko ensemble, timpani under cymbals, and slow trailer hits.
taiko = [(bar + i / 4, .5, 36 + 5 * (i % 3 == 0), 118 if i % 8 in (0, 3, 6) else 70) for bar in (0, 4, 8, 12) for i in range(16)]
timpani = [(bar + b, 1.5, n, v) for bar in (0, 8) for b, n, v in ((0, 38, 120), (1.5, 38, 90), (2, 45, 105), (4, 41, 115), (6, 38, 100))] + [(14 + i / 8, .12, 38, 60 + 4 * i) for i in range(16)]
write("drums_cinematictaiko", play((116, taiko)) + lay([(0, S + "drum_bass_hard.flac", .8), (0, F + "Crash18-3.wav", .3)], 8))
write("drums_cinematictimpani", play((47, timpani)) + lay([(0, F + "China-3.wav", .3), (4, F + "Crash18-2.wav", .4), (6, F + "Snare-3.wav", .3)], 8))
write("drums_cinematichits", lay([(0, S + "misc_cineboom.flac", 1), (0, S + "drum_bass_hard.flac", .8), (4, F + "TomLow-4.wav", .9), (4.5, F + "TomLow-3.wav", .6), (6, F + "Kick-4.wav", .8), (6, F + "TomLow-4.wav", .7), (7, F + "TomMid-4.wav", .7)], 8))

band = play((33, line(.5)), (0, held()), (48, held(12, 60)))
for name, beat in (("rock", "drums_rock"), ("house", "drums_house"), ("break", "drums_breakbeat")):
    drums = wavfile.read(os.path.join(out, beat + ".wav"))[1]
    write("fullmix_" + name, np.tanh(1.3 * (drums + 0.7 * band)))
write("fullmix_acoustic", play((32, line(1)), (24, strums(80)), (0, picked(12)), (73, picked(24))))
write("fullmix_quietpiano", play((0, picked(12) + held(-12, 50))))

# Spoken syllables: dry, close voices of different people.
for language in ("en", "it", "ru", "es"):
    files = sorted(glob.glob(V + language + "/syllab/*.ogg") or glob.glob(V + language + "/alpha/*.ogg"))[:32]
    write("vocal_" + language, lay([(i / 2, f, 1) for i, f in enumerate(files)], 16))
print(len(glob.glob(out + "/*.wav")), "loops")
