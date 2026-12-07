"""Generates ../mechanics/signatur_2d.scad: the Wolkenpost signature as 2D polygons (sign and inlays).
Needs: pip install fonttools brotli shapely numpy

Front-view coordinates in mm, origin = lower left of the signature's bounding box.
Two colours: blue (mark + "post") and grey ("Wolken" + "luchlabs.de" + dash).
"""
import re, sys
import numpy as np
from fontTools.ttLib import TTFont
from fontTools.pens.basePen import BasePen
from shapely.geometry import Polygon, LineString, LinearRing, box
from shapely.ops import unary_union
from shapely import affinity

import os
HERE = os.path.dirname(os.path.abspath(__file__))
FONT = os.path.join(HERE, "fonts", "nunito-latin-800-normal.woff2")
F_WORD, F_BY = 10, 8.5
BY_TRACK = 0.0
MARK_W, STROKE = 22, 1.6
GAP_MARK = 4.5                    # mark ↔ word
DASH_L, DASH_T, DASH_GAP = 5.0, 1.2, 2.2
EMBOLDEN = 0.12               # grow glyph outlines (mm) so thin horizontals survive a 0.8 mm nozzle
MIN_W = 0.75                  # narrowest printable feature with Arachne walls and a 0.8 mm nozzle

font = TTFont(FONT)
gs, hmtx, cmap = font.getGlyphSet(), font["hmtx"], font.getBestCmap()


class FlatPen(BasePen):
    def __init__(self, gs):
        super().__init__(gs); self.contours, self.cur = [], []
    def _moveTo(self, p): self.cur = [p]
    def _lineTo(self, p): self.cur.append(p)
    def _curveToOne(self, p1, p2, p3):
        p0 = np.array(self.cur[-1])
        for t in np.linspace(0, 1, 10)[1:]:
            self.cur.append(tuple((1-t)**3*p0 + 3*(1-t)**2*t*np.array(p1) + 3*(1-t)*t**2*np.array(p2) + t**3*np.array(p3)))
    def _qCurveToOne(self, p1, p2):
        p0 = np.array(self.cur[-1])
        for t in np.linspace(0, 1, 8)[1:]:
            self.cur.append(tuple((1-t)**2*p0 + 2*(1-t)*t*np.array(p1) + t**2*np.array(p2)))
    def _closePath(self):
        if len(self.cur) > 2: self.contours.append(self.cur)
        self.cur = []
    _endPath = _closePath


def text_poly(s, size, x0=0.0, y0=0.0, track=0.0):
    k, x, out = size / 1000.0, x0, []
    for ch in s:
        g = cmap[ord(ch)]
        pen = FlatPen(gs); gs[g].draw(pen)
        geom = Polygon()
        for c in pen.contours:
            geom = geom.symmetric_difference(Polygon(c).buffer(0))
        out.append(affinity.translate(affinity.scale(geom, k, k, origin=(0, 0)), x, y0))
        x += hmtx[g][0] * k + track
    return unary_union(out).buffer(EMBOLDEN, join_style=1), x


# --- word: "Wolken" grey, "post" blue, baseline y = 0
wolken, xe = text_poly("Wolken", F_WORD)
post, xw = text_poly("post", F_WORD, x0=xe)
# --- by-line
cap_by = 0.73 * F_BY
y_by = -(0.25 * F_WORD) - 1.6 - cap_by
dash = box(0, y_by + 0.242 * F_BY - DASH_T / 2, DASH_L, y_by + 0.242 * F_BY + DASH_T / 2)
by, _ = text_poly("luchlabs.de", F_BY, x0=DASH_L + DASH_GAP, y0=y_by, track=BY_TRACK)
# --- mark: cloud outline + envelope flap, line width STROKE
d = open(os.path.join(HERE, "cloud_path.txt")).read()
pts = np.array([[float(a), -float(b)] for a, b in re.findall(r"(-?[\d.]+) (-?[\d.]+)", d)])
v = np.array([[-166, 3], [0, -50], [161.1, 3.9]])
lo, hi = pts.min(0), pts.max(0)
k = (MARK_W - STROKE) / (hi[0] - lo[0])
f = lambda a: (a - lo) * k
mark = unary_union([LinearRing(f(pts)).buffer(STROKE / 2, join_style=1),
                    LineString(f(v)).buffer(STROKE / 2, cap_style=1, join_style=1)])
mark_h = (hi[1] - lo[1]) * k + STROKE
# text block sits right of the mark; mark centred on the block
block = unary_union([wolken, post, by, dash])
bx0, by0, bx1, by1 = block.bounds
mark = affinity.translate(mark, -STROKE / 2 - MARK_W - GAP_MARK + bx0, (by0 + by1) / 2 - mark_h / 2 + STROKE / 2 - 0)
blue = unary_union([mark, post])
grey = unary_union([wolken, by, dash])
allp = unary_union([blue, grey])
x0, y0, x1, y1 = allp.bounds
blue = affinity.translate(blue, -x0, -y0); grey = affinity.translate(grey, -x0, -y0)
W, H = x1 - x0, y1 - y0
print(f"signature {W:.1f} x {H:.1f} mm")

# --- printability check for a 0.8 mm nozzle: features and white counters narrower than MIN_W
for name, g in [("blue", blue), ("grey", grey)]:
    kept = g.buffer(-MIN_W / 2).buffer(MIN_W / 2).area / g.area
    print(f"{name}: area kept after opening at MIN_W {kept:.1%}")
white = box(0, 0, W, H).difference(unary_union([blue, grey]))
holes = [Polygon(r) for p in getattr(unary_union([blue, grey]), "geoms", [unary_union([blue, grey])]) for r in p.interiors]
small = [h for h in holes if h.buffer(-MIN_W / 2).is_empty]
print(f"white counters: {len(holes)}, narrower than MIN_W: {len(small)}")


def scad_poly(geom):
    out = []
    for p in getattr(geom, "geoms", [geom]):
        rings = [np.array(p.exterior.coords)[:-1]] + [np.array(r.coords)[:-1] for r in p.interiors]
        pts, paths, n = [], [], 0
        for r in rings:
            pts += [f"[{x:.3f},{y:.3f}]" for x, y in r]
            paths.append("[" + ",".join(str(i) for i in range(n, n + len(r))) + "]"); n += len(r)
        out.append(f"polygon(points=[{','.join(pts)}], paths=[{','.join(paths)}]);")
    return "\n".join(out)


with open(os.path.join(HERE, "..", "mechanics", "signatur_2d.scad"), "w") as fh:
    fh.write("// Generated by gen_signatur.py – Wolkenpost signature, front-view mm, origin lower left\n")
    fh.write(f"sig_w = {W:.3f};\nsig_h = {H:.3f};\n")
    fh.write("module sig_blau2d() {\n" + scad_poly(blue.simplify(0.02)) + "\n}\n")
    fh.write("module sig_grau2d() {\n" + scad_poly(grey.simplify(0.02)) + "\n}\n")
