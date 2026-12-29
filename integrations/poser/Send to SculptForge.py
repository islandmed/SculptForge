# -*- coding: utf-8 -*-
# RAMWorks SculptForge Bridge for Poser  v0.1  -  Poser 11 / 12 / 13 / 14  (Python 2.7 and 3.x)
# A free gift from RAMWorks & Claude.  CC BY 4.0, https://creativecommons.org/licenses/by/4.0/
# Changed for SculptForge: installed and set up by SculptForge (no program or folder to choose), hands the mesh to a
# SculptForge that is already open, and reads only the file SculptForge's Send back writes.
from __future__ import print_function
import os, sys, json, subprocess, time
import poser

PNU_TO_M = 2.62128          # 1 Poser Native Unit = 8.6 ft = 2.62128 m (SculptForge works in metres)
# Written by SculptForge when it sets this script up (File > DAZ Studio and Poser).
SF_FOLDER = u"@SF_FOLDER@"
SF_PROGRAM = u"@SF_PROGRAM@"

# ---------------------------------------------------------------- settings
def _cfg_path():
    base = None
    try: base = poser.PrefsLocation()
    except Exception: base = None
    if not base or not os.path.isdir(base):
        base = os.path.expanduser("~")
    return os.path.join(base, "RAMWorks_SculptForgeBridge.json")

def load_cfg():
    try:
        with open(_cfg_path(), "r") as f: return json.load(f)
    except Exception: return {}

def save_cfg(c):
    try:
        with open(_cfg_path(), "w") as f: json.dump(c, f, indent=1)
    except Exception as e: print("SculptForge Bridge: couldn't save settings:", e)

# ---------------------------------------------------------------- little dialogs (work in Poser 11 and up)
def msg(text):
    try: poser.DialogSimple.MessageBox(text)
    except Exception: print(text)

def yes_no(text):
    try: return bool(poser.DialogSimple.YesNo(text))
    except Exception: return True

def ask_text(message, default=""):
    try:
        d = poser.DialogTextEntry(message=message)
        try: d.SetText(default)
        except Exception: pass
        if d.Show(): return d.Text()
        return None
    except Exception:
        return default

def clean(s):
    return "".join(ch if (ch.isalnum() or ch in "_-") else "_" for ch in str(s))

# ---------------------------------------------------------------- what to work on
def pick_target(for_send=True):
    """Returns (kind, actor, figure). kind = 'figure' (unimesh) or 'actor'."""
    scene = poser.Scene()
    act = scene.CurrentActor()
    if act is None:
        msg("Select a figure or prop first."); return None
    fig = None
    try:
        if act.IsBodyPart(): fig = act.ItsFigure()
    except Exception: fig = None
    if fig is None:
        try:
            if act.IsProp() or act.Geometry(): return ("actor", act, None)
        except Exception: pass
        msg("\"%s\" has no geometry." % act.Name()); return None
    try: has_uni = fig.UnimeshInfo() is not None
    except Exception: has_uni = False
    # BODY (and other grouping actors) carry no mesh of their own: go straight to the whole figure
    try:
        g = act.Geometry()
        part_has_mesh = g is not None and g.NumVertices() > 0
    except Exception:
        part_has_mesh = False
    if has_uni and (act.Name() == "BODY" or not part_has_mesh):
        return ("figure", act, fig)
    if not part_has_mesh:
        msg("\"%s\" has no geometry of its own - select a body part or the figure." % act.Name()); return None
    if has_uni:
        if yes_no("Work on the WHOLE figure \"%s\"?\n\nYes = whole figure (full-body morph)\nNo = just the body part \"%s\""
                  % (fig.Name(), act.Name())):
            return ("figure", act, fig)
    return ("actor", act, None)

def base_geometry(kind, act, fig):
    """The unposed, unmorphed base mesh (what morphs are measured from)."""
    if kind == "figure":
        info = fig.UnimeshInfo()
        return info[0], info
    return act.Geometry(), None

# ================================================================ SEND TO SCULPTFORGE
def sculptforge_running():
    # SculptForge writes the time (seconds) into alive.txt every two seconds while it is open.
    try:
        with open(os.path.join(SF_FOLDER, "alive.txt"), "r") as f:
            return abs(time.time() - int(f.readline())) < 10
    except Exception:
        return False

def remove(path):
    try: os.remove(path)
    except Exception: pass

def write_obj(geom, path):
    verts = geom.Vertices()
    tverts = geom.TexVertices()
    sets = geom.Sets()
    tsets = geom.TexSets()
    polys = geom.Polygons()
    tpolys = geom.TexPolygons()
    out = []
    out.append("# RAMWorks SculptForge Bridge (Poser) - metres")
    for v in verts:
        out.append("v %.6f %.6f %.6f" % (v.X() * PNU_TO_M, v.Y() * PNU_TO_M, v.Z() * PNU_TO_M))
    for t in tverts:
        out.append("vt %.6f %.6f" % (t.U(), t.V()))
    cur = None
    for i, p in enumerate(polys):
        try: m = p.MaterialName()
        except Exception: m = None
        if m and m != cur:
            out.append("g " + clean(m)); out.append("usemtl " + clean(m)); cur = m
        s, n = p.Start(), p.NumVertices()
        vi = sets[s:s + n]
        if tpolys and i < len(tpolys) and tpolys[i].NumTexVertices() == n:
            ts = tpolys[i].Start()
            ti = tsets[ts:ts + n]
            out.append("f " + " ".join("%d/%d" % (a + 1, b + 1) for a, b in zip(vi, ti)))
        else:
            out.append("f " + " ".join(str(a + 1) for a in vi))
    with open(path, "w") as f:
        f.write("\n".join(out) + "\n")
    return len(verts)

def main():
    cfg = load_cfg()
    tgt = pick_target(True)
    if not tgt: return
    kind, act, fig = tgt
    name = clean(fig.Name() if kind == "figure" else act.Name())
    folder = os.path.join(SF_FOLDER, "poser_to_sculptforge")
    if not os.path.isdir(folder): os.makedirs(folder)
    manifest = os.path.join(folder, "manifest.json")
    remove(manifest)
    remove(os.path.join(SF_FOLDER, "sculptforge_to_poser", RETURN_NAME))   # no stale sculpt from an earlier trip

    geom, info = base_geometry(kind, act, fig)
    path = os.path.join(folder, "figure.obj")
    n = write_obj(geom, path)

    cfg["last"] = {"kind": kind, "actor": act.Name(), "figure": fig.Name() if fig else "",
                   "file": path, "verts": n, "time": time.time()}
    save_cfg(cfg)

    with open(manifest, "w") as f:
        json.dump({"format": "sculptforge-poser", "version": 1, "revision": int(time.time() * 1000),
                   "sender": "poser", "objects": [{"name": name, "file": "figure.obj"}]}, f)
    print("SculptForge Bridge: sent %s (%d points)" % (path, n))
    if sculptforge_running(): return   # the open SculptForge loads it by itself

    try:
        if SF_PROGRAM.endswith(".app"):   # macOS
            subprocess.Popen(["/usr/bin/open", "-a", SF_PROGRAM])
        else:
            subprocess.Popen([SF_PROGRAM], cwd=os.path.dirname(SF_PROGRAM))
    except Exception as e:
        msg("The figure is waiting for SculptForge, but SculptForge couldn't be started from here:\n%s\n\n"
            "Open it yourself: the figure loads by itself." % e)

main()
