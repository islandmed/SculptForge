// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/CurveBrush.h"

#include "core/BrushAlpha.h"
#include "core/BrushRecipe.h"
#include "core/Commands.h"
#include "core/DetailPass.h"
#include "core/Document.h"
#include "core/Masking.h"
#include "core/SurfaceQuery.h"
#include "core/Tube.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <limits>

namespace sf {
namespace {

// A stroke from a curve: what it changed (the vertices, where they were before it and where it left them) and how it
// was made (curve_stroke's arguments, to make it again). Newest last, several per curve: after an undo the surface is
// as an earlier stroke left it, and that one is put back next.
struct CurveStrokeMemory {
    const Document* doc = nullptr;
    uint32_t curveId = 0;
    uint32_t targetKey = 0;
    size_t vertexCount = 0;
    std::vector<uint32_t> indices;
    std::vector<glm::vec3> before, after;
    Args args; // (without "curve"; empty when it was not made by the command)
};
std::deque<CurveStrokeMemory>& memories() {
    static std::deque<CurveStrokeMemory> m;
    return m;
}

// The Part the stroke was made on, or -1 when it is gone.
int targetPart(const Document& doc, const CurveStrokeMemory& m) {
    for (int i = 0; i < doc.partCount(); ++i)
        if (doc.meshKey(i) == m.targetKey) return i;
    return -1;
}

// Whether Part `part`'s surface is still exactly as the remembered stroke left it (and plain enough to restore).
bool stillAsLeft(const Document& doc, int part, const CurveStrokeMemory& m, std::string& why) {
    if (part < 0 || part >= doc.partCount()) return why = "the Part it was made on is gone", false;
    if (m.targetKey != doc.meshKey(part)) return why = "it was made on another Part", false;
    const Mesh& mesh = doc.partMesh(part);
    if (mesh.vertexCount() != m.vertexCount) return why = "the Part's mesh has changed since", false;
    if (!mesh.layers.empty() || mesh.micro) return why = "the Part has sculpt layers or a micro level", false;
    for (size_t i = 0; i < m.indices.size(); ++i)
        if (m.indices[i] >= mesh.vertexCount() || mesh.positions[m.indices[i]] != m.after[i])
            return why = "the surface was sculpted there since", false;
    return true;
}

// The newest stroke from the curve that can be put back on `part` now (`part` < 0: on the Part it was made on, and one
// made by the command), or null; `why` then says why the newest one can't (empty: the curve has none).
const CurveStrokeMemory* findMemory(const Document& doc, uint32_t curveId, int part, std::string& why) {
    const auto& all = memories();
    for (auto it = all.rbegin(); it != all.rend(); ++it) {
        if (it->doc != &doc || it->curveId != curveId || (part < 0 && it->args.empty())) continue;
        std::string w;
        if (stillAsLeft(doc, part < 0 ? targetPart(doc, *it) : part, *it, w)) return &*it;
        if (why.empty()) why = w;
    }
    return nullptr;
}

// The closest point of `mesh` (visible triangles) to `p`, with its face normal; false when none is within `maxDistance`.
bool closestOnMesh(const Mesh& mesh, const BVH& bvh, const glm::vec3& p, float maxDistance, glm::vec3& out,
                   glm::vec3& normal, std::vector<uint32_t>& tris) {
    float r = std::max(maxDistance / 16.0f, 1e-6f);
    for (; r <= maxDistance * 1.0001f; r *= 2.0f) {
        bvh.queryTriangles(mesh, p, r, tris);
        float best = std::numeric_limits<float>::infinity();
        for (const uint32_t t : tris) {
            if (!mesh.hidden.empty() && mesh.hidden[t]) continue;
            const glm::uvec3& tri = mesh.triangles[t];
            glm::vec3 bary;
            const glm::vec3 c = closestPointOnTriangle(p, mesh.positions[tri.x], mesh.positions[tri.y], mesh.positions[tri.z], bary);
            const float d = glm::distance(p, c);
            if (d < best) {
                best = d;
                out = c;
                const glm::vec3 fn = glm::cross(mesh.positions[tri.y] - mesh.positions[tri.x], mesh.positions[tri.z] - mesh.positions[tri.x]);
                normal = glm::length(fn) > 1e-20f ? glm::normalize(fn) : glm::vec3(0, 1, 0);
            }
        }
        if (best <= r) return true; // (nothing nearer lies outside this sphere)
    }
    return false;
}

bool grabBrush(BrushType t) {
    return t == BrushType::Move || t == BrushType::Tendril || t == BrushType::KelvinGrab || t == BrushType::KelvinSnake ||
           t == BrushType::KelvinTwist || t == BrushType::KelvinScale || t == BrushType::Bend || t == BrushType::Carry;
}

} // namespace

void curveBrushForget() { memories().clear(); }

bool curveBrushLinked(const Document& doc, int curve) {
    if (curve < 0 || curve >= doc.partCount()) return false;
    std::string why;
    return findMemory(doc, doc.parts[size_t(curve)].id, doc.activePart, why) != nullptr;
}

bool curveBrushCanReapply(const Document& doc, int curve) {
    if (curve < 0 || curve >= doc.partCount()) return false;
    std::string why;
    return findMemory(doc, doc.parts[size_t(curve)].id, -1, why) != nullptr;
}

bool curveBrushStroke(Document& doc, const BrushRecipe* recipe, BrushType type, const CurveBrushOptions& o,
                      CurveBrushResult& result, std::string& error) {
    result = {};
    if (o.curve < 0 || o.curve >= doc.partCount()) return error = "Brush along curve: no such Part", false;
    if (o.curve == doc.activePart || doc.checkedOut(o.curve))
        return error = "Brush along curve: select the Part to sculpt, not the curve", false;
    const Mesh& curveMesh = doc.partMesh(o.curve);
    if (curveMesh.tube.empty()) return error = "Brush along curve: '" + doc.parts[size_t(o.curve)].name + "' is not a Curve or Tube Part", false;
    Mesh& mesh = doc.mesh;
    if (mesh.triangleCount() == 0) return error = "Brush along curve: the active Part is empty", false;
    if (!mesh.tube.empty() || !mesh.forgespheres.empty())
        return error = "Brush along curve: the active Part is a curve, tube or Forge Spheres; bake it first or pick a mesh", false;
    if (!recipe && grabBrush(type)) return error = "Brush along curve: pick a surface brush (Move and the grab brushes follow the pointer)", false;
    if (!(o.strength >= 0.0f && o.strength <= 1.0f) || !(o.width > 0.0f && o.width <= 100.0f) || !std::isfinite(o.radius) || o.radius < 0.0f)
        return error = "Brush along curve: strength 0..1, width above 0, radius 0 or more", false;

    // The curve in the active Part's space.
    const TubeShape& shape = curveMesh.tube;
    const Part& from = doc.parts[size_t(o.curve)];
    const Part& to = doc.activePartInfo();
    const glm::mat4 toLocal = (to.moved() ? glm::inverse(to.transform) : glm::mat4(1.0f)) * from.transform;
    const float scale = glm::length(glm::vec3(toLocal[0]));
    float thickest = 0.0f, thinnest = std::numeric_limits<float>::infinity();
    for (const TubePoint& p : shape.points) {
        thickest = std::max(thickest, p.radius);
        thinnest = std::min(thinnest, p.radius);
    }
    if (!(thickest > 0.0f)) return error = "Brush along curve: the curve has no thickness", false;
    auto dabRadius = [&](float r) { return (o.radius > 0.0f ? o.radius : r * o.width * scale); };

    // A dense line, then dabs `spacing` dab radii apart along it (wider when the line would need too many; with `fit`
    // the whole number of dabs that covers it, each in the middle of its own equal share of the line).
    // Roll (core/RollStroke.h): one whole alpha per tile along the curve, its top along it (a stamp is 2 radii long), the first
    // tile starting at the curve's end; with `fit` each tile takes an equal share of the line.
    const bool roll = o.alpha.roll;
    const float spacing = roll ? 2.0f : std::max(o.spacing >= 0.0f ? o.spacing : recipe ? recipe->spacing : 0.15f, 0.02f);
    const std::vector<TubeSample> line = tubeCenterline(shape, std::max(thinnest * 0.25f, 1e-6f));
    if (line.empty()) return error = "Brush along curve: the curve can't be followed", false;
    double length = 0.0, reach = 0.0;
    for (size_t i = 1; i < line.size(); ++i) {
        const float seg = glm::distance(line[i].position, line[i - 1].position) * scale;
        length += seg;
        reach += seg / (spacing * dabRadius(0.5f * (line[i].radius + line[i - 1].radius)));
    }
    const double widen = std::max(1.0, reach / double(kCurveBrushMaxDabs));
    struct Spot {
        glm::vec3 p;
        float radius;
    };
    auto local = [&](const TubeSample& s) { return glm::vec3(toLocal * glm::vec4(s.position, 1.0f)); };
    std::vector<Spot> spots;
    if ((o.fit || roll) && reach > 0.0) {
        const double n = std::clamp(std::round(reach), 1.0, double(kCurveBrushMaxDabs));
        const double share = o.fit ? reach / n : 1.0; // (Roll without fit: whole tiles from the start, the last one when half of it is left)
        result.spacing = float(double(spacing) * share);
        double done = 0.0, next = 0.5 * share; // (in dabs' worth of line)
        for (size_t i = 1; i < line.size() && spots.size() < size_t(n); ++i) {
            const double seg = glm::distance(line[i].position, line[i - 1].position) * scale /
                               (spacing * dabRadius(0.5f * (line[i].radius + line[i - 1].radius)));
            for (; seg > 0.0 && spots.size() < size_t(n) && next <= done + seg; next += share) {
                const float t = float((next - done) / seg);
                spots.push_back({glm::mix(local(line[i - 1]), local(line[i]), t), glm::mix(line[i - 1].radius, line[i].radius, t)});
            }
            done += seg;
        }
        while (spots.size() < size_t(n)) spots.push_back({local(line.back()), line.back().radius}); // (rounding)
    } else {
        result.spacing = float(double(spacing) * widen);
        spots.push_back({local(line.front()), line.front().radius});
        double walked = 0.0;
        for (size_t i = 1; i < line.size(); ++i) {
            const glm::vec3 a = local(line[i - 1]);
            const glm::vec3 b = local(line[i]);
            const float r = 0.5f * (line[i].radius + line[i - 1].radius);
            walked += glm::distance(a, b) / (spacing * dabRadius(r) * widen);
            if (walked >= 1.0) {
                spots.push_back({b, line[i].radius});
                walked = 0.0;
            }
        }
        if (length > 0.0 && glm::distance(spots.back().p, local(line.back())) > 0.0f)
            spots.push_back({local(line.back()), line.back().radius});
    }

    doc.syncBvh();
    BrushAlpha::finishCreature(doc.brushAlpha, true);

    // Put back what the last stroke from this curve did, when the surface is still as it left it.
    const uint32_t curveId = from.id;
    UndoChannel<glm::vec3> restored; // (the positions before the put-back: this step's undo puts them back again)
    if (o.reapply) {
        std::string why;
        const CurveStrokeMemory* m = findMemory(doc, curveId, doc.activePart, why);
        if (m && !doc.sculptor.dyntopo.enabled) {
            for (size_t i = 0; i < m->indices.size(); ++i) {
                restored.add(m->indices[i], mesh.positions[m->indices[i]]);
                mesh.positions[m->indices[i]] = m->before[i];
            }
            mesh.updateNormals(m->indices);
            doc.bvh.refit(mesh, m->indices);
            result.replaced = true;
        } else if (m || !why.empty()) {
            result.note = "The last stroke from this curve stays (" + (m ? std::string("dynamic topology is on") : why) + ")";
        }
    }

    const std::string label = "Brush along curve";
    if (!doc.sculptor.beginStroke(mesh, label, doc.activeLayer)) {
        error = "Active layer weight is 0 - raise it to sculpt into the layer";
        if (!restored.empty()) { // (nothing changes after all)
            restored.swapWithUnique(mesh.positions);
            mesh.updateNormals(restored.indices);
            doc.bvh.refit(mesh, restored.indices);
        }
        return false;
    }
    Symmetry sym = o.symmetry;
    if (shape.mirrorX) sym.x = true;

    DabParams base;
    base.strength = o.strength;
    base.invert = o.invert;
    base.frontFacesOnly = recipe && recipe->frontFacesOnly;
    base.alpha = &doc.brushAlpha;
    if (roll) base.focal = -1.0f; // (Falloff off: each tile fills its square, so the next one meets it)
    base.vdm = doc.brushVdm.get();

    // The alpha's top: along the curve (Follow stroke direction) or one direction (up), then Angle and its jitter.
    const glm::vec3 worldUp = glm::normalize(glm::vec3((to.moved() ? glm::inverse(to.transform) : glm::mat4(1.0f))[1]));
    uint32_t seed = o.alphaSeed ? o.alphaSeed : 1u;
    const float turn = glm::radians(o.alpha.angle);

    std::vector<uint32_t> tris;
    glm::vec3 last(0.0f);
    bool haveLast = false;
    for (size_t si = 0; si < spots.size(); ++si) {
        const Spot& s = spots[si];
        const float jitter = alphaJitterAngle(roll ? 0.0f : o.alpha.jitter, seed); // (drawn for every stamp: a miss doesn't shift the rest)
        const float radius = dabRadius(s.radius);
        glm::vec3 at, normal;
        // The curve lies on the surface, or within a few dab radii of it (a curve snapped half sunk, or drawn just off it).
        if (!closestOnMesh(mesh, doc.bvh, s.p, 4.0f * radius + s.radius * scale, at, normal, tris)) {
            haveLast = false;
            continue;
        }
        DabParams p = base;
        p.radius = radius;
        p.center = at;
        p.viewDir = -normal; // pressed along the surface, as if seen square on
        p.pickNormal = normal;
        const glm::vec3 side = std::abs(normal.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
        auto onSurface = [&](glm::vec3 v) { // (v laid on the tangent plane; zero when it stands along the normal)
            v -= normal * glm::dot(v, normal);
            return glm::length(v) > 1e-6f ? glm::normalize(v) : glm::vec3(0.0f);
        };
        glm::vec3 up(0.0f);
        if (o.alpha.followStroke || roll) // the line's direction here (across the neighbours), else the way the stroke came
            up = onSurface(spots[std::min(si + 1, spots.size() - 1)].p - spots[si > 0 ? si - 1 : 0].p);
        else
            up = onSurface(worldUp);
        if (glm::length(up) == 0.0f) up = haveLast ? onSurface(at - last) : glm::vec3(0.0f);
        if (glm::length(up) == 0.0f) up = glm::normalize(glm::cross(normal, side));
        const float a = turn + jitter;
        if (a != 0.0f) up = up * std::cos(a) - glm::cross(up, normal) * std::sin(a); // (counter-clockwise seen from outside)
        p.alphaUp = up;
        p.pressure = o.followThickness ? std::clamp(s.radius / thickest, 0.0f, 1.0f) : 1.0f;
        p.strokeDelta = haveLast ? at - last : glm::vec3(0.0f);
        last = at;
        haveLast = true;
        if (recipe) doc.sculptor.dabRecipe(mesh, doc.bvh, *recipe, p, sym);
        else doc.sculptor.dab(mesh, doc.bvh, type, p, sym);
        ++result.dabs;
    }
    doc.sculptor.flushDetailClone(mesh, doc.bvh, sym);
    UndoRecord record = doc.sculptor.endStroke();

    // Remember it, when it can be put back exactly (only moved positions on a plain mesh).
    const bool plain = record.layer < 0 && mesh.layers.empty() && !mesh.micro && !record.topology && !record.micro &&
                       !record.mesh && record.mask.empty() && record.colors.empty() && record.facegroups.empty();
    if (plain && result.dabs > 0) {
        CurveStrokeMemory m;
        m.doc = &doc;
        m.curveId = curveId;
        m.targetKey = doc.meshKey(doc.activePart);
        m.vertexCount = mesh.vertexCount();
        m.indices = record.positions.indices;
        m.before = record.positions.values;
        // (vertices the put-back moved that this stroke left alone: their "before" is where they are now)
        std::vector<uint8_t> seen;
        if (!restored.empty()) {
            seen.assign(mesh.vertexCount(), 0);
            for (const uint32_t v : m.indices) seen[v] = 1;
            for (const uint32_t v : restored.indices)
                if (!seen[v]) {
                    m.indices.push_back(v);
                    m.before.push_back(mesh.positions[v]);
                }
        }
        m.after.reserve(m.indices.size());
        for (const uint32_t v : m.indices) m.after.push_back(mesh.positions[v]);
        // Nothing moved at all: nothing to put back next time.
        bool any = false;
        for (size_t i = 0; i < m.indices.size() && !any; ++i) any = m.before[i] != m.after[i];
        if (any) {
            memories().push_back(std::move(m));
            while (memories().size() > kCurveBrushMemory) memories().pop_front();
            result.linked = true;
        }
    }

    // One undo step: the put-back and the stroke. A vertex both moved: its value before the put-back.
    if (!restored.empty()) {
        std::vector<int32_t> slot(mesh.vertexCount(), -1);
        for (size_t i = 0; i < record.positions.indices.size(); ++i) slot[record.positions.indices[i]] = int32_t(i);
        for (size_t i = 0; i < restored.indices.size(); ++i) {
            const uint32_t v = restored.indices[i];
            if (slot[v] >= 0) record.positions.values[size_t(slot[v])] = restored.values[i];
            else record.positions.add(v, restored.values[i]);
        }
        record.label = label;
    }
    if (!record.empty()) doc.undo.push(std::move(record));
    if (result.dabs == 0 && !result.replaced) return error = "Brush along curve: the curve never comes near the active Part's surface", false;
    return true;
}

namespace {

// curve_stroke (and curve_reapply, with the arguments a stroke was made with).
CommandResult curveStrokeCommand(Document& doc, const Args& a) {
    const std::string which = argString(a, "curve");
    int curve = which.empty() ? int(argNumber(a, "curve", -1.0)) : doc.findPart(which);
    if (curve < 0 && !which.empty()) {
        char* end = nullptr;
        const long v = std::strtol(which.c_str(), &end, 10);
        if (end != which.c_str() && *end == 0) curve = int(v);
    }
    if (curve < 0 || curve >= doc.partCount()) return {false, "No such Part: " + which};
    CurveBrushOptions o;
    o.curve = curve;
    std::string err;
    const std::string name = argString(a, "brush");
    const DetailPreset* detail = findDetailPreset(name);
    o.width = float(argNumber(a, "width", 1.0));
    o.radius = float(argNumber(a, "radius", 0.0));
    o.strength = float(argNumber(a, "strength", detail ? detail->strength : 0.5));
    o.invert = argBool(a, "invert", false) != (detail && detail->invert);
    o.followThickness = argBool(a, "follow_thickness", false);
    o.spacing = float(argNumber(a, "spacing", detail ? detail->spacing : -1.0));
    o.fit = argBool(a, "fit", false);
    o.alpha.followStroke = argBool(a, "alpha_follow", true);
    o.alpha.angle = float(argNumber(a, "alpha_angle", 0.0));
    o.alpha.jitter = float(argNumber(a, "alpha_jitter", 0.0));
    o.alpha.roll = argBool(a, "roll", false);
    o.alpha.clamp();
    o.alphaSeed = uint32_t(std::max(1.0, argNumber(a, "alpha_seed", 1.0)));
    o.reapply = argBool(a, "reapply", true);
    if (!symmetryArg(a, doc.mesh, o.symmetry, err)) return {false, err};

    const BrushRecipe* recipe = nullptr;
    BrushType type = BrushType::Standard;
    CurveBrushResult r;
    bool ok = false;
    if (detail) {
        BrushAlpha alpha; // (its alpha for this stroke only)
        if (*detail->alpha) BrushAlpha::builtin(detail->alpha, alpha);
        std::swap(doc.brushAlpha, alpha);
        ok = curveBrushStroke(doc, nullptr, detail->type, o, r, err);
        std::swap(doc.brushAlpha, alpha);
    } else {
        auto lower = [](std::string s) {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            return s;
        };
        if (name.empty()) {
            if (doc.activeBrush >= 0 && doc.activeBrush < int(doc.brushes.size())) recipe = &doc.brushes[size_t(doc.activeBrush)];
        } else {
            for (const auto& b : doc.brushes)
                if (!recipe && lower(b.name) == lower(name)) recipe = &b;
            if (!recipe && !brushFromName(name, type)) return {false, "No such brush: " + name};
        }
        ok = curveBrushStroke(doc, recipe, type, o, r, err);
    }
    if (!ok) return {false, err};
    if (r.linked) { // how it was made, to make it again (curve_reapply): the brush by name, the curve by the caller
        Args& kept = memories().back().args;
        kept = a;
        kept.erase("curve");
        kept["reapply"] = true;
        if (name.empty()) kept["brush"] = recipe ? recipe->name : std::string(brushName(type));
    }
    std::string msg = std::string(r.replaced ? "Re-applied" : "Stroked") + " along the curve: " + std::to_string(r.dabs) + " dabs";
    if (!r.note.empty()) msg += ". " + r.note;
    return {true, msg};
}

} // namespace

bool curveBrushReapply(Document& doc, int curve, bool join, std::string& message) {
    if (curve < 0 || curve >= doc.partCount()) return message = "Brush along curve: no such Part", false;
    std::string why;
    const CurveStrokeMemory* m = findMemory(doc, doc.parts[size_t(curve)].id, -1, why);
    if (!m) {
        message = why.empty() ? "Brush along curve: no stroke from this curve to re-apply"
                              : "Brush along curve: the last stroke from this curve stays (" + why + ")";
        return false;
    }
    const int target = targetPart(doc, *m);
    Args a = m->args; // (a copy: the new stroke's memory may push this one out)
    a["curve"] = double(curve);
    const int back = doc.activePart;
    UndoBatchScope batch; // (the new stroke's step carries its id)
    doc.selectPart(target);
    const CommandResult r = curveStrokeCommand(doc, a);
    const UndoRecord* stroke = doc.undo.lastUndo();
    const uint64_t strokeSeq = r.ok && stroke ? stroke->seq : 0;
    doc.selectPart(back);
    message = r.message;
    if (!r.ok) return false;
    // One step with the curve's last change: whichever batch id one of them has, both get.
    UndoRecord* moved = doc.partUndo(curve).lastUndo();
    UndoRecord* made = doc.partUndo(target).lastUndo();
    if (join && moved && made && made->seq == strokeSeq && moved->seq < strokeSeq) {
        if (moved->batch) made->batch = moved->batch;
        else moved->batch = made->batch;
    }
    return true;
}

void registerCurveBrushCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"curve_stroke",
             "Apply a sculpt brush along a Curve (or Tube) Part onto the active Part, one undo step: each dab lands on the "
             "closest point of the surface to the curve, pressed along the surface normal, as big as the curve is thick "
             "there times `width`. Applied again from the same curve after its points moved, the last stroke from it is "
             "put back first, so the result follows the curve (while the surface is still as that stroke left it).",
             {{"curve", T::String, "The Curve or Tube Part (name or index from part_list).", true},
              {"brush", T::String,
               "Custom brush (library name), built-in brush (Crease, Inflate, Clay, Standard, ...) or a detail preset "
               "(Detail Crease, Detail Wrinkle, Detail Scar, ...). Default: the active brush.", false},
              {"width", T::Number, "Dab radius as a multiple of the curve's thickness there (default 1).", false},
              {"radius", T::Number, "A fixed dab radius in scene units instead (default: from the curve).", false},
              {"strength", T::Number, "Strength 0-1 (default 0.5; a detail preset's own).", false},
              {"invert", T::Bool, "Invert the brush (carve instead of build).", false},
              {"follow_thickness", T::Bool, "Pressure follows the curve's thickness, so a taper fades the stroke (default false).", false},
              {"spacing", T::Number, "Dab spacing in dab radii (default: the brush's own).", false},
              {"fit", T::Bool, "Space the stamps so a whole number of them covers the curve end to end (spacing is rounded to what fits; default false).", false},
              {"alpha_follow", T::Bool, "Turn the alpha's top along the curve (default true); false keeps it pointing up on the surface.", false},
              {"alpha_angle", T::Number, "Turn the alpha by this many degrees (-180..180, counter-clockwise seen from outside; default 0).", false},
              {"alpha_jitter", T::Number, "Turn each stamp by a random amount up to this many degrees either way (0..180; default 0).", false},
              {"roll", T::Bool, "Roll: lay the alpha along the curve as one continuous strip, one whole alpha per tile with its top along the curve (spacing is not used; fit rounds the tiles to equal shares; default false).", false},
              {"alpha_seed", T::Number, "Seed of the random turns (default 1: the same curve gives the same stroke).", false},
              {"symmetry", T::String, "Mirror axes, e.g. \"x\" (default none; a curve with a mirror copy adds x).", false},
              {"reapply", T::Bool, "Put back the last stroke from this curve first, when the surface is still as it left it (default true).", false}},
             curveStrokeCommand});
    reg.add({"curve_reapply",
             "Make the last curve_stroke from a Curve (or Tube) Part again along it, with the same brush and settings, on "
             "the Part it was made on (active or not): the old stroke is put back first, so after moving the curve's "
             "points (tube_set_point) the stroke follows the new line. Refused when that surface was changed since.",
             {{"curve", T::String, "The Curve or Tube Part (name or index from part_list).", true},
              {"join", T::Bool, "One undo step with the curve's last change, e.g. its point moved (default false).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const std::string which = argString(a, "curve");
                 const int curve = which.empty() ? int(argNumber(a, "curve", -1.0)) : doc.findPart(which);
                 if (curve < 0 || curve >= doc.partCount()) return {false, "No such Part: " + which};
                 std::string message;
                 const bool ok = curveBrushReapply(doc, curve, argBool(a, "join", false), message);
                 return {ok, message};
             }});
}

} // namespace sf
