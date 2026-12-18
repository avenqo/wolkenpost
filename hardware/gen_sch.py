"""Generates wolke.kicad_sch (KiCad 7) for the wall cloud."""
import math, os, re, uuid

LIB = os.path.join(os.environ.get("KICAD_SYMBOL_DIR", "/usr/share/kicad/symbols"), "")
ROOT = str(uuid.uuid4())
U = lambda: str(uuid.uuid4())
F = '(effects (font (size 1.27 1.27)))'
FH = '(effects (font (size 1.27 1.27)) hide)'
def n(v): return f"{round(v, 4):g}"

# ---------------------------------------------------------------- library symbols
def extract(path, name):
    s = open(path).read(); i = s.find(f'\n  (symbol "{name}"'); assert i >= 0, name; i += 1; d = 0
    for j in range(i, len(s)):
        if s[j] == '(': d += 1
        elif s[j] == ')':
            d -= 1
            if d == 0: return s[i:j + 1]

LIBSYMS = {}   # lib_id -> (sexpr, pins{num:(x,y,angle)})
def use_lib(lib, name):
    lid = f"{lib}:{name}"
    if lid not in LIBSYMS:
        t = extract(LIB + lib + ".kicad_sym", name)
        t = t.replace(f'(symbol "{name}"', f'(symbol "{lid}"', 1)
        pins = {p[4]: (float(p[1]), float(p[2]), int(p[3]))
                for p in re.findall(r'\(pin (\w+) \w+ \(at ([-\d.]+) ([-\d.]+) (\d+)\).*?\(number "(\w+)"', t, re.S)}
        LIBSYMS[lid] = (t, pins)
    return lid

def custom(name, body, pins, ref="U", value=None):
    """pins: (num, name, type, x, y, angle), length 5.08"""
    lid = f"Wolke:{name}"
    x1, y1, x2, y2 = body
    ps = "\n".join(
        f'      (pin {t} line (at {n(x)} {n(y)} {a}) (length 5.08) (name "{nm}" {F}) (number "{num}" {F}))'
        for num, nm, t, x, y, a in pins)
    s = (f'(symbol "{lid}" (pin_names (offset 1.016)) (in_bom yes) (on_board yes)\n'
         f'    (property "Reference" "{ref}" (at 0 {n(y1 + 2.54)} 0) {F})\n'
         f'    (property "Value" "{value or name}" (at 0 {n(y2 - 2.54)} 0) {F})\n'
         f'    (property "Footprint" "" (at 0 0 0) {FH})\n    (property "Datasheet" "" (at 0 0 0) {FH})\n'
         f'    (symbol "{name}_0_1" (rectangle (start {n(x1)} {n(y1)}) (end {n(x2)} {n(y2)}) '
         f'(stroke (width 0.254) (type default)) (fill (type background))))\n'
         f'    (symbol "{name}_1_1"\n{ps}))')
    LIBSYMS[lid] = (s, {p[0]: (p[3], p[4], p[5]) for p in pins})
    return lid

ESP = custom("ESP32_DevKit", (-7.62, 10.16, 7.62, -12.7), [
    ("1", "VIN", "power_in", -12.7, 7.62, 0), ("2", "3V3", "power_out", -12.7, 0, 0), ("3", "GND", "power_in", -12.7, -7.62, 0),
    ("4", "GPIO5", "output", 12.7, 7.62, 180), ("5", "GPIO18", "output", 12.7, 5.08, 180),
    ("6", "GPIO27", "input", 12.7, -2.54, 180), ("7", "GPIO34", "input", 12.7, -5.08, 180),
    ("8", "GPIO4", "bidirectional", 12.7, -7.62, 180), ("9", "GPIO32", "input", 12.7, -10.16, 180)], "U", "ESP32 DevKit")
def six(name, value, l, r):
    return custom(name, (-7.62, 5.08, 7.62, -5.08), [
        ("1", l[0], l[3], -12.7, 2.54, 0), ("2", l[1], "input", -12.7, 0, 0), ("3", l[2], l[3], -12.7, -2.54, 0),
        ("4", r[0], r[3], 12.7, 2.54, 180), ("5", r[1], "output", 12.7, 0, 180), ("6", r[2], r[3], 12.7, -2.54, 180)], "M", value)
MOD = six("WS2812B_8x8", "WS2812B-64 8×8", ("V+", "IN", "V-", "power_in"), ("V+", "OUT", "V-", "passive"))
STRIP = six("WS2812B_Strip", "WS2812B strip 53 LED", ("+5V", "DIN", "GND", "power_in"), ("+5V", "DOUT", "GND", "power_in"))
PIRS = custom("AM312", (-5.08, 5.08, 5.08, -5.08), [
    ("1", "VCC", "power_in", -10.16, 2.54, 0), ("2", "OUT", "output", 10.16, 0, 180), ("3", "GND", "power_in", -10.16, -2.54, 0)], "U", "AM312")
PSU = custom("PSU_5V", (-5.08, 5.08, 2.54, -5.08), [
    ("1", "+", "power_out", 7.62, 2.54, 180), ("2", "−", "power_out", 7.62, -2.54, 180)], "J", "PSU 5 V 4–6 A")
TEMP = custom("DS18B20", (-5.08, 5.08, 5.08, -5.08), [
    ("3", "VDD", "power_in", -10.16, 2.54, 0), ("2", "DQ", "bidirectional", 10.16, 0, 180), ("1", "GND", "power_in", -10.16, -2.54, 0)], "U", "DS18B20")
TOUCH = custom("TTP223", (-5.08, 5.08, 5.08, -5.08), [
    ("1", "VCC", "power_in", -10.16, 2.54, 0), ("2", "I/O", "output", 10.16, 0, 180), ("3", "GND", "power_in", -10.16, -2.54, 0)], "U", "TTP223 module")

R = use_lib("Device", "R"); C = use_lib("Device", "C"); CP = use_lib("Device", "C_Polarized")
FUSE = use_lib("Device", "Fuse"); LDR = use_lib("Device", "R_Photo"); BUF = use_lib("74xx", "74LS125")
P5 = use_lib("power", "+5V"); P33 = use_lib("power", "+3V3"); PG = use_lib("power", "GND"); FLG = use_lib("power", "PWR_FLAG")

# ---------------------------------------------------------------- placement
items = []
pwr_count = [0]

def pinpos(lid, num, X, Y, rot):
    px, py, a = LIBSYMS[lid][1][num]
    c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    rx, ry = px * c - py * s, px * s + py * c
    # outward direction (opposite to the pin direction)
    da = math.radians(a + 180 + rot)
    return (round(X + rx, 4), round(Y - ry, 4)), (round(math.cos(da)), -round(math.sin(da)))

class Sym:
    def __init__(s, lid, ref, value, X, Y, rot=0, unit=1, refpos=None, valpos=None, hide_ref=False, pins=None):
        s.lid, s.X, s.Y, s.rot = lid, X, Y, rot
        allpins = LIBSYMS[lid][1]
        pins = pins or list(allpins)
        rp = refpos or (X + 2.54, Y - 7.0); vp = valpos or (X + 2.54, Y + 7.0)
        pe = "\n".join(f'    (pin "{p}" (uuid {U()}))' for p in pins)
        items.append(
            f'  (symbol (lib_id "{lid}") (at {n(X)} {n(Y)} {rot}) (unit {unit}) (in_bom yes) (on_board yes) (dnp no) (uuid {U()})\n'
            f'    (property "Reference" "{ref}" (at {n(rp[0])} {n(rp[1])} 0) {FH if hide_ref else F})\n'
            f'    (property "Value" "{value}" (at {n(vp[0])} {n(vp[1])} 0) {F})\n'
            f'    (property "Footprint" "" (at {n(X)} {n(Y)} 0) {FH})\n'
            f'    (property "Datasheet" "" (at {n(X)} {n(Y)} 0) {FH})\n{pe}\n'
            f'    (instances (project "wolke" (path "/{ROOT}" (reference "{ref}") (unit {unit}))))\n  )')
    def p(s, num): return pinpos(s.lid, num, s.X, s.Y, s.rot)

def wire(a, b):
    items.append(f'  (wire (pts (xy {n(a[0])} {n(a[1])}) (xy {n(b[0])} {n(b[1])})) (stroke (width 0) (type default)) (uuid {U()}))')
def junction(a): items.append(f'  (junction (at {n(a[0])} {n(a[1])}) (diameter 0) (color 0 0 0 0) (uuid {U()}))')
def nc(a): items.append(f'  (no_connect (at {n(a[0])} {n(a[1])}) (uuid {U()}))')
def text(s, x, y, size=1.27, bold=False):
    b = " bold" if bold else ""
    s = s.replace('"', '\\"').replace("\n", "\\n")
    items.append(f'  (text "{s}" (at {n(x)} {n(y)} 0) (effects (font (size {size} {size}){b}) (justify left bottom)) (uuid {U()}))')

def power(kind, at):
    pwr_count[0] += 1
    lid, val, refp = {"+5V": (P5, "+5V", "#PWR"), "+3V3": (P33, "+3V3", "#PWR"), "GND": (PG, "GND", "#PWR"),
                      "FLG": (FLG, "PWR_FLAG", "#FLG")}[kind]
    off = 5.08 if kind == "GND" else -3.81
    Sym(lid, f"{refp}{pwr_count[0]:02d}", val, at[0], at[1], refpos=(at[0], at[1] + (6.35 if kind == "GND" else -6.35)),
        valpos=(at[0], at[1] + off), hide_ref=True)

def label(name, at, d):
    ang, just = (0, "left") if d[0] >= 0 else (180, "right")
    items.append(f'  (label "{name}" (at {n(at[0])} {n(at[1])} {ang}) (fields_autoplaced) '
                 f'(effects (font (size 1.27 1.27)) (justify {just} bottom)) (uuid {U()}))')

def stub(sym, num, net, length=5.08):
    (x, y), (dx, dy) = sym.p(num)
    e = (x + dx * length, y + dy * length)
    wire((x, y), e)
    if net in ("+5V", "+3V3", "GND"): power(net, e)
    else: label(net, e, (dx, dy))
    return e

# ---------------------------------------------------------------- circuit
# 1 Power
text("1  Power", 25.4, 33.02, 2.0, True)
J1 = Sym(PSU, "J1", "PSU 5 V, 4–6 A", 38.1, 50.8, refpos=(36.83, 43.18), valpos=(30.48, 58.42))
F1 = Sym(FUSE, "F1", "5 A", 55.88, 48.26, rot=90, refpos=(55.88, 44.45), valpos=(55.88, 52.07))
wire(J1.p("1")[0], F1.p("1")[0])
a = F1.p("2")[0]; wire(a, (63.5, 48.26)); wire((63.5, 48.26), (76.2, 48.26))
power("+5V", (63.5, 48.26)); power("FLG", (76.2, 48.26))
stub(J1, "2", "GND")
C1 = Sym(CP, "C1", "1000 µF / 16 V", 91.44, 53.34, refpos=(93.98, 52.07), valpos=(93.98, 55.88))
stub(C1, "1", "+5V", 2.54); stub(C1, "2", "GND", 2.54)
text("Star distribution: +5 V and GND separately\nto each module and to the strip (0.5 mm²).\nPSU → distribution block 0.75 mm².\nElectrolytic C1 at the distribution block.", 25.4, 72.39)

# 2 ESP32
text("2  ESP32 DevKit", 101.6, 33.02, 2.0, True)
U2 = Sym(ESP, "U2", "ESP32 DevKit (WROOM-32D)", 127.0, 55.88, refpos=(127.0, 43.18), valpos=(127.0, 71.12))
stub(U2, "1", "+5V"); stub(U2, "2", "+3V3"); stub(U2, "3", "GND")
stub(U2, "4", "MATRIX_3V3"); stub(U2, "5", "HALO_3V3"); stub(U2, "6", "PIR"); stub(U2, "7", "LDR")
stub(U2, "8", "ONEWIRE"); stub(U2, "9", "TOUCH")
text("ESP32 DevKit with WROOM-32D, 52 × 28.8 mm.\nGPIO34 is input only.", 101.6, 78.74)

# 3 Pegelwandler
text("3  Level shifter 3.3 V → 5 V", 172.72, 33.02, 2.0, True)
U1A = Sym(BUF, "U1", "74AHCT125", 190.5, 48.26, unit=1, refpos=(190.5, 39.37), valpos=(190.5, 41.91), pins=["1", "2", "3"])
U1B = Sym(BUF, "U1", "74AHCT125", 190.5, 73.66, unit=2, refpos=(190.5, 64.77), valpos=(190.5, 67.31), pins=["4", "5", "6"])
U1C = Sym(BUF, "U1", "74AHCT125", 190.5, 99.06, unit=3, refpos=(190.5, 90.17), valpos=(190.5, 92.71), pins=["8", "9", "10"])
U1D = Sym(BUF, "U1", "74AHCT125", 190.5, 124.46, unit=4, refpos=(190.5, 115.57), valpos=(190.5, 118.11), pins=["11", "12", "13"])
U1E = Sym(BUF, "U1", "74AHCT125", 226.06, 96.52, unit=5, refpos=(228.6, 93.98), valpos=(228.6, 99.06), pins=["7", "14"])
stub(U1A, "2", "MATRIX_3V3"); stub(U1A, "1", "GND", 2.54)
stub(U1B, "5", "HALO_3V3"); stub(U1B, "4", "GND", 2.54)
stub(U1C, "9", "GND"); stub(U1C, "10", "GND", 2.54); nc(U1C.p("8")[0])
stub(U1D, "12", "GND"); stub(U1D, "13", "GND", 2.54); nc(U1D.p("11")[0])
stub(U1E, "14", "+5V", 2.54); stub(U1E, "7", "GND", 2.54)
C2 = Sym(C, "C2", "100 nF", 238.76, 96.52, refpos=(241.3, 95.25), valpos=(241.3, 99.06))
stub(C2, "1", "+5V", 2.54); stub(C2, "2", "GND", 2.54)
R1 = Sym(R, "R1", "330", 205.74, 48.26, rot=90, refpos=(205.74, 44.45), valpos=(205.74, 52.07))
R2 = Sym(R, "R2", "330", 205.74, 73.66, rot=90, refpos=(205.74, 69.85), valpos=(205.74, 77.47))
wire(U1A.p("3")[0], R1.p("1")[0]); wire(U1B.p("6")[0], R2.p("1")[0])
stub(R1, "2", "M1_DIN"); stub(R2, "2", "HALO_DIN")
text("C2 directly at pins 14/7.\nUnused gates C, D: inputs and OE to GND.\nWithout U1: GPIO5 → R1 and GPIO18 → R2 directly (worked on the prototype).", 213.36, 129.54)

# 4 Matrix
text("4  Matrix 32×8 (4 modules, data in series)", 25.4, 147.32, 2.0, True)
mods = []
for k, x in enumerate((50.8, 91.44, 132.08, 172.72)):
    m = Sym(MOD, f"M{k+1}", "WS2812B-64 8×8", x, 160.02, refpos=(x, 153.67), valpos=(x, 166.37))
    stub(m, "1", "+5V"); stub(m, "3", "GND")
    nc(m.p("4")[0]); nc(m.p("6")[0])
    mods.append(m)
stub(mods[0], "2", "M1_DIN")
for a_, b_ in zip(mods, mods[1:]): wire(a_.p("5")[0], b_.p("2")[0])
nc(mods[-1].p("5")[0])
text("Per module: IN corner = V+, IN, V−; OUT corner = V−, OUT, V+ (diagonally opposite).\nPower fed at the IN corner; OUT corner pads stay unused.", 25.4, 177.8)

# 5 Halo
text("5  Halo strip", 25.4, 195.58, 2.0, True)
LED1 = Sym(STRIP, "LED1", "WS2812B strip, 53 LED, 60/m", 63.5, 210.82, refpos=(63.5, 204.47), valpos=(63.5, 217.17))
stub(LED1, "1", "+5V"); stub(LED1, "2", "HALO_DIN"); stub(LED1, "3", "GND")
stub(LED1, "4", "+5V"); stub(LED1, "6", "GND"); nc(LED1.p("5")[0])
text("Start and end meet at the cable hole in the base:\nboth ends to +5 V / GND, data at the start only.", 25.4, 228.6)

# 6 Sensoren
text("6  Sensors", 116.84, 195.58, 2.0, True)
U3 = Sym(PIRS, "U3", "AM312", 139.7, 210.82, refpos=(139.7, 203.2), valpos=(139.7, 218.44))
stub(U3, "1", "+3V3"); stub(U3, "3", "GND"); stub(U3, "2", "PIR")
R4 = Sym(LDR, "R4", "GL5528", 182.88, 205.74, refpos=(186.69, 204.47), valpos=(186.69, 207.01))
R3 = Sym(R, "R3", "10k", 182.88, 217.17, refpos=(186.69, 215.9), valpos=(186.69, 218.44))
stub(R4, "1", "+3V3", 2.54)
node = R3.p("1")[0]
wire(R4.p("2")[0], node); wire(node, (190.5, node[1])); label("LDR", (190.5, node[1]), (1, 0)); junction(node)
stub(R3, "2", "GND", 2.54)
text("brighter → higher voltage at GPIO34 (ADC1)", 116.84, 233.68)

U4 = Sym(TEMP, "U4", "DS18B20", 226.06, 210.82, refpos=(226.06, 203.2), valpos=(226.06, 218.44))
stub(U4, "3", "+3V3"); stub(U4, "1", "GND")
R5 = Sym(R, "R5", "4k7", 246.38, 207.01, refpos=(250.19, 205.74), valpos=(250.19, 208.28))
stub(R5, "1", "+3V3", 2.54)
dq = U4.p("2")[0]; node = R5.p("2")[0]
wire(dq, node); wire(node, (256.54, node[1])); label("ONEWIRE", (256.54, node[1]), (1, 0)); junction(node)
text("DS18B20 outside the cloud on a 10–15 cm lead\nthrough the cable notch of the base (LED/ESP heat).\nR5 close to the ESP.", 210.82, 233.68)
U5 = Sym(TOUCH, "U5", "TTP223 module", 302.26, 210.82, refpos=(302.26, 203.2), valpos=(302.26, 218.44))
stub(U5, "1", "+3V3"); stub(U5, "3", "GND"); stub(U5, "2", "TOUCH")
text("TTP223 default: I/O high while touched (pads A/B open).\nSensor pad facing the front, 1.2 mm wall.", 284.48, 233.68)

# ---------------------------------------------------------------- file
libs = "\n".join("    " + s.replace("\n", "\n  ") for s, _ in LIBSYMS.values())
out = f'''(kicad_sch (version 20230121) (generator eeschema)
  (uuid {ROOT})
  (paper "A3")
  (title_block (title "Wall cloud – schematic") (date "2026-11-23") (rev "4")
    (comment 1 "ESP32 DevKit (WROOM-32D), 4× WS2812B-64, halo strip, AM312, LDR, DS18B20, TTP223, 5 V"))
  (lib_symbols
{libs}
  )
{chr(10).join(items)}
  (sheet_instances (path "/" (page "1")))
)
'''
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "wolke.kicad_sch"), "w").write(out)
print("ok", len(items), "items")
