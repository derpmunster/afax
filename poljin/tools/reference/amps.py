"""The two amps as ngspice netlists, written from the published drawings without looking at the C++.
Tubes: Koren's equations and numbers (1996); 12AX7, 6L6 and 6550 compared with the table in his article. Volts, amperes, ohms. Used by make_reference.py."""

TUBES = """
.subckt T12AX7 p g k
E1 7 0 VALUE={V(p,k)/600*LOG(1+EXP(600*(1/100+V(g,k)/SQRT(300+V(p,k)*V(p,k)))))}
R1 7 0 1G
G1 p k VALUE={2*PWR(V(7),1.4)/1060}
CGP g p 2.4p
CGK g k 2.3p
CPK p k 0.9p
D3 5 k DX
R2 g 5 2000
.ends
.subckt T12AT7 p g k
E1 7 0 VALUE={V(p,k)/300*LOG(1+EXP(300*(1/60+V(g,k)/SQRT(300+V(p,k)*V(p,k)))))}
R1 7 0 1G
G1 p k VALUE={2*PWR(V(7),1.35)/460}
CGP g p 1.5p
CGK g k 2.2p
CPK p k 1p
D3 5 k DX
R2 g 5 2000
.ends
.model DX D(IS=1N RS=1 N=1)
"""

def pentode(name, mu, ex, kg1, kg2, kp, kvb):
    return f"""
.subckt {name} p s g k
E1 7 0 VALUE={{V(s,k)/{kp}*LOG(1+EXP(MIN(100,{kp}*(1/{mu}+V(g,k)/V(s,k)))))}}
R1 7 0 1G
G1 p k VALUE={{2*PWR(V(7),{ex})/{kg1}*ATAN(V(p,k)/{kvb})}}
G2 s k VALUE={{PWR(MAX(0,V(s,k)/{mu}+V(g,k)),{ex})/{kg2}}}
CGK g k 14p
CGP g p 1p
D3 5 k DX
R2 g 5 2000
.ends
"""

def bias(tube, supply, idle):
    """Grid voltage and screen current for an idle current, with plate and screen at `supply`."""
    import math
    _, mu, ex, kg1, kg2, kp, kvb = tube
    low, high = -supply / 2, 0
    for _ in range(100):
        g = (low + high) / 2
        i = 2 * (supply / kp * math.log1p(math.exp(kp * (1 / mu + g / supply)))) ** ex / kg1 * math.atan(supply / kvb)
        low, high = (g, high) if i < idle else (low, g)
    return g, max(0, supply / mu + g) ** ex / kg2

def audio(x):
    import math
    k = 2 * math.log(1 / 0.12 - 1)
    return 0.0003 + 0.9997 * (math.exp(k * x) - 1) / (math.exp(k) - 1)

def warm(netlist):
    """Grids that begin to draw as measured, over some tenths of a volt: Dempwolf and Zoelzer, DAFx 2011, the 12AX7 RSD-1, whose
    cathode is 1100 K. Koren's own diode is one at room temperature. It makes a corner in each wave that no tube has."""
    out = netlist.replace("D3 5 k DX", "G3 5 k VALUE={19U*EXP(MIN(60,V(5,k)/0.101))}\nC3 5 k 0.05p").replace("R2 g 5 2000", "R2 g 5 1000")
    assert out.count("19U") >= 2 and "D3 " not in out # a real diode would let 19 uA back out of a negative grid
    return out

def r(name, a, b, ohms): return f"R{name} {a} {b} {max(ohms, 1):.6g}\n"

def power(inv, tail, couple, stop, tube, supply, idle, raa, peak_hz, peak, q, feedback, invsupply, presence, sag, cathode=470):
    """Phase inverter, push-pull stage, transformer without losses, speaker, feedback, supply."""
    import math
    m = raa / 4 / 8
    w = 2 * math.pi * peak_hz
    lres = peak * m / (w * q)
    ratio = 2 / math.sqrt(raa / 8)
    source = 15 * 50 ** sag
    grid, screens = bias(tube, supply, idle)
    tube = tube[0]
    return f"""
* phase inverter
VBI bi 0 {invsupply}
RPA a1 bi 82k
RPB b1 bi 100k
XPA a1 pg ck {inv}
XPB b1 pg2 ck {inv}
RCK ck j {cathode}
CPP a1 b1 47p
RTL j fb {tail}
RG1 pg j 1MEG
RG2 pg2 j 1MEG
CG2 pg2 fb 100n
* power tubes
CCA a1 a2 {couple}
CCB b1 b2 {couple}
RLA a2 bias 220k
RLB b2 bias 220k
VBIAS bias 0 {grid}
RSA a2 a3 {stop}
RSB b2 b3 {stop}
XA pa vs a3 0 {tube}
XB pb vs b3 0 {tube}
* transformer: half of the primary moves by e, 1:1
VSA pa pa1 0
EPA pa1 vb e 0 1
VSB pb pb1 0
EPB pb1 vb e 0 -1
FA 0 e VSA 1
FB 0 e VSB -1
LPRI e 0 6.25
CPRI e 0 1.9n
* speaker, seen from there
RDC e s1 {6.4 * m}
RLE s1 s2 {22 * m}
LLE s1 s2 {0.6e-3 * m}
RRES s2 0 {peak * m}
LRES s2 0 {lres}
CRES s2 0 {1 / (w * w * lres)}
EJ jack 0 e 0 {ratio}
RJ jack 0 1MEG
* feedback and presence
RFB jack fb {feedback}
{r('PR1', 'fb', 'pw', 5000 * (1 - presence))}{r('PR2', 'pw', '0', 5000 * presence)}CPR pw 0 100n
* supply
VSUP sup 0 {supply + source * 2 * idle}
RSUP sup vb {source}
CSUP vb 0 47u
* the screens stand as high as the plates at rest
VSCR vc vb {2000 * screens}
RSCR vc vs 1k
CSCR vs 0 20u
"""

T6L6 = ("T6L6", 8.7, 1.35, 1460, 4500, 48, 12)
T6550 = ("T6550", 7.9, 1.35, 890, 4800, 60, 24)
TEL84 = ("TEL84", 21.29, 1.24, 401.7, 1155, 111.04, 17.9) # a fit by others; screen current from a maker's data sheet (5.5 mA at 250 V, 250 V, -7.3 V)
TEL34 = ("TEL34", 11, 1.35, 650, 4200, 60, 24)

def american(gain=.5, bass=.5, middle=.5, treble=.5, presence=.5, master=.5, sag=.5):
    v, mv = audio(gain), audio(master)
    return TUBES + pentode(*T6L6) + f"""
RIN0 in 0 1MEG
RGS in g1 34k
VB1 b1p 0 270
RP1 p1 b1p 100k
X1 p1 g1 k1 T12AX7
RK1 k1 0 1.5k
CK1 k1 0 25u
C1 p1 t 250p
RS p1 a 100k
{r('T1', 't', 'o', 250e3 * (1 - treble))}{r('T2', 'o', 't2', 250e3 * treble)}C2 a t2 100n
{r('B', 't2', 'm', 250e3 * audio(bass))}C3 a m 47n
{r('M', 'm', '0', 10e3 * middle)}{r('V1', 'o', 'g2', 1e6 * (1 - v))}{r('V2', 'g2', '0', 1e6 * v)}CBR o g2 47p
RP2 p2 b1p 100k
X2 p2 g2 k2 T12AX7
RK2 k2 0 1.5k
CK2 k2 0 25u
CC2 p2 x 47n
{r('MV1', 'x', 'mw', 1e6 * (1 - mv))}{r('MV2', 'mw', '0', 1e6 * mv)}RMX mw y 220k
RMY y 0 220k
CPI y pg 1n
""" + power("T12AT7", "22k", "100n", "1.5k", T6L6, 450, 38e-3, 4200, 82, 45, 4.5, "27k", 400, presence, sag)

def british(gain=.5, bass=.5, middle=.5, treble=.5, presence=.5, master=.5, sag=.5):
    v, mv = 0.0003 + 0.9997 * gain, audio(master)
    return TUBES + pentode(*TEL34) + f"""
RIN0 in 0 1MEG
RGS in g1 34k
VB1 b1p 0 270
VB2 b2p 0 300
RP1 p1 b1p 100k
X1 p1 g1 k1 T12AX7
RK1 k1 0 2.7k
CK1 k1 0 680n
CC1 p1 x 22n
{r('V1', 'x', 'w', 1e6 * (1 - v))}{r('V2', 'w', '0', 1e6 * v)}CBR x w 100p
RMX w g2 470k
CMX w g2 470p
RMY g2 0 470k
RP2 p2 b2p 100k
X2 p2 g2 k2 T12AX7
RK2 k2 0 820
CK2 k2 0 680n
X3 b2p p2 k3 T12AX7
RK3 k3 0 100k
C1 k3 t 470p
RS k3 a 33k
{r('T1', 't', 'o', 250e3 * (1 - treble))}{r('T2', 'o', 't2', 250e3 * treble)}C2 a t2 22n
{r('B', 't2', 'm', 1e6 * audio(bass))}{r('M1', 'm', 'mm', 25e3 * (1 - middle))}{r('M2', 'mm', '0', 25e3 * middle)}C3 a mm 22n
{r('MV1', 'o', 'mv', 1e6 * (1 - mv))}{r('MV2', 'mv', '0', 1e6 * mv)}CPI mv pg 22n
""" + power("T12AX7", "10k", "22n", "5.6k", TEL34, 440, 38e-3, 3400, 95, 40, 4, "47k", 320, presence, sag)

def bassy(gain=.5, bass=.5, middle=.5, treble=.5, presence=.5, master=.5, sag=.5):
    """American Clean's stages, with a stack that scoops lower and two 6550."""
    v, mv = audio(gain), audio(master)
    return TUBES + pentode(*T6550) + f"""
RIN0 in 0 1MEG
RGS in g1 34k
VB1 b1p 0 270
RP1 p1 b1p 100k
X1 p1 g1 k1 T12AX7
RK1 k1 0 1.5k
CK1 k1 0 25u
C1 p1 t 500p
RS p1 a 68k
{r('T1', 't', 'o', 250e3 * (1 - treble))}{r('T2', 'o', 't2', 250e3 * treble)}C2 a t2 100n
{r('B', 't2', 'm', 250e3 * audio(bass))}C3 a m 22n
{r('M', 'm', '0', 50e3 * middle)}{r('V1', 'o', 'g2', 1e6 * (1 - v))}{r('V2', 'g2', '0', 1e6 * v)}CBR o g2 47p
RP2 p2 b1p 100k
X2 p2 g2 k2 T12AX7
RK2 k2 0 1.5k
CK2 k2 0 25u
CC2 p2 x 47n
{r('MV1', 'x', 'mw', 1e6 * (1 - mv))}{r('MV2', 'mw', '0', 1e6 * mv)}RMX mw y 220k
RMY y 0 220k
CPI y pg 1n
""" + power("T12AT7", "22k", "220n", "1.5k", T6550, 600, 40e-3, 4000, 55, 30, 3, "27k", 420, presence, sag)

def lead(gain=.5, bass=.5, middle=.5, treble=.5, presence=.5, master=.5, sag=.5):
    """British Crunch with a cold clipper on 10 k behind the gain control."""
    v, mv = 0.0003 + 0.9997 * gain, audio(master)
    return TUBES + pentode(*TEL34) + f"""
RIN0 in 0 1MEG
RGS in g1 34k
VB1 b1p 0 270
VB2 b2p 0 300
RP1 p1 b1p 100k
X1 p1 g1 k1 T12AX7
RK1 k1 0 2.7k
CK1 k1 0 680n
CC1 p1 x 4.7n
{r('V1', 'x', 'w', 1e6 * (1 - v))}{r('V2', 'w', '0', 1e6 * v)}CBR x w 470p
RMX w gc 470k
CMX w gc 470p
RMY gc 0 470k
RPC pc b2p 100k
XC pc gc kc T12AX7
RKC kc 0 10k
CCC pc xc 4.7n
RCX xc g2 470k
CCX xc g2 470p
RCY g2 0 470k
RP2 p2 b2p 100k
X2 p2 g2 k2 T12AX7
RK2 k2 0 820
CK2 k2 0 680n
X3 b2p p2 k3 T12AX7
RK3 k3 0 100k
C1 k3 t 470p
RS k3 a 33k
{r('T1', 't', 'o', 250e3 * (1 - treble))}{r('T2', 'o', 't2', 250e3 * treble)}C2 a t2 22n
{r('B', 't2', 'm', 1e6 * audio(bass))}{r('M1', 'm', 'mm', 25e3 * (1 - middle))}{r('M2', 'mm', '0', 25e3 * middle)}C3 a mm 22n
{r('MV1', 'o', 'mv', 1e6 * (1 - mv))}{r('MV2', 'mv', '0', 1e6 * mv)}CPI mv pg 22n
""" + power("T12AX7", "10k", "22n", "5.6k", TEL34, 440, 38e-3, 3400, 95, 40, 4, "47k", 320, presence, sag)

def chime(gain=.5, bass=.5, middle=.5, treble=.5, presence=.5, master=.5, sag=.5):
    """No feedback. Presence is a cut control across the inverter's grid. One pair of EL84, its bias held still. OPEN, both here and in
    BritishCrunch.cpp: the published amp has 130 ohms at their cathodes, and 1.2 k under the inverter where 470 ohms stand here."""
    v, mv = 0.0003 + 0.9997 * gain, audio(master)
    return warm(TUBES + pentode(*TEL84)) + f"""
RIN0 in 0 1MEG
RGS in g1 34k
VB1 b1p 0 270
VB2 b2p 0 300
RP1 p1 b1p 220k
X1 p1 g1 k1 T12AX7
RK1 k1 0 1.5k
CK1 k1 0 25u
CC1 p1 x 4.7n
{r('V1', 'x', 'w', 1e6 * (1 - v))}{r('V2', 'w', '0', 1e6 * v)}CBR x w 120p
RMX w g2 470k
CMX w g2 470p
RMY g2 0 470k
RP2 p2 b2p 100k
X2 p2 g2 k2 T12AX7
RK2 k2 0 1.5k
CK2 k2 0 25u
X3 b2p p2 k3 T12AX7
RK3 k3 0 56k
C1 k3 t 56p
RS k3 a 100k
{r('T1', 't', 'o', 1e6 * (1 - treble))}{r('T2', 'o', 't2', 1e6 * treble)}C2 a t2 22n
{r('B', 't2', 'm', 1e6 * audio(bass))}{r('M1', 'm', 'mm', 20e3 * (1 - middle))}{r('M2', 'mm', '0', 20e3 * middle)}C3 a mm 22n
{r('MV1', 'o', 'mv', 1e6 * (1 - mv))}{r('MV2', 'mv', '0', 1e6 * mv)}CPI mv pg 22n
CCUT pg nc 470p
RCUT nc 0 {2e3 + 1e6 * presence ** 2}
""" + power("T12AX7", "47k", "100n", "1.5k", TEL84, 320, 36e-3, 8000, 90, 40, 3.5, "1G", 290, 0.5, sag, cathode=470)

AMPS = {"american": american, "british": british, "chime": chime, "lead": lead, "bass": bassy}
