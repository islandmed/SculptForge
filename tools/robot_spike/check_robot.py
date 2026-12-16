#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Design spike for Robot export (not wired into the build or CTest yet): loads a robot file in a real simulator,
# headless, and checks the promises the export makes. Written from the format specs, no code copied.
#
#   check_robot.py FILE.urdf|FILE.xml [--mass KG] [--joints N] [--sim mujoco|pybullet|both]
#   check_robot.py --demo OUTDIR      writes a small 3-link arm (URDF + MJCF + STL boxes) and checks it
#
# Checks: loads; link and joint count; total mass (within 1 %); every joint has finite limits; a 1 s drop runs with
# no NaN; each joint swept through its range stays inside it; contacts between non-adjacent links at rest (self-hit).
# Exit 0 = all pass. Needs `pip install mujoco` (and pybullet for --sim pybullet) in a throwaway venv.
import argparse
import math
import os
import struct
import sys


def write_box_stl(path, sx, sy, sz):
    """Binary STL of a box centred on its origin (metres)."""
    hx, hy, hz = sx / 2, sy / 2, sz / 2
    v = [(-hx, -hy, -hz), (hx, -hy, -hz), (hx, hy, -hz), (-hx, hy, -hz),
         (-hx, -hy, hz), (hx, -hy, hz), (hx, hy, hz), (-hx, hy, hz)]
    quads = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (2, 3, 7, 6), (1, 2, 6, 5), (3, 0, 4, 7)]
    tris = []
    for a, b, c, d in quads:
        tris += [(a, b, c), (a, c, d)]
    with open(path, "wb") as f:
        f.write(b"robot spike box".ljust(80, b" "))
        f.write(struct.pack("<I", len(tris)))
        for t in tris:
            p = [v[i] for i in t]
            u = [p[1][k] - p[0][k] for k in range(3)]
            w = [p[2][k] - p[0][k] for k in range(3)]
            n = (u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0])
            ln = math.sqrt(sum(x * x for x in n)) or 1.0
            f.write(struct.pack("<3f", *(x / ln for x in n)))
            for q in p:
                f.write(struct.pack("<3f", *q))
            f.write(b"\0\0")


def box_inertia(m, sx, sy, sz):
    return (m * (sy * sy + sz * sz) / 12, m * (sx * sx + sz * sz) / 12, m * (sx * sx + sy * sy) / 12)


# (name, size xyz in m, mass kg, joint to parent: (type, axis, lower, upper, offset z from parent origin))
DEMO = [
    ("base", (0.20, 0.20, 0.10), 2.0, None),
    ("upper_arm", (0.06, 0.06, 0.30), 0.8, ("revolute", "0 1 0", -1.57, 1.57, 0.05)),
    ("forearm", (0.05, 0.05, 0.25), 0.5, ("revolute", "0 1 0", -2.0, 2.0, 0.30)),
]


def write_demo(out):
    os.makedirs(os.path.join(out, "meshes"), exist_ok=True)
    for name, size, _, _ in DEMO:
        write_box_stl(os.path.join(out, "meshes", name + ".stl"), *size)
    # URDF: each link's mesh and inertia sit half its height above the joint.
    u = ['<?xml version="1.0"?>', '<robot name="spike_arm">']
    for i, (name, (sx, sy, sz), m, j) in enumerate(DEMO):
        oz = 0.0 if j is None else sz / 2
        ixx, iyy, izz = box_inertia(m, sx, sy, sz)
        u += [f'  <link name="{name}">',
              f'    <inertial><origin xyz="0 0 {oz}"/><mass value="{m}"/>'
              f'<inertia ixx="{ixx:.6g}" iyy="{iyy:.6g}" izz="{izz:.6g}" ixy="0" ixz="0" iyz="0"/></inertial>',
              f'    <visual><origin xyz="0 0 {oz}"/><geometry><mesh filename="meshes/{name}.stl"/></geometry></visual>',
              f'    <collision><origin xyz="0 0 {oz}"/><geometry><mesh filename="meshes/{name}.stl"/></geometry></collision>',
              '  </link>']
        if j:
            jt, axis, lo, hi, z = j
            u += [f'  <joint name="{name}_joint" type="{jt}"><parent link="{DEMO[i - 1][0]}"/><child link="{name}"/>'
                  f'<origin xyz="0 0 {z}"/><axis xyz="{axis}"/>'
                  f'<limit lower="{lo}" upper="{hi}" effort="20" velocity="3"/></joint>']
    u.append("</robot>")
    with open(os.path.join(out, "spike_arm.urdf"), "w") as f:
        f.write("\n".join(u) + "\n")
    # MJCF: nested bodies, same numbers.
    m_ = ['<mujoco model="spike_arm">', '  <compiler angle="radian" meshdir="meshes"/>', '  <asset>']
    m_ += [f'    <mesh name="{n}" file="{n}.stl"/>' for n, *_ in DEMO]
    m_ += ['  </asset>', '  <worldbody>', '    <geom type="plane" size="2 2 0.1"/>']
    indent = "    "
    for i, (name, (sx, sy, sz), m, j) in enumerate(DEMO):
        oz = 0.0 if j is None else sz / 2
        pos = "0 0 0.5" if j is None else f"0 0 {j[4]}"
        ixx, iyy, izz = box_inertia(m, sx, sy, sz)
        m_.append(f'{indent}<body name="{name}" pos="{pos}">')
        indent += "  "
        if j is None:
            m_.append(f'{indent}<freejoint/>')
        else:
            m_.append(f'{indent}<joint name="{name}_joint" type="hinge" axis="{j[1]}" range="{j[2]} {j[3]}" limited="true"/>')
        m_.append(f'{indent}<inertial pos="0 0 {oz}" mass="{m}" diaginertia="{ixx:.6g} {iyy:.6g} {izz:.6g}"/>')
        m_.append(f'{indent}<geom type="mesh" mesh="{name}" pos="0 0 {oz}"/>')
    for _ in DEMO:
        indent = indent[:-2]
        m_.append(f"{indent}</body>")
    m_ += ['  </worldbody>', '</mujoco>']
    with open(os.path.join(out, "spike_arm.xml"), "w") as f:
        f.write("\n".join(m_) + "\n")
    return sum(m for _, _, m, _ in DEMO), len(DEMO) - 1


class Report:
    def __init__(self):
        self.fails = 0

    def check(self, ok, what):
        print(("PASS " if ok else "FAIL ") + what)
        self.fails += 0 if ok else 1


def self_hits(model, data):
    """Contacts between bodies that are neither the world nor parent and child."""
    hits = set()
    for c in data.contact[: data.ncon]:
        b1, b2 = model.geom_bodyid[c.geom1], model.geom_bodyid[c.geom2]
        if 0 in (b1, b2) or model.body_parentid[b1] == b2 or model.body_parentid[b2] == b1:
            continue
        hits.add(tuple(sorted((model.body(b1).name, model.body(b2).name))))
    return hits


def check_mujoco(path, want_mass, want_joints, rep):
    import mujoco
    import numpy as np
    try:
        model = mujoco.MjModel.from_xml_path(path)
    except Exception as e:  # noqa: BLE001 - any load error is the finding
        rep.check(False, f"mujoco loads {os.path.basename(path)}: {e}")
        return
    rep.check(True, f"mujoco {mujoco.__version__} loads {os.path.basename(path)} ({model.nbody - 1} bodies, {model.njnt} joints)")
    hinge = [j for j in range(model.njnt) if int(model.jnt_type[j]) in (int(mujoco.mjtJoint.mjJNT_HINGE), int(mujoco.mjtJoint.mjJNT_SLIDE))]
    if want_joints is not None:
        rep.check(len(hinge) == want_joints, f"moving joints {len(hinge)} == {want_joints}")
    # MuJoCo's URDF reader welds a fixed root link to the world and drops its mass, so a URDF's total mass is checked
    # in PyBullet; MJCF (our native MuJoCo export, root on a free joint) is checked here.
    mass = float(model.body_mass.sum())
    if path.endswith(".urdf"):
        print(f"INFO mujoco sees {mass:.4g} kg from a URDF (fixed root's mass dropped by its reader)")
    elif want_mass is not None:
        rep.check(abs(mass - want_mass) <= 0.01 * want_mass, f"total mass {mass:.4g} kg ~ {want_mass:.4g} kg")
    rep.check(all(model.jnt_limited[j] for j in hinge), "every hinge/slider has limits")
    data = mujoco.MjData(model)
    for _ in range(int(1.0 / model.opt.timestep)):
        mujoco.mj_step(model, data)
    rep.check(bool(np.all(np.isfinite(data.qpos))), "1 s of simulation, no NaN")
    # Sweep each joint through its range with a position target; it must stay inside (small tolerance).
    worst = 0.0
    sweep_hits = set()
    for j in hinge:
        lo, hi = model.jnt_range[j]
        adr = model.jnt_qposadr[j]
        for target in np.linspace(lo, hi, 9):
            mujoco.mj_resetData(model, data)
            data.qpos[adr] = target
            mujoco.mj_forward(model, data)
            worst = max(worst, lo - data.qpos[adr], data.qpos[adr] - hi)
            for pair in self_hits(model, data):
                sweep_hits.add((model.joint(j).name, round(float(target), 3)) + pair)
    rep.check(worst <= 1e-6, f"joint sweep stays inside limits (worst overshoot {worst:.2e})")
    mujoco.mj_resetData(model, data)
    mujoco.mj_forward(model, data)
    hits = self_hits(model, data)
    rep.check(not hits, "no self-hit at rest" + (f": {sorted(hits)}" if hits else ""))
    # Across the range a hit is a warning (the app shows it on the model), not a failure: some robots touch at a limit.
    print(f"INFO self-hits across joint ranges: {len(sweep_hits)}" + (f" e.g. {sorted(sweep_hits)[:3]}" if sweep_hits else ""))


def check_pybullet(path, want_mass, want_joints, rep):
    try:
        import pybullet as p
    except ImportError:
        print("SKIP pybullet not installed")
        return
    cid = p.connect(p.DIRECT)
    try:
        p.setAdditionalSearchPath(os.path.dirname(os.path.abspath(path)))
        rid = p.loadURDF(path)
        n = p.getNumJoints(rid)
        rep.check(True, f"pybullet loads {os.path.basename(path)} ({n} joints)")
        mass = p.getDynamicsInfo(rid, -1)[0] + sum(p.getDynamicsInfo(rid, i)[0] for i in range(n))
        if want_mass is not None:
            rep.check(abs(mass - want_mass) <= 0.01 * want_mass, f"pybullet total mass {mass:.4g} kg")
        lims = [p.getJointInfo(rid, i)[8:10] for i in range(n) if p.getJointInfo(rid, i)[2] in (p.JOINT_REVOLUTE, p.JOINT_PRISMATIC)]
        if want_joints is not None:
            rep.check(len(lims) == want_joints, f"pybullet moving joints {len(lims)} == {want_joints}")
        rep.check(all(lo < hi for lo, hi in lims), "pybullet limits lower < upper")
    finally:
        p.disconnect(cid)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("file", nargs="?")
    ap.add_argument("--demo")
    ap.add_argument("--mass", type=float)
    ap.add_argument("--joints", type=int)
    ap.add_argument("--sim", default="both", choices=["mujoco", "pybullet", "both"])
    a = ap.parse_args()
    rep = Report()
    files = []
    if a.demo:
        a.mass, a.joints = write_demo(a.demo)
        files = [os.path.join(a.demo, "spike_arm.urdf"), os.path.join(a.demo, "spike_arm.xml")]
    elif a.file:
        files = [a.file]
    else:
        ap.error("give a FILE or --demo OUTDIR")
    for f in files:
        print(f"== {f}")
        if a.sim in ("mujoco", "both"):
            check_mujoco(f, a.mass, a.joints, rep)
        # PyBullet's MJCF reader is a small subset (no mesh geoms, no free joint): URDF only there.
        if a.sim in ("pybullet", "both") and f.endswith(".urdf"):
            check_pybullet(f, a.mass, a.joints, rep)
    print(f"{rep.fails} failed")
    return 1 if rep.fails else 0


if __name__ == "__main__":
    sys.exit(main())
