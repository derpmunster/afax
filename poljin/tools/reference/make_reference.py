"""python3 tools/reference/make_reference.py [amps|green|gold|blues|... ...], or some amps alone: chime lead
Runs the circuits in ngspice (some minutes) and writes tests' data beside this file: ReferenceAmps.h, ReferenceGreen.h, and
for the other modes of pedals Reference<Name>.h each."""
import os, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from spice import run, harmonics

HERE = os.path.dirname(os.path.abspath(__file__))
HZ = [80, 110, 150, 200, 280, 400, 560, 800, 1000, 1400, 2000, 2800, 4000, 5000, 6300, 8000]
DRIVES = [0.1, 0.3, 0.5, 0.7, 1.0]

def response(netlist, nodes):
    """dB from the input's volts, at HZ."""
    out = run(netlist + "\nVIN in 0 DC 0 AC 1\n", "ac dec 60 60 10000\nwrdata OUT " + " ".join(f"vdb({n})" for n in nodes), 1 + len(nodes))
    return [np.interp(np.log(HZ), np.log(out[:, 0]), out[:, 1 + i]) for i in range(len(nodes))]

def tone(netlist, nodes, f, volts, settle):
    """Volts of harmonics 1 to 7 of each node."""
    end = settle + max(4, round(0.01 * f)) / f
    step = min(2e-6, 1 / f / 1000)
    out = run(netlist + f"\nVIN in 0 DC 0 SIN(0 {volts} {f})\n", f"tran {step} {end} {end - max(4, round(0.01 * f)) / f} {step}\nwrdata OUT " + " ".join(f"v({n})" for n in nodes), 1 + len(nodes))
    return [harmonics(out[:, 0], out[:, 1 + i], f) for i in range(len(nodes))]

def numbers(x): return "{ " + ", ".join(f"{v:.5g}" for v in x) + " }"

def amps(only=None):
    """With `only`, the other amps' numbers stay as they are in the file."""
    import re
    from amps import AMPS
    path = os.path.join(HERE, "ReferenceAmps.h")
    old = [t.split("};")[0] for t in open(path).read().split("[] {\n")[1:]] if only else ["", ""]
    kept = [{p: [r for r in re.findall(r"    \{ \d+, \{.*?\} \},\n", t, re.S) if r.startswith(f"    {{ {p},")] for p in range(len(AMPS))} for t in old]
    order = ["gain", "bass", "middle", "treble", "presence", "master", "sag"]
    responses, tones = [], []
    with ThreadPoolExecutor(2) as pool:
        for place, (name, build) in enumerate(AMPS.items()):
            if only and name not in only: continue
            knobs = [dict(gain=g) for g in DRIVES]
            knobs += [{k: v} for k in ["bass", "middle", "treble", "presence"] for v in (0.0, 1.0)] + [dict(master=0.25), dict(master=1.0)]
            for k in knobs:
                responses.append((place, k, pool.submit(response, build(**k), ["pg", "jack"])))
            for f, volts in ((220, 0.3), (1000, 0.3)):
                for k in [dict(gain=g) for g in DRIVES] + [dict(master=1.0)]:
                    tones.append((place, k, f, volts, pool.submit(tone, build(**k), ["pg", "jack"], f, volts, 0.25)))
        rows = [{p: [] for p in range(len(AMPS))} for _ in range(2)]
        row = lambda k: numbers([k.get(o, 0.5) for o in order])
        for place, k, job in responses:
            a, b = job.result()
            rows[0][place].append(f"    {{ {place}, {row(k)},\n      {numbers(a)},\n      {numbers(b)} }},\n")
        for place, k, f, volts, job in tones:
            a, b = job.result()
            rows[1][place].append(f"    {{ {place}, {row(k)}, {f}, {volts},\n      {numbers(a)},\n      {numbers(b)} }},\n")
        with open(path, "w") as out:
            out.write("// Written by make_reference.py from ngspice. Don't edit.\n#pragma once\n#include \"Reference.h\"\n\nnamespace reference {\n\n")
            for part, (kind, name) in enumerate((("AmpResponse", "kAmpResponses"), ("AmpTone", "kAmpTones"))):
                out.write(f"inline constexpr {kind} {name}[] {{\n")
                for p in range(len(AMPS)): out.write("".join(rows[part][p] or kept[part][p]))
                if part == 0: out.write("};\n\n")
            out.write("};\n\n} // namespace reference\n")

def green():
    from green import build
    order = {"drive": 0.2, "tone": 0.5, "tight": 0.6}
    row = lambda k: numbers([k.get(o, d) for o, d in order.items()])
    with ThreadPoolExecutor(2) as pool:
        knobs = [dict(drive=d) for d in DRIVES] + [{k: v} for k in ["tone", "tight"] for v in (0.0, 1.0)]
        responses = [(k, pool.submit(response, build(**k), ["out"])) for k in knobs]
        tones = [(k, f, volts, pool.submit(tone, build(**k), ["out"], f, volts, 0.5))
                 for f, volts in ((220, 0.3), (1000, 0.3), (1000, 0.03)) for k in [dict(drive=d) for d in DRIVES]]
        with open(os.path.join(HERE, "ReferenceGreen.h"), "w") as out:
            out.write("// Written by make_reference.py from ngspice. Don't edit.\n#pragma once\n#include \"Reference.h\"\n\nnamespace reference {\n\n")
            out.write("inline constexpr GreenResponse kGreenResponses[] {\n")
            for k, job in responses: out.write(f"    {{ {row(k)}, {numbers(job.result()[0])} }},\n")
            out.write("};\n\ninline constexpr GreenTone kGreenTones[] {\n")
            for k, f, volts, job in tones: out.write(f"    {{ {row(k)}, {f}, {volts}, {numbers(job.result()[0])} }},\n")
            out.write("};\n\n} // namespace reference\n")

def pedal(name):
    from pedals import PEDALS
    build, defaults, drives = PEDALS[name]
    row = lambda k: numbers([k.get(o, d) for o, d in defaults.items()] + [0] * (4 - len(defaults)))
    others = [o for o in defaults if o != drives and build(**{o: 0.0}) != build(**{o: 1.0})]
    with ThreadPoolExecutor(3) as pool:
        knobs = [{drives: d} for d in DRIVES] + [{k: v} for k in others for v in (0.0, 1.0)]
        responses = [(k, pool.submit(response, build(**k), ["out"])) for k in knobs if name != "octave"]
        notes = [(k, f, volts) for f, volts in ((220, 0.3), (1000, 0.3), (1000, 0.03)) for k in knobs[:len(DRIVES)]]
        if name == "octave":
            # A rectifier gives nothing at all for a very soft sound. In the place of a response: notes from low to high.
            notes += [(dict(fuzz=0.0), f, 0.1) for f in (80, 400, 2000, 4000)] + [({k: v}, 220, 0.03) for k in others for v in (0.0, 1.0)]
        tones = [(k, f, volts, pool.submit(tone, build(**k), ["out"], f, volts, 0.5)) for k, f, volts in notes]
        title = "".join(p.capitalize() for p in name.split("_"))
        with open(os.path.join(HERE, f"Reference{title}.h"), "w") as out:
            out.write("// Written by make_reference.py from ngspice. Don't edit.\n#pragma once\n#include \"Reference.h\"\n\nnamespace reference {\n\n")
            if responses:
                out.write(f"inline constexpr PedalResponse k{title}Responses[] {{\n")
                for k, job in responses: out.write(f"    {{ {row(k)}, {numbers(job.result()[0])} }},\n")
                out.write("};\n\n")
            out.write(f"inline constexpr PedalTone k{title}Tones[] {{\n")
            for k, f, volts, job in tones: out.write(f"    {{ {row(k)}, {f}, {volts}, {numbers(job.result()[0])} }},\n")
            out.write("};\n\n} // namespace reference\n")

if __name__ == "__main__":
    from pedals import PEDALS
    from amps import AMPS
    some = [a for a in sys.argv[1:] if a in AMPS]
    if some: amps(some)
    for what in [a for a in sys.argv[1:] if a not in AMPS] or ([] if some else ["amps", "green", *PEDALS]):
        if what in PEDALS: pedal(what)
        else: globals()[what]()
