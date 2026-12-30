"""The mode Green of Pakkanen: the overdrive of the late seventies from its published schematic. The transistor buffers at both
ends are left out, but for the coupling capacitors behind and in front of them. V, A, ohm, F here."""
import math

def build(drive=0.2, tone=0.5, tight=0.6):
    corner = 400 * (1060 / 400) ** tight
    leg = 1 / (2 * math.pi * 4700 * corner)   # 47 nF at 720 Hz, as in the drawing
    return f"""
.model D1N4148 D(IS=2.52n RS=.568 N=1.752 CJO=4p M=.4 TT=20n)
CI in p1 1u
RI p1 0 10k
E1 o1 0 p1 m1 1e6
RL m1 leg 4.7k
CL leg 0 {leg}
RF o1 m1 {51e3 + 500e3 * drive}
CF o1 m1 51p
D1 o1 m1 D1N4148
D2 m1 o1 D1N4148
R1 o1 p2 1k
C1 p2 0 0.22u
R2 p2 0 10k
RA p2 w {max(1, 20e3 * tone)}
RB w m2 {max(1, 20e3 * (1 - tone))}
R3 w z 220
C3 z 0 0.22u
E2 o2 0 p2 m2 1e6
R4 o2 m2 1k
CO o2 out 1u
RO out 0 100k
"""
