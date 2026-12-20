// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Curve bridge (src/core/CurveBridge.cpp): the strip between two curves, its quads, thickness (watertight, outward),
// that it follows edits of either curve (a drag preview, a command, undo, redo, a loaded project), that it lets go
// when sculpted or when a curve goes, and what it refuses.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/CurveBridge.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/Tube.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>

using namespace sf;
using glm::vec3;

namespace {

bool watertight(const Mesh& m) {
    std::map<std::pair<uint32_t, uint32_t>, int> edges;
    for (const glm::uvec3& t : m.triangles) {
        if (t.x == t.y || t.y == t.z || t.x == t.z) return false;
        for (int k = 0; k < 3; ++k) ++edges[{std::min(t[k], t[(k + 1) % 3]), std::max(t[k], t[(k + 1) % 3])}];
    }
    for (const auto& [e, n] : edges)
        if (n != 2) return false;
    return !edges.empty();
}

// Every edge used once in each direction: the triangles agree on which side is out.
bool oriented(const Mesh& m) {
    std::map<std::pair<uint32_t, uint32_t>, int> half;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k)
            if (++half[{t[k], t[(k + 1) % 3]}] > 1) return false;
    return true;
}

double signedVolume(const Mesh& m) {
    double v = 0.0;
    for (const glm::uvec3& t : m.triangles) v += glm::dot(m.positions[t.x], glm::cross(m.positions[t.y], m.positions[t.z])) / 6.0;
    return v;
}

bool finite(const Mesh& m) {
    for (const vec3& p : m.positions)
        if (!std::isfinite(p.x + p.y + p.z)) return false;
    for (const vec3& n : m.normals)
        if (!std::isfinite(n.x + n.y + n.z)) return false;
    return true;
}

// A curve Part from "x,y,z ..." points; the Part's index.
int addCurve(Document& doc, CommandRegistry& reg, const char* points, const char* name, bool straight = false) {
    const CommandResult r = reg.execute(doc, "tube_new", {{"points", std::string(points)}, {"radius", 0.05}, {"curve", true}, {"straight", straight}, {"name", std::string(name)}});
    CHECK(r.ok);
    return doc.findPart(name);
}

// The strip's vertex at (row i, segment j) when it has `cols` columns.
vec3 at(const Mesh& m, size_t cols, int i, size_t j) { return m.positions[size_t(i) * cols + j]; }

} // namespace

TEST(bridge_strip_quads_rows_and_front) {
    Document doc;
    CommandRegistry reg;
    const int a = addCurve(doc, reg, "0,0,0 4,0,0", "A", true);
    const int b = addCurve(doc, reg, "0,1,0 4,1,0", "B", true);
    CHECK(a > 0 && b > 0);
    BridgeSpec spec;
    spec.rows = 4;
    int segments = 0;
    std::string err;
    const Mesh m = bridgeBuild(doc, doc.findPart("A"), doc.findPart("B"), spec, &err, &segments);
    CHECK(err.empty());
    // About square quads: length 4 over width 1, times 4 rows = 16 segments.
    CHECK(segments == 16);
    CHECK(m.positions.size() == size_t(5) * 17 && m.quadCount() == size_t(4) * 16 && m.triangleCount() == size_t(2) * 4 * 16);
    const size_t cols = 17;
    // Rows run from curve A to curve B by length; the front faces along x across (x cross y = +z).
    CHECK(glm::distance(at(m, cols, 0, 0), vec3(0, 0, 0)) < 1e-4f && glm::distance(at(m, cols, 4, 16), vec3(4, 1, 0)) < 1e-4f);
    CHECK(glm::distance(at(m, cols, 2, 8), vec3(2, 0.5f, 0)) < 1e-4f);
    for (const vec3& n : m.normals) CHECK(n.z > 0.99f);
    // Not an open sheet by accident: its border has edges used once.
    CHECK(!watertight(m));
    // Segments set by hand.
    spec.segments = 5;
    const Mesh five = bridgeBuild(doc, doc.findPart("A"), doc.findPart("B"), spec);
    CHECK(five.quadCount() == size_t(4) * 5);
    // The same curves swapped turn the front over.
    BridgeSpec flip = spec;
    flip.flip = true;
    const Mesh turned = bridgeBuild(doc, doc.findPart("A"), doc.findPart("B"), flip);
    for (const vec3& n : turned.normals) CHECK(n.z < -0.99f);
}

TEST(bridge_invariant_thickness_is_watertight_outward_and_has_the_volume) {
    Document doc;
    CommandRegistry reg;
    addCurve(doc, reg, "0,0,0 4,0,0", "A", true);
    addCurve(doc, reg, "0,1,0 4,1,0", "B", true);
    BridgeSpec spec;
    spec.rows = 3;
    spec.segments = 8;
    spec.thickness = 0.2f; // of the width: 0.2
    const Mesh m = bridgeBuild(doc, doc.findPart("A"), doc.findPart("B"), spec);
    CHECK(watertight(m) && oriented(m) && finite(m));
    // Top and bottom 3 x 8 quads each, the walls 2 * (3 + 8): all quads.
    CHECK(m.quadCount() == size_t(2 * 3 * 8 + 2 * (3 + 8)) && m.triangleCount() == 2 * m.quadCount());
    CHECK(std::abs(signedVolume(m) - 4.0 * 1.0 * 0.2) < 1e-3); // outward: positive, length x width x thickness
    // The faces are in their groups: front 1, back 2, walls 3.
    size_t g[4] = {0, 0, 0, 0};
    for (const uint32_t f : m.facegroups) ++g[std::min<uint32_t>(f, 3)];
    CHECK(g[1] == 2 * 3 * 8 && g[2] == 2 * 3 * 8 && g[3] == 2 * 2 * (3 + 8));
    // Flip keeps it a closed outward solid.
    spec.flip = true;
    const Mesh f = bridgeBuild(doc, doc.findPart("A"), doc.findPart("B"), spec);
    CHECK(watertight(f) && oriented(f) && std::abs(signedVolume(f) - 0.8) < 1e-3);
}

TEST(bridge_invariant_curved_curves_in_space_stay_between_them_and_closed) {
    Document doc;
    CommandRegistry reg;
    // Two curves that bend, rise and are not parallel, one drawn the other way round.
    addCurve(doc, reg, "0,0,0 1,0.6,0.2 2,0.2,0.9 3,-0.4,1.2 4,0,2", "A");
    addCurve(doc, reg, "4.5,2.5,2 3,2.1,1.2 2,2.8,0.4 1,2.2,-0.2 0,2.6,0.3", "B");
    const int ia = doc.findPart("A"), ib = doc.findPart("B");
    CHECK(bridgeCurvesOpposed(bridgeCurveLine(doc.partMesh(ia).tube, glm::mat4(1.0f), 16), bridgeCurveLine(doc.partMesh(ib).tube, glm::mat4(1.0f), 16)));
    const CommandResult made = reg.execute(doc, "curve_bridge", {{"curve_a", std::string("A")}, {"curve_b", std::string("B")}, {"rows", 5.0}, {"thickness", 0.1}});
    CHECK(made.ok);
    const int s = doc.findPart("Bridge");
    CHECK(s > 0);
    const Mesh& m = doc.partMesh(s);
    CHECK(finite(m) && watertight(m) && oriented(m) && signedVolume(m) > 0.0);
    // Joined start to start although B was drawn backwards: no twist, so every row of quads across has a similar length.
    const std::vector<vec3> la = bridgeCurveLine(doc.partMesh(doc.findPart("A")).tube, glm::mat4(1.0f), 40), lb = bridgeCurveLine(doc.partMesh(doc.findPart("B")).tube, glm::mat4(1.0f), 40);
    CHECK(la.size() == 41 && lb.size() == 41);
    float minAcross = 1e9f, maxAcross = 0.0f;
    for (size_t k = 0; k <= 40; ++k) {
        const float d = glm::distance(la[k], lb[40 - k]);
        minAcross = std::min(minAcross, d), maxAcross = std::max(maxAcross, d);
    }
    CHECK(maxAcross < 2.0f * minAcross + 1.0f); // (the curves are 2 to 3 apart: a twisted strip would cross the whole length)
    // The strip's own bounds sit inside the two curves' bounds grown by the thickness.
    vec3 lo(1e9f), hi(-1e9f);
    for (const vec3& p : la) lo = glm::min(lo, p), hi = glm::max(hi, p);
    for (const vec3& p : lb) lo = glm::min(lo, p), hi = glm::max(hi, p);
    for (const vec3& p : m.positions) CHECK(glm::all(glm::greaterThan(p, lo - vec3(0.2f))) && glm::all(glm::lessThan(p, hi + vec3(0.2f))));
}

TEST(bridge_invariant_follow_surface_keeps_the_rows_on_the_model) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(makeQuadSphere(32)); // radius 1 (the harness' unit sphere)
    float radius = 0.0f;
    for (const vec3& p : doc.mesh.positions) radius = std::max(radius, glm::length(p));
    CHECK(radius > 0.9f);
    // Two curves on the sphere, a wide step apart: latitudes at 10 and 80 degrees, both on the surface.
    auto ring = [&](float lat) {
        std::string pts;
        for (int i = 0; i <= 8; ++i) {
            const float a = glm::radians(-60.0f + 15.0f * float(i));
            pts += std::to_string(radius * std::cos(glm::radians(lat)) * std::sin(a)) + "," + std::to_string(radius * std::sin(glm::radians(lat))) + "," +
                   std::to_string(radius * std::cos(glm::radians(lat)) * std::cos(a)) + " ";
        }
        return pts;
    };
    addCurve(doc, reg, ring(10.0f).c_str(), "Low", true);
    addCurve(doc, reg, ring(80.0f).c_str(), "High", true);
    auto build = [&](bool surface, const char* name) {
        CHECK(reg.execute(doc, "curve_bridge", {{"curve_a", std::string("Low")}, {"curve_b", std::string("High")}, {"rows", 6.0}, {"segments", 8.0}, {"follow_surface", surface}}).ok);
        return doc.findPart(name);
    };
    // Straight across, the middle rows cut through the sphere; following the surface they sit on it (within its facets).
    float inside = 1e9f, onSurface = 0.0f;
    {
        const Mesh& m = doc.partMesh(build(false, "Bridge"));
        for (size_t j = 0; j <= 8; ++j) inside = std::min(inside, glm::length(at(m, 9, 3, j)));
    }
    {
        const int s = build(true, "Bridge 2");
        CHECK(doc.partMesh(s).bridge.surface);
        const Mesh& m = doc.partMesh(s);
        for (int i = 1; i < 6; ++i) // (the two curves are chords of the sphere themselves)
            for (size_t j = 0; j <= 8; ++j) onSurface = std::max(onSurface, std::abs(glm::length(at(m, 9, i, j)) - radius));
        CHECK(s > 0);
    }
    std::printf("  middle row radius straight across %.3f, following the surface: worst %.4f off it (radius %.3f)\n", inside, onSurface, radius);
    CHECK(inside < 0.85f * radius);
    CHECK(onSurface < 0.02f * radius);
}

TEST(bridge_follow_surface_waits_for_the_release_of_a_drag) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(makeQuadSphere(32));
    addCurve(doc, reg, "0.9,0.17,0.0 0.0,0.17,0.98", "Low", true);
    addCurve(doc, reg, "0.0,0.98,0.17 0.17,0.98,0.0", "High", true);
    CHECK(reg.execute(doc, "curve_bridge", {{"curve_a", std::string("Low")}, {"curve_b", std::string("High")}, {"rows", 4.0}, {"segments", 6.0}, {"follow_surface", true}}).ok);
    const int s = doc.findPart("Bridge");
    auto middleRadius = [&] { return glm::length(at(doc.partMesh(doc.findPart("Bridge")), 7, 2, 3)); };
    const float onSphere = middleRadius();
    CHECK(onSphere > 0.97f);
    // Mid-drag the curve moves and the strip follows straight across (cheap); the first refresh after the release puts it on the model.
    doc.selectPart(doc.findPart("Low"));
    TubeShape drag = doc.mesh.tube;
    drag.points[1].position = vec3(0.0f, 0.17f, 0.9f);
    doc.mesh = tubeMesh(drag, kTubePreviewTriangles);
    CHECK(bridgeRefresh(doc, true) == 1);
    CHECK(middleRadius() < onSphere - 0.01f);
    CHECK(bridgeRefresh(doc, true) == 0); // still dragging, nothing changed: no work
    CHECK(bridgeRefresh(doc, false) == 1);
    CHECK(middleRadius() > 0.97f && doc.partMesh(doc.findPart("Bridge")).bridge.surface);
    CHECK(bridgeRefresh(doc, false) == 0);
    CHECK(s > 0);
}

TEST(bridge_follows_curve_edits_undo_redo_and_drags) {
    Document doc;
    CommandRegistry reg;
    addCurve(doc, reg, "0,0,0 2,0,0 4,0,0", "A");
    addCurve(doc, reg, "0,1,0 2,1,0 4,1,0", "B");
    CHECK(reg.execute(doc, "curve_bridge", {{"curve_a", std::string("A")}, {"curve_b", std::string("B")}, {"rows", 2.0}, {"segments", 4.0}}).ok);
    const int s = doc.findPart("Bridge");
    CHECK(s > 0 && doc.partMesh(s).bridge.active());
    const size_t verts = doc.partMesh(s).positions.size();
    auto centreHeight = [&] { return doc.partMesh(doc.findPart("Bridge")).positions[size_t(0) * 5 + 2].y; }; // row 0 (curve A), middle
    CHECK(std::abs(centreHeight()) < 1e-4f);
    // Move A's middle point up through a command: the strip follows in the same command.
    doc.selectPart(doc.findPart("A"));
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"position", std::string("2,0.5,0")}}).ok);
    CHECK(std::abs(centreHeight() - 0.5f) < 0.02f && doc.partMesh(doc.findPart("Bridge")).positions.size() == verts);
    // Undo the curve's edit: the strip comes back with it. Redo, and again.
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(std::abs(centreHeight()) < 1e-4f);
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(std::abs(centreHeight() - 0.5f) < 0.02f);
    // The other curve follows too, and a radius change (nothing to the strip) leaves it as it is.
    doc.selectPart(doc.findPart("B"));
    const uint64_t before = doc.partMesh(doc.findPart("Bridge")).bridge.meshHash;
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"radius", 0.3}}).ok);
    CHECK(doc.partMesh(doc.findPart("Bridge")).bridge.meshHash == before);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 2.0}, {"position", std::string("4,3,0")}}).ok);
    const Mesh& m = doc.partMesh(doc.findPart("Bridge"));
    CHECK(glm::distance(at(m, 5, 2, 4), vec3(4, 3, 0)) < 1e-3f);
    // A drag in the view swaps the active curve's mesh for a preview without a command: the frame's refresh follows.
    TubeShape drag = doc.mesh.tube;
    drag.points[0].position = vec3(0, -2, 0);
    doc.mesh = tubeMesh(drag, kTubePreviewTriangles);
    CHECK(bridgeRefresh(doc) == 1);
    CHECK(glm::distance(at(doc.partMesh(doc.findPart("Bridge")), 5, 2, 0), vec3(0, -2, 0)) < 1e-3f);
    CHECK(bridgeRefresh(doc) == 0); // nothing changed since: nothing built
    // Adding a point to either curve is followed as well.
    doc.selectPart(doc.findPart("A"));
    CHECK(reg.execute(doc, "tube_insert_point", {{"index", 1.0}}).ok);
    CHECK(watertight(doc.partMesh(doc.findPart("Bridge"))) == false && finite(doc.partMesh(doc.findPart("Bridge"))));
}

TEST(bridge_settings_commands_undo_and_bake) {
    Document doc;
    CommandRegistry reg;
    addCurve(doc, reg, "0,0,0 4,0,0", "A", true);
    addCurve(doc, reg, "0,1,0 4,1,0", "B", true);
    CHECK(reg.execute(doc, "curve_bridge", {{"curve_a", std::string("A")}, {"curve_b", std::string("B")}, {"rows", 2.0}, {"segments", 4.0}}).ok);
    const int parts = doc.partCount();
    CHECK(doc.parts[size_t(doc.findPart("Bridge"))].name == "Bridge");
    CHECK(reg.execute(doc, "curve_bridge_set", {{"part", std::string("Bridge")}, {"rows", 6.0}, {"thickness", 0.25}}).ok);
    Mesh m = doc.partMesh(doc.findPart("Bridge"));
    CHECK(m.bridge.rows == 6 && m.bridge.thickness == 0.25f && watertight(m));
    CHECK(doc.partCount() == parts); // the active Part stays the curve
    CHECK(doc.parts[size_t(doc.activePart)].name != "Bridge");
    // One undo step: back to a 2-row sheet; redo the solid.
    doc.selectPart(doc.findPart("Bridge"));
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.mesh.bridge.rows == 2 && doc.mesh.bridge.thickness == 0.0f && doc.mesh.quadCount() == size_t(2 * 4));
    CHECK(reg.execute(doc, "redo").ok && doc.mesh.bridge.rows == 6);
    // Flip, then bake: a plain Part that no longer follows, and undo gives the live strip back.
    CHECK(reg.execute(doc, "curve_bridge_set", {{"flip", true}}).ok && doc.mesh.bridge.flip);
    const uint64_t hash = doc.mesh.bridge.meshHash;
    CHECK(reg.execute(doc, "curve_bridge_bake").ok && !doc.mesh.bridge.active());
    doc.selectPart(doc.findPart("A"));
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 0.0}, {"position", std::string("0,-3,0")}}).ok);
    CHECK(!doc.partMesh(doc.findPart("Bridge")).bridge.active() && doc.partMesh(doc.findPart("Bridge")).positions[0].y > -0.5f);
    CHECK(reg.execute(doc, "undo").ok);
    doc.selectPart(doc.findPart("Bridge"));
    CHECK(reg.execute(doc, "undo").ok && doc.mesh.bridge.active() && doc.mesh.bridge.meshHash == hash);
}

TEST(bridge_lets_go_when_sculpted_or_a_curve_is_gone) {
    Document doc;
    CommandRegistry reg;
    addCurve(doc, reg, "0,0,0 2,0,0 4,0,0", "A");
    addCurve(doc, reg, "0,1,0 2,1,0 4,1,0", "B");
    CHECK(reg.execute(doc, "curve_bridge", {{"curve_a", std::string("A")}, {"curve_b", std::string("B")}, {"rows", 2.0}}).ok);
    // A vertex pulled by hand: the strip is the user's now and the next curve edit leaves it alone.
    Mesh& strip = doc.partMesh(doc.findPart("Bridge"));
    strip.positions[3].z += 0.7f;
    doc.selectPart(doc.findPart("A"));
    const CommandResult r = reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"position", std::string("2,2,0")}});
    CHECK(r.ok && r.message.find("no longer follows") != std::string::npos);
    CHECK(!doc.partMesh(doc.findPart("Bridge")).bridge.active() && std::abs(doc.partMesh(doc.findPart("Bridge")).positions[3].z - 0.7f) < 1e-5f);

    // A curve removed: the strip stays as a plain Part.
    Document d2;
    addCurve(d2, reg, "0,0,0 4,0,0", "A", true);
    addCurve(d2, reg, "0,1,0 4,1,0", "B", true);
    CHECK(reg.execute(d2, "curve_bridge", {{"curve_a", std::string("A")}, {"curve_b", std::string("B")}}).ok);
    const size_t tris = d2.partMesh(d2.findPart("Bridge")).triangleCount();
    d2.removePart(d2.findPart("B"));
    bridgeRefresh(d2);
    const Mesh& kept = d2.partMesh(d2.findPart("Bridge"));
    CHECK(!kept.bridge.active() && kept.triangleCount() == tris);
}

TEST(bridge_refusals) {
    Document doc;
    CommandRegistry reg;
    addCurve(doc, reg, "0,0,0 4,0,0", "A", true);
    addCurve(doc, reg, "0,1,0 4,1,0", "B", true);
    CHECK(!reg.execute(doc, "curve_bridge", {{"curve_a", std::string("A")}, {"curve_b", std::string("A")}}).ok);       // the same curve
    CHECK(!reg.execute(doc, "curve_bridge", {{"curve_a", std::string("A")}, {"curve_b", std::string("Sculpt")}}).ok); // not a curve
    CHECK(!reg.execute(doc, "curve_bridge", {{"curve_a", std::string("A")}, {"curve_b", std::string("Nothing")}}).ok);
    CHECK(reg.execute(doc, "curve_bridge", {{"curve_a", std::string("A")}, {"curve_b", std::string("B")}, {"rows", 500.0}}).ok); // (clamped to 64)
    CHECK(doc.partMesh(doc.findPart("Bridge")).bridge.rows == kBridgeMaxRows);
    CHECK(!reg.execute(doc, "curve_bridge_set", {{"part", std::string("A")}}).ok); // not a bridge
    CHECK(!reg.execute(doc, "curve_bridge_bake", {{"part", std::string("A")}}).ok);
    // The strip itself is never a curve to bridge.
    CHECK(!reg.execute(doc, "curve_bridge", {{"curve_a", std::string("A")}, {"curve_b", std::string("Bridge")}}).ok);
    // Too many segments: refused by bridgeStrip with the reason; the densest allowed strip builds.
    std::string err;
    BridgeSpec big;
    big.rows = 64;
    std::vector<vec3> line(1001), other(1001);
    for (size_t i = 0; i < line.size(); ++i) line[i] = vec3(float(i), 0, 0), other[i] = vec3(float(i), 1, 0);
    const Mesh dense = bridgeStrip(line, other, big, &err);
    CHECK(dense.quadCount() == size_t(64) * 1000 && finite(dense));
    line.push_back(vec3(1001, 0, 0)), other.push_back(vec3(1001, 1, 0));
    CHECK(bridgeStrip(line, other, big, &err).triangleCount() == 0 && err.find("segments") != std::string::npos);
    CHECK(bridgeStrip(line, std::vector<vec3>(10), big, &err).triangleCount() == 0);
}

TEST(bridge_project_roundtrip_and_follows_after_load) {
    Document doc;
    CommandRegistry reg;
    addCurve(doc, reg, "0,0,0 2,0,0 4,0,0", "A");
    addCurve(doc, reg, "0,1,0 2,1,0 4,1,0", "B");
    CHECK(reg.execute(doc, "curve_bridge", {{"curve_a", std::string("A")}, {"curve_b", std::string("B")}, {"rows", 3.0}, {"thickness", 0.1}, {"flip", true}}).ok);
    const std::string path = tempPath("sf_bridge.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    const int s = back.findPart("Bridge");
    CHECK(s > 0 && back.partMesh(s).bridge.active());
    const BridgeSpec& spec = back.partMesh(s).bridge;
    CHECK(spec.rows == 3 && spec.thickness == 0.1f && spec.flip && spec.a == back.parts[size_t(back.findPart("A"))].id && spec.b == back.parts[size_t(back.findPart("B"))].id);
    CHECK(bridgeRefresh(back) == 0); // as saved: nothing to build
    back.selectPart(back.findPart("A"));
    CHECK(reg.execute(back, "tube_set_point", {{"index", 2.0}, {"position", std::string("4,5,0")}}).ok);
    CHECK(back.partMesh(back.findPart("Bridge")).bridge.active());
    float top = -1e9f;
    for (const vec3& p : back.partMesh(back.findPart("Bridge")).positions) top = std::max(top, p.y);
    CHECK(top > 4.9f);
    std::filesystem::remove(path);
    CHECK(bridgeFromJson(Json::object()).a == 0);
}

TEST(bridge_rebuild_speed) {
    // The strip is rebuilt every frame of a drag: 6 rows of about square quads and the densest allowed strip.
    Document doc;
    CommandRegistry reg;
    std::string pa, pb;
    for (int i = 0; i <= 60; ++i) {
        const float x = float(i) * 0.1f;
        pa += std::to_string(x) + "," + std::to_string(std::sin(x)) + ",0 ";
        pb += std::to_string(x) + "," + std::to_string(std::sin(x) + 1.0f) + "," + std::to_string(0.3f * x) + " ";
    }
    addCurve(doc, reg, pa.c_str(), "A");
    addCurve(doc, reg, pb.c_str(), "B");
    const auto time = [&](int rows, int segments) {
        BridgeSpec spec;
        spec.rows = rows;
        spec.segments = segments;
        const auto t0 = std::chrono::steady_clock::now();
        Mesh m;
        for (int k = 0; k < 5; ++k) m = bridgeBuild(doc, doc.findPart("A"), doc.findPart("B"), spec);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 5.0;
        std::printf("  bridge %d rows x %d segments (%zu triangles): %.2f ms\n", rows, segments, m.triangleCount(), ms);
        return ms;
    };
    CHECK(time(6, 0) < 30.0);
    CHECK(time(32, 400) < 400.0);
}

// Opt-in bench (nightly): SF_BRIDGE_BENCH=1 times the densest strip (64 rows x 1000 segments) with Follow surface over a ~1.3M triangle
// sphere: making it, the rebuild a curve edit causes (what a drag does every frame), and the per-frame check when nothing changed.
TEST(nightly_bridge_surface_bench) {
    if (!std::getenv("SF_BRIDGE_BENCH")) return;
    const auto ms = [](std::chrono::steady_clock::time_point t0) {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    };
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(makeQuadSphere(330));
    std::printf("  sphere: %zu triangles\n", doc.mesh.triangleCount());
    auto ring = [&](float lat) {
        std::string pts;
        for (int i = 0; i <= 24; ++i) {
            const float a = glm::radians(-60.0f + 5.0f * float(i));
            pts += std::to_string(std::cos(glm::radians(lat)) * std::sin(a)) + "," + std::to_string(std::sin(glm::radians(lat))) + "," +
                   std::to_string(std::cos(glm::radians(lat)) * std::cos(a)) + " ";
        }
        return pts;
    };
    addCurve(doc, reg, ring(10.0f).c_str(), "Low");
    addCurve(doc, reg, ring(80.0f).c_str(), "High");
    for (const bool surface : {false, true}) {
        auto t0 = std::chrono::steady_clock::now();
        CHECK(reg.execute(doc, "curve_bridge", {{"curve_a", std::string("Low")}, {"curve_b", std::string("High")}, {"rows", 64.0}, {"segments", 1000.0}, {"follow_surface", surface}}).ok);
        std::printf("  64 x 1000, follow surface %s: make %.1f ms\n", surface ? "on" : "off", ms(t0));
    }
    const int s = doc.findPart("Bridge 2");
    CHECK(s > 0 && doc.partMesh(s).bridge.surface);
    auto t0 = std::chrono::steady_clock::now();
    for (int k = 0; k < 20; ++k) bridgeRefresh(doc);
    std::printf("  per-frame check, nothing changed (two strips, 65k vertices each): %.3f ms\n", ms(t0) / 20.0);
    {
        const BridgeSpec spec = doc.partMesh(s).bridge;
        const int ia = doc.findPart("Low"), ib = doc.findPart("High");
        t0 = std::chrono::steady_clock::now();
        const Mesh m = bridgeBuild(doc, ia, ib, spec);
        std::printf("  one rebuild (bridgeBuild, 64 x 1000, Follow surface, %zu triangles): %.1f ms\n", m.triangleCount(), ms(t0));
    }
    doc.selectPart(doc.findPart("Low"));
    {   // a drag frame: the curve moves, the strips are built without Follow surface
        TubeShape drag = doc.mesh.tube;
        drag.points[4].position = glm::normalize(vec3(0.4f, 0.3f, 0.9f));
        doc.mesh = tubeMesh(drag, kTubePreviewTriangles);
        t0 = std::chrono::steady_clock::now();
        const int built = bridgeRefresh(doc, true);
        std::printf("  drag frame (%d strips rebuilt, Follow surface left for the release): %.1f ms\n", built, ms(t0));
        t0 = std::chrono::steady_clock::now();
        const int full = bridgeRefresh(doc, false);
        std::printf("  the release (%d strips built in full): %.1f ms\n", full, ms(t0));
    }
    t0 = std::chrono::steady_clock::now();
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 3.0}, {"position", std::string("0.3,0.3,0.9")}}).ok);
    std::printf("  curve edit with both strips rebuilt (one with Follow surface): %.1f ms\n", ms(t0));
}
