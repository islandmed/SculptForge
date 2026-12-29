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

# ================================================================ GET FROM SCULPTFORGE
def read_points(path):
    pts = []
    with open(path, "r") as f:
        for line in f:
            if line.startswith("v "):
                p = line.split()
                pts.append((float(p[1]) / PNU_TO_M, float(p[2]) / PNU_TO_M, float(p[3]) / PNU_TO_M))
    return pts

def set_target(actor, morph, deltas):
    """Create (or replace) a morph dial on one actor. deltas: list of (dx,dy,dz) per actor vertex, in PNU."""
    parm = actor.Parameter(morph)
    if parm is None:
        actor.SpawnTarget(morph)
        parm = actor.Parameter(morph)
    if parm is None: raise RuntimeError("couldn't create the morph on " + actor.Name())
    for i, d in enumerate(deltas):
        parm.SetMorphTargetDelta(i, d[0], d[1], d[2])
    return parm

def main():
    cfg = load_cfg()
    path = os.path.join(SF_FOLDER, "sculptforge_to_poser", RETURN_NAME)
    if not os.path.isfile(path):
        msg("There's no sculpt waiting yet:\n%s\n\nIn SculptForge click  Send back to Poser  (top bar).\n"
            "Then run this script again." % path)
        return
    tgt = pick_target(False)
    if not tgt: return
    kind, act, fig = tgt
    geom, info = base_geometry(kind, act, fig)
    base = geom.Vertices()
    pts = read_points(path)
    if len(pts) != len(base):
        msg("The sculpt has %d points, but the selected item has %d.\n\nA morph needs the same points in the same order:\n"
            " - was it remeshed / decimated / dynamic topology in SculptForge?\n - is a different item selected?"
            % (len(pts), len(base)))
        return
    default = clean(fig.Name() if kind == "figure" else act.Name()) + "_SF_01"
    morph = ask_text("Name for the new morph dial:", default)
    if not morph: return
    morph = clean(morph)

    # deltas against the unposed, unmorphed base
    d_all = [(p[0] - v.X(), p[1] - v.Y(), p[2] - v.Z()) for p, v in zip(pts, base)]
    moved = sum(1 for d in d_all if abs(d[0]) + abs(d[1]) + abs(d[2]) > 1e-7)

    if kind == "actor":
        parm = set_target(act, morph, d_all)
        parm.SetValue(1.0)
        where = act.Name()
    else:
        actors, vinfo = info[1], info[2]
        made = []
        for a, idx in zip(actors, vinfo):
            dl = [d_all[k] for k in idx]
            if not any(abs(d[0]) + abs(d[1]) + abs(d[2]) > 1e-7 for d in dl): continue
            set_target(a, morph, dl)
            made.append(a)
        if not made:
            msg("Nothing moved - the sculpt matches the base mesh."); return
        # one master dial in BODY that drives every part's morph
        master = None
        try:
            body = fig.Actor("BODY")
            master = body.Parameter(morph) or body.CreateValueParameter(morph)
            for a in made:
                p = a.Parameter(morph)
                vop = p.AddValueOperation(poser.kValueOpTypeCodeDELTAADD, master)
                try: vop.SetDelta(1.0)
                except Exception: pass
                p.SetValue(0.0)
            master.SetValue(1.0)
            where = "BODY (master dial for %d parts)" % len(made)
        except Exception as e:
            print("SculptForge Bridge: master dial not made:", e)
            for a in made: a.Parameter(morph).SetValue(1.0)
            where = "%d body parts (one dial each - no master dial)" % len(made)
    poser.Scene().DrawAll()
    msg("Morph \"%s\" created on %s.\n%d of %d points moved.\n\nSave it with the figure or as a morph injection to keep it."
        % (morph, where, moved, len(base)))

main()
