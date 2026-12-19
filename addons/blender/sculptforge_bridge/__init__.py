# SculptForge bridge for Blender
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Send the selected meshes to SculptForge, sculpt them there, send them back: the objects update in
# place (transform, materials and modifiers kept), the way Bridge files work between sculpting apps. Ideas and the
# Bridge conventions come from GoB (github.com/JoseConseco/GoB, GPL) by Daniel Grauer, JoseConseco and
# contributors. The exchange itself (folder, manifest, Bridge reading and writing) is in exchange.py.
#
# What travels: positions (object space, with each object's matrix_world in the manifest), triangles
# and quads (n-gons as triangle fans), the active UV map, the active colour attribute (vertex paint),
# the sculpt mask (.sculpt_mask) and face sets (.sculpt_face_set, SculptForge's face groups).
#
# Gaussian splats (Blender 5.3+: point clouds of type 3D Gaussian Splat) travel the same way as standard 3DGS PLY
# files (splats.py): positions, scales, rotations, opacity and spherical harmonics, with the object's matrix_world
# beside them. Blender imports splats itself but cannot export them: File > Export > Gaussian Splats (.ply) here
# does, and a dropped .splat file (the compact web format) imports like a PLY. On older Blenders the splat parts
# say so and do nothing.
#
# The preference "Classic sculpting keys in Sculpt Mode" adds the classic keys to Blender's Sculpt Mode (classic_keys.py).

bl_info = {  # legacy add-on install (Blender 4.2+ reads blender_manifest.toml instead)
    "name": "SculptForge Bridge",
    "author": "SculptForge contributors",
    "version": (1, 3, 1),
    "blender": (4, 2, 0),
    "location": "3D View > Sidebar > SculptForge, Object menu, File > Import / Export",
    "description": "Send meshes and Gaussian splats to SculptForge and back, updating the objects in place",
    "doc_url": "https://sculptforge.app/guide/blender.html",
    "category": "Import-Export",
}

import contextlib
import math
import os
import tempfile
import time
import traceback

import bpy
import numpy as np
from bpy_extras.io_utils import ExportHelper, ImportHelper, poll_file_object_drop
from bpy.props import BoolProperty, CollectionProperty, EnumProperty, StringProperty

from . import exchange, classic_keys, splats as splat_io

ADDON_VERSION = ".".join(str(x) for x in bl_info["version"])  # (build_addon.py stamps bl_info with the manifest's)
APPLIED_KEY = "sculptforge_applied_modifiers"
MASK = ".sculpt_mask"
FACE_SETS = ".sculpt_face_set"


class _State:
    sent = False         # this session sent something: what SculptForge sends back loads by itself
    launched = 0.0       # when this session last started SculptForge (time.time())
    seen = -1            # revision last loaded (or present when the add-on started)
    message = ""         # last result, shown in the panel
    carried = []         # (seam edges, UV maps, UV maps that could not be carried) carried over by the receive in progress
    reset = []           # UV maps the receive in progress had to reset (rebuilt mesh, Carry seams and UV maps off)
    notes = []           # what the send in progress could not carry (Multires levels)


state = _State()


def prefs(context=None):
    context = context or bpy.context
    addon = context.preferences.addons.get(__package__)
    return addon.preferences if addon else None


def exchange_root(p=None):
    p = p or prefs()
    folder = p.exchange_folder if p else ""
    return bpy.path.abspath(folder) if folder else exchange.default_root()


# --------------------------------------------------------------------------------------------------
# Blender mesh -> arrays
# --------------------------------------------------------------------------------------------------


def _get(collection, prop, count, dtype, width=1):
    out = np.empty(count * width, dtype=dtype)
    if count:
        collection.foreach_get(prop, out)
    return out.reshape(-1, width) if width > 1 else out


def mesh_topology(me, mirrored=False):
    """(loops, face_polygon, faces) of the Bridge file faces for `me` (exchange.polygon_corners)."""
    starts = _get(me.polygons, "loop_start", len(me.polygons), np.int32)
    totals = _get(me.polygons, "loop_total", len(me.polygons), np.int32)
    loop_vert = _get(me.loops, "vertex_index", len(me.loops), np.int32)
    loops, face_poly = exchange.polygon_corners(starts, totals, mirrored)
    return loops, face_poly, exchange.faces_from_loops(loops, loop_vert), loop_vert


def mesh_arrays(me, mirrored):
    """Everything write_bridge takes, from a Blender mesh (object space)."""
    nv = len(me.vertices)
    loops, face_poly, faces, loop_vert = mesh_topology(me, mirrored)
    out = {"positions": _get(me.vertices, "co", nv, np.float32, 3), "faces": faces}
    safe = np.maximum(loops, 0)
    uv_layer = me.uv_layers.active
    if uv_layer is not None and len(me.loops):
        uv = _get(uv_layer.data, "uv", len(me.loops), np.float32, 2)
        out["uvs"] = uv[safe]
    color = me.color_attributes.active_color
    if color is not None and color.domain in {"POINT", "CORNER"}:
        rgba = _get(color.data, "color_srgb", len(color.data), np.float32, 4)
        if color.domain == "POINT":
            out["colors"] = rgba[:, :3]
        else:  # one colour per vertex: the mean of its corners
            sums = np.zeros((nv, 3))
            np.add.at(sums, loop_vert, rgba[:, :3])
            out["colors"] = sums / np.maximum(np.bincount(loop_vert, minlength=nv), 1)[:, None]
    mask = me.attributes.get(MASK)
    if mask is not None and mask.domain == "POINT" and mask.data_type == "FLOAT":
        out["mask"] = _get(mask.data, "value", nv, np.float32)
    sets = me.attributes.get(FACE_SETS)
    if sets is not None and sets.domain == "FACE" and sets.data_type == "INT":
        # Face sets start at 1; SculptForge's face groups at 0.
        out["groups"] = np.maximum(_get(sets.data, "value", len(me.polygons), np.int32)[face_poly] - 1, 0)
    return out


# --------------------------------------------------------------------------------------------------
# Arrays -> Blender mesh
# --------------------------------------------------------------------------------------------------


def set_geometry(me, positions, faces):
    """Replaces the mesh's geometry (materials stay; attributes go). Returns the loop of each face corner."""
    quad = faces[:, 3] != exchange.NO_INDEX
    totals = np.where(quad, 4, 3).astype(np.int32)
    starts = (np.cumsum(totals) - totals).astype(np.int32)
    loop_vert = faces[np.arange(4)[None, :] < totals[:, None]].astype(np.int32)
    me.clear_geometry()
    me.vertices.add(len(positions))
    me.vertices.foreach_set("co", np.ascontiguousarray(positions, dtype=np.float32).ravel())
    me.loops.add(len(loop_vert))
    me.loops.foreach_set("vertex_index", loop_vert)
    me.polygons.add(len(faces))
    me.polygons.foreach_set("loop_start", starts)
    try:
        me.polygons.foreach_set("loop_total", totals)  # read-only (and implied) in newer versions
    except (AttributeError, TypeError, RuntimeError):
        pass
    me.update(calc_edges=True)
    return np.where(np.arange(4)[None, :] < totals[:, None], starts[:, None] + np.arange(4)[None, :], -1)


def write_attributes(me, g, loops, corner, face_poly, names):
    """Received UVs, vertex paint, mask and face groups into `me`. `loops[i, s]` is the loop of corner s of face i
    and `corner[i, s]` the received face's corner at that vertex; `names` the attribute names to (re)use."""
    nl, nv = len(me.loops), len(me.vertices)
    valid = loops >= 0
    if g.uvs is not None and nl:
        layer = me.uv_layers.get(names.get("uv", "")) or me.uv_layers.active or me.uv_layers.new(name=names.get("uv") or "UVMap")
        uv = _get(layer.data, "uv", nl, np.float32, 2)
        picked = np.take_along_axis(g.uvs, corner[:, :, None].repeat(2, axis=2), axis=1)
        uv[loops[valid]] = picked[valid]
        layer.data.foreach_set("uv", uv.ravel())
        me.uv_layers.active = layer
    if g.colors is not None:
        name = names.get("color", "")
        attr = me.color_attributes.get(name) if name else None
        if attr is None or attr.domain not in {"POINT", "CORNER"}:
            attr = me.color_attributes.new(name or "Color", "FLOAT_COLOR", "POINT")
        rgba = np.ones((nv, 4), dtype=np.float32)
        rgba[:, :3] = g.colors
        if attr.domain == "CORNER":
            rgba = rgba[_get(me.loops, "vertex_index", nl, np.int32)]
        attr.data.foreach_set("color_srgb", rgba.ravel())
        me.color_attributes.active_color = attr
        try:
            me.color_attributes.render_color_index = me.color_attributes.active_color_index
        except (AttributeError, TypeError):
            pass
    mask = me.attributes.get(MASK)
    if g.mask is not None:
        if mask is None:
            mask = me.attributes.new(MASK, "FLOAT", "POINT")
        mask.data.foreach_set("value", g.mask.astype(np.float32))
    elif mask is not None:  # SculptForge leaves the mask out when nothing is masked
        me.attributes.remove(mask)
    if g.groups is not None and len(me.polygons):
        sets = me.attributes.get(FACE_SETS)
        if sets is None:
            sets = me.attributes.new(FACE_SETS, "INT", "FACE")
        values = _get(sets.data, "value", len(me.polygons), np.int32)
        values[face_poly] = g.groups + 1
        sets.data.foreach_set("value", values)


def carry_source(me, active):
    """What a rebuilt mesh can take over from `me` before its geometry goes: its seams and the UV maps other than
    `active` (the one SculptForge sends; "" when it sends none, then every map is carried). Per map, the pieces of
    the surface its UVs cut it into (the islands), so a new face can look up its own island only. None when there is
    nothing to carry."""
    others = [layer.name for layer in me.uv_layers if layer.name != active]
    ne, nl, nf, nv = len(me.edges), len(me.loops), len(me.polygons), len(me.vertices)
    seam = np.zeros(ne, dtype=bool)
    if ne:
        try:
            me.edges.foreach_get("use_seam", seam)
        except (TypeError, RuntimeError):
            seam = np.fromiter((e.use_seam for e in me.edges), dtype=bool, count=ne)
    if not others and not seam.any():
        return None
    src = {"co": _get(me.vertices, "co", nv, np.float32, 3).astype(np.float64), "layers": {}, "labels": {}, "seam_labels": None, "seam_near": None,
           "active": me.uv_layers.active.name if me.uv_layers.active else "",
           "render": next((layer.name for layer in me.uv_layers if layer.active_render), "")}
    if not len(me.loops):
        return src
    starts = _get(me.polygons, "loop_start", nf, np.int32)
    totals = np.diff(np.append(starts, nl)).astype(np.int32)  # (loop_total is gone in newer Blenders)
    me.calc_loop_triangles()
    nt = len(me.loop_triangles)
    src["tri_verts"] = _get(me.loop_triangles, "vertices", nt, np.int32, 3)
    src["tri_loops"] = _get(me.loop_triangles, "loops", nt, np.int32, 3)
    src["tri_poly"] = _get(me.loop_triangles, "polygon_index", nt, np.int32)
    src["layers"] = {name: _get(me.uv_layers[name].data, "uv", nl, np.float32, 2) for name in others}
    src["labels"], src["seam_labels"], src["seam_near"] = exchange.carry_pieces(
        starts, totals, _get(me.loops, "vertex_index", nl, np.int32), _get(me.loops, "edge_index", nl, np.int32), seam, src["layers"])
    return src


def _nearest_in(src):
    """`exchange.carry_maps`' nearest(tris, points): the closest of the old triangles `tris` to each point."""
    from mathutils import bvhtree
    old, tri_verts = src["co"], src["tri_verts"]

    def nearest(tris, points):
        tris = np.arange(len(tri_verts)) if tris is None else tris
        used, compact = np.unique(tri_verts[tris], return_inverse=True)
        tree = bvhtree.BVHTree.FromPolygons(old[used].tolist(), compact.reshape(-1, 3).tolist())
        hit = np.zeros((len(points), 3))
        index = np.zeros(len(points), dtype=np.int64)
        for i, q in enumerate(points.tolist()):
            location, _normal, found, _dist = tree.find_nearest(q)
            if found is None:  # (never for a mesh with triangles)
                location, found = q, 0
            hit[i] = location
            index[i] = found
        return tris[index], hit

    return nearest


def carry_over(me, src, active, sent=False):
    """Puts the seams and UV maps of `carry_source` on the rebuilt `me` (see exchange.carry_maps); `active` is the
    UV map to leave active, `sent` that SculptForge sent its UVs (they are in `me` already). Returns (number of
    seam edges, number of UV maps, names of the UV maps that could not be carried)."""
    nv, nl, nf, ne = len(me.vertices), len(me.loops), len(me.polygons), len(me.edges)
    co = _get(me.vertices, "co", nv, np.float32, 3).astype(np.float64)
    seams, maps, dropped = 0, 0, []
    if not nl or "tri_verts" not in src or not len(src["tri_verts"]):
        return seams, maps, list(src["layers"])
    starts = _get(me.polygons, "loop_start", nf, np.int32)
    totals = np.diff(np.append(starts, nl)).astype(np.int32)
    loop_vert = _get(me.loops, "vertex_index", nl, np.int32)
    loop_edge = _get(me.loops, "edge_index", nl, np.int32)
    layer = me.uv_layers.get(active) if sent else None
    sent_uv = _get(layer.data, "uv", nl, np.float32, 2) if layer is not None else None
    got, seam = exchange.carry_maps(src, co, loop_vert, starts, totals, loop_edge, ne, sent_uv, _nearest_in(src))
    for name, uv in got.items():
        layer = me.uv_layers.get(name)
        if layer is None:
            try:
                layer = me.uv_layers.new(name=name)
            except RuntimeError:  # (more UV maps than Blender allows)
                dropped.append(name)
                continue
        layer.data.foreach_set("uv", uv.ravel())
        maps += 1
    for name in (active, src.get("active", "")):  # (by name: adding a layer moves the others)
        if name and me.uv_layers.get(name) is not None:
            me.uv_layers.active = me.uv_layers[name]
            break
    if src.get("render") and me.uv_layers.get(src["render"]) is not None:
        me.uv_layers[src["render"]].active_render = True
    if seam is not None:
        try:
            me.edges.foreach_set("use_seam", seam)
        except (TypeError, RuntimeError):
            for i in np.flatnonzero(seam).tolist():
                me.edges[i].use_seam = True
        seams = int(seam.sum())
    return seams, maps, dropped


def update_object(obj, g):
    """Puts a received mesh (world space) into an existing object, keeping its transform, materials and
    modifiers. Returns "updated" (same topology: positions and attributes only) or "rebuilt"."""
    m = np.array(obj.matrix_world, dtype=np.float64)
    positions = exchange.transform_points(np.linalg.inv(m), g.positions)
    # A mirrored object (negative scale) was sent with every polygon reversed (polygon_corners), so its
    # normals point out once SculptForge placed it: compare with that, and reverse only when rebuilding.
    mirrored = np.linalg.det(m[:3, :3]) < 0
    me = obj.data
    loops, face_poly, sent, _ = mesh_topology(me, mirrored)
    names = {"uv": me.uv_layers.active.name if me.uv_layers.active else "",
             "color": me.color_attributes.active_color.name if me.color_attributes.active_color else ""}
    if len(me.vertices) == len(positions) and exchange.same_topology(sent, g.faces):
        flat = np.ascontiguousarray(positions, dtype=np.float32).ravel()
        me.vertices.foreach_set("co", flat)
        if me.shape_keys is not None:  # the basis is what shows; other keys keep their shapes
            me.shape_keys.reference_key.data.foreach_set("co", flat)
        write_attributes(me, g, loops, exchange.corner_map(sent, g.faces), face_poly, names)
        result = "updated"
    else:
        if mirrored:
            g.faces, g.uvs = exchange.reverse_faces(g.faces, g.uvs)
        if me.shape_keys is not None:
            obj.shape_key_clear()
        p = prefs()
        sends_uv = g.uvs is not None
        keep = names["uv"] if sends_uv else ""  # (SculptForge's map is written below; with none sent, every map is carried)
        carry = carry_source(me, keep) if p is not None and p.carry_uv_seams else None
        lost = [layer.name for layer in me.uv_layers if layer.name != keep] if carry is None else []
        loops = set_geometry(me, positions, g.faces)
        corner = np.tile(np.arange(4), (len(g.faces), 1))
        write_attributes(me, g, loops, corner, np.arange(len(g.faces)), names)
        if carry is not None:
            state.carried.append(carry_over(me, carry, names["uv"], sends_uv))
        elif lost:
            state.reset.extend(lost)
        result = "rebuilt"
    me.update()
    return result


def apply_shapes(obj, path):
    """Shape keys from a SculptForge shapes file (exchange.read_shapes) on a received object: a Basis, then one
    key per sculpt layer, named as in SculptForge (the facial shapes keep their ARKit names), at its weight."""
    try:
        nv, shapes = exchange.read_shapes(path)
    except (OSError, ValueError):
        return 0  # the mesh still arrives, without its shape keys
    me = obj.data
    if nv != len(me.vertices) or not shapes:
        return 0
    if me.shape_keys is None:
        obj.shape_key_add(name="Basis", from_mix=False)
    basis = np.empty(nv * 3, dtype=np.float64)
    me.shape_keys.reference_key.data.foreach_get("co", basis)
    basis = basis.reshape(-1, 3)
    to_local = np.linalg.inv(np.array(obj.matrix_world, dtype=np.float64))[:3, :3]
    for name, weight, idx, off in shapes:
        key = me.shape_keys.key_blocks.get(name) or obj.shape_key_add(name=name, from_mix=False)
        co = basis.copy()
        co[idx] += off @ to_local.T  # offsets are world-space vectors
        key.data.foreach_set("co", np.ascontiguousarray(co, dtype=np.float32).ravel())
        key.value = max(key.slider_min, min(key.slider_max, weight))
    me.update()
    return len(shapes)


# --------------------------------------------------------------------------------------------------
# Divide levels <-> the Multires modifier (exchange.multires_pairing explains the pairing). Blender keeps one
# displacement field at the top level (the lower levels it shows are samples of it), so the top level is what is
# carried exactly, and the modifier gets as many levels as SculptForge's Divide made.
# --------------------------------------------------------------------------------------------------


def multires_modifier(obj):
    """The object's first Multires modifier with levels, or None."""
    return next((m for m in obj.modifiers if m.type == "MULTIRES" and m.total_levels > 0 and m.show_viewport), None)


def _vertex_nearest(a, b):
    """exchange.nearest_vertices with a KD tree."""
    from mathutils import kdtree
    tree = kdtree.KDTree(len(b))
    for i, q in enumerate(np.asarray(b).tolist()):
        tree.insert(q, i)
    tree.balance()
    index = np.empty(len(a), dtype=np.int64)
    dist = np.empty(len(a))
    for i, q in enumerate(np.asarray(a).tolist()):
        _co, index[i], dist[i] = tree.find(q)
    return index, dist


@contextlib.contextmanager
def _active(context, *objects):
    """The first of `objects` active, all selected, for operators that work on the active object."""
    with context.temp_override(object=objects[0], active_object=objects[0], selected_objects=list(objects),
                               selected_editable_objects=list(objects)):
        yield


@contextlib.contextmanager
def _scratch_object(context, data, name=".sculptforge_multires"):
    """A temporary object in the scene (the dependency graph only evaluates what the scene holds), removed again
    with its mesh."""
    tmp = bpy.data.objects.new(name, data)
    context.scene.collection.objects.link(tmp)
    try:
        yield tmp
    finally:
        bpy.data.objects.remove(tmp)
        if data.users == 0:
            bpy.data.meshes.remove(data)


@contextlib.contextmanager
def _multires_clone(context, obj, mod):
    """A copy of `obj` (mesh copied: its displacement comes along) with the modifier `mod` as its only modifier, in
    the scene, removed again."""
    clone = obj.copy()
    clone.data = obj.data.copy()
    data = clone.data
    for m in list(clone.modifiers):
        if m.name != mod.name:
            clone.modifiers.remove(m)
    context.scene.collection.objects.link(clone)
    try:
        yield clone
    finally:
        bpy.data.objects.remove(clone)
        if data.users == 0:
            bpy.data.meshes.remove(data)


def _evaluated_mesh_arrays(context, obj):
    """(positions, faces) of `obj` evaluated with its modifiers, object space."""
    context.view_layer.update()
    evaluated = obj.evaluated_get(context.evaluated_depsgraph_get())
    me = evaluated.to_mesh()
    try:
        if len(me.polygons) and int(_get(me.polygons, "loop_total", len(me.polygons), np.int32).max()) > 4:
            raise ValueError("the levels have n-gons")
        return _get(me.vertices, "co", len(me.vertices), np.float64, 3), mesh_topology(me)[2]
    finally:
        evaluated.to_mesh_clear()


def multires_arrays(context, obj, mod):
    """(top, pure) for sending: the object's Multires modifier evaluated at its top level, and the object's base
    subdivided the same number of levels without displacement; each (positions, faces) in object space."""
    n = mod.total_levels
    with _multires_clone(context, obj, mod) as clone:
        clone.modifiers[mod.name].levels = n
        top = _evaluated_mesh_arrays(context, clone)
    # The same mesh without displacement (its edges and faces in the same order, so Blender numbers the subdivided
    # vertices the same way as in `top`): the levels above the base deleted, then subdivided again.
    with _multires_clone(context, obj, mod) as clone:
        clone_mod = clone.modifiers[mod.name]
        clone_mod.levels = 0
        with _active(context, clone):
            bpy.ops.object.multires_higher_levels_delete(modifier=clone_mod.name)
            for _ in range(n):
                bpy.ops.object.multires_subdivide(modifier=clone_mod.name, mode="CATMULL_CLARK")
        clone_mod.levels = n
        return top, _evaluated_mesh_arrays(context, clone)


_MULTIRES_SETTINGS = ("name", "quality", "uv_smooth", "boundary_smooth", "use_creases", "use_custom_normals",
                      "show_only_control_edges", "show_render", "show_in_editmode")


def apply_multires(context, obj, info, folder):
    """Rebuilds `obj`'s Multires modifier from SculptForge's Divide levels (the manifest entry's "multires"): the
    modifier gets `levels` levels and the top level's shape. Returns the number of levels; ValueError (saying why)
    leaves the object without a Multires modifier."""
    n = int(info.get("levels", 0))
    if n < 1 or n > 16:
        raise ValueError("no usable levels")
    if exchange.multires_too_big(len(obj.data.polygons), n):
        raise ValueError("%d levels of %d faces is more than %d million faces" % (
            n, len(obj.data.polygons), exchange.MULTIRES_MAX_FACES // 1000000))
    for name in (info.get("top"), info.get("pure")):
        if not exchange.plain_file_name(name):
            raise ValueError("a bad file name %r" % (name,))
    top = exchange.read_bridge(os.path.join(folder, info["top"]))
    pure = exchange.read_bridge(os.path.join(folder, info["pure"]))
    to_local = np.linalg.inv(np.array(obj.matrix_world, dtype=np.float64))
    top_co = exchange.transform_points(to_local, top.positions)
    pure_co = exchange.transform_points(to_local, pure.positions)
    old = next((m for m in obj.modifiers if m.type == "MULTIRES"), None)
    index = None if old is None else list(obj.modifiers).index(old)
    settings = {} if old is None else {k: getattr(old, k) for k in _MULTIRES_SETTINGS if hasattr(old, k)}
    for m in [m for m in obj.modifiers if m.type == "MULTIRES"]:
        obj.modifiers.remove(m)
    mod = obj.modifiers.new(settings.get("name", "Multires"), "MULTIRES")
    for k, v in settings.items():
        try:
            setattr(mod, k, v)
        except (AttributeError, TypeError, ValueError):
            pass  # (read-only here, or a value this Blender doesn't know)
    try:
        with _active(context, obj):
            for _ in range(n):
                bpy.ops.object.multires_subdivide(modifier=mod.name, mode="CATMULL_CLARK")
        mod.levels = mod.sculpt_levels = mod.render_levels = n
        # Blender's own numbering of the top level (the object evaluated with its Multires modifier alone).
        with _multires_clone(context, obj, mod) as clone:
            blender_pure, blender_faces = _evaluated_mesh_arrays(context, clone)
            pair = exchange.multires_pairing(pure_co, pure.faces, blender_pure, blender_faces, _vertex_nearest)
            shape = bpy.data.meshes.new_from_object(clone.evaluated_get(context.evaluated_depsgraph_get()))
        shape.vertices.foreach_set("co", np.ascontiguousarray(exchange.multires_target(top_co, pair), dtype=np.float32).ravel())
        shape.update()
        with _scratch_object(context, shape) as goal, _active(context, obj, goal):
            result = bpy.ops.object.multires_reshape(modifier=mod.name)
        if "FINISHED" not in result:
            raise ValueError("Blender would not reshape the Multires modifier")
    except (ValueError, RuntimeError):
        obj.modifiers.remove(mod)
        raise
    mod.levels = mod.sculpt_levels = mod.render_levels = n
    if index is not None and index < len(obj.modifiers) - 1:
        with _active(context, obj):
            bpy.ops.object.modifier_move_to_index(modifier=mod.name, index=index)
    return n


def _link_object(context, obj):
    collection = getattr(context, "collection", None) or context.scene.collection
    collection.objects.link(obj)


def new_object(context, name, g, matrix=None):
    """A new mesh object from a received mesh; with `matrix` the mesh is in the object's own space and it is placed there."""
    me = bpy.data.meshes.new(name)
    loops = set_geometry(me, g.positions, g.faces)
    write_attributes(me, g, loops, np.tile(np.arange(4), (len(g.faces), 1)), np.arange(len(g.faces)), {})
    me.update()
    obj = bpy.data.objects.new(name, me)
    _link_object(context, obj)
    if matrix is not None:
        obj.matrix_world = matrix
    return obj


def linked_object(context, name, prototype, matrix):
    """A linked duplicate of `prototype` named `name`: shares its mesh data, placed by `matrix`. An object of that name
    that is already there (an earlier send) is relinked to the prototype's mesh and moved."""
    if prototype is None or prototype.type != "MESH":
        raise ValueError("%s: the object to share a mesh with is not a mesh object" % name)
    obj = bpy.data.objects.get(name)
    if obj is None or obj.type != "MESH" or obj.library is not None:
        obj = bpy.data.objects.new(name, prototype.data)
        _link_object(context, obj)
    elif obj.data is not prototype.data:
        obj.data = prototype.data
    if matrix is not None:
        obj.matrix_world = matrix
    return obj


# --------------------------------------------------------------------------------------------------
# Gaussian splats (Blender 5.3+). A splat object is a point cloud of type GAUSSIAN_SPLAT with the attributes
# "scale" (linear), "rotation" (quaternion), "radiance:base" (the band-0 coefficient and the linear opacity as a
# colour) and "radiance:sh_<k>" (the higher bands, one vector per coefficient).
# --------------------------------------------------------------------------------------------------

SPLAT_TYPE = "GAUSSIAN_SPLAT"
NEEDS_53 = "Gaussian splats need Blender 5.3 or newer"


def splats_supported():
    try:
        return SPLAT_TYPE in bpy.types.PointCloud.bl_rna.properties["type"].enum_items.keys()
    except (AttributeError, KeyError):
        return False


def is_splat_object(obj):
    return obj is not None and obj.type == "POINTCLOUD" and getattr(obj.data, "type", None) == SPLAT_TYPE


def selected_splats(context):
    found = [o for o in context.selected_objects if is_splat_object(o)]
    if not found and is_splat_object(context.active_object):
        found = [context.active_object]
    return found


_VALUE_PROPS = {"FLOAT_VECTOR": ("vector",), "FLOAT_COLOR": ("color",), "FLOAT": ("value",),
                "QUATERNION": ("value",), "FLOAT4": ("value", "vector", "color")}
slow_reads = []  # attributes that had to be read element by element (a test checks there are none)


def _attribute_values(pc, name, width, count):
    """Attribute `name` of a point cloud as float32 (count, width), or None when it is missing."""
    attr = pc.attributes.get(name)
    if attr is None or len(attr.data) != count:
        return None
    out = np.empty(count * width, dtype=np.float32)
    if count:
        for prop in _VALUE_PROPS.get(attr.data_type, ()):
            try:
                attr.data.foreach_get(prop, out)
                return out.reshape(count, width)
            except (AttributeError, TypeError, RuntimeError, ValueError):
                continue
        # (a type foreach_get does not take: read element by element, slowly)
        slow_reads.append((name, attr.data_type))
        for i, item in enumerate(attr.data):
            out[i * width:(i + 1) * width] = list(getattr(item, "value", None) or getattr(item, "vector", None) or item.color)
    return out.reshape(count, width)


def splat_arrays(pc):
    """The splats of a point cloud as splat_io.SplatArrays (object space). Raises ValueError when it lacks
    what a splat has."""
    pos = pc.attributes.get("position")
    count = len(pos.data) if pos is not None else 0
    positions = _attribute_values(pc, "position", 3, count)
    scales = _attribute_values(pc, "scale", 3, count)
    rotations = _attribute_values(pc, "rotation", 4, count)
    base = _attribute_values(pc, "radiance:base", 4, count)
    for what, found in (("position", positions), ("scale", scales), ("rotation", rotations), ("radiance:base", base)):
        if found is None:
            raise ValueError("This point cloud has no '%s' attribute: it is not a Gaussian splat" % what)
    bands = []
    while True:
        band = _attribute_values(pc, "radiance:sh_%d" % len(bands), 3, count)
        if band is None:
            break
        bands.append(band)
    # Whole bands only: 3, 8 or 15 coefficients beyond the first.
    usable = max((k for k in (0, 3, 8, 15) if k <= len(bands)), default=0)
    sh = np.empty((count, usable + 1, 3), dtype=np.float32)
    sh[:, 0, :] = base[:, :3]
    for k in range(usable):
        sh[:, k + 1, :] = bands[k]
    return splat_io.SplatArrays(positions, rotations, scales, base[:, 3], sh)


def _matrix_rows(obj):
    return [list(row) for row in obj.matrix_world]


def _write_splats(objects, folder, prefix):
    """The first splat object as a PLY file in `folder`; returns its manifest entries (a scene holds one capture)."""
    entries = []
    for obj in objects[:1]:
        arrays = splat_arrays(obj.data)
        if len(arrays) == 0:
            continue
        file = "%ssplats%s" % (prefix, ".ply")
        splat_io.write_ply(os.path.join(folder, file), arrays)
        entries.append({"name": obj.name, "file": file, "matrix_world": _matrix_rows(obj)})
    return entries


def import_splat_ply(context, path, name, matrix=None):
    """Blender's own PLY import of a splat file (it decodes opacity and scale itself), as the object `name`, placed
    by `matrix` (rows). An object of that name that is a splat cloud takes the new data instead (its collections,
    materials and modifiers stay). Returns (object, whether it replaced one). Raises ValueError when Blender does
    not read the file as splats."""
    if not splats_supported():
        raise ValueError(NEEDS_53)
    before = {o.name for o in bpy.data.objects}
    try:
        bpy.ops.wm.ply_import(filepath=path, forward_axis="Y", up_axis="Z")
    except RuntimeError as e:
        raise ValueError("Blender cannot import %s: %s" % (os.path.basename(path), e))
    fresh = [o for o in bpy.data.objects if o.name not in before]
    new = next((o for o in fresh if is_splat_object(o)), None)
    if new is None:
        for o in fresh:  # (a mesh: the file was not a splat file)
            bpy.data.objects.remove(o)
        raise ValueError("Blender did not read %s as Gaussian splats" % os.path.basename(path))
    replaced = False
    old = bpy.data.objects.get(name)
    if old is not None and old is not new and is_splat_object(old) and old.library is None:
        try:
            old_data = old.data
            old.data = new.data
            bpy.data.objects.remove(new)
            if old_data.users == 0:
                bpy.data.pointclouds.remove(old_data)
            new, replaced = old, True
        except (AttributeError, TypeError, RuntimeError):
            bpy.data.objects.remove(old)
    new.name = name
    new.data.name = name
    if matrix is not None:
        new.matrix_world = matrix
    return new, replaced


def _entry_matrix(entry):
    """The entry's matrix_world as a mathutils.Matrix, None when it has none. Raises ValueError unless it is 4 rows of 4
    finite numbers (a bad manifest must not throw in the middle of a receive)."""
    rows = entry.get("matrix_world")
    if rows is None or rows == []:
        return None
    ok = isinstance(rows, list) and len(rows) == 4
    for row in rows if ok else []:
        ok = ok and isinstance(row, list) and len(row) == 4 and all(
            isinstance(v, (int, float)) and not isinstance(v, bool) and math.isfinite(v) for v in row)
    if not ok:
        raise ValueError("%s has a bad matrix_world (it must be 4 rows of 4 finite numbers)" % (entry.get("name") or "an object"))
    import mathutils
    return mathutils.Matrix(rows)


def import_dot_splat(context, path):
    """A .splat file (the compact web format) as a splat object: written out as a PLY, which Blender imports."""
    arrays = splat_io.read_dot_splat(path)
    name = os.path.splitext(os.path.basename(path))[0]
    with tempfile.TemporaryDirectory(prefix="sculptforge_splat_") as tmp:
        ply = os.path.join(tmp, name + ".ply")
        splat_io.write_ply(ply, arrays)
        obj, _ = import_splat_ply(context, ply, name)
    return obj, len(arrays)


# --------------------------------------------------------------------------------------------------
# Modes (meshes are updated in Object Mode; the previous mode comes back afterwards)
# --------------------------------------------------------------------------------------------------

_MODE_SET = {"EDIT_MESH": "EDIT", "SCULPT": "SCULPT", "PAINT_VERTEX": "VERTEX_PAINT",
             "PAINT_WEIGHT": "WEIGHT_PAINT", "PAINT_TEXTURE": "TEXTURE_PAINT"}


def _override(context):
    window = context.window or next(iter(context.window_manager.windows), None)
    if window is None:
        return {}
    for area in window.screen.areas:
        if area.type == "VIEW_3D":
            region = next((r for r in area.regions if r.type == "WINDOW"), None)
            return {"window": window, "area": area, "region": region}
    return {"window": window}


def _set_mode(context, mode):
    with context.temp_override(**_override(context)):
        bpy.ops.object.mode_set(mode=mode)


@contextlib.contextmanager
def _object_mode(context, objects):
    """Object Mode while the block runs when any of `objects` is in another mode (Edit Mode keeps the mesh's data
    in its edit mesh; Sculpt Mode in its sculpt session), then the previous mode again. Raises RuntimeError when
    Blender won't switch."""
    active = context.view_layer.objects.active
    previous = context.mode
    switched = any(o is not None and o.mode != "OBJECT" for o in objects)
    if switched:
        _set_mode(context, "OBJECT")
    try:
        yield
    finally:
        if switched and previous in _MODE_SET and context.mode != previous and active is not None and \
                active.name in bpy.data.objects:
            try:
                _set_mode(context, _MODE_SET[previous])
            except RuntimeError:
                pass


# --------------------------------------------------------------------------------------------------
# Send and receive
# --------------------------------------------------------------------------------------------------


def shape_key_offsets(me):
    """A mesh's shape keys as SculptForge sculpt layers: (name, weight, indices, offsets) for each key but the Basis,
    the offsets (N, 3) being its points minus the Basis's (object space, Blender's axes; only moved points listed), at
    the key's current value, in the order of Blender's key list. Empty when it has none. Each key counts against the
    Basis, not against its "relative to" key, so a layer is the whole shape the key makes."""
    keys = me.shape_keys
    if keys is None or len(keys.key_blocks) < 2:
        return []
    nv = len(me.vertices)
    basis = _get(keys.reference_key.data, "co", nv, np.float64, 3)
    shapes = []
    for key in keys.key_blocks:
        if key == keys.reference_key or len(key.data) != nv:
            continue
        off = _get(key.data, "co", nv, np.float64, 3) - basis
        idx = np.nonzero(np.any(off != 0.0, axis=1))[0]
        shapes.append((key.name, key.value, idx, off[idx]))
    return shapes


def _write_objects(context, objects, folder, prefix, apply):
    """The objects' Bridge files in `folder`; returns their manifest entries."""
    depsgraph = context.evaluated_depsgraph_get() if apply else None
    entries = []
    for k, obj in enumerate(objects):
        mirrored = obj.matrix_world.determinant() < 0
        if apply:
            evaluated = obj.evaluated_get(depsgraph)
            me = evaluated.to_mesh()
            try:
                arrays = mesh_arrays(me, mirrored)
            finally:
                evaluated.to_mesh_clear()
            obj[APPLIED_KEY] = [m.name for m in obj.modifiers if m.show_viewport]
        else:
            arrays = mesh_arrays(obj.data, mirrored)
            if APPLIED_KEY in obj:
                del obj[APPLIED_KEY]
        if len(arrays["faces"]) == 0:
            continue
        file = "%s%03d%s" % (prefix, k, exchange.EXT)
        exchange.write_bridge(os.path.join(folder, file), obj.name, **arrays)
        entry = {"name": obj.name, "file": file, "matrix_world": [list(row) for row in obj.matrix_world]}
        mod = None if apply or obj.data.shape_keys is not None else multires_modifier(obj)
        if mod is not None:
            # Divide levels: the base is the object above; the top level and its smooth twin ride along.
            try:
                top, pure = multires_arrays(context, obj, mod)
                stem = "%s%03d" % (prefix, k)
                for tag, (co, faces) in (("top", top), ("pure", pure)):
                    if mirrored:
                        faces = exchange.reverse_faces(faces)[0]
                    exchange.write_bridge(os.path.join(folder, "%s.%s%s" % (stem, tag, exchange.EXT)), obj.name, co, faces)
                entry["multires"] = {"levels": mod.total_levels, "top": "%s.top%s" % (stem, exchange.EXT),
                                     "pure": "%s.pure%s" % (stem, exchange.EXT)}
            except (ValueError, RuntimeError) as e:
                state.notes.append("%s: Multires levels not sent (%s)" % (obj.name, e))
        # Shape keys travel as sculpt layers (with modifiers applied the mesh is another one: its keys are baked in).
        shapes = [] if apply else shape_key_offsets(obj.data)
        if shapes:
            entry["shapes"] = "%s%03d.shapes" % (prefix, k)
            exchange.write_shapes(os.path.join(folder, entry["shapes"]), len(obj.data.vertices), shapes)
        entries.append(entry)
    return entries


_notice_cache = {}  # root -> (time read, notice): the panel draws often, the files change rarely


def addon_notice(root, fresh=False):
    """exchange.addon_notice for this add-on, read again at most every 2 s (always when `fresh`)."""
    now = time.time()
    hit = _notice_cache.get(root)
    if fresh or hit is None or now - hit[0] > 2.0:
        hit = _notice_cache[root] = (now, exchange.addon_notice(root, ADDON_VERSION))
    return hit[1]


def _with_notice(result, root):
    """(level, message) with the add-on version notice (exchange.addon_notice) added; a WARNING at least. Also tells
    SculptForge which add-on is here (addon.json), in case the exchange folder changed since Blender started."""
    exchange.write_addon_info(root, ADDON_VERSION, bpy.app.version_string)
    level, message = result
    notice = addon_notice(root, fresh=True)
    if not notice:
        return level, message
    return ("ERROR" if level == "ERROR" else "WARNING"), message + ". " + notice


def send(context):
    """send_meshes with the add-on version notice."""
    return _with_notice(send_meshes(context), exchange_root(prefs(context)))


def send_meshes(context):
    """Writes the selected meshes for SculptForge and starts it if needed. Returns (level, message)."""
    p = prefs(context)
    root = exchange_root(p)
    objects = [o for o in context.selected_objects if o.type == "MESH"]
    if not objects and context.active_object is not None and context.active_object.type == "MESH":
        objects = [context.active_object]
    splat_objects = selected_splats(context)
    if not objects and not splat_objects:
        return "ERROR", "Select one or more mesh objects (or a Gaussian splat object) to send"
    apply = p is not None and p.modifiers == "APPLY"
    folder = exchange.outbox(root)
    first = not os.path.isdir(folder)
    os.makedirs(folder, exist_ok=True)
    prefix = exchange.next_file_prefix(folder)
    state.notes = []
    try:
        with _object_mode(context, objects):
            entries = _write_objects(context, objects, folder, prefix, apply)
    except RuntimeError as e:
        return "ERROR", "Leave %s to send to SculptForge (%s)" % (context.mode.replace("_", " ").title(), e)
    try:
        splat_entries = _write_splats(splat_objects, folder, prefix)
    except ValueError as e:
        return "ERROR", str(e)
    if not entries and not splat_entries:
        return "ERROR", "The selected meshes have no faces" if objects else "The selected splat object has no splats"
    exchange.write_manifest(folder, entries, bpy.app.version_string, splat_entries, ADDON_VERSION)
    state.sent = True
    count = "%d object%s" % (len(entries), "" if len(entries) == 1 else "s")
    levels = sum(1 for e in entries if "multires" in e)
    if levels:
        count += " (%d with Divide levels as Multires)" % levels
    if state.notes:
        count += "; " + "; ".join(state.notes)
    if splat_entries:
        count = ("%s and " % count if entries else "") + "the Gaussian splats \"%s\"" % splat_entries[0]["name"]
        if len(splat_objects) > 1:
            count += " (SculptForge holds one splat capture: the others stay here)"
    # A running SculptForge loads it within a second. It beats only once the folder exists, and one this session
    # started may still be starting: wait for its heartbeat rather than start a second one.
    starting = time.time() - state.launched < 60.0
    if exchange.sculptforge_running(root) or ((first or starting) and exchange.wait_for_heartbeat(root, 5.0 if starting else 2.5)):
        return "INFO", "Sent %s to SculptForge" % count
    path = exchange.find_sculptforge(root, p.sculptforge_path if p else "")
    if not path:
        return "WARNING", ("Sent %s, but SculptForge was not found: set its path in the add-on's preferences, or "
                           "start it and use File > Blender > Receive from Blender" % count)
    try:
        exchange.launch_sculptforge(path)
        state.launched = time.time()
    except OSError as e:
        return "WARNING", "Sent %s, but SculptForge could not be started (%s): %s" % (count, path, e)
    return "INFO", "Sent %s; starting SculptForge" % count


def _receive_multires(context, obj, info, folder, notes):
    """apply_multires, with what went wrong in `notes`. Returns 1 when the modifier was rebuilt."""
    try:
        apply_multires(context, obj, info, folder)
        return 1
    except (ValueError, RuntimeError, OSError, KeyError) as e:
        notes.append("%s: Divide levels not rebuilt as Multires (%s)" % (obj.name, e))
        return 0


def receive(context):
    """receive_objects with the add-on version notice."""
    return _with_notice(receive_objects(context), exchange_root())


def receive_objects(context):
    """Loads what SculptForge sent into the scene. Returns (level, message)."""
    root = exchange_root()
    folder = exchange.inbox(root)
    try:
        manifest = exchange.read_manifest(folder)
    except ValueError as e:
        return "ERROR", str(e)
    if manifest is None:
        return "ERROR", "Nothing has been sent from SculptForge yet (File > Blender > Send to Blender)"
    state.seen = int(manifest.get("revision", 0))
    entries = manifest.get("objects", [])
    splat_entries = manifest.get("splats", [])
    meshes = []
    instanced = {entry.get("instance_of") for entry in entries if entry.get("instance_of")}
    for entry in entries:
        if entry.get("instance_of"):  # a linked copy: the prototype's mesh, placed by its own matrix
            meshes.append((entry.get("name") or "Object", None, None, None, entry))
            continue
        try:
            meshes.append((entry.get("name") or "Object", exchange.read_bridge(os.path.join(folder, entry["file"])),
                           os.path.join(folder, entry["shapes"]) if entry.get("shapes") else None, entry.get("multires"), entry))
        except (OSError, ValueError) as e:
            return "ERROR", "Cannot read %s from SculptForge: %s" % (entry.get("name", "?"), e)

    def target(name):
        obj = bpy.data.objects.get(name)
        return obj if obj is not None and obj.type == "MESH" and obj.library is None else None

    # Check the whole manifest before touching the scene: a bad matrix, or a copy whose prototype is neither in this send
    # nor a mesh object here, stops the receive with a message instead of failing half way.
    shared = {n for n, g, _, _, _ in meshes if g is not None}
    for name, g, _, _, entry in meshes:
        try:
            _entry_matrix(entry)
        except ValueError as e:
            return "ERROR", "Cannot read SculptForge's send: %s" % e
        proto = entry.get("instance_of")
        if g is None and proto not in shared and target(proto) is None:
            return "ERROR", "The linked copy %s has no mesh object %s to share with" % (name, proto)

    imported = []
    skipped = ""
    for entry in splat_entries[:1]:
        try:
            obj, replaced = import_splat_ply(context, os.path.join(folder, entry["file"]), entry.get("name") or "Splats",
                                             _entry_matrix(entry))
            imported.append((obj, replaced))
        except ValueError as e:
            if not meshes and str(e) == NEEDS_53:
                return "ERROR", "SculptForge sent Gaussian splats. %s (this is Blender %s)" % (NEEDS_53, bpy.app.version_string)
            skipped = "; the splats were skipped: %s" % e
    counts = {"updated": 0, "rebuilt": 0, "new": 0, "linked": 0}
    state.carried = []
    state.reset = []
    disabled = 0
    keys = 0
    levels = 0
    levels_note = []
    previous = context.mode
    placed = {}  # name -> the object made or updated from that entry (the prototypes of linked copies)
    try:
        with _object_mode(context, [target(n) for n, _, _, _, _ in meshes]):  # back to the previous mode afterwards
            for name, g, shapes, multires, entry in meshes:
                matrix = _entry_matrix(entry)  # SculptForge's placement: the mesh is then in the object's own space
                if g is None:  # a linked copy
                    proto = placed.get(entry["instance_of"]) or target(entry["instance_of"])
                    if proto is None or proto.type != "MESH":
                        return "ERROR", "The linked copy %s has no mesh object %s to share with" % (name, entry["instance_of"])
                    placed[name] = linked_object(context, name, proto, matrix)
                    counts["linked"] += 1
                    continue
                obj = target(name)
                if obj is None:
                    obj = new_object(context, name, g, matrix)
                    placed[name] = obj
                    counts["new"] += 1
                    if shapes:
                        keys += apply_shapes(obj, shapes)
                    if multires:
                        levels += _receive_multires(context, obj, multires, folder, levels_note)
                    continue
                if matrix is not None:
                    if name in instanced:  # its copies share the mesh and are placed by SculptForge's matrices: so is this one
                        obj.matrix_world = matrix
                    g.positions = exchange.transform_points(np.array(matrix, dtype=np.float64), g.positions)
                placed[name] = obj
                counts[update_object(obj, g)] += 1
                if shapes:
                    keys += apply_shapes(obj, shapes)
                if multires:
                    levels += _receive_multires(context, obj, multires, folder, levels_note)
                applied = obj.get(APPLIED_KEY)
                if applied is not None:  # those modifiers are in the mesh now
                    for m in obj.modifiers:
                        if m.name in applied and m.show_viewport:
                            m.show_viewport = m.show_render = False
                            disabled += 1
                    del obj[APPLIED_KEY]
    except RuntimeError as e:
        return "ERROR", "Leave %s to receive from SculptForge (%s)" % (previous.replace("_", " ").title(), e)
    parts = []
    if counts["updated"]:
        parts.append("%d updated" % counts["updated"])
    if counts["rebuilt"]:
        parts.append("%d with new topology" % counts["rebuilt"])
    if counts["new"]:
        parts.append("%d new" % counts["new"])
    if counts["linked"]:
        parts.append("%d linked" % counts["linked"])
    if imported:
        obj, replaced = imported[0]
        parts.append("Gaussian splats %s" % ("updated" if replaced else "new"))
    message = "Received %d object%s from SculptForge (%s)" % (len(meshes) + len(imported),
                                                              "" if len(meshes) + len(imported) == 1 else "s", ", ".join(parts))
    message += skipped
    if disabled:
        message += "; turned off %d modifier%s applied when sending" % (disabled, "" if disabled == 1 else "s")
    if keys:
        message += "; %d shape key%s" % (keys, "" if keys == 1 else "s")
    if levels:
        message += "; Multires rebuilt on %d object%s" % (levels, "" if levels == 1 else "s")
    if levels_note:
        message += "; " + "; ".join(levels_note)
    if state.carried:
        message += "; carried %d seam edge%s and %d UV map%s over to the new faces" % (
            sum(c[0] for c in state.carried), "" if sum(c[0] for c in state.carried) == 1 else "s",
            sum(c[1] for c in state.carried), "" if sum(c[1] for c in state.carried) == 1 else "s")
        dropped = [name for c in state.carried for name in c[2]]
        if dropped:
            message += "; could not carry the UV map%s %s (Blender's limit on UV maps)" % ("" if len(dropped) == 1 else "s", ", ".join(dropped))
    if state.reset:
        message += "; the new faces start without the UV map%s %s (turn on Carry seams and UV maps to keep them)" % (
            "" if len(state.reset) == 1 else "s", ", ".join(state.reset))
    return "INFO", message


def _redraw(context):
    for window in context.window_manager.windows:
        for area in window.screen.areas:
            if area.type == "VIEW_3D":
                area.tag_redraw()


def _poll_inbox():
    """Timer: load what SculptForge sends back, once this session has sent something."""
    try:
        p = prefs()
        if p is None or not p.auto_receive or not state.sent:
            return 1.0
        folder = exchange.inbox(exchange_root(p))
        # The revision, not the file time (copies and coarse file systems can keep the time); the file is tiny.
        rev = exchange.revision(folder)
        if rev < 0 or rev == state.seen:
            return 1.0
        level, state.message = receive(bpy.context)
        print("SculptForge:", state.message)
        if level in {"INFO", "WARNING"}:
            try:
                bpy.ops.ed.undo_push(message="Receive from SculptForge")
            except RuntimeError:
                pass
        _redraw(bpy.context)
    except Exception:  # never let the timer die
        traceback.print_exc()
    return 1.0


# --------------------------------------------------------------------------------------------------
# UI
# --------------------------------------------------------------------------------------------------


class SCULPTFORGE_OT_send(bpy.types.Operator):
    bl_idname = "sculptforge.send"
    bl_label = "Send to SculptForge"
    bl_description = ("Send the selected meshes (and a Gaussian splat object, Blender 5.3+) to SculptForge, starting it if needed; each mesh becomes a Part. "
                      "Send them back from SculptForge with File > Blender > Send to Blender")
    bl_options = {"REGISTER"}

    @classmethod
    def poll(cls, context):
        return any(o.type == "MESH" for o in context.selected_objects) or (
            context.active_object is not None and context.active_object.type == "MESH") or bool(selected_splats(context))

    def execute(self, context):
        level, state.message = send(context)
        self.report({level}, state.message)
        return {"CANCELLED"} if level == "ERROR" else {"FINISHED"}


class SCULPTFORGE_OT_receive(bpy.types.Operator):
    bl_idname = "sculptforge.receive"
    bl_label = "Receive from SculptForge"
    bl_description = ("Load what SculptForge last sent: objects that came from here update in place (transform, "
                      "materials and modifiers kept), new Parts become new objects")
    bl_options = {"REGISTER", "UNDO"}

    def execute(self, context):
        level, state.message = receive(context)
        self.report({level}, state.message)
        return {"CANCELLED"} if level == "ERROR" else {"FINISHED"}


class SCULPTFORGE_OT_export_splats(bpy.types.Operator, ExportHelper):
    bl_idname = "sculptforge.export_splats"
    bl_label = "Gaussian Splats (.ply)"
    bl_description = ("Save the selected Gaussian splat object as a standard 3D Gaussian Splatting PLY (positions, scales, "
                      "rotations, opacity and spherical harmonics), which SculptForge and most splat tools open. "
                      "Blender 5.3 imports splats but does not export them")
    bl_options = {"REGISTER"}

    filename_ext = ".ply"
    filter_glob: StringProperty(default="*.ply", options={"HIDDEN"})
    world_space: BoolProperty(
        name="Apply Object Transform",
        description="Write the splats where the object puts them (move, rotate, scale; their view-dependent colour "
                    "turns with them). Off: as they are in the object",
        default=True)

    @classmethod
    def poll(cls, context):
        return bool(selected_splats(context))

    def invoke(self, context, event):
        if not splats_supported():
            self.report({"ERROR"}, NEEDS_53)
            return {"CANCELLED"}
        objects = selected_splats(context)
        if objects:
            self.filepath = bpy.path.clean_name(objects[0].name) + ".ply"
        return ExportHelper.invoke(self, context, event)

    def execute(self, context):
        objects = selected_splats(context)
        if not objects:
            self.report({"ERROR"}, "Select a Gaussian splat object")
            return {"CANCELLED"}
        obj = objects[0]
        try:
            arrays = splat_arrays(obj.data)
            if self.world_space:
                arrays = splat_io.baked(arrays, np.array(obj.matrix_world))
            if len(arrays) == 0:
                raise ValueError("The splat object has no splats")
            splat_io.write_ply(self.filepath, arrays)
        except (ValueError, OSError) as e:
            self.report({"ERROR"}, str(e))
            return {"CANCELLED"}
        self.report({"INFO"}, "Saved %d splats to %s" % (len(arrays), self.filepath))
        return {"FINISHED"}


class SCULPTFORGE_OT_import_splat(bpy.types.Operator, ImportHelper):
    bl_idname = "sculptforge.import_splat"
    bl_label = "Gaussian Splats (.splat)"
    bl_description = "Import a .splat file (the compact format of web splat viewers) as a Gaussian splat object (Blender 5.3+)"
    bl_options = {"REGISTER", "UNDO"}

    filename_ext = ".splat"
    filter_glob: StringProperty(default="*.splat", options={"HIDDEN"})
    directory: StringProperty(subtype="DIR_PATH", options={"HIDDEN", "SKIP_SAVE"})
    files: CollectionProperty(type=bpy.types.OperatorFileListElement, options={"HIDDEN", "SKIP_SAVE"})

    def invoke(self, context, event):
        if not splats_supported():
            self.report({"ERROR"}, NEEDS_53)
            return {"CANCELLED"}
        return ImportHelper.invoke(self, context, event)

    def execute(self, context):
        if not splats_supported():
            self.report({"ERROR"}, "%s (this is Blender %s)" % (NEEDS_53, bpy.app.version_string))
            return {"CANCELLED"}
        paths = [os.path.join(self.directory, f.name) for f in self.files] if self.directory and self.files else [self.filepath]
        done = 0
        for path in paths:
            try:
                import_dot_splat(context, path)
                done += 1
            except (ValueError, OSError) as e:
                self.report({"ERROR"}, str(e))
        return {"FINISHED"} if done else {"CANCELLED"}


class SCULPTFORGE_FH_splat(bpy.types.FileHandler):
    bl_idname = "SCULPTFORGE_FH_splat"
    bl_label = "Gaussian Splats (.splat)"
    bl_import_operator = "sculptforge.import_splat"
    bl_file_extensions = ".splat"

    @classmethod
    def poll_drop(cls, context):
        return poll_file_object_drop(context)


class SCULPTFORGE_PT_panel(bpy.types.Panel):
    bl_label = "SculptForge"
    bl_space_type = "VIEW_3D"
    bl_region_type = "UI"
    bl_category = "SculptForge"

    def draw(self, context):
        layout = self.layout
        p = prefs(context)
        col = layout.column(align=True)
        col.scale_y = 1.3
        col.operator(SCULPTFORGE_OT_send.bl_idname, icon="EXPORT")
        col.operator(SCULPTFORGE_OT_receive.bl_idname, icon="IMPORT")
        if p is not None:
            layout.prop(p, "modifiers", text="Modifiers")
            layout.prop(p, "auto_receive")
            layout.prop(p, "carry_uv_seams", text="Carry seams and UV maps")
        root = exchange_root(p)
        running = exchange.sculptforge_running(root)
        notice = addon_notice(root)
        if notice:
            box = layout.box()
            box.alert = True
            box.label(text="Update this add-on", icon="ERROR")
            for line in _wrap(notice, 36):
                box.label(text=line)
        layout.label(text="SculptForge is running" if running else "SculptForge is not running",
                     icon="CHECKMARK" if running else "INFO")
        message = state.message.replace(". " + notice, "") if notice else state.message  # (the box above says it)
        if message:
            box = layout.box()
            for line in _wrap(message, 36):
                box.label(text=line)


def _wrap(text, width):
    lines, line = [], ""
    for word in text.split():
        if line and len(line) + 1 + len(word) > width:
            lines.append(line)
            line = word
        else:
            line = (line + " " + word).strip()
    return lines + ([line] if line else [])


class SculptForgePreferences(bpy.types.AddonPreferences):
    bl_idname = __package__

    sculptforge_path: StringProperty(
        name="SculptForge",
        description="The SculptForge program (sculptforge, sculptforge.exe, the .AppImage or SculptForge.app). "
                    "Empty: found automatically (SculptForge records where it is each time it starts)",
        subtype="FILE_PATH")
    exchange_folder: StringProperty(
        name="Exchange folder",
        description="Folder both programs use. Empty: SculptForge's per-user folder (set the same folder with "
                    "SCULPTFORGE_BLENDER_EXCHANGE for SculptForge if you change it)",
        subtype="DIR_PATH")
    modifiers: EnumProperty(
        name="Modifiers",
        description="What to send of objects with modifiers",
        items=[("PRESERVE", "Keep live", "Send the mesh under the modifiers; they keep working on the sculpt in Blender"),
               ("APPLY", "Apply", "Send the result of the modifiers; when it comes back they are turned off (the mesh has them)")],
        default="PRESERVE")
    auto_receive: BoolProperty(
        name="Receive automatically",
        description="After a send, load what SculptForge sends back as soon as it arrives (checked once a second)",
        default=True)
    carry_uv_seams: BoolProperty(
        name="Carry seams and UV maps over a remesh",
        description="When SculptForge changes an object's topology (a remesh, Add Level, Subdivide...), copy its seams "
                    "and its other UV maps onto the new faces from the closest point of the old surface, instead of "
                    "resetting them. Transferred UVs can stretch, or split across new edges, and a seam follows the "
                    "new edges only roughly; it adds about 5 s per million face corners to the receive. Off: they are reset",
        default=False)
    classic_keys: BoolProperty(
        name="Classic sculpting keys in Sculpt Mode",
        description="S / U / O for Size / Intensity / Falloff, B for the brush list, Space for the quick "
                    "menu, Alt to dig in, Ctrl to mask, Ctrl+Shift to hide, D / Shift+D for levels... Turning it off "
                    "removes them again and Blender's own keys are back",
        default=False,
        update=lambda self, context: _apply_classic_keys(self))

    def draw(self, context):
        layout = self.layout
        notice = addon_notice(exchange_root(self))
        if notice:
            box = layout.box()
            box.alert = True
            for k, line in enumerate(_wrap(notice, 90)):
                box.label(text=line, icon="ERROR" if k == 0 else "NONE")
        layout.label(text="Add-on version %s, Blender %s" % (ADDON_VERSION, bpy.app.version_string))
        layout.prop(self, "sculptforge_path")
        found = exchange.find_sculptforge(exchange_root(self), self.sculptforge_path)
        layout.label(text="Found: " + found if found else "SculptForge not found: set its path above", icon="FILE_TICK" if found else "ERROR")
        layout.prop(self, "exchange_folder")
        layout.label(text="Exchange folder: " + exchange_root(self))
        layout.prop(self, "modifiers")
        layout.prop(self, "auto_receive")
        layout.prop(self, "carry_uv_seams")
        layout.prop(self, "classic_keys")
        if self.classic_keys:
            box = layout.box()
            col = box.column(align=True)
            for zkey, what, *_ in classic_keys.key_table():
                if zkey:
                    col.label(text="%s: %s" % (zkey, what))
            col.separator()
            col.label(text="Not in Blender:", icon="INFO")
            for zkey, why in classic_keys.MISSING:
                col.label(text="%s: %s" % (zkey, why))


def _object_menu(self, context):
    self.layout.separator()
    self.layout.operator(SCULPTFORGE_OT_send.bl_idname, icon="EXPORT")
    self.layout.operator(SCULPTFORGE_OT_receive.bl_idname, icon="IMPORT")


def _export_menu(self, context):
    self.layout.operator(SCULPTFORGE_OT_send.bl_idname, text="SculptForge (send)")


def _import_menu(self, context):
    self.layout.operator(SCULPTFORGE_OT_receive.bl_idname, text="SculptForge (receive)")
    self.layout.operator(SCULPTFORGE_OT_import_splat.bl_idname)


def _export_splats_menu(self, context):
    self.layout.operator(SCULPTFORGE_OT_export_splats.bl_idname)


CLASSES = (SculptForgePreferences, SCULPTFORGE_OT_send, SCULPTFORGE_OT_receive, SCULPTFORGE_OT_export_splats,
           SCULPTFORGE_OT_import_splat, SCULPTFORGE_FH_splat, SCULPTFORGE_PT_panel)


def _apply_classic_keys(p=None):
    p = p or prefs()
    if p is not None and p.classic_keys:
        classic_keys.enable()
    else:
        classic_keys.disable()


def _apply_classic_keys_later():
    _apply_classic_keys()  # (the preferences are loaded by the time Blender runs timers)
    return None


def register():
    for cls in CLASSES:
        bpy.utils.register_class(cls)
    classic_keys.register()
    _apply_classic_keys()
    bpy.app.timers.register(_apply_classic_keys_later, first_interval=0.1)
    bpy.types.VIEW3D_MT_object.append(_object_menu)
    bpy.types.TOPBAR_MT_file_export.append(_export_menu)
    bpy.types.TOPBAR_MT_file_export.append(_export_splats_menu)
    bpy.types.TOPBAR_MT_file_import.append(_import_menu)
    # What SculptForge sent before Blender started is not loaded by itself (Receive loads it).
    root = exchange_root()
    folder = exchange.inbox(root)
    state.seen = exchange.revision(folder)
    if os.path.isdir(root):  # (SculptForge or an earlier send made it: say which add-on is here)
        exchange.write_addon_info(root, ADDON_VERSION, bpy.app.version_string)
    if not bpy.app.timers.is_registered(_poll_inbox):
        bpy.app.timers.register(_poll_inbox, first_interval=1.0, persistent=True)


def unregister():
    if bpy.app.timers.is_registered(_poll_inbox):
        bpy.app.timers.unregister(_poll_inbox)
    bpy.types.TOPBAR_MT_file_import.remove(_import_menu)
    bpy.types.TOPBAR_MT_file_export.remove(_export_splats_menu)
    bpy.types.TOPBAR_MT_file_export.remove(_export_menu)
    bpy.types.VIEW3D_MT_object.remove(_object_menu)
    classic_keys.unregister()  # (removes the classic keys)
    for cls in reversed(CLASSES):
        bpy.utils.unregister_class(cls)
