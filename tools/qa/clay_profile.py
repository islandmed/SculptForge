#!/usr/bin/env python3 -I
"""Clay variants: height profiles per brush per version, as SVG charts and a table.

  clay_profile.py OUT_DIR LABEL=LOG [LABEL=LOG ...]

Each LOG is the output of `ctest -V -R clay_profile` (tests/test_clay_variants.cpp prints CLAYCSV lines when
SF_CLAY_PROFILE_OUT is set). Writes OUT_DIR/profile-<brush>.svg (one chart per brush, a line per version),
OUT_DIR/profile-<version>.svg (one chart per version, a line per brush) and OUT_DIR/profile.md (the numbers).
"""
import sys, os

COLORS = ["#c0392b", "#2471a3", "#1e8449", "#b9770e", "#7d3c98"]
COLS = ["peak", "w10", "w50", "w90", "edge", "flat", "volume", "corner", "reach"]


def read(path):
    out = {}
    for line in open(path, errors="replace"):
        i = line.find("CLAYCSV,")
        if i < 0:
            continue
        f = line[i:].rstrip("\n").split(",")
        name = f[1]
        vals = [float(x) for x in f[2:11]]
        z = [float(x) for x in f[11].split()]
        h = [float(x) for x in f[12].split()]
        out[name] = dict(zip(COLS, vals), z=z, h=h)
    return out


def chart(path, title, series):
    W, H, L, B, T = 640, 360, 56, 40, 40
    xs = [z for _, d, _ in series for z in d["z"]]
    ys = [h for _, d, _ in series for h in d["h"]]
    if not xs:
        return
    x0, x1, y1 = min(xs), max(xs), max(max(ys), 0.05) * 1.1
    px = lambda x: L + (x - x0) / (x1 - x0) * (W - L - 16)
    py = lambda y: H - B - y / y1 * (H - B - T)
    s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" font-family="sans-serif" font-size="12">',
         f'<rect width="{W}" height="{H}" fill="#fff"/>', f'<text x="{L}" y="22" font-size="15" font-weight="bold">{title}</text>']
    for k in range(0, 5):
        y = y1 * k / 4
        s.append(f'<line x1="{L}" x2="{W-16}" y1="{py(y):.1f}" y2="{py(y):.1f}" stroke="#ddd"/><text x="6" y="{py(y)+4:.1f}">{y:.2f}</text>')
    for x in (-2, -1, 0, 1, 2):
        s.append(f'<line x1="{px(x):.1f}" x2="{px(x):.1f}" y1="{T}" y2="{H-B}" stroke="#eee"/><text x="{px(x)-6:.1f}" y="{H-B+16}">{x}</text>')
    s.append(f'<text x="{L}" y="{H-8}">across the stroke (brush radii)     height (radii)</text>')
    for n, (label, d, c) in enumerate(series):
        pts = " ".join(f"{px(z):.1f},{py(h):.1f}" for z, h in zip(d["z"], d["h"]))
        s.append(f'<polyline fill="none" stroke="{c}" stroke-width="2.2" points="{pts}"/>')
        s.append(f'<rect x="{W-190}" y="{T+n*18-10}" width="12" height="3" fill="{c}"/><text x="{W-172}" y="{T+n*18-6}">{label}</text>')
    s.append("</svg>")
    open(path, "w").write("\n".join(s))


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    runs = []
    for a in sys.argv[2:]:
        label, path = a.split("=", 1)
        runs.append((label, read(path)))
    keys = list(runs[0][1].keys())  # "scene/brush"
    scenes = list(dict.fromkeys(k.split("/")[0] for k in keys))
    for b in keys:
        chart(f"{out}/profile-{b.replace(' ', '-').replace('/', '-')}.svg", f"{b}: height across the stroke",
              [(lab, r[b], COLORS[i % 5]) for i, (lab, r) in enumerate(runs) if b in r])
    for lab, r in runs:
        for sc in scenes:
            chart(f"{out}/profile-{lab}-{sc}.svg", f"{lab}, {sc}: the four Clay brushes",
                  [(b.split("/")[1], r[b], COLORS[i % 5]) for i, b in enumerate([k for k in r if k.startswith(sc + "/")])])
    md = ["| version | scene / brush | " + " | ".join(COLS) + " |", "|---|---|" + "---|" * len(COLS)]
    for lab, r in runs:
        for b, d in r.items():
            md.append(f"| {lab} | {b} | " + " | ".join(f"{d[c]:.3f}" for c in COLS) + " |")
    open(f"{out}/profile.md", "w").write("\n".join(md) + "\n")
    print("\n".join(md))


main()
