"""The modes of Pakkanen, Ahjo and Halla as ngspice netlists, after the published drawings of each type of circuit, written
without the C++ in mind: what is left out is said beside it. V, A, ohm, F here. Knobs from 0 to 1 in the order of each
pedal's row. Used by make_reference.py."""
import math

DIODES = """
.model DSI D(IS=2.52n RS=.568 N=1.752 CJO=4p M=.4 TT=20n)
.model DGE D(IS=2.6u RS=6.5 N=1.6 CJO=1p)
.model DIDEAL D(IS=1n N=0.05)
"""

def opamp(name, p, m, o, low=-1e3, high=1e3, slew=100e6, pair=0.32):
    """An input pair that charges one capacitor of 1 F: far quicker than any real one (50 MHz) unless it is told otherwise.
    Its output can't leave the rails."""
    return f"""BU{name}I 0 v{name} I={slew:.6g}*tanh((V({p})-V({m}))/{pair:.6g})
CU{name} v{name} 0 1
RU{name} v{name} 0 1MEG
BU{name}H v{name} 0 I=1e10*max(0,V(v{name})-{high})
BU{name}L 0 v{name} I=1e10*max(0,{low}-V(v{name}))
EU{name}O {o} 0 v{name} 0 1
"""

def taper(x):
    k = 2 * math.log(1 / 0.12 - 1)
    return (math.exp(k * x) - 1) / (math.exp(k) - 1)

def boost(drive=.2, tone=.5, tight=.6):
    c = 1 / (2 * math.pi * 1e6 * 15 * 20 ** tight)
    return DIODES + f"""
CI in p {c}
RI p 0 1MEG
{opamp('1', 'p', 'm', 'o', -4.2, 4.2)}RF o m 56k
CF o m 47p
RL m 0 {2.7e3 * (502.7 / 2.7) ** (1 - drive)}
RT m t {330e3 * (12 / 330) ** tone}
CT t 0 4.7n
CO o x 15u
RO x out 470
RP out 0 10k
"""

def gold(drive=.2, tone=.5, tight=.6):
    """Values compared with the parts list of a published clone (a builders' site) and a circuit analysis on the web:
    422 k, 390 pF, 15 k, 2 k, 82 nF, 1 uF and 1 k, 47 k, 392 k, 820 pF, 1.8 k, 4.7 k, 100 k, 3.9 nF, 4.7 uF and 560 ohm agree.
    The buffer in front is left out, and the clean way is made simpler: two branches in the place of three."""
    turn = .02 + .98 * drive
    clean = 1 - .8 * drive
    tone = 1 - (1 - tone) ** 2.3219  # the pot stands at .8 in the middle of the knob, see Gold.h
    return DIODES + f"""
CI in x 100n
RI x 0 100k
EP p 0 x 0 {turn}
{opamp('1', 'p', 'm', 'o', -4.3, 4.3)}RF o m 422k
CF o m 390p
R1 m 0 15k
R2 m l 2k
CL l 0 {82e-9 * 2.65 ** (.6 - tight)}
CD o d1 1u
RD d1 d 1k
D1 d 0 DGE
D2 0 d DGE
RS d s 47k
EC c 0 x 0 {clean}
RC1 c s 68k
CC c c1 27n
RC2 c1 s 27k
{opamp('2', '0', 's', 'a')}RA a s 392k
CA a s 820p
R3 a n 100k
R4 b n 100k
R5 a h {1.8e3 + 10e3 * (1 - tone)}
R6 b h {4.7e3 + 10e3 * tone}
CT h n 3.9n
{opamp('3', '0', 'n', 'b')}CO b y 4.7u
RO y out 560
RP out 0 100k
"""

def blues(drive=.2, tone=.5, tight=.6):
    """OPEN: these are not the published values. Around the amplifiers stand 1.5 k, 150 nF, 22 k, 47 pF and 2.2 k, 1 uF, 33 k, 100 pF,
    and between them a fixed tone stack: see src/drive/Blues.h, which says where they are from and why they aren't here yet.
    Each amplifier of three transistors is one with rails that are not alike. A follower in front of the tone control."""
    return DIODES + f"""
CI in p 47n
RI p 0 1MEG
{opamp('1', 'p', 'm', 'o', -4.4, 2.6)}RF o m {4.7e3 + 250e3 * drive}
CF o m 47p
R1 m l 3.3k
CL l 0 {47e-9 * 8 ** (.6 - tight)}
CC o q 47n
R2 q p2 15k
C2 q p2 10n
R3 p2 0 10k
{opamp('2', 'p2', 'm2', 'o2', -2.9, 4.2)}RF2 o2 m2 {10e3 + 250e3 * drive}
CF2 o2 m2 100p
R4 m2 l2 10k
CL2 l2 0 220n
CD o2 d1 1u
RD d1 d 2.2k
D1 d da DSI
D2 da 0 DSI
D3 0 d DSI
RL d 0 100k
EF f 0 d 0 1
RT f t {1e3 + 20e3 * (1 - tone)}
CT t 0 10n
EG g 0 t 0 1
CO g out 1u
RO out 0 100k
"""

def rodent(gain=.6, low=.5, mid=.5, high=.5):
    """Every value agrees with a published circuit analysis on the web, which has the slew rate from the maker's data sheet.
    A slow op-amp: 0.3 V/us and 0.9 MHz. A follower behind the tone control."""
    return DIODES + f"""
CI in p0 22n
RI p0 0 1MEG
RH p0 p 1k
CH p 0 1n
{opamp('1', 'p', 'm', 'o', -4.3, 4.3, 0.3e6, 0.051704)}RF o m {100 + 1e5 * taper(gain)}
CF o m 100p
R1 m l1 47
C1 l1 0 2.2u
R2 m l2 560
C2 l2 0 4.7u
CD o d1 4.7u
RD d1 d 1k
D1 d 0 DSI
D2 0 d DSI
RT d t {1.5e3 + 100e3 * (1 - high) ** 3}
CT t 0 3.3n
EG g 0 t 0 1
CO g out 1u
RO out 0 100k
"""

TRANSISTORS = """
.model QGE NPN(IS=2u BF=90 BR=8 RB=50)
.model QSI NPN(IS=5.911f BF=600 RB=100 CJE=8p CJC=3p TF=.4n)
"""

def round_(fuzz=.7, tear=.4, body=.5, tone=.5):
    """Every value agrees with a published circuit analysis on the web. Its transistors have a gain of 85 and 120, here both 90.
    With the poles of the battery turned round, which changes nothing but the sign. The transistors have no capacitances."""
    return TRANSISTORS + f"""
VCC cc 0 9
RS in a 10k
CI a b1 2.2u
RF b1 e2 {100e3 * 8 ** (tear - .4)}
Q1 c1 b1 0 QGE
RC1 cc c1 33k
Q2 c2 c1 e2 QGE
RC2 cc x 470
RC3 x c2 8.2k
RP1 e2 w {max(1e-2, 1e3 * (1 - fuzz))}
RP2 w 0 {max(1, 1e3 * fuzz)}
CE w 0 20u
CO x out 10n
RO out 0 500k
"""

def wall(fuzz=.7, tear=.4, body=.5, tone=.5):
    """Compared with a published history of its versions and an analysis of the third one, on the web: 39 k, 470 k, 100 k, 10 k,
    1 uF, 10 nF, 4 nF and 22 k agree; 500 pF, 100 ohm and 2.2 k are those of the maker's drawing of October 1975 (the pedals had
    470 or 560 pF, and 3.3 k was usual). 430 k was not found.
    The volume pot behind it is only its 100 k. The transistors have no Early effect."""
    turn, ground = .01 + .99 * fuzz, 100e3 * .2 ** (tear - .4)
    clip = lambda n, a, c: f"""
RIN{n} {a} b{n} 10k
RG{n} b{n} 0 {ground}
RF{n} c{n} b{n} 470k
CF{n} c{n} b{n} 500p
CD{n} c{n} d{n} 1u
DA{n} d{n} b{n} DSI
DB{n} b{n} d{n} DSI
Q{n} c{n} b{n} e{n} QSI
RC{n} cc c{n} 10k
RE{n} e{n} 0 100
"""
    return TRANSISTORS + DIODES + f"""
VCC cc 0 9
C1 in a1 100n
R1 a1 b1 39k
RG1 b1 0 100k
RF1 c1 b1 470k
CF1 c1 b1 500p
Q1 c1 b1 e1 QSI
RC1 cc c1 10k
RE1 e1 0 100
CO1 c1 s1 1u
RP1 s1 s2 {max(1, 1e5 * (1 - turn))}
RP2 s2 0 {1e5 * turn}
C2 s2 a2 100n
{clip(2, 'a2', 'c2')}C3 c2 a3 100n
{clip(3, 'a3', 'c3')}RT1 c3 ta 39k
CT1 ta 0 10n
CT2 c3 tb 4n
RT2 tb 0 22k
RT3 ta w {10 + 1e5 * tone}
RT4 tb w {10 + 1e5 * (1 - tone)}
C4 w b4 100n
RB4 cc b4 430k
RG4 b4 0 100k
Q4 c4 b4 e4 QSI
RC4 cc c4 10k
RE4 e4 0 2.2k
CO4 c4 out 100n
RO out 0 100k
"""

def octave(fuzz=.7, tear=.4, body=.5, tone=.5):
    """A transformer without losses that passes up to 13 kHz: 1 k and 12 nF stand for its leakage. The diodes' own resistance is in the 2.2 k behind them. Followers around them."""
    return f"""
.model DGO D(IS=2.6u N=1.6)
CI in p 100n
RI p 0 1MEG
{opamp('1', 'p', 'm', 'o', -4.2, 4.2)}RF o m 470k
CF o m 100p
R1 m l {1e3 * 100 ** (1 - fuzz)}
CL l 0 1u
CT o t 1u
RT t 0 100k
ELK lt 0 t 0 1
RLK lt lk 1k
CLK lk 0 12n
EA a 0 lk 0 1
EB b 0 0 lk 1
DA a c DGO
DB b c DGO
RC c d 2.2k
RL d k 22k
VK k 0 {1.2 * tear ** 2}
EF f 0 d 0 1
CO f out 1u
RO out 0 100k
"""

def box(gain=.6, low=.5, mid=.5, high=.5):
    """Compared with the parts list of a published clone: 22 nF, 1 M, 2.2 k, 18 k, the 1 M pot, 220 pF, 10 k, 1 uF, 33 k, 10 nF,
    68 nF, MOSFETs and germanium agree. 68 nF is also in two others (aionfx.com, titan_documentation.pdf, and pcbguitarmania.com, TOC-2v1).
    The MOSFETs without capacitances, their body diodes drawn beside them. The second amplifier is a plain gain of 1."""
    return f"""
.model MN NMOS(LEVEL=1 VTO=2 KP=.1 IS=1e-20)
.model DB D(IS=1p N=1.1)
.model DGO D(IS=2.6u RS=6.5 N=1.6)
CI in p 22n
RI p 0 1MEG
{opamp('1', 'p', 'm', 'o', -4.2, 4.2)}RF o m {18e3 + 1e6 * taper(gain)}
CF o m 220p
R1 m l 2.2k
CL l 0 68n
CD o d1 1u
RD d1 d 10k
RL d 0 100k
M1 d d x x MN W=1u L=1u
DB1 x d DB
M2 y y x x MN W=1u L=1u
DB2 x y DB
DG1 0 y DGO
DG2 y 0 DBY
* DG2 is a way for one half of the wave past the germanium. It must hold back the other half, or that shorts it.
.model DBY D(IS=1n N=.02)
RX x 0 1G
EF f 0 d 0 1
RT f t {1e3 + 33e3 * (1 - high) ** 2}
CT t 0 10n
EG g 0 t 0 1
CO g out 1u
RO out 0 100k
"""

# circuit, its knobs' defaults, the one that drives
PEDALS = {
    "gold": (gold, dict(drive=.2, tone=.5, tight=.6), "drive"),
    "blues": (blues, dict(drive=.2, tone=.5, tight=.6), "drive"),
    "boost": (boost, dict(drive=.2, tone=.5, tight=.6), "drive"),
    "rodent": (rodent, dict(gain=.6, low=.5, mid=.5, high=.5), "gain"),
    "round": (round_, dict(fuzz=.7, tear=.4, body=.5, tone=.5), "fuzz"),
    "wall": (wall, dict(fuzz=.7, tear=.4, body=.5, tone=.5), "fuzz"),
    "octave": (octave, dict(fuzz=.7, tear=.4, body=.5, tone=.5), "fuzz"),
    "box": (box, dict(gain=.6, low=.5, mid=.5, high=.5), "gain"),
}
