// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// QRemesh Guides: drawing, storing and scripting the curves QRemesh follows (core/QRemeshGuides.h). The field
// side is in core/QRemesh.cpp.
#include "core/QRemeshGuides.h"

#include "core/Commands.h"
#include "core/GuideEdit.h"
#include "core/PathStroke.h"
#include "core/RingGuides.h"
#include "core/SurfaceQuery.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace sf {

namespace {

using glm::vec3;

float polylineLength(const std::vector<vec3>& p, bool closed) {
    float len = 0.0f;
    for (size_t i = 1; i < p.size(); ++i) len += glm::length(p[i] - p[i - 1]);
    if (closed && p.size() > 2) len += glm::length(p.front() - p.back());
    return len;
}

// Points every `step` along the polyline (the last one at its end, or before the start of a closed one).
std::vector<vec3> resample(const std::vector<vec3>& p, bool closed, float step) {
    std::vector<vec3> line = p;
    if (closed) line.push_back(p.front());
    std::vector<vec3> out;
    if (line.empty()) return out;
    out.push_back(line.front());
    float carry = 0.0f; // distance walked since the last point placed
    for (size_t i = 1; i < line.size(); ++i) {
        const vec3 a = line[i - 1], b = line[i];
        const float len = glm::length(b - a);
        if (len <= 0.0f) continue;
        float at = step - carry;
        while (at <= len) {
            out.push_back(a + (b - a) * (at / len));
            at += step;
        }
        carry = len - (at - step);
    }
    if (closed) {
        if (out.size() > 1 && glm::length(out.back() - out.front()) < 0.5f * step) out.pop_back();
    } else if (glm::length(out.back() - line.back()) > 0.25f * step) {
        out.push_back(line.back());
    }
    return out;
}

// The closest point of the mesh within `reach` of p (p itself when there is none).
vec3 snapToSurface(const Mesh& mesh, const BVH& bvh, const vec3& p, float reach, std::vector<uint32_t>& scratch) {
    bvh.queryTriangles(mesh, p, reach, scratch);
    float best = std::numeric_limits<float>::max();
    vec3 at = p;
    for (uint32_t t : scratch) {
        const glm::uvec3 tri = mesh.triangles[t];
        glm::vec3 bary;
        const vec3 q = closestPointOnTriangle(p, mesh.positions[tri.x], mesh.positions[tri.y], mesh.positions[tri.z], bary);
        const float d = glm::dot(q - p, q - p);
        if (d < best) best = d, at = q;
    }
    return at;
}

// Mean distance from the points of `a` to the polyline `b`.
float meanDistance(const std::vector<vec3>& a, const std::vector<vec3>& b, bool closedB) {
    if (a.empty() || b.size() < 2) return std::numeric_limits<float>::max();
    double sum = 0.0;
    const size_t segs = closedB ? b.size() : b.size() - 1;
    for (const vec3& p : a) {
        float best = std::numeric_limits<float>::max();
        for (size_t s = 0; s < segs; ++s) {
            const vec3 u = b[s], v = b[(s + 1) % b.size()], d = v - u;
            const float l2 = glm::dot(d, d);
            const float t = l2 > 0.0f ? std::clamp(glm::dot(p - u, d) / l2, 0.0f, 1.0f) : 0.0f;
            best = std::min(best, glm::length(u + d * t - p));
        }
        sum += best;
    }
    return float(sum / double(a.size()));
}

} // namespace

std::vector<QRemeshGuide> remeshGuides(const std::vector<QRemeshGuide>& guides) {
    std::vector<QRemeshGuide> out;
    for (const QRemeshGuide& g : guides)
        if (!g.fold) out.push_back(g);
    return out;
}

size_t foldGuideCount(const std::vector<QRemeshGuide>& guides) {
    return size_t(std::count_if(guides.begin(), guides.end(), [](const QRemeshGuide& g) { return g.fold; }));
}

std::vector<std::vector<vec3>> foldGuideLines(const std::vector<QRemeshGuide>& guides) {
    std::vector<std::vector<vec3>> out;
    for (const QRemeshGuide& g : guides) {
        if (!g.fold || g.points.size() < 2) continue;
        out.push_back(g.points);
        if (g.closed) out.back().push_back(g.points.front());
    }
    return out;
}

float guideMirrorTolerance(const QRemeshGuide& guide, const vec3& m, float size) {
    const float length = polylineLength(guide.points, guide.closed), n = float(guide.points.size());
    const float close = 2.0f * length / std::max(n, 1.0f);
    for (int axis = 0; axis < 3; ++axis) {
        if (m[axis] > 0.0f) continue;
        const float right = float(std::count_if(guide.points.begin(), guide.points.end(), [&](const vec3& p) { return p[axis] > 0.0f; }));
        if (std::min(right, n - right) < 0.25f * n) return std::min(close, 0.01f * size);
    }
    return std::max(std::min(close, 0.01f * size), std::min(0.06f * length, 0.01f * size));
}

int addQRemeshGuide(std::vector<QRemeshGuide>& guides, const Mesh& mesh, const BVH& bvh, const std::vector<vec3>& path,
                    const Symmetry& symmetry, float step, bool fold, bool closeNear) {
    if (path.size() < 2 || mesh.triangleCount() == 0) return 0;
    const float diag = glm::length(mesh.bounds().extent());
    if (!(diag > 0.0f)) return 0;
    const float length = polylineLength(path, false);
    // (Short curves in finer steps: on a whole figure 0.5% is a fingertip, and an eye has to be a loop.)
    if (step <= 0.0f) step = length > 0.001f * diag ? std::min(0.005f * diag, length / 24.0f) : 0.005f * diag;
    if (length < 4.0f * step) return 0;
    // Ends close together (within a tenth of the curve's length and a few steps): a loop.
    const float gap = glm::length(path.back() - path.front());
    const bool closed = length > 12.0f * step && (closeNear ? gap < std::max(0.1f * length, 3.0f * step) : gap < 0.01f * step);
    QRemeshGuide g;
    g.closed = closed;
    g.fold = fold;
    std::vector<uint32_t> scratch;
    // Two passes of resample + snap: the chord between hits cuts under a curved surface.
    g.points = path;
    for (int pass = 0; pass < 2; ++pass) {
        g.points = resample(g.points, closed && pass > 0, step);
        for (vec3& p : g.points) p = snapToSurface(mesh, bvh, p, 4.0f * step, scratch);
    }
    if (g.points.size() < 3) return 0;
    uint32_t stroke = 1;
    for (const QRemeshGuide& o : guides) stroke = std::max(stroke, o.stroke + 1);
    g.stroke = stroke;

    std::vector<QRemeshGuide> added{g};
    for (const vec3& m : Sculptor::mirrors(symmetry)) {
        if (m == vec3(1.0f)) continue;
        QRemeshGuide copy = g;
        // (At least the usual reach: a ring round a finger has small steps, and the two hands are never quite alike.)
        for (vec3& p : copy.points) p = snapToSurface(mesh, bvh, p * m, 4.0f * std::max(step, 0.005f * diag), scratch);
        // A curve that is its own mirror image (a loop round the mouth, across the middle) is kept once.
        bool same = false;
        for (const QRemeshGuide& a : added) same |= meanDistance(copy.points, a.points, a.closed) < guideMirrorTolerance(g, m, diag);
        if (!same) added.push_back(std::move(copy));
    }
    guides.insert(guides.end(), added.begin(), added.end());
    return int(added.size());
}

bool deleteLastQRemeshGuide(std::vector<QRemeshGuide>& guides, bool fold) {
    auto last = std::find_if(guides.rbegin(), guides.rend(), [&](const QRemeshGuide& g) { return g.fold == fold; });
    if (last == guides.rend()) return false;
    const uint32_t stroke = last->stroke;
    guides.erase(std::remove_if(guides.begin(), guides.end(), [&](const QRemeshGuide& g) { return g.fold == fold && g.stroke == stroke; }),
                 guides.end());
    return true;
}

float qremeshGuideLength(const std::vector<QRemeshGuide>& guides) {
    float len = 0.0f;
    for (const QRemeshGuide& g : guides) len += polylineLength(g.points, g.closed);
    return len;
}

Json qremeshGuidesToJson(const std::vector<QRemeshGuide>& guides) {
    Json out = Json::array();
    for (const QRemeshGuide& g : guides) {
        Json j = Json::object();
        j.set("closed", g.closed);
        j.set("stroke", double(g.stroke));
        if (g.fold) j.set("fold", true); // (optional: older versions read it as a Quad Remesh guide)
        Json pts = Json::array();
        for (const vec3& p : g.points)
            for (int k = 0; k < 3; ++k) pts.push(double(p[k]));
        j.set("points", std::move(pts));
        out.push(std::move(j));
    }
    return out;
}

std::vector<QRemeshGuide> qremeshGuidesFromJson(const Json& json) {
    std::vector<QRemeshGuide> out;
    if (!json.isArray()) return out;
    for (const Json& j : json.items()) {
        const Json& pts = j["points"];
        if (!pts.isArray() || pts.size() < 6 || pts.size() % 3 != 0) continue;
        QRemeshGuide g;
        g.closed = j["closed"].asBool(false);
        g.fold = j["fold"].asBool(false);
        g.stroke = uint32_t(std::max(0.0, j["stroke"].asNumber(double(out.size() + 1))));
        bool ok = true;
        for (size_t i = 0; i < pts.size() && ok; i += 3) {
            const vec3 p(float(pts[i].asNumber(NAN)), float(pts[i + 1].asNumber(NAN)), float(pts[i + 2].asNumber(NAN)));
            ok = std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
            g.points.push_back(p);
        }
        if (ok) out.push_back(std::move(g));
    }
    return out;
}

namespace {

// The four commands of one kind of guide: Quad Remesh Guides (qremesh_*) or Fold guides (fold_*).
void registerGuideKind(CommandRegistry& reg, bool fold) {
    using T = ParamSpec::Type;
    const std::string pre = fold ? "fold_guide" : "qremesh_guide", name = fold ? "Fold guides" : "Quad Remesh Guides";
    const std::string one = fold ? "Fold guide" : "Quad Remesh guide", many = fold ? "Fold guides" : "Quad Remesh guides";
    auto count = [fold](const Document& doc) {
        const size_t folds = foldGuideCount(doc.qremeshGuides);
        return fold ? folds : doc.qremeshGuides.size() - folds;
    };
    reg.add({pre,
             fold ? "Fold guides: draw a curve on the active Part (cloth) that the Cloth brush and Drape pull folds along: "
                    "the fabric buckles along it, with folds running parallel to it. The guides are kept with the Part and "
                    "saved in projects."
                  : "Quad Remesh Guides: draw a curve on the active Part for Quad Remesh to "
                    "follow; an edge loop runs along it and the edge flow around it turns with it. A curve that ends where it "
                    "started becomes a loop (around an eye or the mouth). The guides are kept with the Part and saved in "
                    "projects.",
             {{"points", T::String, "The curve: \"x,y,z x,y,z ...\" (2+ points), on or near the surface.", true},
              {"view", T::String, "Project the points onto the surface along this direction \"x,y,z\" (as a stroke "
                                  "seen from the camera). Default: each point goes to the closest surface point.", false},
              {"symmetry", T::String, "Mirror the curve across these planes through the centre, e.g. \"x\" or \"xz\". "
                                      "Default: none.", false}},
             [=](Document& doc, const Args& a) -> CommandResult {
                 if (doc.mesh.triangleCount() == 0) return {false, name + ": the Part is empty"};
                 std::vector<vec3> pts;
                 std::string err;
                 if (!parsePathPoints(argString(a, "points"), pts, err)) return {false, err};
                 doc.syncBvh();
                 if (a.contains("view")) {
                     vec3 view;
                     if (!parseVec3(argString(a, "view"), view) || !(glm::length(view) > 1e-6f))
                         return {false, "view must be a direction \"x,y,z\""};
                     view = glm::normalize(view);
                     const AABB box = doc.mesh.bounds();
                     const float diag = glm::length(box.extent());
                     // Through the dense samples of the path, so the curve hugs the surface between the points.
                     std::vector<vec3> hits;
                     for (const vec3& p : samplePath(pts, false, 0.005f * diag)) {
                         RayHit hit;
                         const vec3 origin = p - view * (glm::dot(p - box.center(), view) + diag);
                         if (doc.bvh.raycast(doc.mesh, origin, view, hit)) hits.push_back(hit.position);
                     }
                     pts = std::move(hits);
                 }
                 const std::string sym = argString(a, "symmetry");
                 Symmetry s{false, false, false};
                 for (char c : sym) {
                     if (c == 'x' || c == 'X') s.x = true;
                     else if (c == 'y' || c == 'Y') s.y = true;
                     else if (c == 'z' || c == 'Z') s.z = true;
                     else return {false, "symmetry takes the letters x, y and z"};
                 }
                 const int added = addQRemeshGuide(doc.qremeshGuides, doc.mesh, doc.bvh, pts, s, 0.0f, fold);
                 if (added == 0) return {false, name + ": the curve is too short or misses the Part"};
                 doc.modified = true;
                 const QRemeshGuide& g = doc.qremeshGuides[doc.qremeshGuides.size() - size_t(added)];
                 return {true, one + " added (" + (g.closed ? "a loop" : "a curve") + (added > 1 ? ", mirrored" : "") + "); " +
                                   std::to_string(count(doc)) + " guides on the Part"};
             }});
    reg.add({pre + "_delete_last", name + ": delete the last curve drawn (with its mirror copies).", {},
             [=](Document& doc, const Args&) -> CommandResult {
                 if (!deleteLastQRemeshGuide(doc.qremeshGuides, fold)) return {false, "No " + many + " to delete"};
                 doc.modified = true;
                 return {true, std::to_string(count(doc)) + " " + many + " left"};
             }});
    reg.add({pre + "s_clear", name + ": delete every guide curve of the active Part.", {},
             [=](Document& doc, const Args&) -> CommandResult {
                 if (count(doc) == 0) return {false, "No " + many + " to delete"};
                 auto& g = doc.qremeshGuides;
                 g.erase(std::remove_if(g.begin(), g.end(), [fold](const QRemeshGuide& q) { return q.fold == fold; }), g.end());
                 doc.modified = true;
                 return {true, many + " cleared"};
             }});
    reg.add({pre + "s_info", name + ": how many guide curves the active Part has, and their length.", {},
             [=](Document& doc, const Args&) -> CommandResult {
                 size_t loops = 0, n = 0;
                 std::vector<QRemeshGuide> mine;
                 for (const QRemeshGuide& g : doc.qremeshGuides)
                     if (g.fold == fold) mine.push_back(g), loops += g.closed, ++n;
                 char buf[160];
                 std::snprintf(buf, sizeof buf, "%zu %s (%zu loops), total length %.4g", n, many.c_str(), loops,
                               double(qremeshGuideLength(mine)));
                 return {true, buf};
             }});
}

void registerRingCommand(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"qremesh_guide_ring",
             "Quad Remesh Guides: rings that wrap all the way round a limb (an arm, a leg, a finger) of the active Part, for "
             "Quad Remesh's edge loops to follow. With `to`, `count` rings evenly spaced from `at` to there.",
             {{"at", T::String, "A point \"x,y,z\" on or near the surface of the limb.", true},
              {"to", T::String, "The other end of a row of rings \"x,y,z\", further along the same limb.", false},
              {"count", T::Number, "How many rings from `at` to `to` (1-64). Default 5.", false},
              {"normal", T::String, "One ring in the plane with this normal \"x,y,z\". Default: square to the limb, whose "
                                    "direction is found from the surface.", false},
              {"symmetry", T::String, "Mirror the rings across these planes through the centre, e.g. \"x\". Default: none.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (doc.mesh.triangleCount() == 0) return {false, "Quad Remesh Guides: the Part is empty"};
                 vec3 at, to, normal;
                 if (!parseVec3(argString(a, "at"), at)) return {false, "at must be a point \"x,y,z\""};
                 if (a.contains("to") && a.contains("normal")) return {false, "give to or normal, not both"};
                 Symmetry s{false, false, false};
                 for (char c : argString(a, "symmetry")) {
                     if (c == 'x' || c == 'X') s.x = true;
                     else if (c == 'y' || c == 'Y') s.y = true;
                     else if (c == 'z' || c == 'Z') s.z = true;
                     else return {false, "symmetry takes the letters x, y and z"};
                 }
                 doc.syncBvh();
                 std::vector<SurfaceRing> rings;
                 if (a.contains("to")) {
                     if (!parseVec3(argString(a, "to"), to)) return {false, "to must be a point \"x,y,z\""};
                     const double n = argNumber(a, "count", 5.0);
                     if (!(n >= 1.0 && n <= double(kMaxRings))) return {false, "count must be 1 to 64"};
                     // The straight line, laid onto the limb.
                     const float reach = 0.1f * glm::length(doc.mesh.bounds().extent());
                     std::vector<uint32_t> scratch;
                     std::vector<vec3> path;
                     for (int i = 0; i <= 64; ++i)
                         path.push_back(snapToSurface(doc.mesh, doc.bvh, glm::mix(at, to, float(i) / 64.0f), reach, scratch));
                     rings = ringsAlong(doc.mesh, doc.bvh, path, int(n));
                 } else {
                     SurfaceRing r;
                     bool ok = false;
                     if (a.contains("normal")) {
                         if (!parseVec3(argString(a, "normal"), normal) || !(glm::length(normal) > 1e-6f))
                             return {false, "normal must be a direction \"x,y,z\""};
                         ok = ringThrough(doc.mesh, doc.bvh, at, normal, r);
                     } else {
                         ok = ringAround(doc.mesh, doc.bvh, at, r);
                     }
                     if (ok) rings.push_back(std::move(r));
                 }
                 const int added = addRingGuides(doc.qremeshGuides, doc.mesh, doc.bvh, rings, s);
                 if (added == 0) return {false, "Quad Remesh Guides: no ring closes there (off the Part, or an open hole in the way)"};
                 doc.modified = true;
                 return {true, std::to_string(added) + " ring guides added; " +
                                   std::to_string(doc.qremeshGuides.size() - foldGuideCount(doc.qremeshGuides)) + " guides on the Part"};
             }});
}

} // namespace

void registerQRemeshGuideCommands(CommandRegistry& reg) {
    registerGuideKind(reg, false);
    registerRingCommand(reg);
    registerGuideEditCommands(reg);
    registerGuideKind(reg, true);
}

} // namespace sf
