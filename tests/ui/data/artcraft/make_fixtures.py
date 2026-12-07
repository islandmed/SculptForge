#!/usr/bin/env python3
# Writes the small models tests/ui/artcraft_bridge.sfui lists (a cube as a GLB, a truncated GLB, a text OBJ).
import json, struct, sys
from pathlib import Path

out = Path(__file__).resolve().parent / "models"
out.mkdir(exist_ok=True)
corners = [(x, y, z) for z in (0, 1) for y in (0, 1) for x in (0, 1)]
faces = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
tris = [t for q in faces for t in ((q[0], q[1], q[2]), (q[0], q[2], q[3]))]
pos = b"".join(struct.pack("<3f", *[c * 3.0 for c in corners[i]]) for t in tris for i in t)
doc = {"asset": {"version": "2.0"}, "buffers": [{"byteLength": len(pos)}],
       "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": len(pos)}],
       "accessors": [{"bufferView": 0, "componentType": 5126, "count": len(tris) * 3, "type": "VEC3"}],
       "meshes": [{"primitives": [{"attributes": {"POSITION": 0}}]}], "nodes": [{"mesh": 0}],
       "scenes": [{"nodes": [0]}], "scene": 0}
j = json.dumps(doc).encode()
j += b" " * (-len(j) % 4)
glb = b"glTF" + struct.pack("<II", 2, 12 + 8 + len(j) + 8 + len(pos)) + struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(pos), 0x004E4942) + pos
(out / "robot.glb").write_bytes(glb)
(out / "broken.glb").write_bytes(glb[:-9])
obj = ["v %g %g %g" % c for c in corners] + ["f %d %d %d %d" % tuple(i + 1 for i in q) for q in faces]
(out / "crate.obj").write_text("\n".join(obj) + "\n")
# The same cube with its top face missing: an open surface (a remesh must close it first, not tear its border).
obj = ["v %g %g %g" % c for c in corners] + ["f %d %d %d %d" % tuple(i + 1 for i in q) for q in faces[:5]]
(out / "lid_off.obj").write_text("\n".join(obj) + "\n")
