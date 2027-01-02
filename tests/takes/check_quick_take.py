#!/usr/bin/env python3
# ui_picture_stroke_quick: plays quick_stroke.sfui twice (without and with SF_STROKE_LOG) and quick_parts.sfui with dabs left out, in the app's own loop.
# ui_picture_stroke_quick_parts ("quick_parts"): quick_parts.sfui where the card can't move the picture, against today's stroke, to the bit.
# ui_picture_stroke_turned, ui_picture_stroke_turned_more ("turned", "turned_more": three strokes, and a second Part): presses after the view turned while
# strokes wait. A press where a waiting stroke has carved the outline in: ui_picture_stroke_outline ("outline") with nothing behind, ui_picture_stroke_outline_behind
# ("outline_behind") with another ball behind, ui_picture_stroke_outline_seen ("outline_seen") where that ball is in the picture already; there too: the view moves under the pen.
# ui_picture_stroke_undone, ui_picture_stroke_undone_mirror ("undone", "undone_mirror"): the stroke in that strip taken back at once, and another one there.
# ui_picture_stroke_second_try, ui_picture_stroke_second_try_lift, ui_picture_stroke_second_try_seen ("second_try", "second_try_lift", "second_try_seen"): a press in
# that strip with six strokes waiting, while the stroke before it still catches up, after its lift, and where that stroke has already brought the ground there into the picture.
# ui_picture_stroke_second_try_places ("second_try_places"): where those three press, measured once for them; a part run by hand without it measures itself.
# ui_picture_stroke_ahead ("ahead"): the takes of a picture taken while the pen rests, before the press; ui_picture_stroke_ahead_changes ("changes"): it is thrown away
# as soon as anything it shows has changed; ui_picture_stroke_ahead_changes_seen ("blind"): the control of that, which must see an old one.
# ui_picture_stroke_card, _card_changes, _card_old: the same for what a stroke's start leaves on the card, begun before the press.
#   check_quick_take.py APP TAKES_DIR OUT_DIR [quick_parts | turned | turned_more | outline | outline_behind | outline_seen | undone | undone_mirror | second_try_places | second_try | second_try_lift | second_try_seen | ahead | changes | blind | card | card_changes | card_old]
import glob, json, os, re, shutil, struct, subprocess, sys, time, zlib
from concurrent.futures import ThreadPoolExecutor

app, takes, root = sys.argv[1], sys.argv[2], sys.argv[3]
part = sys.argv[4] if len(sys.argv) > 4 else "quick"
shutil.rmtree(root, ignore_errors=True)
os.makedirs(root)  # (some parts write their script here before the first play)
fails = []
PLACES = os.path.join(os.path.dirname(os.path.abspath(root)), "second-try-places.json")


def play(name, take, size="1280x720", **more):
    out = os.path.join(root, name)
    user = os.path.join(out, "user")
    os.makedirs(user)
    env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_ISOLATE="1", SF_USER_DATA_DIR=user, SF_SCREEN_FIRST="1", SF_TAKE_TESTS="1",
               SF_SCREEN_FIRST_VERTICES="1000", SF_PICTURE_SOFTWARE="1")
    env.pop("SF_STROKE_LOG", None)
    env.update(more)
    began = time.monotonic()
    run = subprocess.run([app, "--benchmark-script", os.path.join(takes, take + ".sfui"), "--size", size, "--benchmark-out",
                          os.path.join(out, "take.csv"), "--benchmark-no-video", "--log-dir", out], cwd=out, env=env,
                         capture_output=True, text=True, timeout=1100)
    print(f"{name}: {time.monotonic() - began:.0f} s", flush=True)
    text = run.stdout + run.stderr
    fails.extend(f"{name}: {line}" for line in text.splitlines() if line.startswith("FAIL"))
    if run.returncode != 0:
        fails.append(f"{name}: exit code {run.returncode}:\n{text[-3000:]}")
    log = "".join(open(f, errors="replace").read() for f in glob.glob(os.path.join(out, "*.log")))
    fails.extend(f"{name}: {line}" for line in log.splitlines() if "WRONG:" in line)  # (what the app itself calls wrong is red in every play)
    return log, out


def want(name, log, text, times):
    if log.count(text) != times:
        fails.append(f"{name}: '{text}' {log.count(text)} times in the log, {times} wanted")


def done():
    for f in fails:
        print("FAIL", f)
    sys.exit(1 if fails else 0)


def quick():
    for name, more, times in (("quick", {}, 0), ("quick-log", {"SF_STROKE_LOG": "1"}, 1)):
        log, _ = play(name, "quick_stroke", SF_PICTURE_LAY_DELAY_MS="1500", SF_PICTURE_KEEP_S="3", **more)
        want(name, log, "number 2 on its picture, done again on the mesh", 1)
        want(name, log, "px of depth from what was shown", times)
        want(name, log, "moved by the card", 2)
        want(name, log, "of the card's memory given back", 2)
        between = log.split("of the card's memory given back")
        if len(between) < 2 or "the pen is near" not in between[1]:
            fails.append(f"{name}: the memory was not taken again as the pen came near, before the press")
        else:
            frames = int(between[1].split("memory taken in ")[1].split()[0])
            if frames > 12:  # (10 everywhere: a count of pieces, not of time)
                fails.append(f"{name}: the memory was taken in {frames} frames")
    # As people have it, with dabs left out: no two plays are alike then, so only the count says that the mesh got every other dab, once. (4: so few may wait that some are left out.)
    script = open(os.path.join(takes, "quick_parts.sfui")).read()
    thinned = os.path.join(root, "quick_parts_thinned")
    open(thinned + ".sfui", "w").write(script + "expect_value dabs_thinned > 0\n")
    log, _ = play("parts-thinned", thinned, SF_PICTURE_FAIL="2", SF_PICTURE_LATE="4", SF_STROKE_BACKLOG="4")
    want("parts-thinned", log, "no picture to paint on, the mesh takes this stroke (it would go by the processor)", 1)


def quick_parts():
    # Nobody gets the processor's picture: not where the card can't move it (seen at the first stroke's picture, known at the second's press), not where it isn't asked
    # to. The mesh takes the stroke, and it is today's to the bit. With SF_PICTURE_BY_PROCESSOR=1 the same strokes are on that picture (so the check above can fail).
    plays = (("today", {"SF_SCREEN_FIRST_VERTICES": "100000000"}, 0, 0, 0), ("parts", {"SF_PICTURE_FAIL": "2"}, 0, 1, 1), ("processor", {"SF_PICTURE_CARD": "0"}, 0, 0, 2),
             ("processor-may", {"SF_PICTURE_CARD": "0", "SF_PICTURE_BY_PROCESSOR": "1"}, 2, 0, 0))
    # (SF_STROKE_BACKLOG=0: the brush on the mesh leaves out waiting dabs to keep up with the pen, a stroke that waited for its picture has all of them.)
    outs = {}
    for name, more, moved, none, refused in plays:
        log, outs[name] = play(name, "quick_parts", SF_STROKE_BACKLOG="0", **more)
        want(name, log, "moved by the processor", moved)
        want(name, log, "no picture to paint on, the mesh takes this stroke (it would go by the processor)", none)
        want(name, log, "no picture to paint on", none)
        want(name, log, "not this one (by the processor)", refused)
        want(name, log, "not this one", 2 if name == "today" else refused)  # (today: a light model)
    # The picture comes late, and the pen has gone on: those dabs cross to the mesh too, in the frame loop and on the solver thread. Still today's to the bit.
    # KEEP the late plays (these two and the thinned one in quick()): with a dab dropped or made twice at the hand-over, both planted on purpose, only they were red.
    late = os.path.join(root, "quick_parts_late")
    open(late + ".sfui", "w").write(open(os.path.join(takes, "quick_parts.sfui")).read() + "expect_value dabs_handed_over > 8\n")
    for name, more in (("parts-late", {"SF_BACKGROUND_DABS": "0"}), ("parts-late-solver", {"SF_BACKGROUND_DABS": "1"})):
        log, outs[name] = play(name, late, SF_STROKE_BACKLOG="0", SF_PICTURE_FAIL="2", SF_PICTURE_LATE="4", **more)
        want(name, log, "no picture to paint on, the mesh takes this stroke (it would go by the processor)", 1)
    mesh = lambda name, which: open(os.path.join(outs[name], which + ".ply"), "rb").read()
    for name in outs:
        for stroke in ("alone", "parts"):
            if not all(os.path.exists(os.path.join(outs[n], f"{stroke}-{f}.ply")) for n in (name, "today") for f in ("before", "after")):
                fails.append(f"{name}: an export of {stroke} is missing")
            elif mesh(name, stroke + "-before") == mesh(name, stroke + "-after"):
                fails.append(f"{name}: the stroke {stroke} moved nothing")
            elif name != "processor-may" and mesh(name, stroke + "-after") != mesh("today", stroke + "-after"):
                fails.append(f"{name}: the stroke {stroke} is not today's")


def rows(path):  # of a binary file: the vertices as bytes, how many, one of them, and which of its values are x, y, z
    data = open(path, "rb").read()
    head, body = data.split(b"end_header\n", 1)
    lines = head.decode().split("\n")
    count = int(next(l for l in lines if l.startswith("element vertex")).split()[2])
    props = []
    for l in lines[next(i for i, l in enumerate(lines) if l.startswith("element vertex")) + 1:]:
        if not l.startswith("property"):
            break
        props.append(l.split()[1:])
    at = [i for i, p in enumerate(props) if p[1] in ("x", "y", "z")]
    if "format ascii 1.0" in lines:
        return body, count, None, at
    kinds = {"float": "f", "float32": "f", "double": "d", "uchar": "B", "uint8": "B", "char": "b", "short": "h", "ushort": "H", "int": "i", "uint": "I"}
    return body, count, struct.Struct("<" + "".join(kinds[p[0]] for p in props)), at


def points(path):  # x, y, z of every vertex
    body, count, row, at = rows(path)
    if row is None:
        return [tuple(float(v) for i, v in enumerate(row.split()) if i in at) for row in body.decode().split("\n")[:count]]
    return [tuple(v[i] for i in at) for v in row.iter_unpack(body[:row.size * count])]


def apart_there(quick, before, after):
    """Of the points a stroke moved, waited for (before, after): how many, how far at most, and how far off the same stroke among waiting ones left them (quick)."""
    (q, n, row, at), (b, n1, _, _), (a, n2, _, _) = (rows(p) for p in (quick, before, after))
    if not n == n1 == n2:
        return 0, 0.0, float("inf")
    size, moved, high, off = row.size, 0, 0.0, 0.0
    for i in range(0, size * n, size):
        if b[i:i + size] == a[i:i + size]:
            continue
        x, y, z = (row.unpack_from(m, i) for m in (q, b, a))
        far = max(abs(y[k] - z[k]) for k in at)
        if far > 0:
            moved, high, off = moved + 1, max(high, far), max(off, max(abs(x[k] - z[k]) for k in at))
    return moved, high, off


def apart(a, b):
    return max(max(abs(p - q) for p, q in zip(u, v)) for u, v in zip(a, b)) if len(a) == len(b) else float("inf")


# Strokes pressed on a turned view while those before are still being laid begin on the drawing of that view, and leave the mesh the same ones do that wait.
def turned(name, strokes, still, parts=False):
    """strokes: (yaw, x0, y0, x1, y1). still: the turned view stands before the press; else the press comes at once and gets one whole frame."""
    lines = ["run ui_look look=classic layout=classic", f"run new_sphere subdivisions={BALL}", "run part_rename to=Body index=0", "camera 0 0", "key f", "wait_idle 30"]
    if parts:
        lines += ["run part_append type=sphere name=Cover", "run transform scale=0.3,0.3,0.3 pivot=origin", "run transform translate=0.1,0.1,1.0",
                  "run part_select name=Body", "wait_idle 30"]
    begin = ["run open path=start.sfproj", "camera 0 0", "wait_idle 30", "brush_size 30", "wait 1"]
    lines += ["run save_project path=start.sfproj"] + begin
    done = ["wait_value picture_strokes_waiting == 0 60", "wait_value stroke_draining == 0 60", "wait_idle 30", "wait_value picture_strokes_before == 0 1"]

    def export(what):
        return ["run export_ply path=" + what + ".ply", "wait_idle 30"]

    def stroke(i):
        return "drag_frames " + " ".join(f"{v:.2f}" for v in strokes[i][1:]) + f" 8 {name}-{i + 1}"

    lines += export("before")
    for i, s in enumerate(strokes):
        if i:
            lines.append(f"wait_value picture_strokes_waiting == {i} 1")
            if s[0] != strokes[i - 1][0]:
                lines += [f"camera {s[0]} 0"] + (["wait_value view_moving == 0 60"] if still else [])
        lines.append(stroke(i))
    lines += done
    for i in range(len(strokes), 0, -1):
        lines += export(f"quick{i}") + ["key ctrl+z", "wait_idle 30"]
    lines += export("undone")
    for again in ("waited", "waited-again"):
        lines += begin
        for i, s in enumerate(strokes):
            if i and s[0] != strokes[i - 1][0]:
                lines += [f"camera {s[0]} 0", "wait 1", "wait_idle 30"]
            lines += [stroke(i)] + done + export(f"{again}{i + 1}")
    script = os.path.join(root, name + ".sfui")
    open(script, "w").write("\n".join(lines) + "\n")
    log, out = play(name, script[:-5], SF_PICTURE_LAY_DELAY_MS="3000", **({} if still else {"SF_STILL_FRAMES": "400"}))  # (the press, 200 ms after the turn, surely among them: a quick machine draws 130 frames in that)
    want(name, log, "the turned view's drawing with", 1)
    want(name, log, "the next one, on the turned drawing", 1)
    # Each stroke but the first, the turned one too, counts on from those before (its points come from them) and is done again on the mesh they left.
    for i in range(1, len(strokes)):
        want(name, log, f"number {i + 1} on its picture, done again on the mesh", 1)
    want(name, log, "on the turned drawing with the points of the one before", 1)
    want(name, log, "press: waits for", 0 if still else 1)
    want(name, log, "to its first dab: one whole frame of the turned view", 0 if still else 1)
    want(name, log, "on the mesh and with the renderer", 3 * len(strokes))
    names = ["before", "undone"] + [f"{k}{i + 1}" for k in ("quick", "waited", "waited-again") for i in range(len(strokes))]
    if not all(os.path.exists(os.path.join(out, n + ".ply")) for n in names):
        fails.append(f"{name}: an export is missing")
        return
    mesh = {n: points(os.path.join(out, n + ".ply")) for n in names}
    if apart(mesh["undone"], mesh["before"]) != 0:
        fails.append(f"{name}: as many undos as strokes don't give the mesh back")
    for i in range(1, len(strokes) + 1):
        high = apart(mesh[f"waited{i}"], mesh[f"waited{i - 1}" if i > 1 else "before"])
        off, own = apart(mesh[f"quick{i}"], mesh[f"waited{i}"]), apart(mesh[f"waited{i}"], mesh[f"waited-again{i}"])
        print(f"{name}: stroke {i} moves up to {high:.6f}; quick against waited {off:.6f}, the waited one against itself {own:.6f}")
        if not high > 0:
            fails.append(f"{name}: stroke {i} moved nothing")
        if off > (0 if i == 1 else 0.01 * high):  # (the first is the same stroke from the same view)
            fails.append(f"{name}: stroke {i} is not the one that waited: {off:.6f} apart, it moves {high:.6f}")


def png(path):  # 8 bits a channel, RGB or RGBA: (width, height, rows of grey)
    data = open(path, "rb").read()
    w, h, bits, kind = struct.unpack(">IIBB", data[16:26])
    assert data[:8] == b"\x89PNG\r\n\x1a\n" and bits == 8 and kind in (2, 6), path
    n, at, packed = (3 if kind == 2 else 4), 8, b""
    while at < len(data):
        size, = struct.unpack(">I", data[at:at + 4])
        if data[at + 4:at + 8] == b"IDAT":
            packed += data[at + 8:at + 8 + size]
        at += size + 12
    raw, rows, last, step = zlib.decompress(packed), [], bytearray(w * n), w * n + 1
    for y in range(h):
        f, row = raw[y * step], bytearray(raw[y * step + 1:(y + 1) * step])
        for i in range(len(row) if f else 0):
            a, b, c = row[i - n] if i >= n else 0, last[i], last[i - n] if i >= n else 0
            if f == 4:
                p = a + b - c
                da, db, dc = abs(p - a), abs(p - b), abs(p - c)
                guess = a if da <= db and da <= dc else b if db <= dc else c
            else:
                guess = (0, a, b, (a + b) // 2)[f]
            row[i] = (row[i] + guess) & 255
        rows.append([sum(row[x * n:x * n + 3]) / 3 for x in range(w)])
        last = row
    return w, h, rows


def edge(row):  # the outline's right side in a row of a picture: from the view's right border inwards, the first pixel that is no background any more
    for x in range(len(row) - 6, 2, -1):
        if abs(row[x] - row[x + 4]) > 25:
            return x + 2
    return None


strip = {}
INSIDE = 26
NAMES = ("window_w", "window_h", "canvas_edge_left_u", "canvas_edge_right_u", "canvas_edge_top_v")


def measured(begin, done):
    """Where the ball's outline is before the carving stroke and after it, asked of the app's own pictures: the places of the plays hold for any window and any panels."""
    if strip:
        return strip
    shot = ["wait_value view_shot == 1 1", "wait 0.5", "wait_idle 30"]
    values = [f"remember {v} {v}" for v in NAMES]

    def run(name, more):
        lines = ["run ui_look look=classic layout=classic", f"run new_sphere subdivisions={BALL}", "run part_rename to=Body index=0", "run save_project path=start.sfproj"]
        script = os.path.join(root, name + ".sfui")
        open(script, "w").write("\n".join(lines + begin + values + shot + more) + "\n")
        log, out = play(name, script[:-5], size="1000x640", SF_PICTURE_SHOTS=os.path.join(root, name + "-shot"))
        got = {v: float(log.split(f"remember {v} = ")[1].split()[0]) for v in NAMES}
        shots = sorted(glob.glob(os.path.join(root, name + "-shot-*-view.png")), key=lambda p: int(p.split("-")[-2]))
        return got, [png(p) for p in shots]

    got, shots = run("where", [])
    wide, _, first = shots[-1]  # (the app takes one by itself before the asked one, as soon as the first view has stood still)
    w, h = got["window_w"], got["window_h"]
    inside = (wide - (got["canvas_edge_right_u"] - got["canvas_edge_left_u"]) * w) / 2  # (canvas_edge_*: so many pixels inside the view)
    left, top = got["canvas_edge_left_u"] * w - inside, got["canvas_edge_top_v"] * h - inside
    outline = [(edge(row), y) for y, row in enumerate(first)]
    most = max(x for x, y in outline if x is not None)
    middle = [y for x, y in outline if x == most]
    y = middle[len(middle) // 2] + 30  # (a little under the ball's widest place, and the stroke comes from above it)
    x = edge(first[y])
    at = lambda px, py: f"{(left + px) / w:.5f} {(top + py) / h:.5f}"
    carve = lambda inside: ["hold alt", f"view_drag {at(x - inside, y - 65)} {at(x - inside, y + 15)} 0.4", "hold none"]
    # So far inside the outline that the pen stays on this ball to the end: what the outline lays free, nobody has seen. Near it (8 px) the pen itself comes
    # onto the ball behind once the outline has gone from under it, and that ground is in the picture before the next press.
    strip["carve"], strip["carve_onto"] = carve(INSIDE), carve(8)
    _, both = run("where-carved", strip["carve"] + done + shot)
    now = edge(both[-1][2][y])
    print(f"the outline in the row of the press: {x} px before the carving stroke, {now} after it, the ball's widest place {most}")
    if x - now < 6:
        fails.append(f"where: the carving stroke takes the outline in by {x - now} px, the plays need 6 or more")
    strip["press"] = [f"view_drag {at((x + now) / 2, y)} {at((x + now) / 2 + 104, y)} 0.6"]
    strip["press_onto"] = [f"view_drag {at(x - 7, y)} {at(x - 7 + 104, y)} 0.6"]
    return strip


BALL = 6  # (second_try: 9, 2.6 million points)


def scene(behind):
    """The ball whose outline is carved in, alone or before another one of the same Part, and how the plays on it begin and end."""
    view = ["camera 0 0", "look 0 0 0", "camera_distance 3.445", "wait_idle 30", "wait 1"]
    lines = ["run ui_look look=classic layout=classic", f"run new_sphere subdivisions={BALL}", "run part_rename to=Body index=0"]
    if behind:  # (it comes beside the first, 1.42 to the right: ten times bigger, then straight behind)
        lines += ["run part_append type=sphere name=Behind", "run transform scale=10,10,10 pivot=origin", "run transform translate=-14.2,0,-6",
                  "run part_select name=Body", "run part_merge_down", "wait_idle 30"]
    begin = ["run open path=start.sfproj", "wait_idle 30"] + view + ["brush_size 200", 'hover "##strength"', "wait 0.5", 'drag_item "##strength" 2000 0', "wait_value z_intensity == 100 60",
             "hover_window 0.5 0.5", "wait 1"]  # (the pointer rests on the slider, and then on the view, before it presses there: a press straight from elsewhere is ui_press_after_panel's matter)
    lines += ["run save_project path=start.sfproj"] + begin
    done = ["wait_value picture_strokes_waiting == 0 60", "wait_value stroke_draining == 0 60", "wait_idle 30", "wait_value picture_strokes_before == 0 1"]
    export = lambda what: ["run export_ply path=" + what + ".ply", "wait_idle 30"]
    undo = ["key ctrl+z", "wait_idle 30"]
    return lines, begin, done, export, undo


def carved(name, behind, seen=False):
    """A stroke carves the outline in, and the pen comes down in that strip before the stroke is laid. Where nobody has seen what is there only a new frame can say:
    another ball of the same Part (a stroke, as if waited for), or nothing (the pen waits beside the model, and no stroke is made).
    seen: the carving stroke itself ran onto the ball behind. That ground is in the picture, and the press is taken at once."""
    lines, begin, done, export, undo = scene(behind)
    places = measured(begin, done)
    carve, press = (places["carve_onto"], places["press_onto"]) if seen else (places["carve"], places["press"])
    lines += export("before") + carve + ["wait_value picture_strokes_waiting == 1 30"] + press
    if not behind:
        lines += ["wait_value picture_strokes_waiting == 1 30"]  # (the stroke still waits: nobody waited for it)
    lines += done
    strokes = 2 if behind else 1
    for i in range(strokes, 0, -1):
        lines += export(f"quick{i}") + undo
    lines += export("undone") + begin + carve + done + export("waited1") + press + done + export("waited2")
    script = os.path.join(root, name + ".sfui")
    open(script, "w").write("\n".join(lines) + "\n")
    log, out = play(name, script[:-5], size="1000x640", SF_PICTURE_LAY_DELAY_MS="3000")
    reason = "carved away there, what was behind it is not in the picture"
    want(name, log, "being laid: " + reason, 0 if seen else 1)  # (the press waits for a frame ...)
    want(name, log, "to its first dab: " + reason, 1 if behind and not seen else 0)  # (... and is a stroke only where that frame shows something)
    want(name, log, "the next one, on the turned drawing", 1 if behind and not seen else 0)
    want(name, log, "on the mesh and with the renderer", 2 * strokes)
    names = ["before", "undone", "waited1", "waited2"] + [f"quick{i + 1}" for i in range(strokes)]
    if not all(os.path.exists(os.path.join(out, n + ".ply")) for n in names):
        fails.append(f"{name}: an export is missing")
        return
    mesh = {n: points(os.path.join(out, n + ".ply")) for n in names}
    if apart(mesh["undone"], mesh["before"]) != 0:
        fails.append(f"{name}: undo doesn't give the mesh back")
    if not apart(mesh["quick1"], mesh["before"]) > 0:
        fails.append(f"{name}: the carving stroke moved nothing")
    if apart(mesh["quick1"], mesh["waited1"]) != 0:
        fails.append(f"{name}: the carving stroke is not the one that waited")
    if behind:  # (the balls' points: the first ball's lie within 1.5 of the middle)
        onto = sum(p != q for p, q in zip(mesh["before"], mesh["quick1"]) if sum(v * v for v in p) > 2.25)
        print(f"{name}: the carving stroke moved {onto} points of the ball behind")
        if (onto > 0) != seen:
            fails.append(f"{name}: the carving stroke moved {onto} points of the ball behind, this play wants {'some' if seen else 'none'}")
    high = apart(mesh["waited2"], mesh["waited1"])
    if behind:
        off = apart(mesh["quick2"], mesh["waited2"])
        print(f"{name}: the stroke in the strip moves up to {high:.6f}; quick against waited {off:.6f}")
        if not high > 0:
            fails.append(f"{name}: the stroke in the strip moved nothing, even waited for")
        if off > 0.01 * high:
            fails.append(f"{name}: the stroke in the strip is not the one that waited: {off:.6f} apart, it moves {high:.6f}")
    elif high != 0:
        fails.append(f"{name}: waited for, the press in the strip made a stroke: this play has the pen on the model")


def taken_back(name, mirrored):
    """The stroke in that strip goes on from the carving one, on a new drawing. It is undone at once, while the carving one still waits, and the pen comes down there
    again: that stroke must have nothing of the undone one."""
    lines, begin, done, export, undo = scene(True)
    places = measured(begin, done)
    carve, press = places["carve"], places["press"]
    if mirrored:
        begin = begin + ["key x", "wait_value symmetry_x == 1 5", "wait 0.5"]
        lines += begin[-3:]
    lines += carve + ["wait_value picture_strokes_waiting == 1 30"] + press + ["wait_value picture_strokes_waiting == 2 30", "key ctrl+z", "wait_value picture_strokes_dropped == 1 10"]
    lines += press + ["wait_value picture_strokes_waiting == 2 30"] + done + export("quick") + begin
    lines += carve + done + export("carved") + press + done + undo + press + done + export("waited")
    script = os.path.join(root, name + ".sfui")
    open(script, "w").write("\n".join(lines) + "\n")
    log, out = play(name, script[:-5], size="1000x640", SF_PICTURE_LAY_DELAY_MS="6000", SF_PICTURE_SYMMETRY="1")
    want(name, log, "taken back before it was on the mesh", 1)
    want(name, log, "the next one, on the turned drawing", 2)
    want(name, log, "with the points of the one before", 1)  # (the first press in the strip, and not the one after the undo)
    names = ["quick", "carved", "waited"]
    if not all(os.path.exists(os.path.join(out, n + ".ply")) for n in names):
        fails.append(f"{name}: an export is missing")
        return
    mesh = {n: points(os.path.join(out, n + ".ply")) for n in names}
    high, off = apart(mesh["waited"], mesh["carved"]), apart(mesh["quick"], mesh["waited"])
    print(f"{name}: the stroke in the strip moves up to {high:.6f}; after the undo, quick against waited {off:.6f}")
    if not high > 0:
        fails.append(f"{name}: the stroke in the strip moved nothing, even waited for")
    if off > 0.01 * high:
        fails.append(f"{name}: after the undo the stroke in the strip is not the one that waited: {off:.6f} apart, it moves {high:.6f}")


def second_try(name, catching=False, legs=2, held=True, before=5, more=2):
    """A press in that strip with six strokes waiting and more presses behind it. catching: it comes while the carving stroke is still catching up on the picture (the pen
    is up, its last dab is still to be placed), so its first try is itself a held one.
    Else after the carving stroke's lift. Either way that one goes there and back over so many legs, and the pen stands on every turn: its dabs lie the same in every play, however
    fast the machine is. (By the clock a turn fell between two frames, five to seven dabs came of one play, and what the press found was chance.) The longer it carves, the
    further the outline goes in. held (two legs): every dab is on the ball in front, what comes out behind has not been seen yet, the press waits for one whole frame.
    Not held (three): the last two dabs have gone onto the ball behind, on the side that faces the eye, so that ground is in the picture and the press begins at once.
    (Where the pen doesn't know that ball's own few points they land on its far side: nothing shows, and the press waits.) Either way its stroke is the one that waited
    for each before it."""
    global BALL
    BALL = 9
    lines, begin, done, export, _ = scene(True)
    if os.path.exists(PLACES):  # (ui_picture_stroke_second_try_places measured them for all three: each play of its own was a third of a test)
        strip.update(json.load(open(PLACES)))
    places = measured(begin, done)
    known = ["wait_value picture_coarse_known == 1 30"]  # (looked for a part each frame once the model is there: a press before that goes without)
    lines += known
    word = lambda play_line, s: "drag_path " + " ".join(play_line.split()[1:5]) + f" view S={s} steps={round(60 * s)}"
    first = [f"drag_path 0.47 {0.44 + 0.02 * i:.2f} 0.50 {0.45 + 0.02 * i:.2f} view S=0.1 steps=6" for i in range(before)]
    x0, y0, x1, y1 = places["carve"][1].split()[1:5]
    ends = (f"{x0} {y0}", f"{x1} {y1}")
    for i in range(legs):
        carve = (carve if i else []) + [f"drag_path {ends[i % 2]} {ends[(i + 1) % 2]} view S=0.2 steps=12 keep", "wait 0.1"]
    carve = ["hold alt"] + carve + ["release", "hold none"]
    press = [word(places["press"][0], 0.3)]
    # (catching: its last dab stays until the press comes, so it is still catching up then on any machine)
    lines += first + ["wait 0.6"] + ["picture_dab_hold"] * catching + carve + ([] if catching else ["wait 0.6"]) + press
    lines += [f"drag_path 0.47 {0.55 + 0.02 * i:.2f} 0.50 {0.56 + 0.02 * i:.2f} view S=0.1 steps=6" for i in range(more)] + done
    script = os.path.join(root, name + ".sfui")
    open(script, "w").write("\n".join(lines + export("quick")) + "\n")
    # The same strokes, each waited for: a play of its own beside it, and no lay in it is held up (seven times four seconds for nothing).
    twin = scene(True)[0] + known
    for one in first:
        twin += [one] + done
    twin += carve + done + export("carved") + press + done + export("waited")
    open(script[:-5] + "-waited.sfui", "w").write("\n".join(twin) + "\n")
    beside = ThreadPoolExecutor(1).submit(play, name + "-waited", script[:-5] + "-waited", size="1000x640", SF_STROKE_LOG="1", SF_STROKE_BACKLOG="0")
    log, out = play(name, script[:-5], size="1000x640", SF_PICTURE_LAY_DELAY_MS="4000", SF_STROKE_LOG="1", SF_STROKE_BACKLOG="0")
    if held:
        judged(name, catching, log)
    else:
        at_once(name, log, before + 1, catching)
    as_waited(name, log, out, before, more, *beside.result())


def still_catching(name, catching, lines):
    """lines: of the press log, from the carving stroke's press to the one in the strip. The first dab after any press is logged, whosever it is: the carving stroke's own,
    and once more when a dab of it lands after the press in the strip has come."""
    landing = [line for line in lines if "first dab placed after" in line]
    late = len(landing) > 1
    if catching and late:  # (the held dab, timed from the press that let it go)
        print(f"{name}: the carving stroke placed a dab {landing[-1].split('placed after ')[1].split(' ms')[0]} ms after the press had come")
    if late != catching:
        fails.append(f"{name}: this play wants the press {'while the stroke before still catches up' if catching else 'when the stroke before has caught up'}")


def at_once(name, log, strokes, catching):
    """Of the press log: the one in the strip, with so many strokes before it, began a stroke with no wait. (The first of all is not in it: nothing was waiting yet.)"""
    presses = [line for line in log.splitlines() if "strokes are being laid: " in line and "press: button 1" in line]
    for line in presses:
        print(f"{name}: {line[:200]}")
    if len(presses) < strokes or ": a stroke (" not in presses[strokes - 1]:
        fails.append(f"{name}: the press in the strip did not begin a stroke at once")
    want(name, log, "being laid: carved away there", 0)
    lines = [line for line in log.splitlines() if "press:" in line]
    here = [i for i, line in enumerate(lines) if "press: button 1" in line]
    if len(here) >= strokes:
        still_catching(name, catching, lines[here[strokes - 2]:here[strokes - 1]])


def as_waited(name, log, out, before, more, waited_log, waited_out):
    """The stroke in the strip is the one that waited for each stroke before it. The carving stroke must have its dabs in both, or the two lie on other ground.
    Were the dabs up to it asked for alike to the bit in both plays, every bit of it is the same. (The pen is played by the clock: a dab may be asked for one float step
    beside where the other play asked. Then within a hundredth of what the stroke moves.)"""
    dabs = lambda text: [int(line.split("picture stroke: ")[1].split()[0]) for line in text.splitlines() if "picture stroke: " in line and " dabs (" in line]
    quick, waited = dabs(log), dabs(waited_log)
    print(f"{name}: dabs of each stroke {quick}, waited for {waited}")
    if len(quick) != before + 2 + more or len(waited) != before + 2 or quick[:before + 2] != waited:
        fails.append(f"{name}: the strokes waited for have other dabs")
        return
    ply = [os.path.join(out, "quick.ply")] + [os.path.join(waited_out, n + ".ply") for n in ("carved", "waited")]
    if not all(os.path.exists(p) for p in ply):
        fails.append(f"{name}: an export is missing")
        return
    asked = lambda text: [line.split("its dabs as asked: ")[1].split()[0] for line in text.splitlines() if "its dabs as asked: " in line][:before + 2]
    if len(asked(log)) != before + 2 or len(asked(waited_log)) != before + 2:
        fails.append(f"{name}: the log doesn't say how the dabs were asked for")
        return
    alike = asked(log) == asked(waited_log)
    moved, high, off = apart_there(*ply)
    print(f"{name}: the stroke in the strip moves {moved} points by up to {high:.6f}; quick against waited {off:.9f}, the dabs asked for {'alike to the bit' if alike else 'a float step apart'}")
    if not high > 0:
        fails.append(f"{name}: the stroke in the strip moved nothing, even waited for")
    if off > (0.0 if alike else 0.01 * high):
        fails.append(f"{name}: the stroke in the strip is not the one that waited: {off:.6f} apart, it moves {high:.6f}")


def judged(name, catching, log):
    """Of the press log: the press in the strip came when it had to, and no more than one stroke landed before its first dab."""
    lines = [line for line in log.splitlines() if "press:" in line or "the turned view's drawing" in line or "on the mesh and with" in line]
    for line in lines:
        print(f"{name}: {line[:200]}")
    held = next((i for i, line in enumerate(lines) if "being laid: carved away there" in line), None)
    dab = next((i for i, line in enumerate(lines) if held is not None and i > held and "to its first dab" in line), None)
    if dab is None:
        fails.append(f"{name}: no press was held in the carved strip, or it never placed a dab")
        return
    carve = max((i for i, line in enumerate(lines[:held]) if ": a stroke (" in line), default=None)
    if carve is None:
        fails.append(f"{name}: no stroke began before the press in the strip was held")
        return
    still_catching(name, catching, lines[carve:held])
    # (Counted, not timed: a software card reads the picture slowly. Each stroke takes four seconds to land here, so a press that waits for them lets them all by.)
    landed = sum("on the mesh and with" in line for line in lines[held:dab])
    if landed > 1:
        fails.append(f"{name}: the press in the strip waited while {landed} strokes landed, wanted one whole frame")


def ahead():
    log, _ = play("ahead", "quick_ahead", SF_PICTURE_AHEAD="check")
    want("ahead", log, "(taken ahead)", 3)
    want("ahead", log, "taken now: the same to the bit", 3)
    want("ahead", log, "(begun ahead)", 3)
    want("ahead", log, "begun now: alike to the bit", 3)
    want("ahead", log, "NOT THE SAME", 0)
    log, _ = play("rest", "quick_ahead_rest")
    want("rest", log, "taken at rest: the view and the model's facts", 2)
    want("rest", log, "skipped (a take checks", 0)
    want("rest", log, "no picture is taken at rest here", 0)
    log, out = play("mirror", "quick_mirror_ahead", SF_PICTURE_SYMMETRY="1", SF_PICTURE_AHEAD="check")
    want("mirror", log, "(taken ahead)", 3)
    want("mirror", log, "taken now: the same to the bit", 3)
    want("mirror", log, "twins made at rest", 2)  # once a mesh: the first ball's is kept over the undo, the second ball's is new
    if not all(os.path.exists(os.path.join(out, n + ".ply")) for n in ("kept", "anew")):
        fails.append("mirror: an export is missing")
    else:
        kept, anew = points(os.path.join(out, "kept.ply")), points(os.path.join(out, "anew.ply"))
        if apart(kept, anew) != 0:
            fails.append(f"mirror: the stroke with the list kept over the undo is not the one with the list made anew: {apart(kept, anew):.6f} apart")
    want("mirror", log, "the mirrored points found their twins", 0)  # (never at the lay)
    want("mirror", log, "NOT THE SAME", 0)
    log, _ = play("restless", "quick_ahead_restless", SF_PICTURE_AHEAD="restless")
    want("restless", log, "no picture is taken at rest here", 2)
    want("restless", log, "skipped (a take checks", 0)


def balls():
    for name, top in (("ball-a", (230, 120, 60)), ("ball-b", (60, 150, 230))): # two Lit Spheres of one name
        rows = b"".join(b"\0" + bytes(int(c * (63 - y) / 63) for x in range(64) for c in top) for y in range(64))
        chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
        os.makedirs(os.path.join(root, name))
        with open(os.path.join(root, name, "Ball.png"), "wb") as f:
            f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 64, 64, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def changes():
    balls()
    log, _ = play("changes", "quick_ahead_changes", SF_PICTURE_AHEAD="check")
    want("changes", log, "NOT THE SAME", 0)
    if "taken now: the same to the bit" not in log:
        fails.append("changes: no picture was taken ahead at all")


def blind():
    balls()
    log, _ = play("blind", "quick_ahead_changes", SF_PICTURE_AHEAD="blind") # (without the count of uploads the same check must see an old picture)
    if "NOT THE SAME" not in log:
        fails.append("blind: the check doesn't see a Lit Sphere's contents changed")


def begun_first(take, presses):
    """The take, but its first presses come when the card is begun, however long the machine needs for that (a second is too short where the processor draws)."""
    text = open(os.path.join(takes, take + ".sfui")).read()
    text, found = re.subn(r"(?m)^(mouse_move .*\nwait 1\n)", r"\1wait_value picture_card_begun == 1 60\n", text, count=presses)
    if found != presses:
        fails.append(f"{take}: {found} presses after a rest found, {presses} wanted")
    script = os.path.join(root, take + "_begun")
    open(script + ".sfui", "w").write(text)
    return script


def card():
    # The card's side of a stroke's start is done ahead too, piece by piece, and is what the press would have made; without a picture taken ahead the press does it all.
    log, _ = play("card", begun_first("quick_ahead", 3), SF_PICTURE_AHEAD="begun")
    # (the pen also rests where no press follows, and a view that settles takes the next picture before the last one is through: that one is let go)
    def numbers(what):
        return re.findall(r"picture stroke: number (\d+) taken at rest " + what, log)
    rests, begun, gone = numbers("has its depths begun in"), numbers("is begun on the card, in"), numbers("let go before")
    lost = [n for n in rests[:-1] if n not in begun and n not in gone]
    if lost or len(begun) < 3 or len(set(begun)) != len(begun):
        fails.append(f"card: taken at rest {rests}, begun on the card {begun}, let go {gone}")
    want("card", log, "begun on the card ahead beside begun now: alike to the bit", 3)
    want("card", log, "NOT THE SAME", 0)
    want("card", log, "moved by the card", 3)
    # A disk that takes 3 s for the mark a crash needs: the card does nothing for a stroke before it is there, and no press waits for it.
    log, out = play("mark-slow", "quick_ahead", SF_PICTURE_AHEAD="begun", SF_PICTURE_MARK_MS="3000")
    want("mark-slow", log, "this session's mark is on disk after", 1)
    want("mark-slow", log, "moved by the card", 3)
    if "is begun on the card, in" in log.split("this session's mark is on disk after")[0]:
        fails.append("mark-slow: a stroke begun on the card before the mark was on disk")
    if os.path.exists(os.path.join(out, "user", "picture-strokes-in-use")):
        fails.append("mark-slow: the mark is still there after a normal close")
    log, _ = play("not-near", "quick_ahead", SF_PICTURE_AHEAD="0")
    want("not-near", log, "is begun on the card, in", 0)
    want("not-near", log, "moved by the card", 3)


def card_changes():
    balls()
    log, _ = play("card-changes", begun_first("quick_ahead_changes", 3), SF_PICTURE_AHEAD="begun")
    want("card-changes", log, "NOT THE SAME", 0)
    if "begun on the card ahead beside begun now: alike to the bit" not in log:
        fails.append("card-changes: nothing was begun on the card ahead")


def card_old():
    balls()
    log, _ = play("card-old", begun_first("quick_ahead_changes", 3), SF_PICTURE_AHEAD="begun-old") # (never thrown away: the same check must see an old one, after the undo)
    if "beside begun now: NOT THE SAME" not in log:
        fails.append("card-old: the check doesn't see what was begun on the model before the undo")


cross = [(0, 0.44, 0.44, 0.56, 0.50), (25, 0.44, 0.50, 0.56, 0.44)]  # the same two strokes for both turned parts
if part == "quick":
    quick()
elif part == "quick_parts":
    quick_parts()
elif part == "ahead":
    ahead()
elif part == "changes":
    changes()
elif part in ("card", "card_changes", "card_old"):
    {"card": card, "card_changes": card_changes, "card_old": card_old}[part]()
elif part == "blind":
    blind()
elif part == "turned":
    turned("turned", cross, still=True)
    turned("turned-at-once", cross, still=False)
elif part == "turned_more":
    turned("turned-three", cross + [(25, 0.46, 0.42, 0.52, 0.52)], still=True)
    # (with the second Part the view is drawn from twice as far: the ball's middle is at .381, .542 of the window then, its radius 120 px, the Cover's lower edge at .54)
    turned("turned-parts", [(0, 0.35, 0.60, 0.41, 0.66), (25, 0.35, 0.66, 0.41, 0.60)], still=True, parts=True)
elif part == "second_try":
    second_try("catching-up", catching=True)
    second_try("catching-up-seen", catching=True, legs=3, held=False, more=0)
elif part == "second_try_places":
    BALL = 9  # (as second_try)
    if os.path.exists(PLACES):
        os.remove(PLACES)
    _, begin, waits, _, _ = scene(True)  # (not `done`: at this level that is the function that ends the run)
    places = measured(begin, waits)
    if not fails:
        json.dump(places, open(PLACES, "w"))
elif part == "second_try_lift":
    second_try("after-the-lift", legs=2)
elif part == "second_try_seen":
    second_try("ground-seen", legs=3, held=False, more=0)  # (all it checks lies before the press in the strip)
elif part == "undone":
    taken_back("undone-strip", mirrored=False)
elif part == "undone_mirror":
    taken_back("undone-strip-mirrored", mirrored=True)
elif part == "outline":
    carved("carved-outline", behind=False)
elif part == "outline_behind":
    carved("carved-outline-behind", behind=True)
elif part == "outline_seen":
    carved("carved-outline-seen", behind=True, seen=True)

    # The view moves while the pen is down: the stroke ends there, as one undo step that gives the mesh back, and the next one is as ever.
    lines = ["run ui_look look=classic layout=classic", f"run new_sphere subdivisions={BALL}", "camera 0 0", "key f", "wait_idle 30", "brush_size 30", "wait 1"]
    laid = ["wait_value picture_strokes_waiting == 0 60", "wait_value stroke_draining == 0 60", "wait_idle 30"]
    shot = lambda what: ["run export_ply path=" + what + ".ply", "wait_idle 30"]
    undo = ["key ctrl+z", "wait_idle 30"]
    lines += shot("before")
    lines += ["stroke 0.40 0.42 0.56 0.46 0.5 hold", "wait 0.2", "camera 20 5", "wait 0.5", "release"] + laid + shot("one")
    lines += ["stroke 0.44 0.52 0.56 0.56 0.5"] + laid + shot("two") + undo + shot("one-again") + undo + shot("none-again")
    script = os.path.join(root, "turned-under-the-pen.sfui")
    open(script, "w").write("\n".join(lines) + "\n")
    log, out = play("turned-under-the-pen", script[:-5])
    want("turned-under-the-pen", log, "on the mesh and with the renderer", 2)
    if all(os.path.exists(os.path.join(out, n + ".ply")) for n in ("before", "one", "two", "one-again", "none-again")):
        mesh = {n: points(os.path.join(out, n + ".ply")) for n in ("before", "one", "two", "one-again", "none-again")}
        if not apart(mesh["one"], mesh["before"]) > 0 or not apart(mesh["two"], mesh["one"]) > 0:
            fails.append("turned-under-the-pen: a stroke moved nothing")
        if apart(mesh["one-again"], mesh["one"]) != 0 or apart(mesh["none-again"], mesh["before"]) != 0:
            fails.append("turned-under-the-pen: an undo doesn't give back the mesh before its stroke")
    else:
        fails.append("turned-under-the-pen: an export is missing")
else:
    fails.append(f"no such part: {part}")
done()
