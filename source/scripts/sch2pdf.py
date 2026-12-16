#
#   sch2pdf.py <output.pdf> <top.kicad_sch>
#
#   Draws a KiCad 6/7 schematic (the top sheet, then each sub-sheet it names, a page each)
#   to a PDF : symbols (from the file's own lib_symbols), wires, buses, bus entries,
#   junctions, no connects, labels, text, sheets and the title block. Not KiCad's own
#   plotter : close enough to read.
#
import sys, os, math, re
from reportlab.pdfgen import canvas
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib.colors import Color, black

MM = 72.0 / 25.4
FONT = "Helvetica"
for p in ["/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"]:
    if os.path.exists(p):
        pdfmetrics.registerFont(TTFont("Sch", p)); FONT = "Sch"

PAPER = {"A5": (210, 148), "A4": (297, 210), "A3": (420, 297), "A2": (594, 420), "A1": (841, 594), "A0": (1189, 841),
         "A": (279.4, 215.9), "B": (431.8, 279.4), "C": (558.8, 431.8), "D": (863.6, 558.8), "E": (1117.6, 863.6)}
WIRE = Color(0, 0.5, 0); BUS = Color(0, 0, 0.75); BODY = Color(0.52, 0, 0); FILLBG = Color(1, 1, 0.76)
PINC = Color(0.52, 0, 0); TEXTC = Color(0, 0, 0.52); LABELC = black; SHEETC = Color(0.52, 0, 0.52)

# ------------------------------------------------------------------------------------------
#                                       S-expressions
# ------------------------------------------------------------------------------------------

TOKEN = re.compile(r'\s*(?:(\()|(\))|"((?:[^"\\]|\\.)*)"|([^\s()"]+))', re.S)

def parse(text):
    stack = [[]]
    for m in TOKEN.finditer(text):
        if m.group(1): stack.append([])
        elif m.group(2): e = stack.pop(); stack[-1].append(e)
        elif m.group(3) is not None: stack[-1].append(Str(m.group(3).replace('\\"', '"').replace("\\n", "\n").replace("\\\\", "\\")))
        elif m.group(4): stack[-1].append(m.group(4))
    return stack[0][0]

class Str(str): pass                                                                # A quoted string

def kids(e, name): return [x for x in e[1:] if isinstance(x, list) and x and x[0] == name]
def kid(e, name):
    k = kids(e, name); return k[0] if k else None
def num(x): return float(x)
def at(e):
    a = kid(e, "at")
    return (num(a[1]), num(a[2]), num(a[3]) if len(a) > 3 else 0.0) if a else (0.0, 0.0, 0.0)
def pts(e): return [(num(p[1]), num(p[2])) for p in kid(e, "pts")[1:] if p[0] == "xy"]

def effects(e):
    """(size, hidden, hjust, vjust, bold)"""
    ef = kid(e, "effects")
    size, hide, hj, vj, bold = 1.27, False, "center", "center", False
    if ef is not None:
        hide = "hide" in ef[1:]
        f = kid(ef, "font")
        if f is not None:
            s = kid(f, "size")
            if s: size = num(s[1])
            bold = "bold" in f[1:]
        j = kid(ef, "justify")
        if j is not None:
            for v in j[1:]:
                if v in ("left", "right"): hj = v
                if v in ("top", "bottom"): vj = v
    h = kid(e, "hide")
    if h is not None and len(h) > 1 and h[1] == "yes": hide = True
    return size, hide, hj, vj, bold

# ------------------------------------------------------------------------------------------
#                                       Drawing
# ------------------------------------------------------------------------------------------

class Page:
    def __init__(self, c, h):
        self.c, self.h = c, h
    def P(self, x, y): return x * MM, (self.h - y) * MM

    def line(self, points, colour, width=0.15, closed=False, fill=None):
        if len(points) < 2: return
        c = self.c; p = c.beginPath()
        p.moveTo(*self.P(*points[0]))
        for q in points[1:]: p.lineTo(*self.P(*q))
        if closed: p.close()
        c.setStrokeColor(colour); c.setLineWidth(max(width, 0.1) * MM)
        if fill is not None: c.setFillColor(fill)
        c.drawPath(p, stroke=1, fill=1 if fill is not None else 0)

    def circle(self, x, y, r, colour, fill=None, width=0.15):
        c = self.c; c.setStrokeColor(colour); c.setLineWidth(width * MM)
        if fill is not None: c.setFillColor(fill)
        c.circle(*self.P(x, y), r * MM, stroke=1, fill=1 if fill is not None else 0)

    def text(self, s, x, y, size, angle=0, hj="center", vj="center", colour=TEXTC, bold=False):
        if not s: return
        c = self.c; fs = size * 1.36 * MM                                           # KiCad's size : a capital's height
        c.saveState(); c.setFillColor(colour)
        X, Y = self.P(x, y); c.translate(X, Y); c.rotate(angle)
        for i, line in enumerate(s.split("\n")):
            w = pdfmetrics.stringWidth(line, FONT, fs)
            dx = 0 if hj == "left" else (-w if hj == "right" else -w / 2)
            dy = {"top": -size * MM, "bottom": 0, "center": -size * MM / 2}[vj] - i * fs * 1.15
            c.setFont(FONT, fs); c.drawString(dx, dy, line)
        c.restoreState()

# ------------------------------------------------------------------------------------------
#                                       Symbols
# ------------------------------------------------------------------------------------------

def transform(rot, mirror):
    """Library (y up) to the sheet (y down), rotated (counter-clockwise as seen) and mirrored."""
    a = math.radians(rot); ca, sa = round(math.cos(a)), round(math.sin(a))
    def f(x, y):
        y = -y
        x, y = x * ca + y * sa, -x * sa + y * ca
        if mirror == "x": y = -y
        if mirror == "y": x = -x
        return x, y
    return f

def arc_points(s, m, e, n=24):
    (x1, y1), (x2, y2), (x3, y3) = s, m, e
    d = 2 * (x1 * (y2 - y3) + x2 * (y3 - y1) + x3 * (y1 - y2))
    if abs(d) < 1e-9: return [s, e]
    ux = ((x1*x1+y1*y1)*(y2-y3)+(x2*x2+y2*y2)*(y3-y1)+(x3*x3+y3*y3)*(y1-y2))/d
    uy = ((x1*x1+y1*y1)*(x3-x2)+(x2*x2+y2*y2)*(x1-x3)+(x3*x3+y3*y3)*(x2-x1))/d
    r = math.hypot(x1-ux, y1-uy)
    a1, a2, a3 = (math.atan2(y-uy, x-ux) for x, y in (s, m, e))
    def norm(a): return a % (2*math.pi)
    sweep = norm(a3 - a1)
    if norm(a2 - a1) > sweep: sweep -= 2*math.pi
    return [(ux + r*math.cos(a1 + sweep*i/n), uy + r*math.sin(a1 + sweep*i/n)) for i in range(n+1)]

def fill_of(e):
    f = kid(e, "fill")
    t = kid(f, "type")[1] if f is not None and kid(f, "type") else "none"
    return {"background": FILLBG, "outline": BODY}.get(t)

def width_of(e):
    s = kid(e, "stroke")
    w = kid(s, "width") if s is not None else None
    return num(w[1]) if w and num(w[1]) > 0 else 0.254

def draw_symbol(pg, lib, inst):
    lib_id = kid(inst, "lib_id")[1]
    sym = lib.get(lib_id)
    x0, y0, rot = at(inst)
    mi = kid(inst, "mirror"); mirror = mi[1] if mi else None
    unit = int(kid(inst, "unit")[1]) if kid(inst, "unit") else 1
    conv = int(kid(inst, "convert")[1]) if kid(inst, "convert") else 1
    T = transform(rot, mirror)
    def S(x, y):
        dx, dy = T(x, y); return x0 + dx, y0 + dy
    if sym is not None:
        hide_names = False; hide_nums = False; name_off = 0.508
        pn = kid(sym, "pin_names")
        if pn is not None:
            hide_names = "hide" in pn[1:]
            o = kid(pn, "offset");  name_off = num(o[1]) if o else name_off
        pnum = kid(sym, "pin_numbers")
        if pnum is not None: hide_nums = "hide" in pnum[1:]
        for part in kids(sym, "symbol"):
            m = re.search(r"_(\d+)_(\d+)$", part[1])
            u, v = (int(m.group(1)), int(m.group(2))) if m else (0, 0)
            if u not in (0, unit) or v not in (0, conv): continue
            for g in part[1:]:
                if not isinstance(g, list): continue
                k = g[0]
                if k == "rectangle":
                    (ax, ay), (bx, by) = (num(kid(g, "start")[1]), num(kid(g, "start")[2])), (num(kid(g, "end")[1]), num(kid(g, "end")[2]))
                    pg.line([S(ax, ay), S(bx, ay), S(bx, by), S(ax, by)], BODY, width_of(g), True, fill_of(g))
                elif k == "polyline":
                    p = [S(*q) for q in pts(g)]
                    f = fill_of(g)
                    pg.line(p, BODY, width_of(g), f is not None, f)
                elif k == "circle":
                    c = kid(g, "center"); r = num(kid(g, "radius")[1])
                    pg.circle(*S(num(c[1]), num(c[2])), r, BODY, fill_of(g), width_of(g))
                elif k == "arc":
                    s, mm, e = (kid(g, n) for n in ("start", "mid", "end"))
                    if s is not None and mm is not None:
                        p = arc_points((num(s[1]), num(s[2])), (num(mm[1]), num(mm[2])), (num(e[1]), num(e[2])))
                        pg.line([S(*q) for q in p], BODY, width_of(g))
                elif k == "text":
                    tx, ty, ta = at(g); size, hide, hj, vj, b = effects(g)
                    if not hide:
                        X, Y = S(tx, ty); ang = (ta / 10 if ta > 360 else ta) + rot
                        pg.text(g[1], X, Y, size, readable(ang), hj, vj, BODY)
                elif k == "pin":
                    draw_pin(pg, g, S, T, rot, hide_names, hide_nums, name_off)
    for prop in kids(inst, "property"):
        size, hide, hj, vj, b = effects(prop)
        if hide or not prop[2]: continue
        px, py, pa = at(prop)
        ang = readable(pa + (rot if rot in (90, 270) else 0) - (rot if rot in (90, 270) else 0))
        pg.text(prop[2], px, py, size, ang, hj, vj, TEXTC if prop[1] not in ("Reference",) else Color(0, 0.4, 0.4))

def readable(a):
    a = a % 360
    return 90 if a in (90, 270) else 0

def draw_pin(pg, g, S, T, rot, hide_names, hide_nums, name_off):
    if "hide" in g[1:]: return
    px, py, pa = at(g)
    L = num(kid(g, "length")[1]) if kid(g, "length") else 2.54
    a = math.radians(pa)
    ex, ey = px + L * math.cos(a), py + L * math.sin(a)                            # (library, y up)
    shape = g[2] if len(g) > 2 else "line"
    p0, p1 = S(px, py), S(ex, ey)
    pg.line([p0, p1], PINC, 0.15)
    if shape in ("inverted", "inverted_clock"):
        r = 0.4; pg.circle(*S(ex - r * math.cos(a), ey - r * math.sin(a)), r, PINC)
    if "clock" in shape:
        nx, ny = -math.sin(a), math.cos(a); b = 0.6
        pg.line([S(ex + nx * b, ey + ny * b), S(ex + math.cos(a) * b, ey + math.sin(a) * b), S(ex - nx * b, ey - ny * b)], PINC, 0.15)
    dx, dy = p1[0] - p0[0], p1[1] - p0[1]                                           # Its direction on the sheet
    vertical = abs(dy) > abs(dx)
    ang = 90 if vertical else 0
    name = kid(g, "name"); number = kid(g, "number")
    if name is not None and not hide_names and name[1] not in ("~", ""):
        size, hide, *_ = effects(name)
        if not hide:
            nx_, ny_ = p1
            if name_off > 0:                                                        # Inside the body
                if vertical:
                    y = ny_ + (name_off if dy > 0 else -name_off)
                    pg.text(name[1].replace("~{", "").replace("}", ""), nx_, y, size, 90, "right" if dy > 0 else "left", "center", PINC)
                else:
                    x = nx_ + (name_off if dx > 0 else -name_off)
                    pg.text(name[1].replace("~{", "").replace("}", ""), x, ny_, size, 0, "left" if dx > 0 else "right", "center", PINC)
            else:                                                                   # Above the pin's line
                mx, my = (p0[0] + p1[0]) / 2, (p0[1] + p1[1]) / 2
                pg.text(name[1].replace("~{", "").replace("}", ""), mx - (0.4 if vertical else 0), my - (0 if vertical else 0.4), size, ang, "center", "bottom", PINC)
    if number is not None and not hide_nums:
        size, hide, *_ = effects(number)
        if not hide:
            mx, my = (p0[0] + p1[0]) / 2, (p0[1] + p1[1]) / 2
            if vertical: pg.text(number[1], mx - 0.4, my, size, 90, "center", "bottom", PINC)
            else: pg.text(number[1], mx, my - 0.4, size, 0, "center", "bottom", PINC)

# ------------------------------------------------------------------------------------------
#                                       Labels, sheets
# ------------------------------------------------------------------------------------------

def label_just(a, hj):
    """A label's text position from its angle : 0 left to right, 180 right to left, 90 / 270 up / down."""
    if a == 0: return 0, "left" if hj != "right" else "right"
    if a == 180: return 0, "right" if hj != "right" else "left"
    if a == 90: return 90, "left"
    return 90, "right"

def draw_label(pg, e, kind):
    x, y, a = at(e); size, hide, hj, vj, b = effects(e)
    if hide: return
    text = e[1].replace("~{", "").replace("}", "")
    ang, h = label_just(int(a) % 360, hj)
    if kind == "label":
        off = 0.3
        pg.text(text, x, y - (off if ang == 0 else 0), size, ang, h, "bottom", LABELC)
        return
    w = pdfmetrics.stringWidth(text, FONT, size * 1.36 * MM) / MM + size
    hgt = size * 1.6
    d = {0: (1, 0), 180: (-1, 0), 90: (0, -1), 270: (0, 1)}[int(a) % 360]
    if kind == "global_label":                                                     # A box from the pin
        d = (-d[0], -d[1]) if False else d
    sx, sy = d
    nx, ny = -sy, sx
    ex, ey = x + sx * (w + hgt / 2), y + sy * (w + hgt / 2)
    box = [(x, y), (x + sx * hgt / 2 + nx * hgt / 2, y + sy * hgt / 2 + ny * hgt / 2),
           (ex + nx * hgt / 2, ey + ny * hgt / 2), (ex - nx * hgt / 2, ey - ny * hgt / 2),
           (x + sx * hgt / 2 - nx * hgt / 2, y + sy * hgt / 2 - ny * hgt / 2)]
    colour = Color(0.5, 0, 0) if kind == "global_label" else Color(0.5, 0.5, 0)
    pg.line(box, colour, 0.15, True)
    tx, ty = x + sx * (hgt / 2 + size * 0.4), y + sy * (hgt / 2 + size * 0.4)
    if ang == 0: pg.text(text, tx, ty, size, 0, "left" if sx > 0 else "right", "center", LABELC)
    else: pg.text(text, tx, ty, size, 90, "left" if sy < 0 else "right", "center", LABELC)

def draw_sheet(pg, e):
    x, y, _ = at(e); s = kid(e, "size"); w, h = num(s[1]), num(s[2])
    pg.line([(x, y), (x + w, y), (x + w, y + h), (x, y + h)], SHEETC, 0.3, True)
    for prop in kids(e, "property"):
        size, hide, hj, vj, b = effects(prop)
        if hide: continue
        px, py, pa = at(prop)
        pg.text(prop[2], px, py, size, readable(pa), hj, vj, SHEETC)
    for pin in kids(e, "pin"):
        px, py, pa = at(pin); size, hide, hj, vj, b = effects(pin)
        inside = pa == 180                                                          # On the left edge, text to the right
        pg.text(pin[1].replace("~{", "").replace("}", ""), px + (size * 0.6 if inside else -size * 0.6), py, size, 0, "left" if inside else "right", "center", SHEETC)
        pg.circle(px, py, 0.4, SHEETC)

def draw_title(pg, root, W, H, name):
    pg.line([(10, 10), (W - 10, 10), (W - 10, H - 10), (10, H - 10)], BODY, 0.25, True)
    bx, by = W - 10 - 110, H - 10 - 32
    pg.line([(bx, by), (W - 10, by), (W - 10, H - 10), (bx, H - 10)], BODY, 0.25, True)
    tb = kid(root, "title_block")
    fields = {}
    if tb is not None:
        for f in tb[1:]:
            if isinstance(f, list): fields[f[0] + (f[1] if f[0] == "comment" else "")] = f[-1]
    pg.text(fields.get("title", ""), bx + 2, by + 8, 2.5, 0, "left", "center", black)
    pg.text("Sheet : " + name, bx + 2, by + 15, 1.8, 0, "left", "center", black)
    pg.text("Rev : " + fields.get("rev", ""), bx + 2, by + 21, 1.5, 0, "left", "center", black)
    pg.text("Date : " + fields.get("date", ""), bx + 40, by + 21, 1.5, 0, "left", "center", black)
    pg.text(fields.get("company", ""), bx + 2, by + 27, 1.5, 0, "left", "center", black)
    pg.text("Redrawn from the KiCad sources (Board-Folk/Camputers-Lynx)", bx + 2, by + 30.5, 1.1, 0, "left", "center", Color(0.4, 0.4, 0.4))

# ------------------------------------------------------------------------------------------
#                                       A sheet
# ------------------------------------------------------------------------------------------

def draw_file(c, path, name):
    root = parse(open(path, encoding="utf-8").read())
    paper = kid(root, "paper")
    if paper[1] == "User": W, H = num(paper[2]), num(paper[3])
    else: W, H = PAPER.get(paper[1], (420, 297))
    if "portrait" in paper[1:]: W, H = H, W
    c.setPageSize((W * MM, H * MM)); c.setTitle("Camputers Lynx 48/96K schematic")
    c.bookmarkPage(name); c.addOutlineEntry(name, name, 0)
    pg = Page(c, H)
    lib = {}
    ls = kid(root, "lib_symbols")
    if ls is not None:
        for s in kids(ls, "symbol"): lib[s[1]] = s
    for e in root[1:]:
        if not isinstance(e, list): continue
        k = e[0]
        if k == "wire": pg.line(pts(e), WIRE, 0.15)
        elif k == "bus": pg.line(pts(e), BUS, 0.4)
        elif k == "bus_entry":
            x, y, _ = at(e); s = kid(e, "size"); pg.line([(x, y), (x + num(s[1]), y + num(s[2]))], WIRE, 0.15)
        elif k == "polyline": pg.line(pts(e), BUS if kid(e, "stroke") is None else BODY, width_of(e) if kid(e, "stroke") is not None else 0.15)
        elif k == "rectangle":
            s, en = kid(e, "start"), kid(e, "end")
            ax, ay, bx, by = num(s[1]), num(s[2]), num(en[1]), num(en[2])
            pg.line([(ax, ay), (bx, ay), (bx, by), (ax, by)], BODY, 0.15, True)
        elif k == "junction":
            x, y, _ = at(e); d = kid(e, "diameter"); r = (num(d[1]) if d and num(d[1]) > 0 else 0.9) / 2
            pg.circle(x, y, r, WIRE, WIRE)
        elif k == "no_connect":
            x, y, _ = at(e); r = 0.635
            pg.line([(x - r, y - r), (x + r, y + r)], BUS, 0.15); pg.line([(x - r, y + r), (x + r, y - r)], BUS, 0.15)
        elif k in ("label", "global_label", "hierarchical_label"): draw_label(pg, e, k)
        elif k == "text":
            x, y, a = at(e); size, hide, hj, vj, b = effects(e)
            if not hide: pg.text(e[1], x, y, size, readable(a), hj, vj if vj != "center" else "bottom", TEXTC)
        elif k == "sheet": draw_sheet(pg, e)
        elif k == "symbol": draw_symbol(pg, lib, e)
    draw_title(pg, root, W, H, name)
    c.showPage()
    return [(p[2], next(q[2] for q in kids(s, "property") if q[1] in ("Sheetname", "Sheet name")))
            for s in kids(root, "sheet") for p in kids(s, "property") if p[1] in ("Sheetfile", "Sheet file")]

def main():
    out, top = sys.argv[1], sys.argv[2]
    c = canvas.Canvas(out)
    folder = os.path.dirname(top)
    queue = [(top, "Top")]
    while queue:
        path, name = queue.pop(0)
        subs = draw_file(c, path, name)
        queue += [(os.path.join(folder, f), n) for f, n in subs]
        print("drawn", name, os.path.basename(path))
    c.save()

main()
