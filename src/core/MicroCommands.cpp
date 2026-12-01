// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// micro_* commands (core/Micro.h): Tool > Geometry > Micro for scripts, the console, the CLI, MCP and the AI
// assistant.
#include "core/Commands.h"
#include "core/FocusDetail.h"
#include "core/Micro.h"
#include "core/MicroHistory.h"
#include "core/Multires.h"
#include "core/Utf8Path.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace sf {

namespace {

using T = ParamSpec::Type;

std::string mb(size_t bytes) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.0f MB", double(bytes) / 1e6);
    return buf;
}

std::string millions(double n) {
    char buf[32];
    if (n >= 1e9) std::snprintf(buf, sizeof buf, "%.2fB", n / 1e9);
    else std::snprintf(buf, sizeof buf, "%.1fM", n / 1e6);
    return buf;
}

std::string summary(const Mesh& m) {
    if (!m.micro) return "no micro level";
    const MicroMesh& mm = *m.micro;
    char buf[256];
    std::snprintf(buf, sizeof buf, "Micro level %d: %s micro triangles on %s base triangles (%ux%u grid each), %s",
                  mm.level, millions(double(mm.microTriangles())).c_str(), millions(double(mm.baseTriangles)).c_str(), mm.n,
                  mm.n, mb(mm.bytes()).c_str());
    return buf;
}

// An undo step holding every grid tile (whole-surface edits such as micro_noise).
std::unique_ptr<MicroUndo> captureAll(const Mesh& m) {
    if (m.micro->focus) m.micro->focus->ensureAllFull(*m.micro, true); // (streamed: the full tiles are what's kept)
    const MicroMesh& mm = *m.micro;
    auto u = std::make_unique<MicroUndo>();
    u->step = mm.step;
    u->samples = mm.samples;
    u->tris.resize(mm.baseTriangles);
    for (uint32_t t = 0; t < mm.baseTriangles; ++t) u->tris[t] = t;
    u->disp = mm.disp;
    return u;
}

} // namespace

bool microDivideUndoable(Document& doc, int level, std::string& message) {
    std::shared_ptr<MicroMesh> before = doc.mesh.micro;
    if (!microDivide(doc.mesh, level, message)) return false;
    // Beyond the budget the level streams from a detail file (Focus Detail); saved projects keep it beside them.
    std::string streamed;
    if (microWantsFocus(microTriangleCount(doc.mesh), level)) {
        std::string why;
        if (FocusDetail::create(focusUnsavedPath(), doc.mesh, why))
            streamed = "; streamed (Focus Detail): full detail loads where you look and sculpt";
        else
            streamed = "; kept in memory (" + why + ")";
    }
    UndoRecord r;
    r.label = "Micro divide";
    r.micro = std::make_unique<MicroUndo>();
    r.micro->swapWhole = true;
    r.micro->whole = std::move(before);
    doc.undo.push(std::move(r));
    message = "Added micro: " + summary(doc.mesh) + streamed;
    return true;
}

bool microDeleteUndoable(Document& doc, std::string& message) {
    if (!doc.mesh.micro) {
        message = "This Part has no micro level";
        return false;
    }
    UndoRecord r;
    r.label = "Delete micro";
    r.micro = std::make_unique<MicroUndo>();
    r.micro->swapWhole = true;
    r.micro->whole = doc.mesh.micro;
    microDelete(doc.mesh);
    doc.undo.push(std::move(r));
    message = "Micro level deleted (Undo brings it back)";
    return true;
}

void registerMicroCommands(CommandRegistry& reg) {
    reg.add({"micro_divide",
             "Divide to micro level (Tool > Geometry > Micro): store the surface above the highest subdivision level as "
             "a grid of scalar displacements per triangle (2 bytes per point) instead of a mesh, so hundreds of millions "
             "of triangles stay sculptable: 300M micro triangles take about 0.4 GB. Each micro level has 4x the "
             "triangles of the one below. The standard, clay, smooth, inflate, flatten, trim, layer, pinch / crease "
             "and mask brushes work on it; it bakes down to a mesh or to displacement maps. It has no cancel point: once started it runs to the end.",
             {{"level", T::Number, "Micro levels above the base: 1-7 (each 4x; 4 = 256 micro triangles per triangle).", false},
              {"triangles", T::Number, "Instead of level: about this many micro triangles, in millions (e.g. 300).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 int level = int(argNumber(a, "level", 0));
                 if (a.contains("triangles"))
                     level = microLevelFor(doc.mesh, size_t(std::max(1.0, argNumber(a, "triangles", 100)) * 1e6));
                 if (level <= 0) level = microLevelFor(doc.mesh, size_t(100e6));
                 std::string msg;
                 const bool ok = microDivideUndoable(doc, level, msg);
                 return {ok, msg};
             }});

    reg.add({"micro_delete", "Delete the micro level (the highest subdivision level stays). Undoable.", {},
             [](Document& doc, const Args&) -> CommandResult {
                 std::string msg;
                 const bool ok = microDeleteUndoable(doc, msg);
                 return {ok, msg};
             }});

    reg.add({"micro_info", "The micro level of the active Part: level, micro triangles, memory, displacement range.", {},
             [](Document& doc, const Args&) -> CommandResult {
                 if (!doc.mesh.micro) return {true, "No micro level (micro_divide adds one above the highest subdivision level)"};
                 const MicroMesh& mm = *doc.mesh.micro;
                 char buf[160];
                 std::snprintf(buf, sizeof buf, "; displacement step %.3g, range +/-%.3g (used %.3g)%s", double(mm.step),
                               double(mm.rangeWorld()), double(mm.rangeMax) * double(mm.step), mm.hasMask() ? "; masked" : "");
                 return {true, summary(doc.mesh) + buf};
             }});

    reg.add({"micro_bake",
             "Bake down: turn the micro level into a regular mesh (for export or tools that need real geometry). By "
             "default a new Part next to this one, made active, with this one hidden (one Undo brings it back); replace=true "
             "replaces this Part's mesh (undoable). Its UVs, "
             "face groups, hidden faces and the micro mask carry over.",
             {{"level", T::Number, "Micro level to bake (default: the full micro level; lower = 1/4 the triangles each).", false},
              {"replace", T::Bool, "Replace this Part's mesh instead of adding a Part (default false).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (!doc.mesh.micro) return {false, "This Part has no micro level"};
                 const int level = int(argNumber(a, "level", doc.mesh.micro->level));
                 Mesh baked;
                 std::string err;
                 if (!microBakeMesh(doc.mesh, level, baked, err)) return {false, err};
                 const std::string tris = millions(double(baked.triangleCount()));
                 if (argBool(a, "replace", false)) {
                     doc.replaceMeshUndoable(std::move(baked), "Bake micro");
                     return {true, "Baked the micro level into this Part: " + tris + " triangles"};
                 }
                 // The baked Part becomes the active one and the source is hidden (kept): strokes after a bake went to the
                 // 82k source under the 21M surface and poked through it. One Undo takes the baked Part
                 // away and shows the source again.
                 const std::string source = doc.activePartInfo().name;
                 const uint32_t sourceId = doc.activePartInfo().id;
                 const std::string name = doc.uniquePartName(source + " baked");
                 const int at = doc.addPart(std::move(baked), name, false, doc.activePart + 1);
                 doc.parts[size_t(at)].transform = doc.activePartInfo().transform; // (a linked copy's place)
                 doc.parts[size_t(at)].folder = doc.activePartInfo().folder;
                 auto step = std::make_shared<PartStep>();
                 step->id = doc.parts[size_t(at)].id;
                 step->at = at;
                 step->returnTo = sourceId;
                 const int sourceAt = doc.partIndex(sourceId);
                 if (sourceAt >= 0 && doc.parts[size_t(sourceAt)].visible) {
                     doc.parts[size_t(sourceAt)].visible = false;
                     step->hid.push_back(sourceId);
                 }
                 doc.selectPart(at);
                 UndoRecord rec; // in the baked Part's history: undo removes it and shows the source again
                 rec.label = "Bake micro";
                 rec.part = std::move(step);
                 doc.undo.push(std::move(rec));
                 doc.modified = true;
                 return {true, "Baked Micro " + std::to_string(level) + " into '" + name + "' (" + tris + "); '" + source +
                                   "' is hidden"};
             }});

    reg.add({"micro_export_displacement",
             "Export a displacement map of the micro level over the base UVs, for game and film pipelines: scalar "
             "(height along the interpolated normal) or vector (object-space offset), measured from the flat base "
             "triangles. .exr = 32-bit float in world units; .png = 16-bit, mid-grey = 0 (the scale is in the message).",
             {{"path", T::String, "Output file (.exr or .png).", true},
              {"size", T::Number, "Map size in pixels (default 4096).", false},
              {"type", T::String, "scalar (default) or vector.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const std::string path = argString(a, "path");
                 if (path.empty()) return {false, "Give path= (.exr or .png)"};
                 std::string ext = pathToUtf8(std::filesystem::path(std::u8string(path.begin(), path.end())).extension());
                 std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
                 const std::string format = ext == ".png" ? "png" : "exr";
                 const bool vector = argString(a, "type", "scalar") == "vector";
                 float scale = 0.0f;
                 std::string err;
                 if (!microExportDisplacement(doc.mesh, path, int(argNumber(a, "size", 4096)), vector, format, scale, err))
                     return {false, err};
                 char buf[128];
                 std::snprintf(buf, sizeof buf, " (largest offset %.4g world units%s)", double(scale),
                               format == "png" ? ", at white / black" : "");
                 return {true, "Wrote " + std::string(vector ? "vector" : "scalar") + " displacement " + path + buf};
             }});

    reg.add({"micro_noise",
             "Surface noise on the micro level: procedural pore / wrinkle detail over the whole surface (respects the "
             "mask). Undoable.",
             {{"amplitude", T::Number, "Height as a fraction of the model's size (default 0.0015).", false},
              {"scale", T::Number, "Noise features across the model (default 120).", false},
              {"seed", T::Number, "Random seed (default 1).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (!doc.mesh.micro) return {false, "This Part has no micro level"};
                 const float diag = glm::length(doc.mesh.bounds().extent());
                 const float amp = float(argNumber(a, "amplitude", 0.0015)) * diag;
                 const float freq = float(argNumber(a, "scale", 120)) / std::max(diag, 1e-6f);
                 UndoRecord r;
                 r.label = "Micro noise";
                 r.micro = captureAll(doc.mesh);
                 microNoise(doc.mesh, amp, freq, uint32_t(argNumber(a, "seed", 1)));
                 doc.undo.push(std::move(r));
                 return {true, "Added surface noise to " + millions(double(microTriangleCount(doc.mesh))) + " micro triangles"};
             }});

    // Forge Ink (core/MicroHistory.h): the strokes a micro level keeps editable (Preferences > Performance > Keep
    // Strokes Editable), for scripts and the AI assistant until the stroke list has its panel.
    reg.add({"ink_strokes", "Lists the strokes this Part's micro level keeps editable (id, brush dabs, editable or fixed).", {},
             [](Document& doc, const Args&) -> CommandResult {
                 MicroHistory* h = microHistory(doc.mesh, false);
                 if (!h || h->size() == 0) return {true, "No kept strokes"};
                 std::string out;
                 char buf[128];
                 for (const MicroRecord& r : h->records()) {
                     if (!r.applied()) continue;
                     std::snprintf(buf, sizeof buf, "%u: %zu dabs, %zu tiles, %s\n", r.id, r.dabs.size(), r.tiles.size(),
                                   r.baked ? "fixed" : "editable");
                     out += buf;
                 }
                 std::snprintf(buf, sizeof buf, "%zu editable, %.1f KB besides the undo history", h->editable(), double(h->bytes()) / 1e3);
                 return {true, out + buf};
             }});
    reg.add({"ink_edit_stroke",
             "Moves a kept stroke (offset in scene units) and/or scales its strength; the strokes over it follow exactly. Undoable.",
             {{"id", T::Number, "The stroke (ink_strokes).", true},
              {"dx", T::Number, "Offset along X (default 0).", false},
              {"dy", T::Number, "Offset along Y (default 0).", false},
              {"dz", T::Number, "Offset along Z (default 0).", false},
              {"strength", T::Number, "Strength factor (default 1).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 MicroHistory* h = microHistory(doc.mesh, false);
                 const uint32_t id = uint32_t(argNumber(a, "id", 0));
                 const MicroRecord* rec = h ? h->find(id) : nullptr;
                 if (!rec || rec->baked || !rec->applied()) return {false, "No editable stroke " + std::to_string(id)};
                 const glm::vec3 off(float(argNumber(a, "dx", 0)), float(argNumber(a, "dy", 0)), float(argNumber(a, "dz", 0)));
                 const float k = float(argNumber(a, "strength", 1));
                 UndoRecord r;
                 r.label = "Edit stroke";
                 r.ink = std::make_shared<MicroInkStep>();
                 r.ink->op = MicroInkStep::Op::Edit;
                 r.ink->id = id;
                 r.ink->dabs = rec->dabs;
                 for (MicroDab& d : r.ink->dabs) {
                     // (each mirror's dab moves by the offset's mirror image; Move's drags stay as they were)
                     if (d.op == MicroDab::Op::Dab || d.op == MicroDab::Op::GrabBegin) d.center += d.copy.dir(off);
                     if (d.op == MicroDab::Op::Dab) d.strength *= k, d.maskStrength *= k;
                 }
                 std::string why;
                 if (!r.ink->swapWith(doc.mesh, doc.bvh, &why)) return {false, "Can't edit stroke " + std::to_string(id) + ": " + why};
                 doc.undo.push(std::move(r));
                 return {true, "Edited stroke " + std::to_string(id)};
             }});
    reg.add({"ink_remove_stroke", "Takes a kept stroke out; the strokes over it follow exactly. Undoable.",
             {{"id", T::Number, "The stroke (ink_strokes).", true}},
             [](Document& doc, const Args& a) -> CommandResult {
                 MicroHistory* h = microHistory(doc.mesh, false);
                 const uint32_t id = uint32_t(argNumber(a, "id", 0));
                 const MicroRecord* rec = h ? h->find(id) : nullptr;
                 if (!rec || rec->baked || !rec->applied()) return {false, "No editable stroke " + std::to_string(id)};
                 UndoRecord r;
                 r.label = "Remove stroke";
                 r.ink = std::make_shared<MicroInkStep>();
                 r.ink->op = MicroInkStep::Op::Remove;
                 r.ink->id = id;
                 r.ink->out = false;
                 std::string why;
                 if (!r.ink->swapWith(doc.mesh, doc.bvh, &why)) return {false, "Can't remove stroke " + std::to_string(id) + ": " + why};
                 doc.undo.push(std::move(r));
                 return {true, "Removed stroke " + std::to_string(id)};
             }});
}

} // namespace sf
