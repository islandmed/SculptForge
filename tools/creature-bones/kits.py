# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The other built-in insert sets, designed here like the Creature bones (pieces.py): "Eyes", "Ears and fins" and
# "Hard-surface bits". Original signed-distance designs from simple forms (no reference meshes, scans, stock models
# or third-party packs). Metres, +Y up (Insert lays +Y along the surface normal), +Z forward; every piece is one
# closed piece that sits on y = 0 with a base that blends into the surface it lands on.
import math
from sdf import (Chain, add, clamp, ellipsoid, length, lerp, round_box, round_cone, sample_curve, smax, smin, smoothstep,
                 sphere, ssub, sub, torus_xz)
from pieces import curved_tube, rot_x, scaled


def cyl_y(p, c, r, half, round_r=0.0):
    """A cylinder along y about c, radius r, half height `half`, its rims rounded by round_r."""
    dx = math.hypot(p[0] - c[0], p[2] - c[2]) - r + round_r
    dy = abs(p[1] - c[1]) - half + round_r
    return min(max(dx, dy), 0.0) + math.hypot(max(dx, 0.0), max(dy, 0.0)) - round_r


# ---------------------------------------------------------------- eyes
def eyeball(p, c, r, pupil="round", look=0.0):
    """A ball of radius r at c looking along +Y turned by `look` about x: a raised iris disc, a groove around it and a
    pupil dent (round, or a slit for a cat or a snake)."""
    q = rot_x(p, c, look) if look else p
    d = sphere(q, c, r)
    d = smin(d, ellipsoid(q, (c[0], c[1] + r * 0.93, c[2]), (r * 0.5, r * 0.2, r * 0.5)), r * 0.12)  # the cornea's bulge
    d = ssub(d, torus_xz(q, (c[0], c[1] + r * 0.99, c[2]), r * 0.42, r * 0.13), r * 0.1)  # the iris's rim
    if pupil == "slit":
        d = ssub(d, ellipsoid(q, (c[0], c[1] + r * 1.12, c[2]), (r * 0.15, r * 0.25, r * 0.4)), r * 0.05)
    else:
        d = ssub(d, sphere(q, (c[0], c[1] + r * 1.22, c[2]), r * 0.3), r * 0.05)
    return d


def round_eye(p):
    d = eyeball(p, (0.0, 0.03, 0.0), 0.03)
    d = smin(d, ellipsoid(p, (0.0, 0.006, 0.0), (0.052, 0.014, 0.046)), 0.012)  # the lids' skirt
    d = smin(d, torus_xz(p, (0.0, 0.037, 0.0), 0.0345, 0.0075), 0.011)  # the lids' rim round the ball
    return d


def slit_eye(p):
    d = eyeball(p, (0.0, 0.03, 0.0), 0.03, pupil="slit")
    d = smin(d, ellipsoid(p, (0.0, 0.006, 0.0), (0.058, 0.014, 0.05)), 0.012)
    d = smin(d, torus_xz(p, (0.0, 0.036, 0.0), 0.0345, 0.007), 0.011)
    d = smin(d, ellipsoid(p, (0.0, 0.048, -0.032), (0.04, 0.012, 0.016)), 0.014)  # a heavy brow ridge over it
    return d


def lidded_eye(p):
    c = (0.0, 0.03, 0.0)
    d = eyeball(p, c, 0.029, pupil="round", look=0.0)
    # the lids: two thin shells round the ball, an upper one coming down over the iris and a low lower one
    shell = abs(length(sub(p, c)) - 0.0325) - 0.0035
    upper = smax(shell, -p[2], 0.002)  # the z > 0 half
    upper = smax(upper, -(p[1] - 0.012), 0.002)  # not below the socket
    lower = smax(shell, p[2] + 0.017, 0.002)  # the z < -0.017 sliver
    lower = smax(lower, -(p[1] - 0.012), 0.002)
    d = smin(d, smin(upper, lower, 0.004), 0.003)
    d = smin(d, ellipsoid(p, (0.0, 0.006, 0.0), (0.052, 0.014, 0.05)), 0.012)
    d = smin(d, ellipsoid(p, (0.0, 0.047, 0.026), (0.036, 0.008, 0.012)), 0.01)  # a puffy upper lid's fold
    return d


def _stalk_curve(t): return (0.0, 0.085 * t, 0.045 * (1 - math.cos(t * 1.4)) * 1.4)
_stalk = curved_tube(24, _stalk_curve, lambda t: 0.015 * (1 - 0.35 * t) + 0.003 * math.sin(t * 9))


def stalk_eye(p):
    tip = _stalk_curve(1.0)
    d = _stalk(p)
    d = smin(d, ellipsoid(p, (0.0, 0.006, 0.0), (0.03, 0.012, 0.03)), 0.014)  # the base
    # the ball on the end looks along +Z (turned a quarter about x, a little up)
    d = smin(d, eyeball(p, (tip[0], tip[1] + 0.012, tip[2] + 0.004), 0.027, look=-1.35), 0.008)
    return d


def bulge_eye(p):
    """A frog's or a chameleon's eye: a socket dome, a ball in it and a ring of skin."""
    d = ellipsoid(p, (0.0, 0.01, 0.0), (0.05, 0.036, 0.05))
    d = smin(d, eyeball(p, (0.0, 0.04, 0.0), 0.027), 0.002)
    d = ssub(d, torus_xz(p, (0.0, 0.056, 0.0), 0.0285, 0.004), 0.004)  # the lid's seam round the ball
    d = smin(d, torus_xz(p, (0.0, 0.034, 0.0), 0.038, 0.008), 0.01)  # a ridge round the socket
    return d


def compound_eye(p):
    """An insect's compound eye: a dome of hexagonal facets."""
    d = sphere(p, (0.0, 0.0, 0.0), 0.036)
    d = smax(d, -p[1] + 0.0, 0.004)  # a hemisphere
    if d > -0.006 and d < 0.004:
        # a hex lattice of raised facets from three cosine waves 120 degrees apart, strongest on the top
        k = 2 * math.pi / 0.0082
        s = 0.0
        for a in (0.0, 2.0944, 4.1888):
            s += math.cos(k * (p[0] * math.cos(a) + p[2] * math.sin(a)))
        d -= 0.0009 * (s / 3.0 + 0.5) * smoothstep(0.0, 0.012, p[1] + 0.002)
    d = smin(d, cyl_y(p, (0.0, 0.002, 0.0), 0.042, 0.004, 0.003), 0.008)  # the rim it sits in
    return d


# ---------------------------------------------------------------- ears and fins (thin pieces: the plate faces +Z)
def _concha(d, p, c, r, k):
    return ssub(d, ellipsoid(p, c, r), k)


def _elf_curve(t): return (0.012 * t * t, 0.16 * t, -0.03 * t * t)
_elf = curved_tube(32, _elf_curve, lambda t: 0.032 * (1 - t) ** 0.8 + 0.0035)


def pointed_ear(p):
    d = _elf(scaled(p, (0, 0, 0), (1.0, 1.0, 3.6)))
    d = smin(d, ellipsoid(p, (0.0, 0.016, 0.0), (0.03, 0.022, 0.014)), 0.014)  # the base
    d = smin(d, round_cone(p, (0.03, 0.03, -0.002), (0.012, 0.13, -0.014), 0.004, 0.0015), 0.008)  # a ridge along the rim
    d = _concha(d, p, (-0.002, 0.07, 0.016), (0.014, 0.05, 0.012), 0.01)
    return d


def round_ear(p):
    d = ellipsoid(p, (0.0, 0.052, 0.0), (0.046, 0.052, 0.011))
    d = smin(d, ellipsoid(p, (0.0, 0.012, 0.0), (0.024, 0.018, 0.014)), 0.016)
    d = _concha(d, p, (0.0, 0.054, 0.0165), (0.033, 0.037, 0.012), 0.012)  # the bowl
    return d


def _cat_curve(t): return (0.0, 0.1 * t, -0.012 * t * t)
_cat = curved_tube(20, _cat_curve, lambda t: 0.036 * (1 - t) ** 0.9 + 0.003)


def cat_ear(p):
    d = _cat(scaled(p, (0, 0, 0), (1.0, 1.0, 3.2)))
    d = smin(d, ellipsoid(p, (0.0, 0.01, 0.0), (0.04, 0.02, 0.014)), 0.012)
    d = ssub(d, round_cone(p, (0.0, 0.02, 0.026), (0.0, 0.082, 0.02), 0.022, 0.003), 0.008)  # the hollow
    d = smin(d, round_cone(p, (0.0, 0.088, -0.001), (0.0, 0.112, -0.003), 0.0022, 0.0018), 0.004)  # a little tuft's tip
    return d


def _bat_curve(t): return (0.0, 0.2 * t, -0.04 * t * t + 0.012 * math.sin(t * 3.1))
_bat = curved_tube(40, _bat_curve, lambda t: 0.045 * math.sin(math.pi * (0.12 + 0.88 * (1 - t)) * 0.5) ** 0.9 * (1 - t) ** 0.35
                   + 0.0025)


def bat_ear(p):
    d = _bat(scaled(p, (0, 0, 0), (1.0, 1.0, 5.0)))
    d = smin(d, ellipsoid(p, (0.0, 0.014, 0.0), (0.034, 0.022, 0.012)), 0.014)
    for x in (-0.017, 0.0, 0.017):  # ribs of cartilage up the front
        d = smin(d, round_cone(p, (x * 1.1, 0.02, 0.006), (x * 0.45, 0.16 - abs(x) * 1.5, 0.0), 0.0042, 0.0014), 0.006)
    return d


def frill(p):
    """A fan of spines and skin, like a lizard's head frill or a fish's fin."""
    r = math.hypot(p[0], p[1] - 0.012)
    ang = math.atan2(p[0], p[1] - 0.012)
    scallop = 0.012 * (math.cos(ang * 11) * 0.5 - 0.5)
    sector = max((r - (0.115 + scallop)), (abs(ang) - 1.05) * max(r, 0.02)) * 0.9
    d = smax(sector, abs(p[2]) - 0.0042, 0.003)
    for i in range(-3, 4):
        a = i * 0.32
        tip = (0.115 * math.sin(a), 0.012 + 0.12 * math.cos(a), 0.0)
        d = smin(d, round_cone(p, (0.0, 0.012, 0.0), tip, 0.0075, 0.0038), 0.005)  # a spine each
    d = smin(d, ellipsoid(p, (0.0, 0.01, 0.0), (0.03, 0.02, 0.012)), 0.014)
    return d


def dorsal_fin(p):
    """A sail along z: a swept-back fin with spines (the plate faces +X, the fin's front is +Z)."""
    t = clamp((p[2] + 0.08) / 0.16, 0.0, 1.0)
    height = 0.115 * (math.sin(math.pi * t ** 0.62)) ** 1.1 * (1 - 0.25 * t)
    top = (p[1] - 0.012 - height) * 0.75
    d = smax(top, abs(p[0]) - (0.0042 + 0.003 * (1 - clamp(p[1] / 0.05, 0.0, 1.0))), 0.003)
    d = smax(d, abs(p[2] + 0.0) - 0.08, 0.003)
    d = smax(d, -p[1] - 0.0, 0.0)
    for z0, z1, h in ((0.056, 0.04, 0.115), (0.03, 0.002, 0.118), (0.0, -0.034, 0.1), (-0.03, -0.062, 0.07)):
        d = smin(d, round_cone(p, (0.0, 0.006, z0), (0.0, h, z1), 0.0065, 0.0034), 0.005)
    d = smin(d, ellipsoid(p, (0.0, 0.008, 0.0), (0.014, 0.014, 0.075)), 0.012)  # the root along the back
    return d


# ---------------------------------------------------------------- hard-surface bits (kept sharp: not quad-remeshed)
def _hex2(x, z, r):
    """A hexagon (corners pointing along x), 'radius' r to the flat sides; roughly a distance."""
    k = (-0.866025404, 0.5, 0.577350269)
    x, z = abs(x), abs(z)
    m = 2.0 * min(k[0] * x + k[1] * z, 0.0)
    x, z = x - m * k[0], z - m * k[1]
    x -= clamp(x, -k[2] * r, k[2] * r)
    z -= r
    return math.hypot(x, z) * (1.0 if z > 0 else -1.0)


def hex_bolt(p):
    h = _hex2(p[0], p[2], 0.0225)
    w = (h, abs(p[1] - 0.0155) - 0.0105)
    d = min(max(w[0], w[1]), 0.0) + math.hypot(max(w[0], 0.0), max(w[1], 0.0)) - 0.0012
    d = smax(d, sphere(p, (0.0, -0.012, 0.0), 0.0445), 0.0012)  # the head's chamfer (a big sphere clips the corners)
    d = smin(d, cyl_y(p, (0.0, 0.0035, 0.0), 0.031, 0.0035, 0.0012), 0.0008)  # the washer
    d = ssub(d, cyl_y(p, (0.0, 0.0265, 0.0), 0.0075, 0.0035, 0.0012), 0.0008)  # a socket
    return d


def rivet(p):
    d = sphere(p, (0.0, 0.0, 0.0), 0.0205)
    d = smax(d, -p[1], 0.0)
    d = smin(d, cyl_y(p, (0.0, 0.0017, 0.0), 0.032, 0.0017, 0.0008), 0.0008)  # the flange it sits on
    return d


def _gear2(x, z, teeth, r_root, r_tip):
    r = math.hypot(x, z)
    a = math.atan2(z, x)
    s = clamp(math.cos(a * teeth) * 3.2, -1.0, 1.0)  # a trapezoid wave: flat tips, flat roots
    return (r - lerp(r_root, r_tip, 0.5 + 0.5 * s)) * 0.75


def gear(p):
    d2 = _gear2(p[0], p[2], 14, 0.0345, 0.0425)
    w = (d2, abs(p[1] - 0.009) - 0.009)
    d = min(max(w[0], w[1]), 0.0) + math.hypot(max(w[0], 0.0), max(w[1], 0.0)) - 0.0006
    d = smin(d, cyl_y(p, (0.0, 0.013, 0.0), 0.016, 0.013, 0.002), 0.003)  # the hub
    d = ssub(d, cyl_y(p, (0.0, 0.012, 0.0), 0.0075, 0.02, 0.0), 0.001)  # the bore
    for i in range(6):  # lightening holes
        a = i * math.pi / 3
        d = ssub(d, cyl_y(p, (0.0245 * math.cos(a), 0.01, 0.0245 * math.sin(a)), 0.0042, 0.02, 0.0), 0.0008)
    return d


def _elbow_pts():
    pts = [(0.0, 0.0, 0.0), (0.0, 0.03, 0.0)]
    for i in range(1, 13):  # a quarter turn of radius 0.045 from straight up to straight along +z
        a = i / 12 * math.pi / 2
        pts.append((0.0, 0.03 + 0.045 * math.sin(a), 0.045 * (1 - math.cos(a))))
    pts.append((0.0, 0.075 + 0.0, 0.045 + 0.03))
    return pts
_elbow_chain = Chain(_elbow_pts(), [0.0165] * len(_elbow_pts()))


def pipe_elbow(p):
    d = _elbow_chain(p)
    d = smin(d, cyl_y(p, (0.0, 0.004, 0.0), 0.027, 0.004, 0.0012), 0.001)  # the flange it stands on
    pq = (p[0], p[2] - 0.075, 0.075 - p[1])  # the flange on the other end faces +z
    d = smin(d, cyl_y(pq, (0.0, 0.0, 0.0), 0.027, 0.004, 0.0012), 0.001)
    for y in (0.016, 0.045):  # two bands round the first leg
        d = smin(d, cyl_y(p, (0.0, y, 0.0), 0.0205, 0.0028, 0.001), 0.0008)
    return d


def vent(p):
    d = round_box(p, (0.0, 0.007, 0.0), (0.055, 0.007, 0.038), 0.002)
    d = smin(d, round_box(p, (0.0, 0.0125, 0.0), (0.047, 0.0045, 0.03), 0.0015), 0.0)
    for i in range(7):  # slots, sunk into the face
        z = -0.0225 + i * 0.0075
        d = ssub(d, round_box(p, (0.0, 0.0185, z), (0.037, 0.005, 0.0033), 0.0018), 0.001)
    for sx in (-1, 1):  # the corner screws
        for sz in (-1, 1):
            d = ssub(d, cyl_y(p, (sx * 0.0505, 0.014, sz * 0.0335), 0.0028, 0.0025, 0.0), 0.0006)
    return d


def piston(p):
    d = cyl_y(p, (0.0, 0.034, 0.0), 0.0215, 0.034, 0.003)  # the barrel
    d = smin(d, cyl_y(p, (0.0, 0.0035, 0.0), 0.026, 0.0035, 0.0012), 0.001)  # the foot
    d = ssub(d, torus_xz(p, (0.0, 0.018, 0.0), 0.0222, 0.0032), 0.001)  # a groove round the barrel
    for y in (0.05, 0.062):  # two bands
        d = smin(d, cyl_y(p, (0.0, y, 0.0), 0.0243, 0.003, 0.001), 0.0008)
    d = smin(d, cyl_y(p, (0.0, 0.1, 0.0), 0.0085, 0.05, 0.0016), 0.0012)  # the rod
    d = smin(d, sphere(p, (0.0, 0.147, 0.0), 0.0135), 0.002)  # its eye
    d = ssub(d, cyl_y(rot_x(p, (0.0, 0.147, 0.0), math.pi / 2), (0.0, 0.147, 0.0), 0.005, 0.02, 0.0), 0.001)  # the pin hole
    return d


def grounded(f):
    """The piece cut flat on y = 0: where it stands on the surface (a base that runs below would be open at the mesher's bounds)."""
    return lambda p: smax(f(p), -p[1], 0.0015)


# name, sdf, bounds lo, bounds hi, cell size (m), mirror about x = 0, quad target (0 = keep the mesher's quads)
EYES = [
    ("Round eye", round_eye, (-0.07, -0.02, -0.07), (0.07, 0.07, 0.07), 0.0012, True, 1800),
    ("Slit eye", slit_eye, (-0.07, -0.02, -0.07), (0.07, 0.07, 0.07), 0.0012, True, 1800),
    ("Lidded eye", lidded_eye, (-0.07, -0.02, -0.07), (0.07, 0.07, 0.07), 0.0012, False, 1800),
    ("Eye stalk", stalk_eye, (-0.05, -0.02, -0.05), (0.05, 0.15, 0.11), 0.0012, True, 1600),
    ("Bulging eye", bulge_eye, (-0.08, -0.02, -0.08), (0.08, 0.075, 0.08), 0.0013, True, 1800),
    ("Compound eye", compound_eye, (-0.06, -0.02, -0.06), (0.06, 0.05, 0.06), 0.0009, False, 5000),
]
EARS = [
    ("Pointed ear", pointed_ear, (-0.06, -0.02, -0.04), (0.07, 0.19, 0.04), 0.0016, False, 1400),
    ("Round ear", round_ear, (-0.07, -0.02, -0.04), (0.07, 0.12, 0.04), 0.0014, True, 1400),
    ("Cat ear", cat_ear, (-0.06, -0.02, -0.04), (0.06, 0.13, 0.05), 0.0018, True, 0),
    ("Bat ear", bat_ear, (-0.07, -0.02, -0.04), (0.07, 0.23, 0.04), 0.0016, True, 1600),
    ("Frill", frill, (-0.14, -0.02, -0.03), (0.14, 0.14, 0.03), 0.0018, True, 2200),
    ("Dorsal fin", dorsal_fin, (-0.03, -0.02, -0.1), (0.03, 0.14, 0.1), 0.0016, False, 1600),
]
HARDWARE = [
    ("Hex bolt", hex_bolt, (-0.045, -0.005, -0.045), (0.045, 0.034, 0.045), 0.0015, True, 0),
    ("Rivet", rivet, (-0.04, -0.005, -0.04), (0.04, 0.028, 0.04), 0.0013, True, 0),
    ("Gear", gear, (-0.05, -0.005, -0.05), (0.05, 0.03, 0.05), 0.0021, False, 0),
    ("Pipe elbow", pipe_elbow, (-0.03, -0.005, -0.03), (0.03, 0.11, 0.11), 0.0023, True, 0),
    ("Vent", vent, (-0.065, -0.005, -0.05), (0.065, 0.03, 0.05), 0.0022, True, 0),
    ("Piston", piston, (-0.04, -0.005, -0.04), (0.04, 0.17, 0.04), 0.0023, False, 0),
]

# set id -> (display name, pieces)
SETS = {name: (title, [(n, grounded(f), *rest) for n, f, *rest in pcs])
        for name, title, pcs in (("eyes", "Eyes", EYES), ("ears-and-fins", "Ears and fins", EARS),
                                 ("hard-surface-bits", "Hard-surface bits", HARDWARE))}
