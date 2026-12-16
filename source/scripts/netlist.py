# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      netlist.py
#       Purpose :   A netlist from a KiCad 6/7 schematic, for reading how it is wired
#       Date :      16th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 netlist.py <top.kicad_sch> [part ...]
#
#       Joins every sheet's wires, junctions, labels, power symbols and pins into nets (local
#       labels within a sheet, global labels and power everywhere, hierarchical labels to
#       their sheet pin), then prints each part's pins and the net on each, or only the parts
#       named. Nets are named by a label on them (sheet/label for a local one), else by a pin.
#
import sys, os, re, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

TOKEN = re.compile(r'\s*(?:(\()|(\))|"((?:[^"\\]|\\.)*)"|([^\s()"]+))', re.S)
def parse(text):
    stack = [[]]
    for m in TOKEN.finditer(text):
        if m.group(1): stack.append([])
        elif m.group(2): e = stack.pop(); stack[-1].append(e)
        elif m.group(3) is not None: stack[-1].append(m.group(3))
        elif m.group(4): stack[-1].append(m.group(4))
    return stack[0][0]
def kids(e, n): return [x for x in e[1:] if isinstance(x, list) and x and x[0] == n]
def kid(e, n):
    k = kids(e, n); return k[0] if k else None
def at(e):
    a = kid(e, "at"); return (float(a[1]), float(a[2]), float(a[3]) if len(a) > 3 else 0.0)
def key(x, y): return (round(x * 100), round(y * 100))

class Union:
    def __init__(self): self.p = {}
    def find(self, a):
        self.p.setdefault(a, a)
        while self.p[a] != a: self.p[a] = self.p[self.p[a]]; a = self.p[a]
        return a
    def join(self, a, b): self.p[self.find(a)] = self.find(b)

U = Union()
names = {}                                                                          # point -> [names]
pins = []                                                                           # (ref, pin no, pin name, point)
def name(point, n, strong): names.setdefault(point, []).append((strong, n))

def transform(rot, mirror):
    a = math.radians(rot); ca, sa = round(math.cos(a)), round(math.sin(a))
    def f(x, y):
        y = -y; x, y = x * ca + y * sa, -x * sa + y * ca
        if mirror == "x": y = -y
        if mirror == "y": x = -x
        return x, y
    return f

def bus_members(n):
    m = re.fullmatch(r"(.*)\[(\d+)\.\.(\d+)\](.*)", n)
    if not m: return None
    a, b = int(m.group(2)), int(m.group(3))
    return [m.group(1) + str(i) + m.group(4) for i in range(min(a, b), max(a, b) + 1)]

def sheet(path, sname, parent_pins):
    root = parse(open(path, encoding="utf-8").read())
    S = lambda x, y: (sname, key(x, y))
    lib = {s[1]: s for s in kids(kid(root, "lib_symbols"), "symbol")}
    segs = []
    for w in kids(root, "wire"):
        p = [(float(q[1]), float(q[2])) for q in kid(w, "pts")[1:]]
        U.join(S(*p[0]), S(*p[1])); segs.append((p[0], p[1]))
    def on_seg(x, y):
        for (a, b) in segs:
            if min(a[0], b[0]) - 1e-3 <= x <= max(a[0], b[0]) + 1e-3 and min(a[1], b[1]) - 1e-3 <= y <= max(a[1], b[1]) + 1e-3:
                if abs((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) < 1e-3: U.join(S(x, y), S(*a))
    for j in kids(root, "junction"): on_seg(*at(j)[:2])
    for k in ("label", "global_label", "hierarchical_label"):
        for l in kids(root, k):
            x, y, _ = at(l); on_seg(x, y); n = l[1]
            if k == "label": name(S(x, y), sname + "/" + n, 2); name(S(x, y), "@" + sname + "/" + n, 9)
            elif k == "global_label": name(S(x, y), n, 3); name(S(x, y), "@G/" + n, 9)
            else:
                name(S(x, y), sname + "/" + n, 1)
                if n in parent_pins: U.join(S(x, y), parent_pins[n])
    for be in kids(root, "bus_entry"):                                              # (the wire end is joined by its label)
        pass
    for s in kids(root, "symbol"):
        lid = kid(s, "lib_id")[1]; sym = lib.get(lid)
        x0, y0, rot = at(s); mi = kid(s, "mirror"); T = transform(rot, mi[1] if mi else None)
        unit = int(kid(s, "unit")[1]) if kid(s, "unit") else 1
        ref = next((p[2] for p in kids(s, "property") if p[1] == "Reference"), "?")
        val = next((p[2] for p in kids(s, "property") if p[1] == "Value"), "")
        if sym is None: continue
        for part in kids(sym, "symbol"):
            m = re.search(r"_(\d+)_(\d+)$", part[1]); u = int(m.group(1)) if m else 0
            if u not in (0, unit): continue
            for pin in kids(part, "pin"):
                px, py, _ = at(pin); dx, dy = T(px, py); pt = S(x0 + dx, y0 + dy)
                on_seg(x0 + dx, y0 + dy)
                num = kid(pin, "number")[1]; pnm = kid(pin, "name")[1]
                if ref.startswith("#"): name(pt, val, 4); name(pt, "@G/" + val, 9)
                else: pins.append((ref, val, num, pnm, pt))
    subs = []
    for sh in kids(root, "sheet"):
        props = {p[1]: p[2] for p in kids(sh, "property")}
        f = props.get("Sheetfile") or props.get("Sheet file"); n = props.get("Sheetname") or props.get("Sheet name")
        pp = {}
        for pin in kids(sh, "pin"):
            x, y, _ = at(pin); on_seg(x, y); pp[pin[1]] = S(x, y)
        subs.append((os.path.join(os.path.dirname(path), f), n, pp))
    for f, n, pp in subs: sheet(f, n, pp)

def main():
    sheet(sys.argv[1], "Top", {})
    for p in list(names):                                                           # Same name : same net
        for strong, n in names[p]:
            if n.startswith("@"): U.join(p, ("name", n))
    for p in list(names):                                                           # A bus label's members
        for strong, n in names[p]:
            pass
    net = {}
    for p, ns in names.items():
        r = U.find(p)
        for strong, n in ns:
            if not n.startswith("@"): net.setdefault(r, set()).add((strong, n))
    def netname(pt):
        r = U.find(pt); ns = net.get(r)
        if ns: return sorted(ns, key=lambda t: (-t[0], len(t[1])))[0][1]
        return None
    pinsof = {}
    for ref, val, num, pnm, pt in pins: pinsof.setdefault((ref, val), []).append((num, pnm, pt))
    members = {}
    for ref, val, num, pnm, pt in pins:
        r = U.find(pt); members.setdefault(r, []).append(f"{ref}.{num}")
    want = sys.argv[2:]
    for (ref, val), ps in sorted(pinsof.items(), key=lambda t: (re.sub(r"\d", "", t[0][0]), int(re.sub(r"\D", "", t[0][0]) or 0))):
        if want and ref not in want: continue
        print(f"{ref} {val}")
        for num, pnm, pt in sorted(ps, key=lambda t: int(t[0]) if t[0].isdigit() else 999):
            n = netname(pt)
            if n is None:
                others = [m for m in members.get(U.find(pt), []) if m != f"{ref}.{num}"]
                n = ("-> " + " ".join(others[:6])) if others else "(none)"
            print(f"    {num:>3} {pnm:<10} {n}")

main()
