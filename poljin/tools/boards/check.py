#!/usr/bin/env python3
"""Plays every ready board with recorded guitar and says what is wrong with it. In numbers only: nothing here has ears.

    python3 tools/boards/check.py --render <build>/tests/poljin_render --di <folder of direct recordings> [names or files ...]
                                  [--jobs 2] [--level] [--takes] [--keep <folder>]

Each board says in a line of its own, which Poljin skips, what it is played with and compared to:

    # check: Lead high P3_10 [meant: tail, mono]

that is its group (whose median tone it is held against), its kind (whose loudness it has to share: clean, crunch, high,
ambient or bass), the recording, and the flags that are meant. The recording comes at -18 dBFS rms, as the input step sets it.
A bass is a guitar an octave down, at half the speed.

--takes also plays each board with the first 8 seconds of every recording in TEMPO, at -18 dBFS rms and 120 bpm, for the peaks alone. It
takes some minutes more. A board that somebody else plays harder than its own recording must not clip either.

--level writes the levels that bring each board to its kind's loudness, or lower where the peaks need it. Run it twice or three times, and with --takes, or
what was done for the peaks of other recordings is undone.

Flags: loud, soft   more than 1.5 LU from the middle of its kind
       peak         over -1 dBFS; with a quick knob at an end, over 0 dBFS
       takes        over -1 dBFS on one of the recordings (--takes)
       boomy, harsh, dull, thin   more than 8 dB from the median of its group, each less what the recording gives by itself
       mono         loses more than 2.5 dB when both sides are added
       tail         not silent (-60 dBFS) at the end of the tail
       cost         more than 12 % of a core, in processor time
       end          a quick knob's end moves the loudness by more than 7 LU, or the highs by more than 12 dB
       drive, bite  from end to end the quick Drive moves the loudness by more than 5 LU, or Bite by more than 4 LU
       chime        British Chime with Gain at 0.75 or more, also at the end of a quick knob: it clicks there
"""
import argparse, concurrent.futures, math, os, re, statistics, struct, subprocess, sys, tempfile
import numpy as np

RATE = 48000
HERE = os.path.dirname(os.path.abspath(__file__))
BOARDS = os.path.join(HERE, "..", "..", "content", "boards")
# LUFS. Clean sounds have the highest peaks, so everything stays low enough for them.
TARGET = {"clean": -19.0, "crunch": -18.0, "high": -18.0, "ambient": -19.0, "bass": -18.0}
STEADY = -5.5  # output_gain in dB, where a pedal can do the rest
TEMPO = {"P3_01": 142, "P3_02": 90, "P3_03": 86.5, "P3_04": 110, "P3_05": 76.5, "P3_06": 88.5, "P3_07": 85, "P3_08": 112, "P3_09": 90,
         "P3_10": 115.5, "P3_11": 90, "P3_12": 143.5}
QUICK = ["drive", "body", "bite", "motion", "space"]
LONG, LOOP = 5, 0.8  # seconds of a recording, and of the part of it in which each end of a quick knob is heard
FIRST = 8            # seconds of every recording, with --takes


def read(path):
    data, at = open(path, "rb").read(), 12
    kind = channels = 0
    while at + 8 <= len(data):
        name, size = data[at:at + 4], struct.unpack("<I", data[at + 4:at + 8])[0]
        if name == b"fmt ":
            kind, channels, rate = struct.unpack("<HHI", data[at + 8:at + 16])
            assert rate == RATE, path
        if name == b"data":
            x = np.frombuffer(data[at + 8:at + 8 + size - size % 4], "<f4")
            return x.reshape(-1, channels).T
        at += 8 + size + size % 2
    raise ValueError(path)


def write(path, x):
    raw = x.astype("<f4").tobytes()
    head = struct.pack("<4sI4s4sIHHIIHH4sI", b"RIFF", 36 + len(raw), b"WAVE", b"fmt ", 16, 3, 1, RATE, RATE * 4, 4, 32, b"data", len(raw))
    open(path, "wb").write(head + raw)


def db(power):
    return 10 * math.log10(max(float(power), 1e-20))


def weigh(x):
    """The K weighting of ITU-R BS.1770, by its two filters' response."""
    n = quick(x.shape[-1])
    z = np.exp(-2j * np.pi * np.fft.rfftfreq(n))
    first = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z * z) / (1 - 1.69065929318241 * z + 0.73248077421585 * z * z)
    second = (1 - 2 * z + z * z) / (1 - 1.99004745483398 * z + 0.99007225036621 * z * z)
    return np.fft.irfft(np.fft.rfft(x, n, axis=-1) * np.abs(first * second).astype(np.float32), n, axis=-1)[..., :x.shape[-1]]


def quick(n):
    """The next length that a Fourier transform is fast at."""
    return min(m * 2 ** k for m in (1, 3, 5, 9, 15) for k in range(26) if m * 2 ** k >= n)


def loudness(weighed):
    hop = RATE // 10
    n = weighed.shape[1] // hop
    tenth = (weighed[:, :n * hop].reshape(2, n, hop) ** 2).mean(2).sum(0)
    p = np.convolve(tenth, np.ones(4) / 4, "valid")
    p = p[p > 10 ** ((-70 + 0.691) / 10)]
    if len(p) == 0:
        return -99.0
    p = p[p > p.mean() / 10]
    return db(p.mean()) - 0.691


def tone(x):
    """Lows and highs against the middle, in dB."""
    n = quick(x.shape[1])
    f = np.fft.rfftfreq(n, 1 / RATE)
    p = (np.abs(np.fft.rfft(x, n, axis=1)) ** 2).sum(0)
    band = lambda a, b: p[(f >= a) & (f < b)].sum()
    middle = band(250, 1600)
    return db(band(40, 200) / middle), db(band(1600, 8000) / middle)


class Takes:
    """The loudest seconds of each recording, a loop of a short part of them, and what they sound like through nothing but the usual amp."""

    def __init__(self, o, out):
        self.o, self.folder, self.out, self.made = o, o.di, out, {}

    def get(self, name, bass):
        key = (name, bass)
        if key not in self.made:
            x = read(os.path.join(self.folder, name + ".wav"))[0].astype(float)
            if bass:  # half the speed; what is over the old top stays away
                n = len(x)
                x = np.fft.irfft(np.fft.rfft(x), 2 * n) * 2
            total = np.concatenate([[0], np.cumsum(x * x)])
            best = lambda seconds: max(range(0, len(x) - int(seconds * RATE), RATE // 10), key=lambda i: total[i + int(seconds * RATE)] - total[i])
            paths = []
            for seconds, times in ((LONG, 1), (LOOP, 11)):
                at = best(seconds)
                y = x[at:at + int(seconds * RATE)].copy()
                y *= 10 ** (-18 / 20) / math.sqrt((y * y).mean())
                fade = np.minimum(1, np.arange(len(y)) / 240)
                y *= fade * fade[::-1]
                paths.append(os.path.join(self.out, f"{name}{'-bass' if bass else ''}-{times}.wav"))
                write(paths[-1], np.tile(y, times))
            plain = os.path.join(self.out, "plain.wav")
            run([self.o.render, paths[0], plain, "board=|", "tail=0"] + (["amp_model=6", "cab_model=6"] if bass else []))
            # What everything else costs than the board: start, files and loudness
            least = min(run([self.o.render, paths[1], plain, "board=|", "tail=0.1", "amp_on=0", "cab_on=0"], timed=True) for _ in range(3))
            self.made[key] = paths[0], paths[1], tone(read(plain)), least
        return self.made[key]

    def every(self):
        """The start of each recording, as loud as the input step makes it."""
        if "every" not in self.made:
            self.made["every"] = []
            for name in TEMPO:
                x = read(os.path.join(self.folder, name + ".wav"))[0][:FIRST * RATE].astype(float)
                path = os.path.join(self.out, name + "-first.wav")
                write(path, x * 10 ** (-18 / 20) / math.sqrt((x * x).mean()))
                self.made["every"].append((name, path))
        return self.made["every"]


class Board:
    def __init__(self, path):
        self.path = path
        self.text = open(path, encoding="utf-8").read()
        self.set = dict(re.findall(r"^([\w]+) *= *(.*?) *(?:#.*)?$", self.text, re.M))
        found = re.search(r"^# check: (\w+) (\w+) (\w+)(?: meant: (.*))?$", self.text, re.M)
        if not found:
            sys.exit(f"{path} has no line '# check: <group> <kind> <recording>'")
        self.group, self.kind, self.take = found[1], found[2], found[3]
        self.meant = [m.strip() for m in (found[4] or "").split(",") if m.strip()]
        self.name = self.set["name"]
        self.dirty = self.kind in ("crunch", "high")
        self.flags = []

    def value(self, key, default):
        return float(self.set.get(key, default))


def run(args, timed=False):
    """What it said, or how many seconds of a processor it took."""
    process = subprocess.Popen([str(a) for a in args], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    said = process.stdout.read()
    _, status, used = os.wait4(process.pid, 0)
    process.returncode = os.waitstatus_to_exitcode(status)
    if process.returncode:
        raise RuntimeError(said)
    return used.ru_utime + used.ru_stime if timed else said


def check(b, takes, o):
    whole, loop, plain, least = takes.get(b.take, b.kind == "bass")
    bpm = TEMPO.get(b.take, 100) / (2 if b.kind == "bass" else 1)
    out = os.path.join(o.keep or takes.out, os.path.basename(b.path)[:-6])
    tail = 7 if b.kind == "ambient" else 3.5
    run([o.render, whole, out + ".wav", f"file={b.path}", f"bpm={bpm}", f"tail={tail}", "block=512"])
    y = read(out + ".wav")
    n = LONG * RATE
    b.lufs = loudness(weigh(y[:, :n]))
    b.peak = 20 * math.log10(np.abs(y).max() + 1e-9)
    b.low, b.high = (a - p for a, p in zip(tone(y[:, :n]), plain))
    b.mono = db(((y[0] + y[1]) ** 2).mean() / 4) - db((y ** 2).mean())
    b.tail = db((y[:, -RATE // 2:] ** 2).mean())

    b.most = (-99.0, "")
    for name, path in takes.every() if o.takes else []:
        run([o.render, path, out + "-take.wav", f"file={b.path}", "tail=0.1", "block=512"])
        b.most = max(b.most, (20 * math.log10(np.abs(read(out + "-take.wav")).max() + 1e-9), name))
        os.remove(out + "-take.wav")

    # One long take in which the quick knobs go to their ends, one after the other. It is held against the same take with nothing turned,
    # stretch by stretch, or a tremolo that stands elsewhere in its swing would count as what the knob does.
    steps, at = [], LOOP
    for q in QUICK:
        for end in (0, 1):
            steps.append(f"at={at:.3f}:quick_{q}={end}")
            at += LOOP
        steps.append(f"at={at:.3f}:quick_{q}=0.5")
    common = [f"file={b.path}", f"bpm={bpm}", "block=512"]
    run([o.render, loop, out + "-rest.wav", "tail=0.1"] + common)
    still = read(out + "-rest.wav")
    common += steps
    b.cost = 100 * (run([o.render, loop, out + "-ends.wav", "tail=0.1"] + common, timed=True) - least) / (11 * LOOP + 0.1)
    if b.cost > 11:  # it is slower when somebody else is at work on the same machine, so ask again, and without turning any knob
        b.cost = min(float(run([o.render, "--cost", whole, f"file={b.path}", f"bpm={bpm}", "block=512", "tail=0"]).split()[0]) for _ in range(4))
    y = read(out + "-ends.wav")
    k, kStill = weigh(y), weigh(still)
    part = lambda s, i: s[:, int((i * LOOP + 0.25) * RATE):int((i + 1) * LOOP * RATE)]
    b.ends, b.endPeak = {}, 20 * math.log10(np.abs(y).max() + 1e-9)
    for i in range(10):
        rest = db((part(kStill, i + 1) ** 2).mean()), tone(part(still, i + 1))[1]
        s = part(k, i + 1)
        b.ends[f"{QUICK[i // 2]} {'+' if i % 2 else '-'}"] = (db((s ** 2).mean()) - rest[0], tone(part(y, i + 1))[1] - rest[1])
    if not o.keep:
        os.remove(out + ".wav")
        os.remove(out + "-rest.wav")
        os.remove(out + "-ends.wav")
    return b


def judge(boards):
    for b in boards:
        kind = statistics.median([x.lufs for x in boards if x.kind == b.kind])
        # A melody has no lows for an amp to bring out, so like is held against like, as far as there are enough of them.
        near = [x for x in boards if x.group == b.group and x.dirty == b.dirty and x.take == b.take]
        for wider in ([x for x in boards if x.dirty == b.dirty and x.take == b.take], [x for x in boards if x.group == b.group]):
            if len(near) < 4:
                near = wider
        low, high = (statistics.median([getattr(x, k) for x in near]) for k in ("low", "high"))
        b.off = b.lufs - kind
        b.tone = b.low - low, b.high - high
        gain = b.value("amp_gain", 0.5)
        usual = "drive: amp_gain " + ("+0.15" if re.search("pakkanen|ahjo|halla", b.set["board"]) else "+0.25")  # Quick.cpp
        most = gain + sum(float(a) for a in re.findall(r"amp_gain ([+-][\d.]+)", b.set.get("quick", usual))[:1])
        b.range = {q: max(0, b.ends[f"{q} -"][0], b.ends[f"{q} +"][0]) - min(0, b.ends[f"{q} -"][0], b.ends[f"{q} +"][0]) for q in QUICK}
        worst = max(b.ends.values(), key=lambda e: abs(e[0]))[0]
        for flag, when in (("loud", b.off > 1.5), ("soft", b.off < -1.5), ("peak", b.peak > -1 or b.endPeak > 0), ("takes", b.most[0] > -1), ("boomy", b.tone[0] > 8), ("thin", b.tone[0] < -8),
                           ("harsh", b.tone[1] > 8), ("dull", b.tone[1] < -8), ("mono", b.mono < -2.5), ("tail", b.tail > -60), ("cost", b.cost > 12),
                           ("end", abs(worst) > 7 or any(abs(e[1]) > 12 for e in b.ends.values())),
                           ("drive", b.range["drive"] > 5), ("bite", b.range["bite"] > 4),
                           ("chime", b.set.get("amp_model") == "1" and most >= 0.7501)):
            if when:
                b.flags.append(f"({flag})" if flag in b.meant else flag)


LEVELLED = ("pakkanen", "ahjo", "halla", "paine", "isku", "napa", "kide")  # pedals with a level knob


def level(b):
    """Loud as its kind, but with room for the peaks. `output_gain` moves at once when a board is loaded, while the pedals of the board
    before still fade away, so it stays about the same on all boards, and a pedal's own level does the work where the amp lets it."""
    by = min(TARGET[b.kind] - b.lufs, -1.3 - b.peak, -0.3 - b.endPeak)
    most = -1.1 - b.most[0]  # an amp evens out the peaks of what comes in loud, so less into it would cost more loudness than less behind it
    before, after = ([p for p in side.split() if p.split(".")[0] in LEVELLED] for side in b.set["board"].split("|"))
    loudnessOnly = b.set.get("amp_model", "0") in ("0", "6")  # the clean and the bass amp: what comes in louder goes out louder
    pedal = after[-1] if after else before[-1] if before and loudnessOnly else None
    if most < by:
        by, pedal = most, None
    lines = b.text.rstrip("\n").split("\n")

    def put(key, value, usual):
        at = [i for i, l in enumerate(lines) if re.match(key + r"\b", l)]
        near = [i for i, l in enumerate(lines) if l.startswith(key.rsplit("_", 1)[0])] if key.startswith("ped_") else [i - 1 for i, l in enumerate(lines) if re.match(r"(amp|cab|ped)_\w+ *=", l)][:1]
        for i in at:
            del lines[i]
        if value != usual:
            lines.insert(at[0] if at else near[-1] + 1 if near else len(lines), f"{key} = {value:g}")

    out = b.value("output_gain", 0)
    if pedal:
        by += out - STEADY
        key = "ped_" + pedal.replace(".", "_") + "_level"
        was = b.value(key, 0.5)
        to = round(min(0.95, max(0.05, was + by / 24)), 3)
        by -= 24 * (to - was)
        out = STEADY
        put(key, to, 0.5)
        if abs(by) < 0.1:
            by = 0
    put("output_gain", round(out + by, 1), 0)
    open(b.path, "w", encoding="utf-8").write("\n".join(lines) + "\n")


def unused(boards):
    """Pedals, modes, amps and cabinets that stand on no board, though the window offers them."""
    source = lambda name: open(os.path.join(HERE, "..", "..", "src", name), encoding="utf-8").read()
    missing = []
    for m in re.finditer(r'\{ PedalType::\w+, "(\w+)",.*?(?=\{ PedalType::|\} \};)', source("engine/Pedals.cpp"), re.S):
        on = [(b, copy) for b in boards for copy in "12" if f"{m[1]}.{copy}" in b.set["board"].split()]
        if not on:
            missing.append(m[1])
        for menu, places in re.findall(r'\{ "(mode|voice)", "\w+", \{([^}]*)\}', m[0]):
            used = {int(b.value(f"ped_{m[1]}_{copy}_{menu}", 0)) for b, copy in on}
            missing += [f"{m[1]} {name}" for i, name in enumerate(re.findall(r'"([^"]+)"', places)) if i not in used]
    for key, usual, name in (("amp_model", 0, "drive/Amps.cpp"), ("cab_model", 1, "cabinet/Cabinets.cpp")):
        used = {int(b.value(key, usual)) for b in boards}
        missing += [n for i, (n, ready) in enumerate(re.findall(r'\{ "([^"]+)", (true|false) \}', source(name))) if ready == "true" and i not in used and n != "Own cabinet"]
    return missing


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--render", required=True)
    p.add_argument("--di", required=True)
    p.add_argument("--jobs", type=int, default=2)
    p.add_argument("--level", action="store_true")
    p.add_argument("--takes", action="store_true", help="the peaks on every recording too")
    p.add_argument("--keep", help="a folder for what was played")
    p.add_argument("--ends", action="store_true", help="what each end of each quick knob does: loudness and highs, in dB")
    p.add_argument("only", nargs="*")
    o = p.parse_args()
    boards = [Board(os.path.join(BOARDS, f)) for f in sorted(os.listdir(BOARDS)) if f.endswith(".board")]
    if o.only:
        boards = [b for b in boards if b.name in o.only or os.path.abspath(b.path) in map(os.path.abspath, o.only)]
    with tempfile.TemporaryDirectory() as out, concurrent.futures.ThreadPoolExecutor(o.jobs) as pool:
        takes = Takes(o, out)
        for b in boards:
            takes.get(b.take, b.kind == "bass")
        if o.takes:
            takes.every()
        list(pool.map(lambda b: check(b, takes, o), boards))
    judge(boards)
    boards.sort(key=lambda b: (b.group, b.name))
    print(f"{'group':8} {'name':22} {'kind':8} {'LUFS':>6} {'off':>5} {'peak':>5} {'ends':>5} {'lows':>5} {'highs':>5} {'mono':>5} {'tail':>5} {'cost':>5}  drive  bite  farthest end       flags")
    for b in boards:
        far = max(b.ends, key=lambda e: abs(b.ends[e][0]))
        print(f"{b.group:8} {b.name:22} {b.kind:8} {b.lufs:6.1f} {b.off:+5.1f} {b.peak:5.1f} {b.endPeak:5.1f} {b.tone[0]:+5.1f} {b.tone[1]:+5.1f} {b.mono:5.1f} {b.tail:5.0f} "
              f"{b.cost:5.1f}  {b.range['drive']:5.1f} {b.range['bite']:5.1f}  {far:9} {b.ends[far][0]:+5.1f}    {' '.join(b.flags)}")
        if o.takes:
            print(f"         highest on any recording {b.most[0]:.1f} dBFS, on {b.most[1]}")
        if o.ends:
            print("         " + "  ".join(f"{e} {v[0]:+.1f}/{v[1]:+.1f}" for e, v in b.ends.items()))
    bad = [b for b in boards if any(not f.startswith("(") for f in b.flags)]
    print("Farthest from end to end, LU: " + ", ".join(f"{q} {max(b.range[q] for b in boards):.1f}" for q in QUICK))
    print(f"\n{len(boards)} boards, {len(bad)} with flags that nobody meant")
    if not o.only:
        print("On no board:", ", ".join(unused(boards)) or "nothing that is offered")
    if o.level:
        for b in boards:
            level(b)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
