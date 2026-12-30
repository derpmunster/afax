"""Runs ngspice and reads what it writes."""
import os, subprocess, tempfile
import numpy as np

def run(netlist, control, columns):
    with tempfile.TemporaryDirectory() as d:
        out = os.path.join(d, "out")
        with open(os.path.join(d, "n.cir"), "w") as f:
            f.write("* reference\n" + netlist + "\n.options reltol=1e-5 abstol=1e-12 vntol=1e-8 method=trap\n.control\nset wr_singlescale\n"
                    + control.replace("OUT", out) + "\nquit\n.endc\n.end\n")
        p = subprocess.run(["ngspice", "-b", os.path.join(d, "n.cir")], capture_output=True, text=True, timeout=300)
        if not os.path.exists(out): raise RuntimeError(p.stdout[-3000:] + p.stderr[-3000:])
        return np.loadtxt(out, usecols=range(columns))

def harmonics(t, y, f, count=7):
    """Levels of 1 to `count` in volts, from whole periods at the end."""
    periods = int(np.floor((t[-1] - t[0]) * f + 1e-6))
    grid = t[-1] - periods / f + np.arange(8192 * 4) * periods / f / (8192 * 4)
    y = np.interp(grid, t, y)
    s = np.abs(np.fft.rfft(y - y.mean())) * 2 / len(y)
    return [float(s[k * periods]) for k in range(1, count + 1)]
