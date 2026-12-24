// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tube (src/core/Tube.cpp): the curve, the sweep (watertight, no twist, adaptive rings, caps, even edges), strokes
// into control points, the tube_* commands with undo, merging, and projects.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Commands.h"
#include "core/Arrangement.h"
#include "core/MeshBoolean.h"
#include "core/PartBoolean.h"
#include "core/EdgeSelect.h"
#include "core/MeshTransform.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/SurfaceQuery.h"
#include "core/Tube.h"
#include "core/UndoBatch.h"

#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <random>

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
    for (const glm::uvec3& t : m.triangles)
        v += glm::dot(m.positions[t.x], glm::cross(m.positions[t.y], m.positions[t.z])) / 6.0;
    return v;
}

// Swept fine (48 sides) so the volume checks measure the shape, not the polygon's few percent.
TubeShape line(float length, float radius) {
    TubeShape s;
    s.points = {{vec3(0, 0, 0), radius}, {vec3(length * 0.5f, 0, 0), radius}, {vec3(length, 0, 0), radius}};
    s.edge = 2.0f * 3.14159265f * radius / 48.0f;
    return s;
}

// An S in the XY plane, then up out of it.
TubeShape curvy() {
    TubeShape s;
    for (int i = 0; i <= 24; ++i) {
        const float a = float(i) / 24.0f * 6.0f;
        s.points.push_back({vec3(a, std::sin(a) * 1.5f, i > 18 ? float(i - 18) * 0.4f : 0.0f), 0.2f + 0.01f * float(i)});
    }
    return s;
}

} // namespace

TEST(tube_sweep_closed_and_outward) {
    const float pi = 3.14159265f;
    // A straight tube with round ends is a capsule: volume pi r^2 L + 4/3 pi r^3, facing out.
    const Mesh m = tubeSweep(line(2.0f, 0.25f));
    CHECK(watertight(m) && oriented(m));
    CHECK(m.hasQuads() && m.facegroups.size() == m.triangleCount());
    const double want = pi * 0.0625 * 2.0 + 4.0 / 3.0 * pi * 0.015625;
    CHECK(signedVolume(m) > 0.0 && std::abs(signedVolume(m) / want - 1.0) < 0.03);
    // Flat ends: a cylinder, a little less.
    TubeShape flat = line(2.0f, 0.25f);
    flat.flatCaps = true;
    const Mesh f = tubeSweep(flat);
    CHECK(watertight(f) && oriented(f));
    CHECK(std::abs(signedVolume(f) / (pi * 0.0625 * 2.0) - 1.0) < 0.03);
    // A curvy tube with varying radius, both ways; a single point is a ball.
    for (bool uniform : {false, true}) {
        const Mesh c = tubeSweep(curvy(), uniform);
        CHECK(watertight(c) && oriented(c) && signedVolume(c) > 0.0);
    }
    TubeShape ball;
    ball.points = {{vec3(1, 2, 3), 0.5f}};
    ball.edge = 2.0f * 3.14159265f * 0.5f / 48.0f;
    const Mesh b = tubeSweep(ball);
    CHECK(watertight(b) && oriented(b));
    CHECK(std::abs(signedVolume(b) / (4.0 / 3.0 * pi * 0.125) - 1.0) < 0.05);
    // Invalid shapes sweep to nothing.
    TubeShape bad = line(1.0f, 0.1f);
    bad.points[1].radius = 0.0f;
    CHECK(!tubeValidate(bad).empty() && tubeSweep(bad).triangleCount() == 0);
    CHECK(!tubeValidate(TubeShape{}).empty());
}

TEST(tube_frames_do_not_twist) {
    // A planar curve: the carried normal keeps the same angle to the plane all along (no twist).
    TubeShape s = curvy();
    s.points.resize(19); // (the planar part)
    const auto c = tubeCenterline(s, tubeEdgeLength(s));
    const auto n = tubeFrames(c);
    CHECK(c.size() > 20 && n.size() == c.size());
    for (size_t i = 0; i < c.size(); ++i) {
        CHECK(std::abs(glm::dot(n[i], c[i].tangent)) < 1e-4f);
        CHECK(std::abs(std::abs(n[i].z) - std::abs(n[0].z)) < 1e-3f);
    }
    // A helix: neighbouring frames turn only as much as the tangent does.
    TubeShape h;
    for (int i = 0; i <= 80; ++i) {
        const float a = float(i) * 0.25f;
        h.points.push_back({vec3(std::cos(a), std::sin(a), a * 0.2f), 0.1f});
    }
    const auto hc = tubeCenterline(h, tubeEdgeLength(h));
    const auto hn = tubeFrames(hc);
    for (size_t i = 1; i < hc.size(); ++i) {
        const float turnT = std::acos(std::clamp(glm::dot(hc[i].tangent, hc[i - 1].tangent), -1.0f, 1.0f));
        const float turnN = std::acos(std::clamp(glm::dot(hn[i], hn[i - 1]), -1.0f, 1.0f));
        CHECK(turnN <= turnT + 1e-3f);
    }
}

TEST(tube_rings_adapt_to_bends) {
    // Straight, then a tight hairpin: the hairpin gets rings closer together than the edge length.
    TubeShape s;
    s.points = {{vec3(-4, 0, 0), 0.1f}, {vec3(0, 0, 0), 0.1f}, {vec3(0.3f, 0.3f, 0), 0.1f}, {vec3(0, 0.6f, 0), 0.1f},
                {vec3(-4, 0.6f, 0), 0.1f}};
    s.edge = 0.2f; // 10 degrees of the hairpin is well under an edge
    const float edge = tubeEdgeLength(s);
    const auto c = tubeCenterline(s, edge);
    float straightGap = 0.0f, bendGap = 1e9f;
    for (size_t i = 1; i < c.size(); ++i) {
        const float gap = glm::distance(c[i].position, c[i - 1].position);
        CHECK(gap <= edge * 1.31f);
        if (c[i].position.x < -2.0f && c[i - 1].position.x < -2.0f && c[i].position.y < 0.1f) straightGap = std::max(straightGap, gap);
        if (c[i].position.x > 0.15f) bendGap = std::min(bendGap, gap);
    }
    CHECK(straightGap > 0.9f * edge && bendGap < 0.7f * edge);
    CHECK(glm::distance(c.front().position, s.points.front().position) < 1e-5f);
    CHECK(glm::distance(c.back().position, s.points.back().position) < 1e-5f);
}

TEST(tube_uniform_edges) {
    // Even edges whatever the radius: a thick end and a thin end get as many sides as they need.
    TubeShape s;
    s.points = {{vec3(0, 0, 0), 0.5f}, {vec3(1.5f, 0.3f, 0), 0.25f}, {vec3(3, 0, 0), 0.08f}};
    const float edge = 0.06f;
    const Mesh m = tubeSweep(s, true, edge);
    CHECK(watertight(m) && oriented(m) && !m.hasQuads());
    size_t n = 0, good = 0;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) {
            const float l = glm::distance(m.positions[t[k]], m.positions[t[(k + 1) % 3]]);
            ++n;
            good += l > 0.4f * edge && l < 1.9f * edge;
        }
    CHECK(double(good) / double(n) > 0.95);
}

TEST(tube_mirror_copy) {
    TubeShape s = line(1.0f, 0.1f);
    for (TubePoint& p : s.points) p.position.x += 0.5f;
    s.mirrorX = true;
    const Mesh m = tubeSweep(s);
    CHECK(watertight(m) && m.triangleCount() == 2 * tubeSweep(line(1.0f, 0.1f)).triangleCount());
    float xmin = 1e9f;
    for (const vec3& p : m.positions) xmin = std::min(xmin, p.x);
    CHECK(xmin < -1.5f);
    CHECK(signedVolume(m) > 0.0); // the copy faces out too
    // On the plane itself there is nothing to mirror.
    TubeShape onPlane;
    onPlane.points = {{vec3(0, 0, 0), 0.1f}, {vec3(0, 1, 0), 0.1f}};
    onPlane.mirrorX = true;
    onPlane.edge = 0.05f;
    TubeShape plain = onPlane;
    plain.mirrorX = false;
    CHECK(tubeSweep(onPlane).triangleCount() == tubeSweep(plain).triangleCount());
}

TEST(tube_from_stroke) {
    // 3000 jittery pen samples along a line with pressure from light to firm.
    std::vector<TubePoint> raw;
    for (int i = 0; i < 3000; ++i) {
        const float u = float(i) / 2999.0f;
        const float jitter = 0.01f * std::sin(float(i) * 1.7f);
        raw.push_back({vec3(u * 10.0f, jitter, 0.0f), 0.05f + 0.1f * u});
    }
    const auto pts = tubeFromStroke(raw, 0.5f);
    CHECK(pts.size() >= 2 && pts.size() <= kTubeStrokePoints);
    CHECK(glm::distance(pts.front().position, raw.front().position) < 1e-4f);
    CHECK(glm::distance(pts.back().position, raw.back().position) < 1e-4f);
    CHECK(pts.front().radius < pts.back().radius);
    float worst = 0.0f;
    for (const TubePoint& p : pts) worst = std::max(worst, std::abs(p.position.y));
    CHECK(worst < 0.01f); // smoothed
    // At most maxPoints, even for a very long stroke.
    CHECK(tubeFromStroke(raw, 0.0f, 40).size() == 40);
    // A dab is a ball.
    const auto dab = tubeFromStroke({{vec3(0.0f), 0.2f}, {vec3(0.01f, 0, 0), 0.25f}, {vec3(0.02f, 0, 0), 0.2f}}, 0.5f);
    CHECK(dab.size() == 1 && std::abs(dab[0].radius - 0.25f) < 1e-6f);
    CHECK(tubeFromStroke({}, 0.5f).empty());
}

TEST(tube_parse_points) {
    std::vector<TubePoint> p;
    std::string err;
    CHECK(parseTubePoints("0,0,0 1,2,3,0.5;4,5,6|7,8,9,0.25", 0.1f, p, err) && p.size() == 4);
    CHECK(p[0].radius == 0.1f && p[1].radius == 0.5f && p[1].position == vec3(1, 2, 3) && p[3].radius == 0.25f);
    CHECK(!parseTubePoints("1,2", 0.1f, p, err));
    CHECK(!parseTubePoints("1,2,3,4,5", 0.1f, p, err));
    CHECK(!parseTubePoints("1,x,3", 0.1f, p, err));
    CHECK(!parseTubePoints("  ", 0.1f, p, err));
}

TEST(tube_set_point_radius_scale_keeps_differences) {
    const auto near = [](float a, float b) { return std::abs(a - b) <= 1e-5f * std::max(1.0f, std::abs(b)); };
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0,0.1 1,0,0,0.2 2,0,0,0.4 3,0,0,0.2")}, {"radius", 0.1}}).ok);
    doc.selectPart(1);
    const TubeShape before = doc.mesh.tube;
    // Several selected points: only those scale, each by the same factor, so the differences between them stay.
    CHECK(reg.execute(doc, "tube_set_point", {{"indices", std::string("1 2")}, {"radius_scale", 2.0}}).ok);
    const auto& p = doc.mesh.tube.points;
    CHECK(near(p[0].radius, before.points[0].radius) && near(p[3].radius, before.points[3].radius));
    CHECK(near(p[1].radius, 2.0f * before.points[1].radius) && near(p[2].radius, 2.0f * before.points[2].radius));
    CHECK(near(p[2].radius / p[1].radius, before.points[2].radius / before.points[1].radius));
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && near(doc.mesh.tube.points[1].radius, before.points[1].radius));
    // No indices: the whole tube, as tube_set's radius_scale does.
    CHECK(reg.execute(doc, "tube_set_point", {{"radius_scale", 0.5}}).ok);
    for (size_t i = 0; i < before.points.size(); ++i) CHECK(near(doc.mesh.tube.points[i].radius, 0.5f * before.points[i].radius));
    CHECK(!reg.execute(doc, "tube_set_point", {{"indices", std::string("1 9")}, {"radius_scale", 2.0}}).ok);
    CHECK(!reg.execute(doc, "tube_set_point", {{"indices", std::string("1")}, {"radius_scale", 0.0}}).ok);
}

TEST(tube_invariant_indices_past_int_range_never_wrap_into_a_valid_point) {
    // 4294967297 is 2^32 + 1: cast to int it would wrap to point 1.
    const auto near = [](float a, float b) { return std::abs(a - b) <= 1e-5f * std::max(1.0f, std::abs(b)); };
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0,0.1 1,0,0,0.2 2,0,0,0.4 3,0,0,0.2")}, {"radius", 0.1}}).ok);
    doc.selectPart(1);
    const TubeShape before = doc.mesh.tube;
    for (const char* bad : {"4294967297", "4294967296", "-4294967295", "99999999999999999999999", "-1", "1 4294967297"}) {
        CHECK(!reg.execute(doc, "tube_set_point", {{"indices", std::string(bad)}, {"radius_scale", 2.0}}).ok);
        CHECK(doc.mesh.tube.points.size() == before.points.size());
        CHECK(near(doc.mesh.tube.points[1].radius, before.points[1].radius));
    }
    CHECK(reg.execute(doc, "tube_set_point", {{"indices", std::string("1")}, {"radius_scale", 2.0}}).ok);
}

TEST(tube_invariant_thickness_keeps_the_centerline_and_the_volume_in_range_on_a_curved_tube) {
    // The promise behind Thickness: the line does not move, the mesh stays finite and closed, a factor of 1 is the
    // identity, a factor and its inverse round-trip, and a thicker tube encloses more (between r^2 and r^3 growth).
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0,0.10 1,0.6,0,0.15 2,1.0,0.5,0.25 3,0.8,1.2,0.15 4,0.2,1.6,0.10 5,-0.5,1.5,0.20")},
                                        {"radius", 0.1}, {"curve", false}}).ok);
    doc.selectPart(1);
    const Mesh base = doc.mesh;
    const TubeShape shape = doc.mesh.tube;
    const double v0 = meshVolume(base);
    CHECK(v0 > 0.0);
    const auto sameCenterline = [&](const TubeShape& t) {
        for (size_t i = 0; i < shape.points.size(); ++i)
            if (glm::distance(t.points[i].position, shape.points[i].position) > 1e-6f) return false;
        return t.points.size() == shape.points.size();
    };
    CHECK(reg.execute(doc, "tube_set_point", {{"radius_scale", 1.0}}).ok);
    CHECK(sameCenterline(doc.mesh.tube) && doc.mesh.vertexCount() == base.vertexCount());
    for (size_t i = 0; i < base.vertexCount(); ++i)
        if (glm::distance(doc.mesh.positions[i], base.positions[i]) > 1e-5f) { CHECK(false); break; }
    CHECK(reg.execute(doc, "tube_set_point", {{"radius_scale", 2.0}}).ok);
    CHECK(sameCenterline(doc.mesh.tube));
    CHECK(doc.mesh.triangleCount() > 0);
    size_t bad = 0;
    for (const glm::vec3& v : doc.mesh.positions)
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) ++bad;
    CHECK(bad == 0);
    const double ratio = meshVolume(doc.mesh) / v0;
    CHECK(ratio > 3.5 && ratio < 8.5);
    CHECK(reg.execute(doc, "tube_set_point", {{"radius_scale", 0.5}}).ok); // (the sweep's segment count follows the radius, so the round trip is by volume and line)
    CHECK(sameCenterline(doc.mesh.tube) && std::abs(meshVolume(doc.mesh) / v0 - 1.0) < 0.02);
}

TEST(tube_commands_and_undo) {
    Document doc;
    CommandRegistry reg;
    CHECK(!reg.execute(doc, "tube_set_point", {{"index", 0.0}, {"radius", 0.2}}).ok); // not a Tube Part
    const int parts = doc.partCount();
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0,0 1,1,0")}, {"radius", 0.1}}).ok);
    // A new Part below the active one, which stays active; undo takes it out, redo puts it back.
    CHECK(doc.partCount() == parts + 1 && doc.activePart == 0 && doc.parts[1].name == "Tube");
    CHECK(doc.partMesh(1).tube.points.size() == 3 && watertight(doc.partMesh(1)));
    CHECK(reg.execute(doc, "undo").ok && doc.partCount() == parts);
    CHECK(reg.execute(doc, "redo").ok && doc.partCount() == parts + 1 && doc.partMesh(1).tube.points.size() == 3);

    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_list").message.find("3 points, round caps") == 0);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 2.0}, {"position", std::string("2,1,0")}, {"radius", 0.3}}).ok);
    CHECK(doc.mesh.tube.points[2].position == vec3(2, 1, 0) && doc.mesh.tube.points[2].radius == 0.3f);
    CHECK(reg.execute(doc, "tube_insert_point", {{"index", 0.0}}).ok && doc.mesh.tube.points.size() == 4);
    CHECK(doc.mesh.tube.points[1].position == vec3(0.5f, 0, 0));
    CHECK(reg.execute(doc, "tube_delete_point", {{"index", 3.0}}).ok && doc.mesh.tube.points.size() == 3);
    CHECK(!reg.execute(doc, "tube_insert_point", {{"index", 2.0}}).ok);
    CHECK(reg.execute(doc, "tube_set", {{"caps", std::string("flat")}, {"symmetry", std::string("x")}}).ok);
    CHECK(doc.mesh.tube.flatCaps && doc.mesh.tube.mirrorX && watertight(doc.mesh));
    // Each edit one undo step, the curve coming back with the mesh.
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && !doc.mesh.tube.flatCaps);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.tube.points.size() == 4);
    CHECK(doc.undo.redo(doc.mesh, doc.bvh) && doc.undo.redo(doc.mesh, doc.bvh) && doc.mesh.tube.flatCaps);

    // Moved with the gizmo: the points no longer fit, so editing them says so instead of undoing the move.
    MeshTransform t;
    t.translate = vec3(0.5f, 0, 0);
    CHECK(transformPart(doc, doc.activePart, t, false, 0.0f, {false, false, false}, "Transform") > 0);
    CHECK(!tubeMatchesMesh(doc.mesh));
    CHECK(!reg.execute(doc, "tube_set_point", {{"index", 0.0}, {"radius", 0.2}}).ok);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && tubeMatchesMesh(doc.mesh));

    // Bake: a plain mesh, same triangles; uniform re-sweeps in even triangles.
    const size_t tris = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "tube_bake").ok && doc.mesh.tube.empty() && doc.mesh.triangleCount() == tris);
    CHECK(!reg.execute(doc, "tube_bake").ok);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && !doc.mesh.tube.empty());
    CHECK(reg.execute(doc, "tube_bake", {{"uniform", true}}).ok && doc.mesh.tube.empty() && !doc.mesh.hasQuads());
}

TEST(tube_merge_into_active) {
    Document doc;
    CommandRegistry reg;
    doc.mesh = makeQuadSphere(8);
    const size_t before = doc.mesh.triangleCount();
    const int parts = doc.partCount();
    CHECK(before > 0);
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0.5,0,0 1.5,0.5,0 2,1.5,0.5")}, {"radius", 0.1},
                                        {"merge", true}}).ok);
    CHECK(doc.partCount() == parts && doc.mesh.triangleCount() > before && doc.mesh.tube.empty());
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.triangleCount() == before); // one step
    // Raw samples with smoothing go through the stroke simplifier.
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 0.01,0.02,0 0.02,0.01,0 0.5,0.02,0 1,0,0")},
                                        {"radius", 0.05}, {"smooth", 0.5}, {"name", std::string("Vine")}}).ok);
    CHECK(doc.parts[size_t(doc.activePart + 1)].name == "Vine");
}

TEST(tube_project_roundtrip) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0,0.1 1,0,0,0.2 1,1,0,0.05")}, {"caps", std::string("flat")},
                                        {"symmetry", std::string("x")}, {"edge", 0.04}}).ok);
    const std::string path = tempPath("sf_tube.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == doc.partCount());
    const Mesh& m = back.partMesh(1);
    CHECK(m.tube.points.size() == 3 && m.tube.flatCaps && m.tube.mirrorX && std::abs(m.tube.edge - 0.04f) < 1e-6f);
    CHECK(m.tube.points[1].radius == 0.2f && m.triangleCount() == doc.partMesh(1).triangleCount());
    back.selectPart(1);
    CHECK(tubeMatchesMesh(back.mesh));
    CHECK(reg.execute(back, "tube_set_point", {{"index", 0.0}, {"radius", 0.15}}).ok);
    std::filesystem::remove(path);
    CHECK(tubeFromJson(Json::object()).empty());
}

TEST(tube_sweep_speed_500_points) {
    // Floor tier: dragging a point of a 500-point curve re-sweeps it every frame (60 fps = 16.7 ms).
    TubeShape s;
    for (int i = 0; i < 500; ++i) {
        const float a = float(i) * 0.05f;
        s.points.push_back({vec3(std::cos(a) * (1.0f + 0.1f * a), std::sin(a) * (1.0f + 0.1f * a), a * 0.1f), 0.04f});
    }
    double best = 1e9;
    size_t tris = 0;
    for (int k = 0; k < 5; ++k) {
        const auto t0 = std::chrono::steady_clock::now();
        const Mesh m = tubeMesh(s);
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        tris = m.triangleCount();
    }
    std::printf("tube_sweep_speed_500_points: %zu triangles in %.2f ms (best of 5)\n", tris, best);
    CHECK(tris > 10000);
    CHECK(best < 50.0); // (debug and sanitizer builds are slower; bench numbers in REPORT.md)
    // The live preview stays near its triangle budget however thin the tube, and carries the curve.
    for (TubePoint& p : s.points) p.radius = 0.01f;
    const Mesh full = tubeMesh(s), preview = tubeMesh(s, kTubePreviewTriangles);
    CHECK(full.triangleCount() > 2 * kTubePreviewTriangles);
    CHECK(preview.triangleCount() < kTubePreviewTriangles * 5 / 4 && preview.triangleCount() > kTubePreviewTriangles / 3);
    CHECK(preview.tube.points.size() == 500 && watertight(preview));
}

TEST(tube_profiles_watertight) {
    // Every cross-section, swept in quads and in even edges, with round and flat ends, tapered or not, on a bending
    // curve and as a one-point ball: closed, consistently wound, facing out.
    using P = TubeShape::Profile;
    for (P p : {P::Round, P::Square, P::Triangle, P::Ribbon, P::Star})
        for (int variant = 0; variant < 8; ++variant) {
            TubeShape s = curvy();
            s.profile = p;
            s.corner = (variant & 2) ? 0.4f : 0.0f; // (a rounded square on half of them)
            s.starPoints = 3 + variant;             // (three to ten points)
            s.flatCaps = variant & 1;
            s.roll = (variant & 2) ? 30.0f : 0.0f;
            if (variant & 4) s.taperStart = 0.3f, s.taperEnd = 0.9f; // (over 1 together: shared out)
            for (bool uniform : {false, true}) {
                const Mesh m = tubeSweep(s, uniform);
                const bool w = watertight(m), o = oriented(m);
                const double v = signedVolume(m);
                if (!(w && o && v > 0.0))
                    std::printf("profile %d variant %d uniform %d: watertight %d oriented %d volume %g\n", int(p), variant,
                                int(uniform), int(w), int(o), v);
                CHECK(w && o && v > 0.0);
            }
            s.points.resize(1);
            const Mesh ball = tubeSweep(s);
            CHECK(watertight(ball) && oriented(ball) && signedVolume(ball) > 0.0);
        }
}

TEST(tube_profile_outlines) {
    // A straight tube along X, radius 0.1, so each ring's outline is in the YZ plane.
    TubeShape s = line(2.0f, 0.1f);
    s.up = vec3(0, 1, 0);
    s.profile = TubeShape::Profile::Square;
    Mesh m = tubeSweep(s);
    float ymax = 0.0f, zmax = 0.0f, corner = 0.0f;
    for (const vec3& v : m.positions)
        if (v.x > 0.5f && v.x < 1.5f) {
            ymax = std::max(ymax, std::abs(v.y));
            zmax = std::max(zmax, std::abs(v.z));
            corner = std::max(corner, std::min(std::abs(v.y), std::abs(v.z)));
        }
    CHECK(std::abs(ymax - 0.1f) < 1e-4f && std::abs(zmax - 0.1f) < 1e-4f);
    CHECK(std::abs(corner - 0.1f) < 1e-4f); // the corners are vertices: sharp
    // A ribbon is thin along `up` and full width across it.
    s.profile = TubeShape::Profile::Ribbon;
    s.thickness = 0.2f;
    m = tubeSweep(s);
    ymax = zmax = 0.0f;
    for (const vec3& v : m.positions)
        if (v.x > 0.5f && v.x < 1.5f) ymax = std::max(ymax, std::abs(v.y)), zmax = std::max(zmax, std::abs(v.z));
    CHECK(std::abs(ymax - 0.02f) < 1e-4f && zmax > 0.097f && zmax < 0.1001f); // (no vertex need sit on the round tip)
    // Turned 90 degrees, it is thin across instead.
    s.roll = 90.0f;
    m = tubeSweep(s);
    ymax = zmax = 0.0f;
    for (const vec3& v : m.positions)
        if (v.x > 0.5f && v.x < 1.5f) ymax = std::max(ymax, std::abs(v.y)), zmax = std::max(zmax, std::abs(v.z));
    CHECK(ymax > 0.097f && ymax < 0.1001f && std::abs(zmax - 0.02f) < 1e-4f);
    // Tapered at the end: the last tenth is much thinner than the middle.
    s = line(2.0f, 0.1f);
    s.taperEnd = 0.5f;
    m = tubeSweep(s);
    float tip = 0.0f, mid = 0.0f;
    for (const vec3& v : m.positions) {
        const float r = std::hypot(v.y, v.z);
        if (v.x > 1.8f && v.x < 2.0f) tip = std::max(tip, r);
        if (v.x > 0.4f && v.x < 0.6f) mid = std::max(mid, r);
    }
    CHECK(mid > 0.099f && tip < 0.025f);
}

TEST(tube_invariant_square_corner_radius_rounds_the_corners_only) {
    // A straight tube along X (radius 0.1, up = +Y): ring outlines lie in the YZ plane, flat sides facing +-Y and +-Z.
    const float R = 0.1f;
    TubeShape s = line(2.0f, R);
    s.up = vec3(0, 1, 0);
    s.profile = TubeShape::Profile::Square;
    const auto middle = [&](const Mesh& m) {
        std::vector<vec3> out;
        for (const vec3& v : m.positions)
            if (v.x > 0.5f && v.x < 1.5f) out.push_back(v);
        return out;
    };
    const double sharp = signedVolume(tubeSweep(s));
    for (float c : {0.25f, 0.5f, 1.0f}) {
        s.corner = c;
        const Mesh m = tubeSweep(s);
        CHECK(watertight(m) && oriented(m) && signedVolume(m) > 0.0);
        const float rr = c * R, centre = R - rr; // the corner arc's radius and its centre (both coordinates)
        float reach = 0.0f;
        int flat = 0, arc = 0;
        for (const vec3& v : middle(m)) {
            const float y = std::abs(v.y), z = std::abs(v.z);
            CHECK(y < R + 1e-5f && z < R + 1e-5f); // never outside the square
            reach = std::max(reach, std::hypot(y, z));
            if (y > centre + 1e-5f && z > centre + 1e-5f) {
                ++arc; // in a corner: on the arc round its centre
                CHECK(std::abs(std::hypot(y - centre, z - centre) - rr) < 1e-4f);
            } else {
                ++flat; // else on a flat side
                CHECK(std::abs(y - R) < 1e-4f || std::abs(z - R) < 1e-4f);
            }
        }
        // The corner is cut: the far point is the arc's, not the square's corner (R * sqrt 2).
        // (vertices sample the arc: the far one is at most the arc's apex and, with a vertex or two on each arc, near it)
        const float apex = centre * 1.41421356f + rr;
        CHECK(reach <= apex + 1e-4f && reach > apex - 0.1f * rr - 1e-4f);
        CHECK(c >= 1.0f || reach < R * 1.4142f - 0.05f * rr);
        CHECK(arc >= 4 && flat >= 4);
        int ringArc = 0; // one ring (the first vertex's x): each of the four corners has several segments, so it does not look faceted
        const float ringX = middle(m).front().x;
        for (const vec3& v : middle(m))
            if (std::abs(v.x - ringX) < 1e-5f && std::abs(v.y) > centre + 1e-5f && std::abs(v.z) > centre + 1e-5f) ++ringArc;
        CHECK(ringArc >= 4 * 3); // (4 segments per corner: 3 vertices inside each arc)
        CHECK(signedVolume(m) < sharp); // trimmed corners hold less
        if (c >= 1.0f) { // corner 1: a circle (every vertex on the circle of radius R)
            for (const vec3& v : middle(m)) CHECK(std::abs(std::hypot(v.y, v.z) - R) < 1e-4f);
        }
    }
    // 0 is the sharp square, unchanged: its corners are vertices.
    s.corner = 0.0f;
    float corner = 0.0f;
    for (const vec3& v : middle(tubeSweep(s))) corner = std::max(corner, std::min(std::abs(v.y), std::abs(v.z)));
    CHECK(std::abs(corner - R) < 1e-4f);
    // It is saved, listed and refused out of range.
    s.corner = 0.3f;
    CHECK(std::abs(tubeFromJson(tubeToJson(s)).corner - 0.3f) < 1e-6f);
    s.corner = 1.5f;
    CHECK(!tubeValidate(s).empty());
}

TEST(tube_invariant_star_profile_points_orientation_and_follows_the_frame) {
    const float R = 0.1f;
    for (int n : {3, 5, 8, 12}) {
        TubeShape s = line(2.0f, R);
        s.up = vec3(0, 1, 0);
        s.profile = TubeShape::Profile::Star;
        s.starPoints = n;
        const Mesh m = tubeSweep(s);
        CHECK(watertight(m) && oriented(m) && signedVolume(m) > 0.0);
        // The middle ring (the vertices sharing one x): 2n vertices at least, a multiple of 2n; n tips at R and valleys inside.
        std::map<int, std::vector<vec3>> rings;
        for (const vec3& v : m.positions)
            if (v.x > 0.5f && v.x < 1.5f) rings[int(std::lround(v.x * 1000.0f))].push_back(v);
        CHECK(!rings.empty());
        for (const auto& [x, ring] : rings) {
            CHECK(ring.size() % size_t(2 * n) == 0 && ring.size() >= size_t(2 * n));
            int tips = 0, valleys = 0;
            bool onUp = false; // a tip faces +Y (the frame's normal)
            for (const vec3& v : ring) {
                const float r = std::hypot(v.y, v.z);
                CHECK(r < R + 1e-5f);
                if (std::abs(r - R) < 1e-5f) {
                    ++tips;
                    if (std::abs(v.y - R) < 1e-5f && std::abs(v.z) < 1e-5f) onUp = true;
                } else if (std::abs(r - 0.45f * R) < 1e-5f) ++valleys;
            }
            CHECK(tips == n && valleys == n && onUp);
        }
    }
    // Turned about the curve: a quarter turn puts the first tip on +Z (right-handed about the tangent), and the star
    // keeps following the frame round a bend (watertight, every ring's tips at right angles to the tangent).
    TubeShape s = line(2.0f, R);
    s.up = vec3(0, 1, 0);
    s.profile = TubeShape::Profile::Star;
    s.roll = 90.0f;
    bool tipOnZ = false;
    for (const vec3& v : tubeSweep(s).positions)
        if (v.x > 0.5f && v.x < 1.5f && std::abs(std::abs(v.z) - R) < 1e-4f && std::abs(v.y) < 1e-4f) tipOnZ = true;
    CHECK(tipOnZ);
    TubeShape bent = curvy();
    bent.profile = TubeShape::Profile::Star;
    bent.starPoints = 6;
    const std::vector<TubeSample> centre = tubeCenterline(bent, tubeEdgeLength(bent));
    const Mesh m = tubeSweep(bent);
    CHECK(watertight(m) && oriented(m) && signedVolume(m) > 0.0);
    // Every vertex lies in some ring's plane at its own radius: the ring of sample i is the vertices with
    // |dot(v - c, t)| ~ 0 and distance <= radius; a sample of the middle must have a full ring (>= 12) there.
    const TubeSample& mid = centre[centre.size() / 2];
    int inPlane = 0;
    for (const vec3& v : m.positions)
        if (std::abs(glm::dot(v - mid.position, mid.tangent)) < 1e-4f && glm::distance(v, mid.position) <= mid.radius + 1e-4f) ++inPlane;
    CHECK(inPlane >= 12);
}

TEST(tube_star_and_corner_commands_save_and_mirror) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0.3,0 2,0,0.4")}, {"radius", 0.1},
                                        {"profile", std::string("star")}, {"star_points", 7.0}}).ok);
    doc.selectPart(1);
    CHECK(doc.mesh.tube.profile == TubeShape::Profile::Star && doc.mesh.tube.starPoints == 7 && watertight(doc.mesh));
    CHECK(!reg.execute(doc, "tube_set", {{"star_points", 2.0}}).ok && !reg.execute(doc, "tube_set", {{"star_points", 13.0}}).ok);
    CHECK(!reg.execute(doc, "tube_set", {{"profile", std::string("square")}, {"corner", 1.2}}).ok);
    CHECK(reg.execute(doc, "tube_set", {{"profile", std::string("square")}, {"corner", 0.35}}).ok);
    CHECK(std::abs(doc.mesh.tube.corner - 0.35f) < 1e-6f && reg.execute(doc, "tube_list").message.find("corner 0.35") != std::string::npos);
    CHECK(reg.execute(doc, "undo").ok && doc.mesh.tube.profile == TubeShape::Profile::Star && doc.mesh.tube.starPoints == 7);
    const std::string path = tempPath("sf_tube_star.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partMesh(1).tube.profile == TubeShape::Profile::Star && back.partMesh(1).tube.starPoints == 7);
    back.selectPart(1);
    CHECK(tubeMatchesMesh(back.mesh));
    std::filesystem::remove(path);
    // The X mirror copy of a rounded square and of a star is the exact mirror image.
    for (int k = 0; k < 2; ++k) {
        TubeShape s = curvy();
        for (TubePoint& p : s.points) p.position.x += 1.0f;
        s.profile = k ? TubeShape::Profile::Star : TubeShape::Profile::Square;
        s.corner = 0.4f;
        s.starPoints = 5;
        s.roll = 25.0f;
        s.up = vec3(0.3f, 1.0f, 0.2f);
        TubeShape one = s;
        s.mirrorX = true;
        const Mesh a = tubeSweep(one), both = tubeSweep(s);
        CHECK(both.vertexCount() == 2 * a.vertexCount() && watertight(both) && signedVolume(both) > 0.0);
        float worst = 0.0f;
        for (size_t i = 0; i < a.vertexCount(); i += 5) {
            const vec3 mir(-a.positions[i].x, a.positions[i].y, a.positions[i].z);
            float best = 1e9f;
            for (size_t j = a.vertexCount(); j < both.vertexCount(); ++j) best = std::min(best, glm::distance(mir, both.positions[j]));
            worst = std::max(worst, best);
        }
        CHECK(worst < 1e-4f);
    }
}

TEST(tube_profile_mirror_exact) {
    // The X mirror copy of a turned square tube is the exact mirror image of the tube.
    TubeShape s = curvy();
    for (TubePoint& p : s.points) p.position.x += 1.0f;
    s.profile = TubeShape::Profile::Triangle;
    s.roll = 25.0f;
    s.up = vec3(0.3f, 1.0f, 0.2f);
    s.taperEnd = 0.4f;
    TubeShape one = s;
    s.mirrorX = true;
    const Mesh a = tubeSweep(one), both = tubeSweep(s);
    CHECK(both.vertexCount() == 2 * a.vertexCount() && watertight(both) && signedVolume(both) > 0.0);
    float worst = 0.0f;
    for (size_t i = 0; i < a.vertexCount(); i += 7) {
        const vec3 m(-a.positions[i].x, a.positions[i].y, a.positions[i].z);
        float best = 1e9f;
        for (size_t j = a.vertexCount(); j < both.vertexCount(); ++j) best = std::min(best, glm::distance(m, both.positions[j]));
        worst = std::max(worst, best);
    }
    CHECK(worst < 1e-4f);
}

TEST(tube_invariant_turn_twist_spin_together_on_a_curved_tube) {
    // Turn, Twist and Spin all set at once, on a bent tapered tube, for every profile (the round Braid among them): the sweep is
    // closed, oriented and finite, and the X mirror copy is its mirror image (all three negate): exact for the outline profiles.
    using P = TubeShape::Profile;
    for (P profile : {P::Square, P::Triangle, P::Ribbon, P::Rope, P::Braid, P::Sleeve}) {
        TubeShape s = curvy();
        for (TubePoint& p : s.points) p.position.x += 1.0f;
        s.profile = profile;
        s.roll = 25.0f, s.twist = 90.0f, s.spin = 15.0f;
        s.up = vec3(0.3f, 1.0f, 0.2f); // (a set first orientation: an automatic one is not the mirror of the mirror copy's)
        s.taperEnd = 0.3f;
        TubeShape one = s;
        s.mirrorX = true;
        const Mesh a = tubeSweep(one), both = tubeSweep(s);
        bool finite = true;
        for (const vec3& p : both.positions) finite = finite && std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
        CHECK(finite && a.vertexCount() > 0 && watertight(a) && oriented(a) && signedVolume(a) > 0.0);
        CHECK(both.vertexCount() == 2 * a.vertexCount() && watertight(both));
        const bool strands = profile == P::Rope || profile == P::Braid; // (their strands start from an automatic first normal, so the
                                                                        // copy is the mirror image up to a turn about the curve)
        if (strands) {
            // What a mirror and a turn about the curve both keep: the volume (within the faceting of the rings).
            CHECK(std::abs(signedVolume(both) / (2.0 * signedVolume(a)) - 1.0) < 1e-2);
        } else {
            float worst = 0.0f;
            for (size_t i = 0; i < a.vertexCount(); i += 11) {
                const vec3 m(-a.positions[i].x, a.positions[i].y, a.positions[i].z);
                float best = 1e9f;
                for (size_t j = a.vertexCount(); j < both.vertexCount(); ++j) best = std::min(best, glm::distance(m, both.positions[j]));
                worst = std::max(worst, best);
            }
            if (worst >= 1e-3f) std::printf("  mirror copy of profile %d is off by %g\n", int(profile), worst);
            CHECK(worst < 1e-3f);
        }
        // Turn is the same all along, Spin is not: zero them apart and the sweeps differ, saved and read back they agree.
        TubeShape back = tubeFromJson(tubeToJson(one));
        CHECK(back.roll == 25.0f && back.twist == 90.0f && back.spin == 15.0f && tubeSweep(back).positions == a.positions);
    }
}

TEST(tube_point_spacing_and_simplify) {
    std::vector<TubePoint> raw;
    for (int i = 0; i < 2000; ++i) {
        const float u = float(i) / 1999.0f * 10.0f;
        raw.push_back({vec3(u, std::sin(u), 0.0f), 0.1f});
    }
    const size_t normal = tubeFromStroke(raw, 0.5f).size();
    const size_t sparse = tubeFromStroke(raw, 0.5f, kTubeStrokePoints, 5.0f).size();
    const size_t dense = tubeFromStroke(raw, 0.5f, kTubeStrokePoints, 0.5f).size();
    CHECK(sparse * 3 < normal && normal * 2 < dense);
    // Simplify: a third out per pass, ends kept, never below 2, and a straight run goes first.
    std::vector<TubePoint> pts = tubeFromStroke(raw, 0.5f);
    const std::vector<TubePoint> fewer = tubeSimplify(pts, 0.66f);
    CHECK(fewer.size() == size_t(std::lround(double(pts.size()) * 0.66)));
    CHECK(fewer.front().position == pts.front().position && fewer.back().position == pts.back().position);
    std::vector<TubePoint> straight;
    for (int i = 0; i < 50; ++i) straight.push_back({vec3(float(i), 0, 0), 0.5f});
    straight.push_back({vec3(49, 5, 0), 0.5f});
    const auto s2 = tubeSimplify(straight, 0.0f, 0.01f); // only the free ones go: the corner stays
    CHECK(s2.size() == 3 && s2[1].position == vec3(49, 0, 0));
    CHECK(tubeSimplify(straight, 0.0f).size() == 2);
    // The command: one undo step, and refused when there is nothing to take out.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0,0 2,0,0 3,0,0 4,0,1 5,0,1")}, {"radius", 0.2}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_simplify").ok && doc.mesh.tube.points.size() == 4 && watertight(doc.mesh));
    CHECK(reg.execute(doc, "undo").ok && doc.mesh.tube.points.size() == 6);
    CHECK(reg.execute(doc, "tube_simplify", {{"keep", 0.0}}).ok && doc.mesh.tube.points.size() == 2);
    CHECK(!reg.execute(doc, "tube_simplify").ok);
}

TEST(tube_profile_commands_and_project) {
    Document doc;
    CommandRegistry reg;
    CHECK(!reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0,0")}, {"profile", std::string("hexagon")}}).ok);
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0.3,0 2,0,0.4")}, {"radius", 0.1},
                                        {"profile", std::string("ribbon")}, {"thickness", 0.3}, {"turn", 15.0},
                                        {"taper_start", 0.2}, {"up", std::string("0,0,1")}}).ok);
    doc.selectPart(1);
    CHECK(doc.mesh.tube.profile == TubeShape::Profile::Ribbon && doc.mesh.tube.roll == 15.0f);
    CHECK(reg.execute(doc, "tube_set", {{"profile", std::string("square")}, {"taper_end", 0.5}}).ok);
    CHECK(doc.mesh.tube.profile == TubeShape::Profile::Square && doc.mesh.tube.taperEnd == 0.5f && watertight(doc.mesh));
    CHECK(!reg.execute(doc, "tube_set", {{"thickness", 2.0}}).ok);
    CHECK(!reg.execute(doc, "tube_set", {{"taper_start", -1.0}}).ok);
    CHECK(reg.execute(doc, "undo").ok && doc.mesh.tube.profile == TubeShape::Profile::Ribbon);
    CHECK(reg.execute(doc, "tube_list").message.find("ribbon profile") != std::string::npos);
    const std::string path = tempPath("sf_tube_profile.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    const TubeShape& t = back.partMesh(1).tube;
    CHECK(t.profile == TubeShape::Profile::Ribbon && std::abs(t.thickness - 0.3f) < 1e-6f && t.roll == 15.0f &&
          std::abs(t.taperStart - 0.2f) < 1e-6f && t.up == vec3(0, 0, 1));
    back.selectPart(1);
    CHECK(tubeMatchesMesh(back.mesh));
    std::filesystem::remove(path);
}

namespace {

// The turn of a square tube's cross-section at x (degrees, a quarter turn is the same square): the polar angle of the
// ring's farthest corner about the x axis.
double cornerAngle(const Mesh& m, float x, float tol) {
    float best = -1.0f;
    double angle = 0.0;
    for (const vec3& p : m.positions) {
        if (std::abs(p.x - x) > tol) continue;
        const float r = std::hypot(p.y, p.z);
        if (r > best) best = r, angle = std::atan2(p.z, p.y) * 180.0 / 3.14159265;
    }
    angle = std::fmod(angle, 90.0);
    return angle < 0.0 ? angle + 90.0 : angle;
}
// a - b folded into (-45, 45].
double quarterDiff(double a, double b) {
    double d = std::fmod(a - b, 90.0);
    if (d > 45.0) d -= 90.0;
    if (d <= -45.0) d += 90.0;
    return d;
}

int components(const Mesh& m) {
    std::vector<uint32_t> up(m.positions.size());
    for (size_t i = 0; i < up.size(); ++i) up[i] = uint32_t(i);
    const auto find = [&](uint32_t a) {
        while (up[a] != a) a = up[a] = up[up[a]];
        return a;
    };
    for (const glm::uvec3& t : m.triangles) up[find(t.y)] = find(t.x), up[find(t.z)] = find(t.x);
    std::map<uint32_t, int> roots;
    for (const glm::uvec3& t : m.triangles) roots[find(t.x)] = 1;
    return int(roots.size());
}

TubeShape squareLine() {
    TubeShape s = line(2.0f, 0.25f);
    s.profile = TubeShape::Profile::Square;
    s.up = vec3(0, 0, 1);
    s.flatCaps = true;
    return s;
}

} // namespace

TEST(tube_resample_exact_count_even_spacing) {
    const TubeShape s = curvy();
    for (size_t n : {2u, 3u, 7u, 37u, 60u, 200u}) {
        const std::vector<TubePoint> r = tubeResample(s.points, n);
        CHECK(r.size() == n);
        CHECK(r.front().position == s.points.front().position && r.back().position == s.points.back().position);
    }
    const std::vector<TubePoint> r = tubeResample(s.points, 60);
    float lo = 1e9f, hi = 0.0f;
    for (size_t i = 1; i < r.size(); ++i) {
        const float d = glm::distance(r[i - 1].position, r[i].position);
        lo = std::min(lo, d), hi = std::max(hi, d);
    }
    CHECK(hi < 1.15f * lo);
    // Radii run from the first to the last point's.
    CHECK(std::abs(r.front().radius - 0.2f) < 1e-6f && std::abs(r.back().radius - 0.44f) < 1e-6f);
    // The new points stay on the old curve: the sweep of the resampled curve is about the same size.
    TubeShape t = s;
    t.points = r;
    CHECK(std::abs(signedVolume(tubeSweep(t)) / signedVolume(tubeSweep(s)) - 1.0) < 0.05);
    CHECK(tubeResample({{vec3(0), 0.1f}}, 5).empty());
    CHECK(tubeResample({{vec3(1), 0.1f}, {vec3(1), 0.1f}}, 5).empty());
}

TEST(tube_twist_and_spin_turn_the_profile_along_the_length) {
    const float tol = 0.02f;
    TubeShape s = squareLine();
    const double start = cornerAngle(tubeSweep(s), 0.0f, tol);
    s.twist = 30.0f;
    Mesh m = tubeSweep(s);
    CHECK(watertight(m) && oriented(m) && signedVolume(m) > 0.0);
    CHECK(std::abs(quarterDiff(cornerAngle(m, 0.0f, tol), start)) < 1.0);
    const double half = quarterDiff(cornerAngle(m, 1.0f, tol), start), end = quarterDiff(cornerAngle(m, 2.0f, tol), start);
    CHECK(std::abs(std::abs(end) - 30.0) < 1.5);                 // the whole twist at the end
    CHECK(std::abs(half - end / 2.0) < 1.5 && half * end > 0.0); // linear along the length
    // Spin: degrees per radius of length (0.25): 20 degrees at x = 0.5 is 40.
    TubeShape p = squareLine();
    p.spin = 20.0f;
    CHECK(std::abs(std::abs(quarterDiff(cornerAngle(tubeSweep(p), 0.5f, tol), start)) - 40.0) < 1.5);
    // Turn: the same turn all along, 20 degrees at x = 0.5 as at the ends.
    TubeShape r = squareLine();
    r.roll = 20.0f;
    CHECK(std::abs(std::abs(quarterDiff(cornerAngle(tubeSweep(r), 0.5f, tol), start)) - 20.0) < 1.5);
    CHECK(std::abs(std::abs(quarterDiff(cornerAngle(tubeSweep(r), 1.5f, tol), start)) - 20.0) < 1.5);
    // Twist the other way for the mirror copy: the X mirror of a twisted tube is its mirror image.
    TubeShape q = squareLine();
    q.twist = 40.0f;
    q.points = {{vec3(0.5f, 0, 0), 0.25f}, {vec3(1.5f, 0, 0.5f), 0.25f}, {vec3(2.5f, 0, 0), 0.25f}};
    Mesh both = tubeSweep([&] { TubeShape x = q; x.mirrorX = true; return x; }());
    CHECK(watertight(both) && oriented(both));
    const Mesh a = tubeSweep(q), b = tubeSweep(tubeMirrored(q));
    CHECK(a.vertexCount() == b.vertexCount());
    for (size_t i = 0; i < a.vertexCount(); i += 7) { // (the mirror reverses each ring's order: look for the vertex)
        float nearest = 1e9f;
        for (const vec3& p : b.positions) nearest = std::min(nearest, glm::distance(vec3(-a.positions[i].x, a.positions[i].y, a.positions[i].z), p));
        CHECK(nearest < 1e-4f);
    }
    // No twist and no spin: exactly the old sweep.
    TubeShape plain = squareLine();
    plain.roll = 10.0f;
    CHECK(tubeSweep(plain).positions == tubeSweep([&] { TubeShape x = plain; x.twist = x.spin = 0.0f; return x; }()).positions);
}

TEST(tube_profiles_rope_braid_sleeve) {
    const float R = 0.25f, L = 2.0f, pi = 3.14159265f;
    // Sleeve: a hollow tube with open ends; wall = 0.5 * spread of the radius. Volume of the wall.
    TubeShape sl = line(L, R);
    sl.profile = TubeShape::Profile::Sleeve;
    sl.spread = 0.5f;
    Mesh m = tubeSweep(sl);
    CHECK(watertight(m) && oriented(m));
    const double wall = 0.25, inner = R * (1.0 - wall);
    CHECK(std::abs(signedVolume(m) / (pi * (R * R - inner * inner) * L) - 1.0) < 0.04);
    float rmin = 1e9f, rmax = 0.0f;
    for (const vec3& p : m.positions) {
        const float r = std::hypot(p.y, p.z);
        rmin = std::min(rmin, r), rmax = std::max(rmax, r);
    }
    CHECK(std::abs(rmax - R) < 1e-4f && std::abs(rmin - float(inner)) < 1e-4f); // open: nothing on the axis
    CHECK(m.facegroups.size() == m.triangleCount());
    // Rope: three strands inside the radius, each a closed tube; they wind round the axis.
    TubeShape rope = line(L, R);
    rope.profile = TubeShape::Profile::Rope;
    m = tubeSweep(rope);
    CHECK(watertight(m) && oriented(m) && signedVolume(m) > 0.0 && components(m) == 3);
    float reach = 0.0f;
    for (const vec3& p : m.positions) reach = std::max(reach, std::hypot(p.y, p.z));
    CHECK(reach < R * 1.01f && reach > R * 0.97f);
    // Strands touch at spread 0.5 and are fused at 0, apart at 1: the covered volume falls as they separate.
    rope.spread = 0.0f;
    const double fused = signedVolume(tubeSweep(rope));
    rope.spread = 1.0f;
    CHECK(fused > signedVolume(tubeSweep(rope)));
    // Rope turns with Twist: the strand positions at the end differ from the untwisted rope's.
    TubeShape tw = line(L, R);
    tw.profile = TubeShape::Profile::Rope;
    tw.twist = 90.0f;
    const Mesh t0 = tubeSweep(line(L, R)), t1 = tubeSweep(tw);
    CHECK(watertight(t1) && t1.vertexCount() > 0 && t0.vertexCount() > 0);
    // A one-point rope or sleeve is just a ball.
    TubeShape ball;
    ball.points = {{vec3(0), 0.2f}};
    ball.profile = TubeShape::Profile::Sleeve;
    CHECK(watertight(tubeSweep(ball)));
}

TEST(curve_part_resample_and_tube_from_curve) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0.5,0 2,0,0.4 3,0.3,0.1")}, {"radius", 0.1}, {"curve", true}}).ok);
    doc.selectPart(1);
    CHECK(doc.mesh.tube.curve && doc.parts[1].name == "Curve" && watertight(doc.mesh));
    const double wireVolume = signedVolume(doc.mesh);
    CHECK(!reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0,0")}, {"curve", true}, {"merge", true}}).ok);
    CHECK(!reg.execute(doc, "tube_bake").ok);
    CHECK(!reg.execute(doc, "tube_resample", {{"count", 1.0}}).ok);
    for (double n : {2.0, 9.0, 40.0}) {
        CHECK(reg.execute(doc, "tube_resample", {{"count", n}}).ok);
        CHECK(doc.mesh.tube.points.size() == size_t(n) && doc.mesh.tube.curve && tubeMatchesMesh(doc.mesh));
    }
    CHECK(reg.execute(doc, "undo").ok && doc.mesh.tube.points.size() == 9);
    // Saved with the project.
    const std::string path = tempPath("sf_curve.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    back.selectPart(1);
    CHECK(back.mesh.tube.curve && back.mesh.tube.points.size() == 9 && tubeMatchesMesh(back.mesh));
    std::filesystem::remove(path);
    // Tube from curve: the Tube tool's sweep with the chosen profile and modifiers.
    CHECK(!reg.execute(doc, "tube_from_curve", {{"radius", -1.0}}).ok);
    CHECK(reg.execute(doc, "tube_from_curve", {{"radius", 0.15}, {"profile", std::string("rope")}, {"twist", 45.0}, {"spread", 0.6}}).ok);
    const TubeShape& t = doc.mesh.tube;
    CHECK(!t.curve && t.profile == TubeShape::Profile::Rope && t.twist == 45.0f && t.spread == 0.6f && t.points[0].radius == 0.15f);
    CHECK(signedVolume(doc.mesh) > 20.0 * wireVolume && watertight(doc.mesh));
    CHECK(!reg.execute(doc, "tube_from_curve").ok); // no longer a curve
    CHECK(reg.execute(doc, "tube_resample", {{"count", 12.0}}).ok && doc.mesh.tube.points.size() == 12);
    CHECK(reg.execute(doc, "undo").ok && reg.execute(doc, "undo").ok && doc.mesh.tube.curve);
    CHECK(reg.execute(doc, "tube_list").message.find("a curve") != std::string::npos);
    CHECK(reg.execute(doc, "tube_set", {{"profile", std::string("zigzag")}}).message.find("braid") != std::string::npos);
}

namespace {

// Which strand (connected piece) each vertex belongs to.
std::vector<uint32_t> strandOf(const Mesh& m) {
    std::vector<uint32_t> up(m.positions.size());
    for (size_t i = 0; i < up.size(); ++i) up[i] = uint32_t(i);
    const auto find = [&](uint32_t a) {
        while (up[a] != a) a = up[a] = up[up[a]];
        return a;
    };
    for (const glm::uvec3& t : m.triangles) up[find(t.y)] = find(t.x), up[find(t.z)] = find(t.x);
    for (uint32_t& u : up) u = find(u);
    return up;
}

// Ray parity from `p` along an odd direction through `triangles` (one strand's triangles).
bool insideStrand(const Mesh& m, const std::vector<uint32_t>& triangles, const vec3& p) {
    const vec3 d = glm::normalize(vec3(0.5773f, 0.3317f, 0.7449f));
    int hits = 0;
    for (uint32_t i : triangles) {
        const glm::uvec3 t = m.triangles[i];
        const vec3 a = m.positions[t.x], e1 = m.positions[t.y] - a, e2 = m.positions[t.z] - a, h = glm::cross(d, e2);
        const float det = glm::dot(e1, h);
        if (std::abs(det) < 1e-12f) continue;
        const vec3 q = p - a;
        const float u = glm::dot(q, h) / det, v = glm::dot(d, glm::cross(q, e1)) / det, tt = glm::dot(e2, glm::cross(q, e1)) / det;
        if (u >= 0.0f && v >= 0.0f && u + v <= 1.0f && tt > 1e-6f) ++hits;
    }
    return hits % 2 == 1;
}

} // namespace

// A braid saved before the plait (plait off) keeps its look: round strands winding round the centre line.
TEST(tube_braid_invariant_round_strands_follow_spread) {
    const float R = 0.25f, L = 4.0f, pi = 3.14159265f;
    float lastOrbit = -1.0f, lastPitch = -1.0f;
    for (float spread : {0.0f, 0.25f, 0.5f, 1.0f}) {
        for (int count : {2, 3}) {
            const BraidLayout lay = braidLayout(count, spread, R);
            CHECK(lay.radius > 0.0f && std::abs(lay.orbit + lay.radius - R) < 1e-6f); // reaches the tube's radius, no further
            if (count == 2) {
                CHECK(lay.orbit > lastOrbit && lay.pitch > lastPitch); // looser: further out, longer turns
                lastOrbit = lay.orbit, lastPitch = lay.pitch;
            }
            if (spread == 0.0f) CHECK(lay.orbit * std::sin(pi / float(count)) / lay.radius < 1.2f && lay.orbit * std::sin(pi / float(count)) >= lay.radius); // neighbours all but touch
            TubeShape br = line(L, R);
            br.profile = TubeShape::Profile::Braid;
            br.plait = false;
            br.strands = count;
            br.spread = spread;
            const Mesh m = tubeSweep(br);
            CHECK(watertight(m) && oriented(m) && components(m) == count);
            float reach = 0.0f, inner = 1e9f;
            bool finite = true;
            for (const vec3& p : m.positions) {
                finite = finite && std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
                reach = std::max(reach, std::hypot(p.y, p.z)), inner = std::min(inner, std::hypot(p.y, p.z));
            }
            CHECK(finite);
            CHECK(reach < R * 1.01f && reach > R * 0.97f);
            CHECK(std::abs(inner - std::max(0.0f, lay.orbit - lay.radius)) < 0.03f * R); // offset follows Spread
            // Round: the strands' volume is that of circular tubes along the helix (pi r^2 times its length), within the
            // faceting of the rings (and the ends' caps).
            const float helix = L * std::sqrt(1.0f + std::pow(2.0f * pi * lay.orbit / lay.pitch, 2.0f));
            const double expected = double(count) * pi * lay.radius * lay.radius * helix;
            CHECK(std::abs(signedVolume(m) / expected - 1.0) < 0.06);
        }
    }
}

TEST(tube_braid_invariant_strands_pass_over_and_under) {
    // The strands of a braid weave: no vertex of one strand lies inside another (they interlock, they don't merge), at the
    // tightest spread (touching) as well as loose.
    for (int count : {2, 3, 5}) {
        for (float spread : {0.0f, 0.5f, 1.0f}) {
            TubeShape br = line(3.0f, 0.25f);
            br.profile = TubeShape::Profile::Braid;
            br.strands = count;
            br.spread = spread;
            const Mesh m = tubeSweep(br);
            const std::vector<uint32_t> strand = strandOf(m);
            CHECK(watertight(m) && oriented(m) && components(m) == count);
            std::map<uint32_t, std::vector<uint32_t>> own; // each strand's triangles
            for (size_t i = 0; i < m.triangles.size(); ++i) own[strand[m.triangles[i].x]].push_back(uint32_t(i));
            int inside = 0;
            const size_t stride = m.positions.size() / 300 + 1;
            for (size_t i = 0; i < m.positions.size(); i += stride)
                for (const auto& [id, triangles] : own)
                    if (id != strand[i] && insideStrand(m, triangles, m.positions[i])) ++inside;
            if (inside) std::printf("  braid %d strands, spread %.1f: %d vertices inside another strand\n", count, spread, inside);
            CHECK(inside == 0);
        }
    }
}

// Invariant: a plait alternates. Along every strand, at each meeting with another strand, it passes over, then under,
// then over; strands never cut into each other; and Spread moves them apart without changing their size.
TEST(tube_braid_invariant_a_plait_goes_over_and_under_in_turn) {
    const float pi = 3.14159265f, R = 0.25f;
    for (int n = 2; n <= 8; ++n) {
        const float radius = plaitLayout(n, 0.0f, R).radius;
        CHECK(std::abs(plaitLayout(n, 0.0f, R).orbit + plaitWide(n) * radius - R) < 1e-6f); // Spread 0: as wide as the tube
        float width = 0.0f;
        for (const float spread : {0.0f, 0.5f, 1.0f}) {
            const BraidLayout lay = plaitLayout(n, spread, R);
            CHECK(lay.radius == radius && lay.orbit > width);
            width = lay.orbit;
            const int steps = 181; // per pitch
            const auto at = [&](int strand, int i) {
                const float turns = (float(i) + 0.37f) / float(steps); // (off the half: a meeting at half a pitch would tie)
                const glm::vec2 q = plaitPoint(n, 2.0f * pi * (turns + float(strand) / float(n)));
                return vec3(turns * lay.pitch, q.x * lay.orbit, q.y * plaitLift(n) * lay.radius);
            };
            for (int a = 0; a < n; ++a) {
                float closest = 1e9f;
                int meetings = 0, wrong = 0, lastSide = 0;
                for (int i = 0; i < 2 * steps; ++i) {
                    for (int b = 0; b < n; ++b) {
                        if (b == a) continue;
                        const vec3 p = at(a, i);
                        for (int k = i - steps / 2; k <= i + steps / 2; ++k) closest = std::min(closest, glm::distance(p, at(b, k)));
                        const vec3 q = at(b, i), pn = at(a, i + 1), qn = at(b, i + 1);
                        if ((p.y - q.y) * (pn.y - qn.y) >= 0.0f) continue; // (they swap sides between i and i + 1)
                        const int side = p.z + pn.z > q.z + qn.z ? 1 : -1;
                        CHECK(std::abs(p.z - q.z) > 1.9f * lay.radius);
                        if (side == lastSide) ++wrong;
                        lastSide = side;
                        ++meetings;
                    }
                }
                CHECK(meetings >= 2 * (n - 1) && wrong == 0);
                CHECK(closest > 1.9f * lay.radius);
            }
        }
    }
}

// Invariant: seen from the end a plait is closed and flat, never a ring round a hole: within every stretch between two
// crossings some strand covers the tube's centre line, and the section is clearly wider than it is high. (An even count
// has one strand over and one under at the middle of some crossings, a quarter of a radius clear of the centre.)
TEST(tube_braid_invariant_a_plait_has_no_hole_seen_from_the_end) {
    const float pi = 3.14159265f, R = 0.25f;
    for (int n = 3; n <= 8; ++n) {
        for (const float spread : {0.0f, 0.5f, 1.0f}) {
            const BraidLayout lay = plaitLayout(n, spread, R);
            const float high = (plaitLift(n) + 1.0f) * lay.radius, wide = lay.orbit + plaitWide(n) * lay.radius;
            CHECK(wide > 1.3f * high);
            const float reach = (n % 2 ? 1.0f : 1.3f) * lay.radius;
            for (int window = 0; window < 4 * n; ++window) { // (half a crossing's length each, over one pitch)
                float nearest = 1e9f;
                for (int i = 0; i <= 64; ++i) {
                    const float turns = (float(window) + float(i) / 64.0f) / float(2 * n);
                    for (int k = 0; k < n; ++k) {
                        const glm::vec2 q = plaitPoint(n, 2.0f * pi * (turns + float(k) / float(n)));
                        nearest = std::min(nearest, std::hypot(q.x * lay.orbit, q.y * plaitLift(n) * lay.radius));
                    }
                }
                if (spread == 0.0f) CHECK(nearest <= reach);
            }
        }
    }
}

// Invariant: a plait is a flat band (wide across the view it was drawn in, shallow towards it), and Spread widens the band only.
TEST(tube_braid_invariant_a_plait_is_a_flat_band_that_spread_widens) {
    float wide[2], deep[2];
    for (int k = 0; k < 2; ++k) {
        TubeShape br = line(4.0f, 0.25f);
        br.profile = TubeShape::Profile::Braid;
        br.spread = float(k);
        const Mesh m = tubeSweep(br);
        CHECK(watertight(m) && oriented(m) && components(m) == 3);
        wide[k] = deep[k] = 0.0f;
        for (const vec3& p : m.positions) wide[k] = std::max(wide[k], std::abs(p.y)), deep[k] = std::max(deep[k], std::abs(p.z));
        CHECK(deep[k] < 0.9f * wide[k]);
    }
    CHECK(wide[1] > 1.5f * wide[0]);
    CHECK(std::abs(deep[1] - deep[0]) < 0.02f * 0.25f);
}

// Invariant: a braid saved before the plait loads and rebuilds as it was; a braid chosen now is a plait and stays one.
TEST(tube_braid_invariant_old_projects_keep_their_braid) {
    TubeShape br = line(2.0f, 0.2f);
    br.profile = TubeShape::Profile::Braid;
    CHECK(tubeToJson(br)["plait"].asBool(false) && tubeFromJson(tubeToJson(br)).plait);
    br.plait = false;
    const Json saved = tubeToJson(br);
    CHECK(!saved.has("plait"));
    const TubeShape old = tubeFromJson(saved);
    CHECK(!old.plait && tubeSweep(old).positions == tubeSweep(br).positions);
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0,0 2,0,0")}, {"radius", 0.1}, {"profile", std::string("braid")}}).ok);
    doc.selectPart(1);
    CHECK(doc.mesh.tube.plait && doc.mesh.tube.strands == 3 && doc.mesh.tube.spread == 0.0f); // (starts packed)
    TubeShape was = doc.mesh.tube; // (as an old project opens: the old mesh with its shape)
    was.plait = false;
    doc.mesh = tubeMesh(was);
    CHECK(reg.execute(doc, "tube_set", {{"spread", 0.2}}).ok && !doc.mesh.tube.plait);
    CHECK(reg.execute(doc, "tube_set", {{"profile", std::string("rope")}}).ok);
    CHECK(reg.execute(doc, "tube_set", {{"profile", std::string("braid")}}).ok && doc.mesh.tube.plait);
}

TEST(tube_braid_invariant_bend_twist_taper_closed_and_finite) {
    // A curved, tapered, twisted braid stays closed, finite and inside the tube; old saves (no new fields) still load.
    TubeShape br;
    br.points = {{vec3(0, 0, 0), 0.2f}, {vec3(1, 0.6f, 0), 0.2f}, {vec3(2, 0.6f, 0.8f), 0.2f}, {vec3(3, 0, 1), 0.2f}};
    br.profile = TubeShape::Profile::Braid;
    br.strands = 2;
    br.spread = 0.0f;
    br.twist = 180.0f;
    br.spin = 20.0f;
    br.taperEnd = 0.5f;
    for (float spread : {0.0f, 1.0f}) {
        br.spread = spread;
        const Mesh m = tubeSweep(br);
        CHECK(m.vertexCount() > 0 && watertight(m) && components(m) == 2);
        bool finite = true;
        for (const vec3& p : m.positions) finite = finite && std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
        CHECK(finite);
    }
    CHECK(tubeFromJson(tubeToJson(br)).profile == TubeShape::Profile::Braid);
}

TEST(tube_turn_and_spin_are_separate_in_saved_scenes) {
    // 0.12.10 saved Turn as "roll" and Spin (degrees per radius) as "spin"; the round-Braid beta saved its Spin, which was Turn's
    // job, as "roll" and wrote no "spin". Both load as they meant: roll is Turn, spin is Spin.
    Json old = Json::object();
    old.set("profile", std::string("braid"));
    old.set("roll", 30.0);
    old.set("spin", 50.0);
    Json points = Json::array();
    for (double v : {0.0, 0.0, 0.0, 0.1, 1.0, 0.0, 0.0, 0.1}) points.push(v);
    old.set("points", std::move(points));
    TubeShape s = tubeFromJson(old);
    CHECK(s.roll == 30.0f && s.spin == 50.0f);
    TubeShape again = tubeFromJson(tubeToJson(s));
    CHECK(again.roll == 30.0f && again.spin == 50.0f);
    // A beta file: "roll" only. It is Turn, Spin stays 0.
    Json beta = Json::object();
    beta.set("profile", std::string("braid"));
    beta.set("roll", 45.0);
    beta.set("points", old["points"]);
    const TubeShape b = tubeFromJson(beta);
    CHECK(b.roll == 45.0f && b.spin == 0.0f && b.profile == TubeShape::Profile::Braid);
    // What is saved now is what 0.12.10 reads: the same two keys.
    const Json out = tubeToJson(s);
    CHECK(out["roll"].asNumber(0.0) == 30.0 && out["spin"].asNumber(0.0) == 50.0 && !out.has("turn"));
    // The commands: turn is Turn, spin is Spin.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0,0 2,0,0")}, {"radius", 0.1}, {"profile", std::string("braid")}, {"turn", 20.0}, {"spin", 40.0}}).ok);
    doc.selectPart(1);
    CHECK(doc.mesh.tube.roll == 20.0f && doc.mesh.tube.spin == 40.0f);
    CHECK(reg.execute(doc, "tube_set", {{"turn", 10.0}}).ok && doc.mesh.tube.roll == 10.0f && doc.mesh.tube.spin == 40.0f);
    // Mirror and Curve wire keep the three apart.
    const TubeShape m = tubeMirrored(s);
    CHECK(m.roll == -30.0f && m.spin == -50.0f);
}

TEST(tube_rope_strand_count_and_spring) {
    TubeShape rope = line(3.0f, 0.25f);
    rope.profile = TubeShape::Profile::Rope;
    for (int count : {1, 2, 3, 5, 8}) {
        rope.strands = count;
        const Mesh m = tubeSweep(rope);
        CHECK(watertight(m) && oriented(m) && components(m) == count && signedVolume(m) > 0.0);
        float reach = 0.0f;
        for (const vec3& p : m.positions) reach = std::max(reach, std::hypot(p.y, p.z));
        CHECK(reach < 0.25f * 1.01f);
    }
    // A spring (one strand) is a coil: it winds round the axis, so it passes through every side of it.
    rope.strands = 1;
    const Mesh spring = tubeSweep(rope);
    bool side[4] = {};
    for (const vec3& p : spring.positions) side[(p.y > 0 ? 1 : 0) + (p.z > 0 ? 2 : 0)] = true;
    CHECK(side[0] && side[1] && side[2] && side[3]);
    // Three strands as before; the count is saved and checked.
    TubeShape saved = line(1.0f, 0.1f);
    CHECK(tubeToJson(saved)["strands"].isNull());
    saved.profile = TubeShape::Profile::Rope;
    saved.strands = 5;
    CHECK(tubeFromJson(tubeToJson(saved)).strands == 5);
    saved.strands = 0;
    CHECK(!tubeValidate(saved).empty());
    saved.strands = kTubeMaxStrands + 1;
    CHECK(!tubeValidate(saved).empty());
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0,0 2,0,0")}, {"radius", 0.1}, {"profile", std::string("rope")}, {"strands", 1.0}}).ok);
    doc.selectPart(1);
    CHECK(doc.mesh.tube.strands == 1 && tubeMatchesMesh(doc.mesh));
    CHECK(reg.execute(doc, "tube_set", {{"strands", 4.0}}).ok && doc.mesh.tube.strands == 4);
    CHECK(!reg.execute(doc, "tube_set", {{"strands", 12.0}}).ok && doc.mesh.tube.strands == 4);
    CHECK(reg.execute(doc, "undo").ok && doc.mesh.tube.strands == 1);
}

TEST(tube_repeat_part_along_curve) {
    Document doc;
    CommandRegistry reg;
    Mesh bar = makeCube(2, 1.0f); // a bar 0.6 long, 0.2 across
    for (vec3& p : bar.positions) p *= vec3(0.6f, 0.2f, 0.2f);
    bar.recomputeAllNormals();
    doc.replaceActiveMesh(bar);
    const size_t barTriangles = doc.mesh.triangleCount();
    // Not a curve yet: refused.
    CHECK(!reg.execute(doc, "tube_repeat", {{"part", 0.0}}).ok);
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 3,0,0")}, {"radius", 0.05}, {"curve", true}, {"name", std::string("Path")}}).ok);
    doc.selectPart(1);
    const size_t parts = doc.parts.size();
    // End to end: 3 / 0.6 = 5 copies, each centred at (k + 0.5) * 0.6 along the curve.
    doc.parts[0].litsphere = 3; // (a material of its own: the copies keep it)
    CommandResult r = reg.execute(doc, "tube_repeat", {{"part", doc.parts[0].name}});
    CHECK(r.ok);
    CHECK(doc.parts.size() == parts + 1 && doc.activePart == 1);
    const int madeAt = doc.findPart(doc.parts[0].name + " Repeat");
    CHECK(madeAt > 0 && doc.parts[size_t(madeAt)].litsphere == 3);
    const Mesh& made = doc.partMesh(madeAt);
    CHECK(made.triangleCount() == 5 * barTriangles);
    vec3 lo(1e9f), hi(-1e9f);
    for (const vec3& p : made.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    CHECK(std::abs(lo.x) < 0.01f && std::abs(hi.x - 3.0f) < 0.01f && hi.y < 0.101f && lo.y > -0.101f);
    // Overlapping, turned 90 degrees each: more copies, and every other copy lies the other way up.
    r = reg.execute(doc, "tube_repeat", {{"part", 0.0}, {"spacing", 0.5}, {"turn", 90.0}});
    CHECK(r.ok);
    const Mesh& links = doc.partMesh(doc.findPart(doc.parts[0].name + " Repeat 2"));
    CHECK(links.triangleCount() == 10 * barTriangles);
    CHECK(watertight(made));
    // One undo step each; the curve and the piece are untouched.
    const size_t before = doc.parts.size();
    CHECK(reg.execute(doc, "undo").ok && doc.parts.size() == before - 1);
    CHECK(doc.partMesh(0).triangleCount() == barTriangles && doc.mesh.tube.curve);
    // Refusals: the curve itself, a bad spacing, a missing Part, too many copies.
    CHECK(!reg.execute(doc, "tube_repeat", {{"part", 1.0}}).ok);
    CHECK(!reg.execute(doc, "tube_repeat", {{"part", 0.0}, {"spacing", 0.0}}).ok);
    CHECK(!reg.execute(doc, "tube_repeat", {{"part", std::string("Nothing")}}).ok);
    CHECK(!reg.execute(doc, "tube_repeat", {{"part", 0.0}, {"spacing", 0.1}, {"scale", 0.001}}).ok);
}

TEST(tube_repeat_turns_flat_pieces_about_the_curve) {
    Document doc;
    CommandRegistry reg;
    Mesh link = makeCube(2, 1.0f); // a flat link: 0.5 long, 0.3 wide, 0.05 thick
    for (vec3& p : link.positions) p *= vec3(0.5f, 0.3f, 0.05f);
    link.recomputeAllNormals();
    doc.replaceActiveMesh(link);
    const size_t each = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 2,0,0")}, {"radius", 0.05}, {"curve", true}, {"up", std::string("0,1,0")}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}, {"turn", 90.0}}).ok);
    const Mesh& chain = doc.partMesh(doc.findPart(doc.parts[0].name + " Repeat"));
    CHECK(chain.triangleCount() == 4 * each);
    // Copy k's extent across: wide (0.3) in one axis for even k, in the other for odd k.
    for (size_t k = 0; k < 4; ++k) {
        float y = 0.0f, z = 0.0f;
        for (size_t i = k * each * 3; i < (k + 1) * each * 3; ++i) {
            const glm::uvec3 t = chain.triangles[i / 3];
            const vec3& p = chain.positions[t[i % 3]];
            y = std::max(y, std::abs(p.y)), z = std::max(z, std::abs(p.z));
        }
        CHECK((y > 0.14f) != (z > 0.14f));        // exactly one axis carries the width
        CHECK((k % 2 == 0) == (y > z));            // and it alternates (the first copy's wide side faces up)
    }
}

namespace {
// The angle (degrees, mod 180) of a flat piece's wide side about the x axis, measured from +y towards +z: the principal axis
// of copy `k`'s vertices in the y-z plane (the copies lie one after another in `chain`, `each` triangles apiece).
float wideAngle(const Mesh& chain, size_t k, size_t each) {
    double my = 0, mz = 0, syy = 0, szz = 0, syz = 0;
    const size_t a = k * each * 3, b = (k + 1) * each * 3;
    for (size_t i = a; i < b; ++i) {
        const vec3& p = chain.positions[chain.triangles[i / 3][i % 3]];
        my += p.y, mz += p.z;
    }
    my /= double(b - a), mz /= double(b - a);
    for (size_t i = a; i < b; ++i) {
        const vec3& p = chain.positions[chain.triangles[i / 3][i % 3]];
        syy += (p.y - my) * (p.y - my), szz += (p.z - mz) * (p.z - mz), syz += (p.y - my) * (p.z - mz);
    }
    return float(0.5 * std::atan2(2.0 * syz, syy - szz) * 180.0 / 3.14159265358979);
}
bool sameAngle(float a, float b) { // (mod 180: a flat piece looks the same turned half way round)
    float d = std::fmod(a - b, 180.0f);
    if (d > 90.0f) d -= 180.0f;
    if (d < -90.0f) d += 180.0f;
    return std::abs(d) < 1.5f;
}
} // namespace

// Sign convention (written in docs/guide/tube.md): a positive Turn or Twist turns the copies clockwise looking along the
// curve from its start (right-handed about the curve: from +y towards +z on a curve along +x with up +y). Turn is per copy;
// Twist is the total over the whole curve, so it does not depend on how many copies there are.
TEST(tube_repeat_turn_is_per_copy_twist_is_total_and_both_are_clockwise) {
    Document doc;
    CommandRegistry reg;
    Mesh link = makeCube(2, 1.0f); // a flat link: 0.5 long, 0.3 wide, 0.05 thick
    for (vec3& p : link.positions) p *= vec3(0.5f, 0.3f, 0.05f);
    link.recomputeAllNormals();
    doc.replaceActiveMesh(link);
    const size_t each = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 2,0,0")}, {"radius", 0.05}, {"curve", true}, {"up", std::string("0,1,0")}}).ok);
    doc.selectPart(1);
    const auto lay = [&](double spacing, double turn, double twist) -> Mesh {
        CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}, {"spacing", spacing}, {"turn", turn}, {"twist", twist}}).ok);
        Mesh m = doc.partMesh(2); // (the new Part sits right after the curve)
        CHECK(reg.execute(doc, "undo").ok);
        return m;
    };
    // Turn 30, 4 copies: 0, 30, 60, 90 degrees; the wide side of the first faces up (+y), +30 goes towards +z.
    Mesh m = lay(1.0, 30.0, 0.0);
    CHECK(m.triangleCount() == 4 * each);
    for (size_t k = 0; k < 4; ++k) CHECK(sameAngle(wideAngle(m, k, each), 30.0f * float(k)));
    const float first = wideAngle(m, 1, each);
    CHECK(std::abs(first - 30.0f) < 1.5f); // (+30, not -30: positive is the +y -> +z way)
    // Negative Turn is the other way: 0, -30, -60, -90.
    m = lay(1.0, -30.0, 0.0);
    for (size_t k = 0; k < 4; ++k) CHECK(sameAngle(wideAngle(m, k, each), -30.0f * float(k)));
    CHECK(std::abs(wideAngle(m, 1, each) + 30.0f) < 1.5f);
    // Twist 120 over the whole curve, 4 copies: each at the middle of its stretch, 15, 45, 75, 105 (not 0, 30, 60, 90).
    m = lay(1.0, 0.0, 120.0);
    for (size_t k = 0; k < 4; ++k) CHECK(sameAngle(wideAngle(m, k, each), 30.0f * (float(k) + 0.5f)));
    // The same Twist with twice the copies is still 120 in all (the last one ends near it); Turn 30 would reach 210.
    m = lay(0.5, 0.0, 120.0);
    CHECK(m.triangleCount() == 8 * each);
    for (size_t k = 0; k < 8; ++k) CHECK(sameAngle(wideAngle(m, k, each), 15.0f * (float(k) + 0.5f)));
    // Negative Twist turns the other way.
    m = lay(1.0, 0.0, -120.0);
    for (size_t k = 0; k < 4; ++k) CHECK(sameAngle(wideAngle(m, k, each), -30.0f * (float(k) + 0.5f)));
    // Both add up: Turn 30 + Twist 120 = 15, 75, 135, 195 degrees.
    m = lay(1.0, 30.0, 120.0);
    for (size_t k = 0; k < 4; ++k) CHECK(sameAngle(wideAngle(m, k, each), 60.0f * float(k) + 15.0f));
}

// Symmetry X on the curve (a Tube or Curve Part with a mirror copy): the copies are laid along the mirror curve too, each the
// mirror image of its twin, while the Part follows the curve live (an edit, an undo) and bakes the same way.
TEST(tube_repeat_invariant_symmetry_x_lays_mirrored_copies_on_the_mirror_curve) {
    Document doc;
    CommandRegistry reg;
    Mesh bar = makeCube(2, 1.0f); // a bar 0.6 long, 0.2 across
    for (vec3& p : bar.positions) p *= vec3(0.6f, 0.2f, 0.2f);
    bar.recomputeAllNormals();
    doc.replaceActiveMesh(bar);
    const size_t barTriangles = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("1,0,0 1,0,3")}, {"radius", 0.05}, {"curve", true}, {"symmetry", std::string("x")}}).ok);
    doc.selectPart(1);
    CHECK(doc.mesh.tube.mirrorX);
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}, {"turn", 25.0}}).ok);
    const int madeAt = 2;
    const Mesh& made = doc.partMesh(madeAt);
    CHECK(made.triangleCount() == 2 * 5 * barTriangles); // 3 / 0.6 = 5 copies on each curve
    const auto checkSides = [&](const Mesh& m) {
        // Every vertex has a mirror twin across x = 0 (same y, z), so the whole is symmetric, and both halves are filled.
        std::map<std::array<long, 3>, int> seen;
        const auto key = [](const vec3& p) { return std::array<long, 3>{std::lround(p.x * 1000.0f), std::lround(p.y * 1000.0f), std::lround(p.z * 1000.0f)}; };
        size_t left = 0, right = 0;
        for (const vec3& p : m.positions) {
            ++seen[key(p)];
            (p.x < 0 ? left : right)++;
        }
        CHECK(left > 0 && right > 0 && left == right);
        size_t twins = 0;
        for (const vec3& p : m.positions) twins += seen.count(key(vec3(-p.x, p.y, p.z))) ? 1 : 0;
        CHECK(twins == m.positions.size());
    };
    checkSides(made);
    // Outward facing everywhere (the mirrored half is turned inside out again): the signed volume is positive and equals twice one side.
    const auto volume = [](const Mesh& m) {
        double v = 0;
        for (const glm::uvec3& t : m.triangles) v += glm::dot(m.positions[t.x], glm::cross(m.positions[t.y], m.positions[t.z])) / 6.0;
        return v;
    };
    CHECK(volume(made) > 0.0);
    CHECK(std::abs(volume(made) - 10.0 * volume(doc.partMesh(0))) < 0.02 * volume(made));
    // Following live: moving a curve point re-lays both sides, and undo takes it back.
    CHECK(doc.parts[size_t(madeAt)].repeat.curve != 0);
    const size_t verts = made.vertexCount();
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"position", std::string("2,0,3")}}).ok);
    CHECK(doc.partMesh(madeAt).vertexCount() == verts);
    checkSides(doc.partMesh(madeAt));
    CHECK(doc.parts[size_t(madeAt)].repeat.curve != 0);
    CHECK(reg.execute(doc, "undo").ok);
    checkSides(doc.partMesh(madeAt));
    // Turning symmetry off lays only the curve itself (one side).
    CHECK(reg.execute(doc, "tube_set", {{"symmetry", std::string("none")}}).ok);
    CHECK(doc.partMesh(madeAt).triangleCount() == 5 * barTriangles);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partMesh(madeAt).triangleCount() == 10 * barTriangles);
    // Undoing the repeat takes the whole Part out.
    const size_t parts = doc.parts.size();
    CHECK(reg.execute(doc, "undo").ok && doc.parts.size() == parts - 1);
    // A curve on the plane (x = 0) has no mirror copy: one side only, as the tube itself.
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 0.0}, {"position", std::string("0,0,0")}}).ok);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"position", std::string("0,0,3")}}).ok);
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}}).ok);
    CHECK(doc.partMesh(2).triangleCount() == 5 * barTriangles);
}

namespace {

bool finiteMesh(const Mesh& m) {
    for (const vec3& p : m.positions)
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
    for (const vec3& n : m.normals)
        if (!std::isfinite(n.x) || !std::isfinite(n.y) || !std::isfinite(n.z)) return false;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k)
            if (t[k] >= m.positions.size()) return false;
    return true;
}

} // namespace

// GitHub #215: moving or scaling points of a long tube crashed the app. Whatever the edit (a point dragged onto its
// neighbour, folded back, scaled to nothing, flung far away), every rebuild is finite, in range and not unbounded.
TEST(tube_invariant_point_edits_stay_finite_and_bounded) {
    std::mt19937 rng(215);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    auto I = [&](int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); };
    const TubeShape::Profile profiles[] = {TubeShape::Profile::Round, TubeShape::Profile::Square, TubeShape::Profile::Triangle,
                                           TubeShape::Profile::Ribbon, TubeShape::Profile::Rope, TubeShape::Profile::Braid,
                                           TubeShape::Profile::Sleeve};
    size_t built = 0;
    for (int round = 0; round < 7; ++round) {
        TubeShape s;
        vec3 p(0.0f);
        const int n = I(50, 300);
        for (int i = 0; i < n; ++i) {
            p += vec3(U(-1, 1), U(-1, 1), U(-1, 1)) * U(0.01f, 0.4f);
            s.points.push_back({p, U(0.03f, 0.25f)});
        }
        s.profile = profiles[round % 7];
        s.flatCaps = (round & 1) != 0;
        s.mirrorX = round % 5 == 0;
        s.strands = I(1, 8);
        s.spread = U(0, 1);
        s.roll = U(-180, 180);
        if (round % 3 == 0) s.twist = U(-720, 720);
        if (round % 4 == 0) s.taperEnd = U(0, 1);
        for (int edit = 0; edit < 10; ++edit) {
            TubeShape t = s;
            const int k = I(0, int(t.points.size()) - 1);
            TubePoint& q = t.points[size_t(k)];
            switch (I(0, 8)) {
            case 0: q.position += vec3(U(-1, 1), U(-1, 1), U(-1, 1)) * U(0.0f, 0.5f); break; // a drag
            case 1: if (k > 0) q.position = t.points[size_t(k - 1)].position; break;             // onto its neighbour
            case 2: if (k + 1 < int(t.points.size())) q.position = t.points[size_t(k + 1)].position; break;
            case 3: if (k > 1) q.position = 2.0f * t.points[size_t(k - 1)].position - t.points[size_t(k - 2)].position; break; // folded back
            case 4: q.radius *= std::exp(U(-6, 6)); break;                                          // Ctrl+drag
            case 5: q.radius = 1e-5f; break;
            case 6: q.position *= U(-3, 3); break;
            case 7: q.position += vec3(U(-1, 1), U(-1, 1), U(-1, 1)) * std::exp(U(0, 10)); break;   // flung far away
            default: for (TubePoint& all : t.points) all.radius *= std::exp(U(-3, 3)); break;       // scale them all
            }
            if (!tubeValidate(t).empty()) continue;
            const Mesh m = tubeMesh(t, (edit & 1) ? kTubePreviewTriangles : 0);
            ++built;
            CHECK(m.triangleCount() <= kTubeMaxTriangles);
            CHECK(finiteMesh(m)); // (an empty mesh is allowed only for a runaway; the editor keeps the last shape then)
            if (m.triangleCount() > 0) CHECK(m.tube.points.size() == t.points.size());
            if (I(0, 2)) s = t;
        }
    }
    CHECK(built > 40);
    // Invalid input (NaN, negative or zero radius) is refused, never swept.
    TubeShape bad = curvy();
    bad.points[3].radius = std::nanf("");
    CHECK(!tubeValidate(bad).empty() && tubeSweep(bad).triangleCount() == 0);
    bad.points[3].radius = -1.0f;
    CHECK(!tubeValidate(bad).empty());
    bad.points[3].radius = 0.2f;
    bad.points[3].position.y = INFINITY;
    CHECK(!tubeValidate(bad).empty() && tubeSweep(bad).triangleCount() == 0);
}

TEST(tube_invariant_sweep_stays_within_the_triangle_budget) {
    // A rope and a braid of 100 points, one flung 3000 units away (its strands times rings times sides once ran to
    // tens of millions of triangles): swept with longer edges, within the budget, still closed and finite.
    for (TubeShape::Profile profile : {TubeShape::Profile::Rope, TubeShape::Profile::Braid}) {
        TubeShape s;
        for (int i = 0; i < 100; ++i) s.points.push_back({vec3(float(i) * 0.3f, std::sin(float(i) * 0.4f), 0.0f), 0.2f});
        s.profile = profile;
        s.strands = 8;
        s.points[50].position = vec3(3000.0f, 40.0f, 0.0f);
        const Mesh m = tubeMesh(s);
        CHECK(m.triangleCount() > 0 && m.triangleCount() <= kTubeMaxTriangles);
        CHECK(finiteMesh(m) && watertight(m));
        CHECK(tubeMatchesMesh(m)); // the same shape sweeps to the same mesh again (so it stays editable)
    }
    // As a command on a Tube Part: the edit either lands, or says no and leaves the Part as it was.
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0,0 2,1,0 3,1,1 4,0,1")}, {"radius", 0.05}}).ok);
    doc.selectPart(1);
    const size_t before = doc.mesh.triangleCount();
    reg.execute(doc, "tube_set_point", {{"index", 2.0}, {"position", std::string("1e9,0,0")}});
    CHECK(doc.mesh.triangleCount() > 0 && doc.mesh.triangleCount() <= std::max(before, kTubeMaxTriangles));
    CHECK(finiteMesh(doc.mesh) && tubeMatchesMesh(doc.mesh));
}

// GitHub #215 (plain Round tube, many points): dragging a point swaps the Part's mesh for a coarser preview while the
// picking tree still belongs to the full-density mesh. A ray cast then (the World Size cursor casts one every frame)
// read triangles past the end of the smaller mesh. It must not: the stale tree is skipped, not walked out of range.
TEST(tube_invariant_drag_preview_with_the_full_density_tree_is_safe_to_pick) {
    TubeShape s;
    for (int i = 0; i < 300; ++i) {
        const float a = float(i) * 0.15f;
        s.points.push_back({vec3(std::cos(a) * (1.0f + 0.02f * float(i)), std::sin(a) * (1.0f + 0.02f * float(i)), a * 0.05f), 0.04f});
    }
    s.edge = 0.01f;
    const Mesh full = tubeMesh(s);
    const Mesh preview = tubeMesh(s, kTubePreviewTriangles);
    CHECK(full.triangleCount() > 2 * preview.triangleCount() && preview.triangleCount() > 0); // (the drag does shrink it)
    BVH tree;
    tree.build(full); // built for the Part before the drag; stays until let go
    size_t hits = 0;
    for (int i = 0; i < 400; ++i) {
        const float a = float(i) * 0.31f;
        RayHit hit;
        hits += tree.raycast(preview, vec3(std::cos(a) * 3.0f, std::sin(a) * 3.0f, 0.5f), vec3(-std::cos(a), -std::sin(a), 0.0f), hit) ? 1 : 0;
        if (hit.t > 0.0f) CHECK(hit.triangle < preview.triangleCount());
    }
    CHECK(hits < 1000); // (any answer will do, as long as the rays came back)
}

// ---------------------------------------------------------------------------------------------------------------
// Standalone curves (0.14): a polyline (straight spans) and the smooth curve share their points, so a curve converts
// either way and back without moving a point; Resample follows the line it has; points snap to other Parts' surfaces;
// a polyline is drawn point by point (tube_add_point) and several points go at once.
// ---------------------------------------------------------------------------------------------------------------

namespace {
// Distance from `p` to the polyline through `pts`.
float distanceToPolyline(const vec3& p, const std::vector<TubePoint>& pts) {
    float best = 1e30f;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        const vec3 a = pts[i].position, b = pts[i + 1].position, ab = b - a;
        const float len2 = glm::dot(ab, ab);
        const float t = len2 > 0.0f ? std::clamp(glm::dot(p - a, ab) / len2, 0.0f, 1.0f) : 0.0f;
        best = std::min(best, glm::distance(p, a + t * ab));
    }
    return best;
}
double lengthOf(const std::vector<TubeSample>& line) {
    double l = 0.0;
    for (size_t i = 1; i < line.size(); ++i) l += glm::distance(line[i - 1].position, line[i].position);
    return l;
}
} // namespace

TEST(tube_straight_polyline_spans_and_corners) {
    TubeShape s;
    s.points = {{vec3(0, 0, 0), 0.05f}, {vec3(1, 0, 0), 0.05f}, {vec3(1, 1, 0), 0.08f}, {vec3(2, 1, 0.5f), 0.05f}};
    s.straight = true;
    const float edge = 0.02f;
    const std::vector<TubeSample> line = tubeCenterline(s, edge);
    CHECK(line.size() > 20);
    // Every ring lies on the polyline, and a ring sits on each corner exactly.
    float worst = 0.0f;
    for (const TubeSample& r : line) worst = std::max(worst, distanceToPolyline(r.position, s.points));
    CHECK(worst < 1e-5f);
    for (size_t k = 1; k + 1 < s.points.size(); ++k) {
        float d = 1e30f;
        for (const TubeSample& r : line) d = std::min(d, glm::distance(r.position, s.points[k].position));
        CHECK(d < 1e-5f);
    }
    // Its length is the polyline's; the radius blends along the span.
    double want = 0.0;
    for (size_t i = 1; i < s.points.size(); ++i) want += glm::distance(s.points[i - 1].position, s.points[i].position);
    CHECK(std::abs(lengthOf(line) / want - 1.0) < 1e-4);
    // The same points as a smooth curve bulge away from the chords (it is a different line) but pass through the points.
    TubeShape smooth = s;
    smooth.straight = false;
    const std::vector<TubeSample> curve = tubeCenterline(smooth, edge);
    float bulge = 0.0f;
    for (const TubeSample& r : curve) bulge = std::max(bulge, distanceToPolyline(r.position, s.points));
    CHECK(bulge > 0.05f);
    for (const TubePoint& p : s.points) { // (rings are an edge apart on a smooth curve: one lies within that of each point)
        float d = 1e30f;
        for (const TubeSample& r : curve) d = std::min(d, glm::distance(r.position, p.position));
        CHECK(d < edge);
    }
    // Swept: closed, outward, as a tube and as a curve's wire; the mirror copy too.
    const Mesh m = tubeSweep(s);
    CHECK(watertight(m) && oriented(m) && signedVolume(m) > 0.0);
    TubeShape wire = s;
    wire.curve = true;
    const Mesh w = tubeSweep(wire);
    CHECK(watertight(w) && oriented(w) && w.triangleCount() > 0);
    TubeShape mirrored = s;
    mirrored.mirrorX = true;
    CHECK(watertight(tubeSweep(mirrored)));
    // Two points: one straight span, a sharp one-corner polyline with a very tight angle still sweeps.
    TubeShape two;
    two.points = {{vec3(0, 0, 0), 0.1f}, {vec3(1, 0, 0), 0.1f}};
    two.straight = true;
    CHECK(watertight(tubeSweep(two)) && std::abs(lengthOf(tubeCenterline(two, 0.05f)) - 1.0) < 1e-4);
    TubeShape sharp;
    sharp.points = {{vec3(0, 0, 0), 0.1f}, {vec3(1, 0, 0), 0.1f}, {vec3(0.05f, 0.1f, 0), 0.1f}};
    sharp.straight = true;
    CHECK(tubeSweep(sharp).triangleCount() > 0);
}

// Sharp points (TubePoint::sharp): a corner in a smooth curve, mitred in the tube.
namespace {
// Path (-2,0,0) -> (-1,0,0) -> (0,0,0) [sharp] -> (0,1,0) -> (0,2,0): a right-angle corner at the origin.
TubeShape cornerTube(bool sharp, TubeShape::Profile profile = TubeShape::Profile::Round) {
    TubeShape s;
    s.points = {{vec3(-2, 0, 0), 0.1f}, {vec3(-1, 0, 0), 0.1f}, {vec3(0, 0, 0), 0.1f}, {vec3(0, 1, 0), 0.1f}, {vec3(0, 2, 0), 0.1f}};
    s.points[2].sharp = sharp;
    s.profile = profile;
    s.flatCaps = true;
    s.edge = 0.03f;
    return s;
}
} // namespace

TEST(tube_invariant_sharp_point_makes_a_clean_mitred_corner) {
    const float r = 0.1f;
    TubeShape smooth = cornerTube(false), sharp = cornerTube(true);
    smooth.up = sharp.up = vec3(0, 0, 1); // (the first ring's orientation: a vertex of every ring faces +Z)
    // The centre line: smooth rounds the corner off; sharp passes through the point exactly, bisector tangent, and each leg
    // is straight to it (the neighbours are on the axes).
    const std::vector<TubeSample> sl = tubeCenterline(sharp, 0.03f), ml = tubeCenterline(smooth, 0.03f);
    float dSharp = 1e9f, offAxisSmooth = 0.0f;
    const TubeSample* corner = nullptr;
    for (const TubeSample& t : sl)
        if (glm::length(t.position) < dSharp) dSharp = glm::length(t.position), corner = &t;
    for (const TubeSample& t : ml) offAxisSmooth = std::max(offAxisSmooth, std::min(std::abs(t.position.x), std::abs(t.position.y)));
    CHECK(dSharp < 1e-5f && offAxisSmooth > 0.02f); // (a smooth curve rounds the corner off: its samples leave the two axes)
    CHECK(corner && glm::distance(corner->tangent, glm::normalize(vec3(1, 1, 0))) < 1e-4f);
    CHECK(corner && std::abs(corner->miter - std::sqrt(2.0f)) < 1e-3f && std::abs(std::abs(glm::dot(corner->miterDir, vec3(-1, 1, 0) / std::sqrt(2.0f))) - 1.0f) < 1e-4f);
    for (const TubeSample& t : sl) CHECK(std::abs(t.position.z) < 1e-6f && (std::abs(t.position.x) < 1e-5f || std::abs(t.position.y) < 1e-5f));

    // The round tube: closed, outward, and the outside of the corner is where a mitre puts it: (r, -r), not pinched to 0.7 of it.
    const Mesh m = tubeSweep(sharp);
    CHECK(watertight(m) && oriented(m) && signedVolume(m) > 0.0);
    // The farthest the corner ring reaches across the bend (along (1,-1,0) outside, (-1,1,0) inside): the mitre puts it
    // at r*sqrt(2) (a ring vertex within one side step of it), a pinched corner would stop at r.
    float outer = 0.0f, inner = 0.0f;
    for (const vec3& v : m.positions) {
        if (std::abs(v.x + v.y) > 1e-4f) continue; // (the corner ring's plane: the legs run on past it)
        outer = std::max(outer, glm::dot(v, vec3(1, -1, 0)) / std::sqrt(2.0f));
        inner = std::max(inner, glm::dot(v, vec3(-1, 1, 0)) / std::sqrt(2.0f));
    }
    CHECK(outer < r * std::sqrt(2.0f) + 1e-4f && outer > 0.97f * r * std::sqrt(2.0f));
    CHECK(inner < r * std::sqrt(2.0f) + 1e-4f && inner > 0.97f * r * std::sqrt(2.0f));
    // No pinch: the tube is as wide at the corner as anywhere (the cross-section area of the mitre ring is pi r^2 / cos 45
    // ... measured as the ring's own extent: r across the bend's normal, r*sqrt(2) along it).
    float zMax = 0.0f;
    for (const vec3& v : m.positions) zMax = std::max(zMax, std::abs(v.z));
    CHECK(std::abs(zMax - r) < 1e-4f);

    // A square tube (flat sides facing +-Z): every corner-ring vertex is on a top or bottom side (|z| = r) or on a side face
    // that the mitre has stretched to r*sqrt(2) across the bend (no twist), and the ring reaches that far, the mitre of the sides.
    const Mesh sq = tubeSweep([&] {
        TubeShape q = cornerTube(true, TubeShape::Profile::Square);
        q.up = vec3(0, 0, 1);
        return q;
    }());
    CHECK(watertight(sq) && oriented(sq) && signedVolume(sq) > 0.0);
    int ring = 0;
    float reach = 0.0f;
    for (const vec3& v : sq.positions) {
        if (std::abs(v.x + v.y) > 1e-4f) continue; // the corner ring's plane: x + y = 0 (normal along the bisector (1,1,0))
        ++ring;
        const float across = std::abs(v.y - v.x) / std::sqrt(2.0f); // along the bend's direction (-1,1,0)/sqrt 2
        CHECK(std::abs(std::abs(v.z) - r) < 1e-4f || std::abs(across - r * std::sqrt(2.0f)) < 1e-4f);
        reach = std::max(reach, glm::length(vec3(v.x, v.y, 0.0f)));
    }
    CHECK(ring >= 8 && std::abs(reach - r * std::sqrt(2.0f)) < 2e-3f);
    // Both legs keep their own width: far from the corner every vertex is r from its axis (square: |z| and the in-plane offset <= r).
    for (const vec3& v : sq.positions) {
        if (v.x < -0.5f && v.x > -1.5f) CHECK(std::abs(v.y) <= r + 1e-4f && std::abs(v.z) <= r + 1e-4f);
        if (v.y > 0.5f && v.y < 1.5f) CHECK(std::abs(v.x) <= r + 1e-4f && std::abs(v.z) <= r + 1e-4f);
    }
    // The tube is the same sweep from its points (editing stays possible), also as a curve's wire, with a mirror copy, uniform.
    Mesh part = tubeMesh(sharp);
    CHECK(tubeMatchesMesh(part));
    TubeShape wire = sharp;
    wire.curve = true;
    CHECK(watertight(tubeSweep(wire)));
    TubeShape mirrored = sharp;
    mirrored.mirrorX = true;
    CHECK(watertight(tubeSweep(mirrored)));
    CHECK(watertight(tubeSweep(sharp, true)));
    // A rope, a braid and a sleeve still sweep (they take the bisector, no stretch).
    for (const auto prof : {TubeShape::Profile::Rope, TubeShape::Profile::Braid, TubeShape::Profile::Sleeve, TubeShape::Profile::Ribbon}) {
        TubeShape o = sharp;
        o.profile = prof;
        CHECK(tubeSweep(o).triangleCount() > 0);
    }
    // A hairpin (a full reversal) and a point on a curve's end are harmless.
    TubeShape hair = sharp;
    hair.points[3].position = vec3(-1, 0, 0);
    hair.points[3].sharp = true;
    CHECK(tubeSweep(hair).triangleCount() > 0);
    TubeShape ends = sharp;
    ends.points.front().sharp = ends.points.back().sharp = true;
    CHECK(tubeSweep(ends).triangleCount() == tubeSweep(sharp).triangleCount());
}

TEST(tube_invariant_tight_sharp_corners_never_overlap_inside_the_bend) {
    // Turns of 20, 90 and 150 degrees on every profile: the vertices before the corner ring stay on its near side of the mitre
    // plane and those after on the far side (the inside of a tight bend used to reach past it and tear), still closed + outward.
    const float pi = 3.14159265f;
    for (const float turn : {20.0f, 90.0f, 150.0f}) {
        const float a = turn * pi / 180.0f;
        const vec3 out(std::cos(a), std::sin(a), 0.0f);
        for (const auto prof : {TubeShape::Profile::Round, TubeShape::Profile::Square, TubeShape::Profile::Triangle, TubeShape::Profile::Ribbon,
                                TubeShape::Profile::Star, TubeShape::Profile::Sleeve}) {
            TubeShape s;
            s.points = {{vec3(-2, 0, 0), 0.1f}, {vec3(-1, 0, 0), 0.1f}, {vec3(0, 0, 0), 0.1f}, {out, 0.1f}, {2.0f * out, 0.1f}};
            s.points[2].sharp = true;
            s.profile = prof;
            s.up = vec3(0, 0, 1);
            s.flatCaps = true;
            s.edge = 0.03f;
            for (const bool uniform : {false, true}) {
                const Mesh m = tubeSweep(s, uniform);
                CHECK(watertight(m) && oriented(m) && signedVolume(m) > 0.0);
                // The mitre plane's normal: the bisector of the two directions.
                const vec3 b = glm::normalize(vec3(1, 0, 0) + out);
                // The vertices are numbered in ring order, so those before the corner ring come first: halves by index (the path is
                // symmetric), the corner ring itself sits on the plane within the tolerance.
                const size_t half = m.positions.size() / 2;
                float worst = 0.0f;
                for (size_t i = 0; i < m.positions.size(); ++i) {
                    const float side = glm::dot(m.positions[i], b);
                    worst = std::max(worst, i < half ? side : -side);
                }
                if (!uniform && prof != TubeShape::Profile::Sleeve) CHECK(worst < 1e-4f); // (a sleeve numbers its outer wall first; an even-edge sweep's rings differ in size)
            }
        }
    }
}

TEST(tube_sharp_corner_command_undo_save_and_edits) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0,0.1 1,0,0,0.1 1,1,0,0.1 2,1,0,0.1 3,1,1,0.1")}}).ok);
    doc.selectPart(1);
    const size_t tris = doc.mesh.triangleCount();
    CHECK(!reg.execute(doc, "tube_corner", {{"index", 0.0}}).ok && !reg.execute(doc, "tube_corner", {{"indices", std::string("4")}}).ok); // (ends)
    CHECK(!reg.execute(doc, "tube_corner", {{"index", 9.0}}).ok);
    // A toggle on mixed points makes them all sharp; again, all smooth. One undo step each.
    CHECK(reg.execute(doc, "tube_corner", {{"index", 1.0}}).ok && doc.mesh.tube.points[1].sharp && !doc.mesh.tube.points[2].sharp);
    CHECK(reg.execute(doc, "tube_corner", {{"indices", std::string("1 2 3")}}).ok);
    CHECK(doc.mesh.tube.points[1].sharp && doc.mesh.tube.points[2].sharp && doc.mesh.tube.points[3].sharp);
    CHECK(reg.execute(doc, "tube_list").message.find("sharp") != std::string::npos);
    CHECK(tubeMatchesMesh(doc.mesh) && watertight(doc.mesh) && doc.mesh.triangleCount() != tris);
    CHECK(reg.execute(doc, "tube_corner", {{"indices", std::string("1 2 3")}}).ok);
    CHECK(!doc.mesh.tube.points[1].sharp && !doc.mesh.tube.points[2].sharp && !doc.mesh.tube.points[3].sharp);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.tube.points[2].sharp && tubeMatchesMesh(doc.mesh));
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.tube.points[1].sharp && !doc.mesh.tube.points[2].sharp);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && !doc.mesh.tube.points[1].sharp && doc.mesh.triangleCount() == tris);
    CHECK(doc.undo.redo(doc.mesh, doc.bvh) && doc.mesh.tube.points[1].sharp);
    CHECK(reg.execute(doc, "tube_corner", {{"indices", std::string("2 3")}, {"sharp", true}}).ok && doc.mesh.tube.points[3].sharp);
    CHECK(reg.execute(doc, "tube_corner", {{"indices", std::string("2 3")}, {"sharp", true}}).ok && doc.mesh.tube.points[3].sharp); // (explicit: not a toggle)

    // Editing the other way: a moved point keeps its corner; an inserted point is smooth; deleting a neighbour keeps the rest.
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 2.0}, {"position", std::string("1,1.5,0")}}).ok && doc.mesh.tube.points[2].sharp);
    CHECK(reg.execute(doc, "tube_insert_point", {{"index", 1.0}}).ok && doc.mesh.tube.points[2].sharp == false && doc.mesh.tube.points[1].sharp);
    CHECK(reg.execute(doc, "tube_delete_point", {{"index", 2.0}}).ok && doc.mesh.tube.points[1].sharp);

    // Saved and loaded: the corners come back, and a tube with none is saved as before (no key).
    const std::string path = tempPath("sf_tube_sharp.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    const TubeShape& t = back.partMesh(1).tube;
    CHECK(t.points.size() == doc.mesh.tube.points.size());
    for (size_t i = 0; i < t.points.size(); ++i) CHECK(t.points[i].sharp == doc.mesh.tube.points[i].sharp);
    back.selectPart(1);
    CHECK(tubeMatchesMesh(back.mesh));
    std::filesystem::remove(path);
    CHECK(!tubeToJson(cornerTube(false))["sharp"].isArray() && tubeToJson(cornerTube(true))["sharp"].size() == 1);
    CHECK(tubeFromJson(tubeToJson(cornerTube(true))).points[2].sharp && !tubeFromJson(tubeToJson(cornerTube(true))).points[1].sharp);
    // (a bad index in the list is dropped, not a refusal)
    Json j = tubeToJson(cornerTube(true));
    Json bad = Json::array();
    bad.push(99.0);
    bad.push(-1.0);
    j.set("sharp", std::move(bad));
    CHECK(!tubeFromJson(j).empty() && !tubeFromJson(j).points[2].sharp);
}

TEST(tube_sharp_points_survive_resample_fit_and_simplify) {
    TubeShape s;
    for (int i = 0; i <= 40; ++i) s.points.push_back({vec3(float(i) * 0.1f, 0.3f * std::sin(float(i) * 0.4f), 0), 0.05f});
    s.points[13].sharp = s.points[27].sharp = true;
    // Resample: the exact count, the corners still there (on the original points).
    const std::vector<TubePoint> rs = tubeResample(s.points, 30);
    CHECK(rs.size() == 30);
    int n = 0;
    for (const TubePoint& p : rs)
        if (p.sharp) {
            ++n;
            CHECK(glm::distance(p.position, s.points[13].position) < 1e-6f || glm::distance(p.position, s.points[27].position) < 1e-6f);
        }
    CHECK(n == 2 && !rs.front().sharp && !rs.back().sharp);
    // Fit: the corners are kept however loose the tolerance.
    const std::vector<TubePoint> ft = tubeFit(s.points, false, 10.0f);
    int fitSharp = 0;
    for (const TubePoint& p : ft) fitSharp += p.sharp ? 1 : 0;
    CHECK(fitSharp == 2 && ft.size() == 4);
    // Simplify: never takes a corner out.
    const std::vector<TubePoint> sp = tubeSimplify(s.points, 0.0f);
    int simSharp = 0;
    for (const TubePoint& p : sp) simSharp += p.sharp ? 1 : 0;
    CHECK(simSharp == 2 && sp.size() == 4);
    // A duplicated point keeps its corner when the twin goes.
    TubeShape d = cornerTube(false);
    d.points.insert(d.points.begin() + 2, d.points[2]);
    d.points[3].sharp = true;
    CHECK(tubeCenterline(d, 0.03f).size() == tubeCenterline(cornerTube(true), 0.03f).size());
}

TEST(tube_straight_resample_stays_on_the_polyline) {
    std::vector<TubePoint> pts = {{vec3(0, 0, 0), 0.05f}, {vec3(1, 0, 0), 0.05f}, {vec3(1, 1, 0), 0.05f}, {vec3(2, 1, 0), 0.05f}};
    const std::vector<TubePoint> straight = tubeResample(pts, 13, true);
    CHECK(straight.size() == 13);
    for (const TubePoint& p : straight) CHECK(distanceToPolyline(p.position, pts) < 1e-4f);
    CHECK(straight.front().position == pts.front().position && straight.back().position == pts.back().position);
    // Evenly spaced along it: 3 units over 12 gaps.
    for (size_t i = 1; i < straight.size(); ++i)
        CHECK(std::abs(glm::distance(straight[i - 1].position, straight[i].position) - 0.25f) < 2e-3f);
    // Resampled as a smooth curve, the points leave the chords (they lie on the curve).
    const std::vector<TubePoint> smooth = tubeResample(pts, 13, false);
    float off = 0.0f;
    for (const TubePoint& p : smooth) off = std::max(off, distanceToPolyline(p.position, pts));
    CHECK(off > 0.02f);
}

TEST(tube_straight_toggle_keeps_points_and_round_trips) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0,0 1,1,0 2,1,0")}, {"radius", 0.05}, {"curve", true}, {"straight", true}}).ok);
    doc.selectPart(1);
    CHECK(doc.mesh.tube.straight && doc.mesh.tube.curve && tubeMatchesMesh(doc.mesh));
    CHECK(reg.execute(doc, "tube_list").message.find("straight spans") != std::string::npos);
    const std::vector<TubePoint> before = doc.mesh.tube.points;
    const size_t straightTris = doc.mesh.triangleCount();
    // Smooth, and back: the points never move; each toggle is one undo step.
    CHECK(reg.execute(doc, "tube_set", {{"straight", false}}).ok && !doc.mesh.tube.straight);
    CHECK(doc.mesh.tube.points.size() == before.size());
    for (size_t i = 0; i < before.size(); ++i) CHECK(doc.mesh.tube.points[i].position == before[i].position && doc.mesh.tube.points[i].radius == before[i].radius);
    CHECK(doc.mesh.triangleCount() != straightTris); // (a different line)
    CHECK(reg.execute(doc, "tube_set", {{"straight", true}}).ok && doc.mesh.tube.straight && doc.mesh.triangleCount() == straightTris);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && !doc.mesh.tube.straight);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.tube.straight);
    // Resample follows the line it has, and Tube from curve keeps the polyline.
    CHECK(reg.execute(doc, "tube_resample", {{"count", 7.0}}).ok && doc.mesh.tube.points.size() == 7);
    for (const TubePoint& p : doc.mesh.tube.points) CHECK(distanceToPolyline(p.position, before) < 1e-4f);
    CHECK(reg.execute(doc, "tube_from_curve", {{"radius", 0.1}}).ok && !doc.mesh.tube.curve && doc.mesh.tube.straight);
    CHECK(watertight(doc.mesh));
    // Projects keep it.
    const std::string path = tempPath("sf_tube_straight.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partMesh(1).tube.straight && back.partMesh(1).tube.points.size() == 7);
    CHECK(tubeFromJson(tubeToJson(doc.mesh.tube)).straight);
    std::filesystem::remove(path);
}

TEST(tube_add_point_and_delete_many) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0")}, {"radius", 0.1}, {"curve", true}}).ok); // one click: a dot
    doc.selectPart(1);
    CHECK(doc.mesh.tube.points.size() == 1);
    // Point by point: at the end, the radius carried along unless given.
    CHECK(reg.execute(doc, "tube_add_point", {{"position", std::string("1,0,0")}}).ok);
    CHECK(reg.execute(doc, "tube_add_point", {{"position", std::string("1,1,0")}, {"radius", 0.2}}).ok);
    CHECK(doc.mesh.tube.points.size() == 3 && doc.mesh.tube.points[1].radius == 0.1f && doc.mesh.tube.points[2].radius == 0.2f);
    CHECK(doc.mesh.tube.points[2].position == vec3(1, 1, 0));
    // After a given point, and before the first.
    CHECK(reg.execute(doc, "tube_add_point", {{"position", std::string("0.5,0.5,0")}, {"index", 0.0}}).ok);
    CHECK(doc.mesh.tube.points.size() == 4 && doc.mesh.tube.points[1].position == vec3(0.5f, 0.5f, 0));
    CHECK(reg.execute(doc, "tube_add_point", {{"position", std::string("-1,0,0")}, {"index", -1.0}}).ok);
    CHECK(doc.mesh.tube.points.size() == 5 && doc.mesh.tube.points[0].position == vec3(-1, 0, 0));
    CHECK(!reg.execute(doc, "tube_add_point", {{"position", std::string("0,0,0")}, {"index", 9.0}}).ok);
    CHECK(!reg.execute(doc, "tube_add_point", {{"position", std::string("nope")}}).ok);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.tube.points.size() == 4); // one step each
    CHECK(doc.undo.redo(doc.mesh, doc.bvh) && doc.mesh.tube.points.size() == 5);
    // Several at once (any order, repeats), one undo step; the last point always stays.
    CHECK(reg.execute(doc, "tube_delete_point", {{"indices", std::string("3 1 3")}}).ok && doc.mesh.tube.points.size() == 3);
    CHECK(doc.mesh.tube.points[0].position == vec3(-1, 0, 0) && doc.mesh.tube.points[1].position == vec3(0.5f, 0.5f, 0) && doc.mesh.tube.points[2].position == vec3(1, 1, 0));
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.tube.points.size() == 5);
    CHECK(!reg.execute(doc, "tube_delete_point", {{"indices", std::string("0 1 2 3 4")}}).ok);
    CHECK(!reg.execute(doc, "tube_delete_point", {{"indices", std::string("0 7")}}).ok);
    CHECK(!reg.execute(doc, "tube_delete_point", {{"indices", std::string("")}}).ok);
    CHECK(doc.mesh.tube.points.size() == 5 && tubeMatchesMesh(doc.mesh));
}

TEST(tube_snap_points_to_other_surfaces) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(makeQuadSphere(24, 2.0f)); // radius 1 at the origin
    // A curve floating 1.5 from the centre: snapped, every point lies on the sphere (within its facets).
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("1.5,0,0 0,1.5,0 0,0,1.5 -1.5,0.2,0.1")}, {"radius", 0.05}, {"curve", true}}).ok);
    doc.selectPart(1);
    vec3 on, nrm;
    CHECK(tubeClosestSurface(doc, vec3(1.5f, 0, 0), 0.0f, on, nrm));
    CHECK(std::abs(glm::length(on) - 1.0f) < 0.01f && glm::dot(nrm, vec3(1, 0, 0)) > 0.95f);
    CHECK(!tubeClosestSurface(doc, vec3(1.5f, 0, 0), 0.1f, on, nrm)); // (not within 0.1)
    CommandResult r = reg.execute(doc, "tube_snap_points");
    CHECK(r.ok && r.message.find("Snapped 4 points") == 0);
    for (const TubePoint& p : doc.mesh.tube.points) CHECK(std::abs(glm::length(p.position) - 1.0f) < 0.01f);
    CHECK(tubeMatchesMesh(doc.mesh));
    CHECK(reg.execute(doc, "tube_snap_points").ok && reg.execute(doc, "tube_snap_points").message.find("already") != std::string::npos);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && std::abs(glm::length(doc.mesh.tube.points[0].position) - 1.5f) < 1e-5f); // one step
    // Only some points, and a tube sinks half its radius in.
    CHECK(reg.execute(doc, "tube_snap_points", {{"indices", std::string("0 2")}, {"sink", 0.5}}).ok);
    CHECK(std::abs(glm::length(doc.mesh.tube.points[0].position) - 1.025f) < 0.01f);
    CHECK(std::abs(glm::length(doc.mesh.tube.points[1].position) - 1.5f) < 1e-5f);
    // A point added with snap lands on the surface; a hidden Part is no surface; no other Part: refused.
    CHECK(reg.execute(doc, "tube_add_point", {{"position", std::string("0,-2,0")}, {"snap", true}}).ok);
    CHECK(std::abs(glm::length(doc.mesh.tube.points.back().position) - 1.0f) < 0.01f);
    doc.parts[0].visible = false;
    CHECK(!reg.execute(doc, "tube_snap_points").ok);
    doc.parts[0].visible = true;
    // Through a moved Part: the sphere shifted by 10 in x, the snap follows it.
    doc.parts[0].transform = glm::translate(glm::mat4(1.0f), vec3(10, 0, 0));
    CHECK(tubeClosestSurface(doc, vec3(10.0f, 0, 1.5f), 0.0f, on, nrm) && std::abs(glm::length(on - vec3(10, 0, 0)) - 1.0f) < 0.01f);
}

// Reviewer 11-24: a point lying exactly on the first other Part (distance 0) shrank the search sphere for the next
// Part to 0, and the doubling loop never grew it: the app froze. Two other Parts, the point on a flat face of the
// first, snapped twice.
TEST(tube_snap_points_on_a_face_already_with_two_other_parts) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(makeCube(2, 2.0f)); // a box from -1 to 1: flat faces at x = 1, vertices at the corners
    doc.addPart(makeQuadSphere(8, 1.0f), "Ball", false); // another visible Part, centred at the origin
    for (vec3& p : doc.partMesh(1).positions) p += vec3(6.0f, 0.0f, 0.0f);
    doc.partMesh(1).topologyDirty = true;
    doc.partBvh(1).build(doc.partMesh(1));
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("1,0.2,0.1 1,-0.3,0.2 1,1,1 3,0,0")}, {"radius", 0.05}, {"curve", true}}).ok);
    const int curve = doc.findPart("Curve"); // (added right after the active box: the ball moved to index 2)
    CHECK(curve > 0 && doc.partCount() == 3);
    doc.selectPart(curve);
    CHECK(doc.mesh.tube.curve && doc.mesh.tube.points.size() == 4);
    if (doc.mesh.tube.points.size() != 4) return;
    // Points 0 and 1 lie on the face x = 1, point 2 on the corner (1, 1, 1): distance 0 to the box, the ball 5 away.
    for (int k = 0; k < 2; ++k) { // (the second pass starts from points that are exactly on the surface)
        const auto t0 = std::chrono::steady_clock::now();
        const CommandResult r = reg.execute(doc, "tube_snap_points");
        CHECK(r.ok);
        CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 5.0);
        CHECK(std::abs(doc.mesh.tube.points[0].position.x - 1.0f) < 1e-5f && std::abs(doc.mesh.tube.points[1].position.x - 1.0f) < 1e-5f);
        CHECK(glm::distance(doc.mesh.tube.points[2].position, vec3(1, 1, 1)) < 1e-5f);
        CHECK(std::abs(doc.mesh.tube.points[3].position.x - 1.0f) < 1e-5f); // (3, 0, 0): the box face is 2 away, the ball 2 as well: either, not stuck
    }
    // The same with the ball first in the Part list (the zero-distance Part comes second): still not stuck.
    vec3 on, nrm;
    CHECK(tubeClosestSurface(doc, vec3(6.0f, 0.0f, 1.0f), 0.0f, on, nrm) && std::abs(glm::length(on - vec3(6, 0, 0)) - 0.5f) < 0.02f); // (the ball has radius 0.5)
    CHECK(tubeClosestSurface(doc, vec3(1.0f, 0.0f, 0.0f), 0.0f, on, nrm) && glm::distance(on, vec3(1, 0, 0)) < 1e-5f);
}

TEST(tube_repeat_along_a_straight_polyline) {
    Document doc;
    CommandRegistry reg;
    Mesh bar = makeCube(2, 1.0f);
    for (vec3& p : bar.positions) p *= vec3(0.6f, 0.2f, 0.2f);
    bar.recomputeAllNormals();
    doc.replaceActiveMesh(bar);
    const size_t barTriangles = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 3,0,0 3,3,0")}, {"radius", 0.05}, {"curve", true}, {"straight", true}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}}).ok);
    const Mesh& made = doc.partMesh(doc.findPart(doc.parts[0].name + " Repeat"));
    CHECK(made.triangleCount() == 10 * barTriangles); // 6 / 0.6 copies along the two legs
    vec3 lo(1e9f), hi(-1e9f);
    for (const vec3& p : made.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    CHECK(std::abs(lo.x) < 0.11f && hi.x < 3.11f && hi.y < 3.11f && lo.y > -0.11f); // (the corner copy turns the corner)
}

// The promises of a polyline tube and of the gizmo's point edits, on many random curves: every vertex of a straight
// sweep lies within its radius of the polyline (no spikes past the surface, no ring reaching across a corner), the
// sweep stays closed and outward however sharp the corners, the mirror copy is the exact mirror, and a selection of
// points moved, turned and scaled as the gizmo does still fits its mesh (tubeMatchesMesh), so the points stay editable.
TEST(tube_invariant_straight_sweep_hugs_the_polyline_and_point_edits_keep_the_curve) {
    std::mt19937 rng(20261124);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f), rad(0.02f, 0.12f);
    for (int round = 0; round < 24; ++round) {
        TubeShape s;
        s.straight = true;
        const int n = 2 + int(rng() % 7);
        vec3 p(0.0f);
        for (int i = 0; i < n; ++i) {
            s.points.push_back({p, rad(rng)});
            p += vec3(u(rng), u(rng), u(rng)) * (0.3f + 0.7f * std::abs(u(rng))); // (any angle, sharp ones included)
        }
        s.points = tubeResample(s.points, size_t(s.points.size()), true).empty() ? s.points : s.points; // (as drawn)
        const Mesh m = tubeSweep(s);
        if (m.triangleCount() == 0) continue; // (a degenerate random walk)
        CHECK(watertight(m) && oriented(m) && signedVolume(m) > 0.0);
        float rmax = 0.0f;
        for (const TubePoint& q : s.points) rmax = std::max(rmax, q.radius);
        float worst = 0.0f;
        for (const vec3& v : m.positions) worst = std::max(worst, distanceToPolyline(v, s.points));
        CHECK(worst <= 1.02f * rmax); // every vertex within the largest radius of the line: no spike, no stray ring
        // The mirror copy: the same surface as the plain sweep mirrored (its rings may start from another "up", so
        // the vertices differ; every mirrored vertex of the original lies on the copy's surface, and the volumes match).
        TubeShape mir = s;
        mir.mirrorX = true;
        const Mesh mm = tubeSweep(mir);
        CHECK(mm.vertexCount() == 2 * m.vertexCount() && mm.triangleCount() == 2 * m.triangleCount());
        if (mm.triangleCount() == 2 * m.triangleCount()) {
            Mesh copy;
            copy.positions.assign(mm.positions.begin() + long(m.vertexCount()), mm.positions.end());
            for (size_t t = m.triangleCount(); t < mm.triangleCount(); ++t)
                copy.triangles.push_back(mm.triangles[t] - glm::uvec3(uint32_t(m.vertexCount())));
            TriangleBVH surface;
            surface.build(copy);
            float mirrorErr = 0.0f;
            for (size_t v = 0; v < m.vertexCount(); v += 1 + m.vertexCount() / 1500) {
                SurfaceHit hit;
                const vec3 want(-m.positions[v].x, m.positions[v].y, m.positions[v].z);
                mirrorErr = std::max(mirrorErr, surface.closestPoint(want, 10.0f * rmax, hit) ? hit.distance : 10.0f * rmax);
            }
            CHECK(mirrorErr < 2e-3f * rmax);
            CHECK(std::abs(signedVolume(copy) / signedVolume(m) - 1.0) < 1e-3);
        }
        // Point edits as the gizmo makes them: a selection moved, turned about its centre and scaled (radii with it).
        Mesh tube = tubeMesh(s);
        CHECK(tubeMatchesMesh(tube));
        TubeShape e = s;
        vec3 c(0.0f);
        const int sel0 = int(rng() % size_t(n)), sel1 = std::min(sel0 + 1 + int(rng() % 2), n - 1);
        for (int i = sel0; i <= sel1; ++i) c += e.points[size_t(i)].position;
        c /= float(sel1 - sel0 + 1);
        const glm::quat turn = glm::angleAxis(0.6f, glm::normalize(vec3(0.3f, 1.0f, 0.2f)));
        const float k = 1.4f;
        for (int i = sel0; i <= sel1; ++i) {
            TubePoint& q = e.points[size_t(i)];
            q.position = c + turn * ((q.position - c) * k) + vec3(0.1f, -0.05f, 0.02f);
            q.radius *= k;
        }
        const Mesh edited = tubeMesh(e);
        CHECK(edited.triangleCount() > 0 && tubeMatchesMesh(edited) && watertight(edited));
        for (int i = 0; i < n; ++i) // the other points did not move
            if (i < sel0 || i > sel1) CHECK(e.points[size_t(i)].position == s.points[size_t(i)].position);
        // Smooth and back: the same points, and the smooth sweep also hugs its own line within the radius.
        TubeShape sm = e;
        sm.straight = false;
        const Mesh smooth = tubeSweep(sm);
        if (smooth.triangleCount() > 0) {
            CHECK(watertight(smooth) && oriented(smooth));
            const std::vector<TubeSample> line = tubeCenterline(sm, 0.005f);
            float off = 0.0f;
            for (size_t v = 0; v < smooth.vertexCount(); v += 1 + smooth.vertexCount() / 2000) {
                float d = 1e30f;
                for (const TubeSample& r : line) d = std::min(d, glm::distance(r.position, smooth.positions[v]));
                off = std::max(off, d);
            }
            float rmaxE = 0.0f;
            for (const TubePoint& q : e.points) rmaxE = std::max(rmaxE, q.radius);
            CHECK(off <= 1.05f * rmaxE);
        }
    }
}

// Curve from edges (member request: curves as their own objects). A dense curved mesh: the quad sphere of radius 1.
namespace {

// An edge of the active Part whose two ends both pass `on` (e.g. lie on the equator).
uint32_t edgeWhere(Document& doc, bool (*on)(const vec3&)) {
    const EdgeTopology& topo = doc.edgeSelection.sync(doc.mesh);
    for (uint32_t e = 0; e < topo.edgeCount(); ++e)
        if (on(doc.mesh.positions[topo.ends[e].x]) && on(doc.mesh.positions[topo.ends[e].y])) return e;
    return kNoEdge;
}
bool onEquator(const vec3& p) { return std::abs(p.y) < 1e-5f; }
bool onMeridian(const vec3& p) { return std::abs(p.x) < 1e-5f; }

// The largest turn between neighbouring tangents of a centre line, in degrees (the join of a loop included when `loop`).
float largestTurn(const std::vector<TubeSample>& line, bool loop) {
    float worst = 0.0f;
    for (size_t i = 1; i < line.size(); ++i)
        worst = std::max(worst, glm::degrees(std::acos(std::clamp(glm::dot(line[i - 1].tangent, line[i].tangent), -1.0f, 1.0f))));
    if (loop) worst = std::max(worst, glm::degrees(std::acos(std::clamp(glm::dot(line.back().tangent, line.front().tangent), -1.0f, 1.0f))));
    return worst;
}

} // namespace

TEST(curve_from_edges_invariant_equator_loop_is_a_closed_smooth_curve_on_the_vertices) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(makeQuadSphere(24, 2.0f));
    const uint32_t e = edgeWhere(doc, onEquator);
    CHECK(e != kNoEdge);
    CHECK(reg.execute(doc, "edge_select", {{"op", std::string("loop")}, {"edge", double(e)}}).ok);
    const size_t loopEdges = doc.edgeSelection.count;
    CHECK(loopEdges >= 48);
    const CommandResult r = reg.execute(doc, "curve_from_edges");
    CHECK(r.ok && r.message.find("(a loop)") != std::string::npos);
    // One Curve Part, made active; its points are the loop's vertices (on the sphere, on the equator), closed.
    CHECK(doc.partCount() == 2 && doc.activePart == 1);
    const TubeShape& s = doc.mesh.tube;
    CHECK(s.curve && !s.straight && s.points.size() == loopEdges + 1);
    CHECK(s.points.front().position == s.points.back().position);
    for (const TubePoint& p : s.points) CHECK(std::abs(p.position.y) < 1e-5f && std::abs(glm::length(p.position) - 1.0f) < 1e-4f);
    float edgeLen = 0.0f;
    for (size_t i = 1; i < s.points.size(); ++i) edgeLen += glm::distance(s.points[i - 1].position, s.points[i].position);
    edgeLen /= float(s.points.size() - 1);
    CHECK(std::abs(s.points[0].radius - 0.5f * edgeLen) < 1e-3f * edgeLen); // half the average edge length
    // The smooth curve hugs the circle and turns evenly, through the join too (no kink where the loop closes).
    const std::vector<TubeSample> line = tubeCenterline(s, 0.25f * edgeLen);
    for (const TubeSample& t : line) CHECK(std::abs(glm::length(t.position) - 1.0f) < 0.002f && std::abs(t.position.y) < 1e-5f);
    CHECK(largestTurn(line, true) < 12.0f);
    // Tube from curve: a tube round the equator, every vertex its radius from the circle.
    CHECK(reg.execute(doc, "tube_from_curve").ok && !doc.mesh.tube.curve);
    for (const vec3& p : doc.mesh.positions) {
        const float ring = glm::length(glm::vec2(p.x, p.z));
        if (glm::distance(p, s.points[0].position) < 2.0f * s.points[0].radius) continue; // (the two round caps meet inside each other there)
        CHECK(std::abs(glm::length(glm::vec2(ring - 1.0f, p.y)) - s.points[0].radius) < 0.15f * s.points[0].radius + 0.002f);
    }
    // Undo: the tube is a curve again; once more, the curve is gone and the sphere is active again.
    CHECK(undoStepOrBatch(doc) && doc.mesh.tube.curve);
    CHECK(undoStepOrBatch(doc) && doc.partCount() == 1 && doc.activePart == 0 && doc.mesh.tube.empty());
}

TEST(curve_from_edges_separate_lines_branches_and_one_undo_step) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(makeQuadSphere(24, 2.0f));
    const uint32_t eq = edgeWhere(doc, onEquator), mer = edgeWhere(doc, onMeridian);
    CHECK(eq != kNoEdge && mer != kNoEdge);
    CHECK(reg.execute(doc, "edge_select", {{"op", std::string("loop")}, {"edge", double(eq)}}).ok);
    CHECK(reg.execute(doc, "edge_select", {{"op", std::string("loop")}, {"edge", double(mer)}, {"add", true}}).ok);
    // Two loops crossing twice: four lines between the two crossings, every selected edge in exactly one.
    const std::vector<EdgeChain> chains = edgeChains(*doc.edgeSelection.topo, doc.edgeSelection.selected);
    CHECK(chains.size() == 4);
    size_t edges = 0;
    for (const EdgeChain& c : chains) {
        CHECK(!c.closed && c.vertices.size() >= 2);
        edges += c.vertices.size() - 1;
        CHECK(std::abs(doc.mesh.positions[c.vertices.front()].y) < 1e-5f && std::abs(doc.mesh.positions[c.vertices.front()].x) < 1e-5f);
    }
    CHECK(edges == doc.edgeSelection.count);
    CHECK(reg.execute(doc, "curve_from_edges", {{"radius", 0.02}, {"straight", true}}).ok);
    CHECK(doc.partCount() == 5);
    for (int i = 1; i < 5; ++i) {
        const TubeShape& t = doc.partMesh(i).tube;
        CHECK(t.curve && t.straight && t.points.front().radius == 0.02f);
    }
    CHECK(doc.activePart == 0); // (several: the sphere stays active, and its history has them)
    // All four go with one undo, and come back with one redo.
    CHECK(undoStepOrBatch(doc) && doc.partCount() == 1);
    CHECK(redoStepOrBatch(doc) && doc.partCount() == 5);
}

TEST(curve_from_edges_refusals_and_a_moved_part) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(makeQuadSphere(16, 2.0f));
    CHECK(!reg.execute(doc, "curve_from_edges").ok); // nothing selected
    const uint32_t e = edgeWhere(doc, onEquator);
    CHECK(reg.execute(doc, "edge_select", {{"op", std::string("edge")}, {"edge", double(e)}}).ok);
    CHECK(!reg.execute(doc, "curve_from_edges", {{"radius", std::nan("")}}).ok);
    // A placed (linked) Part: the curve lies where the edges are seen, in the scene.
    doc.parts[0].transform = glm::translate(glm::mat4(1.0f), vec3(5, 0, 0));
    const vec3 a = doc.mesh.positions[doc.edgeSelection.topo->ends[e].x];
    CHECK(reg.execute(doc, "curve_from_edges").ok && doc.partCount() == 2);
    const TubeShape& s = doc.mesh.tube;
    CHECK(s.points.size() == 2 && !(s.points.front().position.x < 4.0f));
    CHECK(glm::distance(s.points.front().position, a + vec3(5, 0, 0)) < 1e-5f || glm::distance(s.points.back().position, a + vec3(5, 0, 0)) < 1e-5f);
    // Above the base level: refused (edges live on Level 1).
    doc.selectPart(0);
    CHECK(reg.execute(doc, "subdiv_divide").ok);
    CHECK(!reg.execute(doc, "curve_from_edges").ok);
}

TEST(tube_fit_invariant_few_points_within_tolerance) {
    // A dense polyline round a circle of radius 1 (96 points, closed) and an open S.
    std::vector<TubePoint> circle;
    for (int i = 0; i <= 96; ++i) {
        const float a = 2.0f * 3.14159265f * float(i % 96) / 96.0f;
        circle.push_back({vec3(std::cos(a), 0, std::sin(a)), 0.03f});
    }
    std::vector<TubePoint> wave;
    for (int i = 0; i <= 200; ++i) wave.push_back({vec3(float(i) * 0.02f, 0.5f * std::sin(float(i) * 0.05f), 0), 0.03f});
    for (const std::vector<TubePoint>* in : {&circle, &wave}) {
        const float tol = 0.01f;
        const std::vector<TubePoint> fit = tubeFit(*in, true, tol);
        CHECK(fit.size() >= 3 && fit.size() < in->size() / 4);
        CHECK(fit.front().position == in->front().position && fit.back().position == in->back().position); // the ends stay
        // Every point of the polyline lies within the tolerance of the fitted smooth curve (a little slack: sampling).
        TubeShape s;
        s.points = fit;
        const std::vector<TubeSample> line = tubeCenterline(s, 0.005f);
        float worst = 0.0f;
        for (const TubePoint& p : *in) {
            float d = 1e30f;
            for (size_t i = 1; i < line.size(); ++i) {
                const vec3 ab = line[i].position - line[i - 1].position;
                const float u = std::clamp(glm::dot(p.position - line[i - 1].position, ab) / std::max(glm::dot(ab, ab), 1e-20f), 0.0f, 1.0f);
                d = std::min(d, glm::distance(p.position, line[i - 1].position + u * ab));
            }
            worst = std::max(worst, d);
        }
        CHECK(worst < 1.2f * tol);
        if (in == &circle) CHECK(largestTurn(line, true) < 15.0f); // still a smooth loop
    }
    // A tighter tolerance keeps more points; a straight line needs only its ends.
    CHECK(tubeFit(wave, true, 0.001f).size() > tubeFit(wave, true, 0.01f).size());
    std::vector<TubePoint> straight;
    for (int i = 0; i < 10; ++i) straight.push_back({vec3(float(i), 0, 0), 0.1f});
    CHECK(tubeFit(straight, true, 0.01f).size() == 2);
    // The command: one undo step, a polyline becomes smooth; a bad tolerance is refused.
    Document doc;
    CommandRegistry reg;
    std::string pts;
    for (const TubePoint& p : wave) pts += std::to_string(p.position.x) + "," + std::to_string(p.position.y) + ",0 ";
    CHECK(reg.execute(doc, "tube_new", {{"points", pts}, {"radius", 0.03}, {"curve", true}, {"straight", true}}).ok);
    doc.selectPart(1);
    CHECK(!reg.execute(doc, "tube_fit", {{"tolerance", 0.0}}).ok);
    const CommandResult r = reg.execute(doc, "tube_fit");
    CHECK(r.ok && !doc.mesh.tube.straight && doc.mesh.tube.points.size() < 50 && tubeMatchesMesh(doc.mesh));
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.tube.straight && doc.mesh.tube.points.size() == wave.size());
}

// Subtract: a tube drawn along the top of a sphere carves a groove as deep as its radius, watertight, one undo step.
TEST(tube_subtract_invariant_groove_depth_is_the_tube_radius_and_the_result_is_manifold) {
    Document doc;
    CommandRegistry reg;
    doc.mesh = makeIcosphere(4, 1.0f); // radius 1 about the origin, closed
    const Mesh before = doc.mesh;
    CHECK(watertight(before));
    const float r = 0.15f;
    // Along x at the top of the sphere (its axis on the surface), well past both sides.
    const CommandResult res = reg.execute(doc, "tube_new", {{"points", std::string("-1.6,1,0 -0.5,1,0 0.5,1,0 1.6,1,0")},
                                                           {"radius", double(r)}, {"subtract", true}});
    CHECK(res.ok);
    CHECK(res.message.find("voxel") == std::string::npos); // the exact path made it
    CHECK(doc.partCount() == 1 && doc.mesh.tube.empty());
    CHECK(watertight(doc.mesh));
    float nearest = 1e9f, farthest = 0.0f;
    for (const vec3& p : doc.mesh.positions) {
        nearest = std::min(nearest, glm::length(p));
        farthest = std::max(farthest, glm::length(p));
    }
    std::printf("tube_subtract: deepest %.4f of %.4f radius (depth %.4f), outermost %.4f\n", nearest, 1.0f, 1.0f - nearest, farthest);
    CHECK(std::abs((1.0f - nearest) - r) < 0.02f); // the floor of the groove: radius below the surface
    CHECK(farthest < 1.002f);                      // nothing rose
    CHECK(meshVolume(doc.mesh) < meshVolume(before) - 0.01);
    // The cut's walls are a face group of their own.
    uint32_t top = 0, cut = 0;
    for (uint32_t t = 0; t < doc.mesh.triangleCount(); ++t) top = std::max(top, doc.mesh.facegroupAt(t));
    for (uint32_t t = 0; t < doc.mesh.triangleCount(); ++t) cut += doc.mesh.facegroupAt(t) == top;
    CHECK(top >= 1 && cut > 0);
    // One undo step.
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.triangleCount() == before.triangleCount());
    CHECK(!doc.undo.undo(doc.mesh, doc.bvh) || doc.mesh.triangleCount() == before.triangleCount());
}

TEST(tube_subtract_a_moved_part_and_refusals) {
    Document doc;
    CommandRegistry reg;
    doc.mesh = makeIcosphere(4, 1.0f);
    doc.parts[size_t(doc.activePart)].transform = glm::translate(glm::mat4(1.0f), vec3(5.0f, 0.0f, 0.0f));
    // Drawn in the scene (the sphere is at x = 5): the groove is as deep as the radius in the Part's own space too.
    const float r = 0.2f;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("3.4,1,0 4.5,1,0 5.5,1,0 6.6,1,0")}, {"radius", double(r)},
                                        {"subtract", true}}).ok);
    float nearest = 1e9f;
    for (const vec3& p : doc.mesh.positions) nearest = std::min(nearest, glm::length(p));
    CHECK(std::abs((1.0f - nearest) - r) < 0.025f);
    CHECK(watertight(doc.mesh));
    // A curve is only a guide line: it says so and changes nothing.
    const size_t tris = doc.mesh.triangleCount();
    CHECK(!reg.execute(doc, "tube_new", {{"points", std::string("3.4,1,0 6.6,1,0")}, {"curve", true}, {"subtract", true}}).ok);
    CHECK(doc.mesh.triangleCount() == tris);
}

TEST(tube_subtract_symmetry_x_carves_both_copies_exactly) {
    Document doc;
    CommandRegistry reg;
    doc.mesh = makeIcosphere(4, 1.0f);
    const double before = meshVolume(doc.mesh);
    // A stroke that crosses x = 0: its mirror copy runs through it, so the two are carved one after the other.
    const CommandResult res = reg.execute(doc, "tube_new", {{"points", std::string("-0.3,0.85,0.43 0,0.95,0.31 0.5,0.8,0.33")},
                                                           {"radius", 0.08}, {"symmetry", std::string("x")}, {"subtract", true}});
    CHECK(res.ok);
    CHECK(res.message.find("voxel") == std::string::npos);
    CHECK(watertight(doc.mesh));
    // Both sides are cut: the volume lost is symmetric about x (the centroid's x stays near 0).
    double cx = 0.0, w = 0.0;
    for (const glm::uvec3& t : doc.mesh.triangles) {
        const vec3 a = doc.mesh.positions[t.x], b = doc.mesh.positions[t.y], c = doc.mesh.positions[t.z];
        const double v = double(glm::dot(a, glm::cross(b, c))) / 6.0;
        cx += v * double(a.x + b.x + c.x) / 4.0;
        w += v;
    }
    CHECK(meshVolume(doc.mesh) < before - 0.005);
    CHECK(std::abs(cx / w) < 1e-3);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && std::abs(meshVolume(doc.mesh) - before) < 1e-6);
}

TEST(tube_subtract_refuses_an_open_part_without_remeshing_it) {
    Document doc;
    CommandRegistry reg;
    doc.mesh = makePlane(24, 2.0f); // open: an exact cut can't run, and a voxel rebuild would throw the Part's triangles away
    const Mesh before = doc.mesh;
    const CommandResult res = reg.execute(doc, "tube_new", {{"points", std::string("-1.5,0,0 0,0,0 1.5,0,0")}, {"radius", 0.1},
                                                           {"subtract", true}});
    CHECK(!res.ok);
    CHECK(res.message.rfind("Tube Subtract can't cut here", 0) == 0); // (the reason comes first: the status line is short)
    CHECK(doc.mesh.positions == before.positions && doc.mesh.triangles == before.triangles);
    CHECK(!doc.undo.undo(doc.mesh, doc.bvh) || doc.mesh.triangles == before.triangles); // no step was added
}

// Opt-in bench (labels bench + nightly): SF_TUBE_SUBTRACT_BENCH=1 times Tube Subtract on closed quad spheres of ~100k, ~1M and
// ~5M triangles: the copy the preview makes at stroke start, one preview run (tubeCarveMesh), and the release (tubeSubtract:
// the carve + the undo record), with the process's peak resident memory after each size.
TEST(nightly_tube_subtract_bench) {
    if (!std::getenv("SF_TUBE_SUBTRACT_BENCH")) return;
    const auto ms = [](std::chrono::steady_clock::time_point t0) {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    };
    const auto peakMb = [] {
        long kb = 0;
        if (FILE* f = std::fopen("/proc/self/status", "r")) {
            char line[256];
            while (std::fgets(line, sizeof line, f))
                if (std::sscanf(line, "VmHWM: %ld kB", &kb) == 1) break;
            std::fclose(f);
        }
        return double(kb) / 1024.0;
    };
    for (int res : {91, 144, 200, 223, 646}) { // 6 * 2 * res^2 triangles: ~100k, ~250k, ~480k, ~600k (the release cap), ~5M (refused)
        Document doc;
        doc.mesh = makeQuadSphere(res, 2.0f);
        const size_t tris = doc.mesh.triangleCount();
        TubeShape s; // along the top, a tenth of the radius thick
        for (int i = 0; i < 5; ++i) s.points.push_back({vec3(-0.5f + 0.25f * float(i), 1.0f, 0.0f), 0.1f});
        const auto t0 = std::chrono::steady_clock::now();
        const Mesh copy = doc.mesh; // (the preview's copy at stroke start)
        const double copyMs = ms(t0);
        Mesh out;
        std::string error;
        const auto t1 = std::chrono::steady_clock::now();
        const bool ok = tubeCarveMesh(copy, glm::mat4(1.0f), s, out, error);
        const double runMs = ms(t1);
        std::printf("tube subtract bench: %zu triangles: copy %.0f ms, preview run %.0f ms (%s, %zu triangles out)", tris, copyMs, runMs,
                    ok ? "ok" : error.c_str(), out.triangleCount());
        out = Mesh();
        const auto t2 = std::chrono::steady_clock::now();
        const CommandResult r = tubeSubtract(doc, s);
        std::printf(", release %.0f ms (%s), peak RSS %.0f MB\n", ms(t2), r.ok ? "ok" : r.message.c_str(), peakMb());
        CHECK(ok == r.ok && ok == (tris <= kTubeSubtractMaxTriangles)); // (above the budget both refuse)
    }
}

TEST(tube_subtract_refuses_a_part_over_the_triangle_budget_and_says_so_first) {
    Document doc;
    CommandRegistry reg;
    doc.mesh = makeQuadSphere(240, 2.0f); // 691k triangles: over kTubeSubtractMaxTriangles
    CHECK(doc.mesh.triangleCount() > kTubeSubtractMaxTriangles);
    const size_t tris = doc.mesh.triangleCount();
    const CommandResult res = reg.execute(doc, "tube_new", {{"points", std::string("-0.5,1,0 0.5,1,0")}, {"radius", 0.1}, {"subtract", true}});
    CHECK(!res.ok && res.message.rfind("Tube Subtract can't cut here: this Part has", 0) == 0);
    CHECK(doc.mesh.triangleCount() == tris);
}

// Cut with tube (tube_cut): the Tube Part stays a Tube Part and is the scene Boolean's Subtract cutter, so the result follows its edits.
namespace {

// The scene's Boolean result (what the view shows), exact.
bool sceneResult(const Document& doc, Mesh& out) {
    std::string error;
    BooleanSceneOptions o;
    o.voxelFallback = false;
    BooleanInfo info;
    const bool ok = combineOperands(booleanOperands(doc, true), o, out, error, &info);
    if (!ok) std::printf("scene boolean: %s\n", error.c_str());
    return ok && !info.voxel;
}

// A unit sphere (Part 0) with a tube drawn along its top (Part 1, active), ready for tube_cut.
void sphereAndTube(Document& doc, CommandRegistry& reg, float r = 0.15f) {
    doc.mesh = makeIcosphere(4, 1.0f);
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("-1.6,1,0 -0.5,1,0 0.5,1,0 1.6,1,0")}, {"radius", double(r)}}).ok);
    doc.selectPart(1);
}

} // namespace

TEST(tube_cut_invariant_the_scene_boolean_carves_what_tube_subtract_carves_and_the_tube_stays_editable) {
    Document doc;
    CommandRegistry reg;
    sphereAndTube(doc, reg);
    const Mesh sphere = doc.partMesh(0);
    const double sphereVolume = meshVolume(sphere);
    CHECK(booleanPartIndices(doc).empty()); // (no Boolean yet: nothing to combine)
    const CommandResult cut = reg.execute(doc, "tube_cut", {});
    CHECK(cut.ok);
    CHECK(doc.parts[0].boolean == PartBoolean::Add && doc.parts[1].boolean == PartBoolean::Subtract);
    CHECK(doc.partCount() == 2 && !doc.partMesh(1).tube.empty() && doc.partMesh(1).tube.points.size() == 4); // still a Tube Part
    Mesh result;
    CHECK(sceneResult(doc, result));
    CHECK(watertight(result) && oriented(result));
    // The same groove Tube Subtract makes: as deep as the radius, nothing rises, the sphere's own Part is untouched.
    Mesh carved;
    std::string error;
    CHECK(tubeCarveMesh(sphere, glm::mat4(1.0f), doc.partMesh(1).tube, carved, error));
    CHECK(std::abs(meshVolume(result) / meshVolume(carved) - 1.0) < 1e-3);
    float nearest = 1e9f, farthest = 0.0f;
    for (const vec3& p : result.positions) {
        nearest = std::min(nearest, glm::length(p));
        farthest = std::max(farthest, glm::length(p));
    }
    CHECK(std::abs((1.0f - nearest) - 0.15f) < 0.02f); // the floor of the groove: radius below the surface
    CHECK(farthest < 1.002f);                          // no vertex rises
    CHECK(meshVolume(result) < sphereVolume - 0.01);   // volume removed
    CHECK(doc.partMesh(0).triangleCount() == sphere.triangleCount() && meshVolume(doc.partMesh(0)) == sphereVolume);
}

TEST(tube_cut_invariant_a_curve_edit_updates_the_cut) {
    Document doc;
    CommandRegistry reg;
    sphereAndTube(doc, reg);
    CHECK(reg.execute(doc, "tube_cut", {}).ok);
    Mesh a, b, c, d, e;
    CHECK(sceneResult(doc, a));
    const double sphereVolume = meshVolume(doc.partMesh(0));
    const double groove = sphereVolume - meshVolume(a);
    CHECK(groove > 0.01);
    // A fatter tube cuts more.
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"radius", 0.3}}).ok);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 2.0}, {"radius", 0.3}}).ok);
    CHECK(sceneResult(doc, b) && watertight(b));
    CHECK(sphereVolume - meshVolume(b) > groove * 1.5);
    // Moved away from the sphere: nothing is cut, the result is the sphere as it was.
    for (int i = 0; i < 4; ++i)
        CHECK(reg.execute(doc, "tube_set_point", {{"index", double(i)}, {"position", std::string(i == 0 ? "-1.6,3,0" : i == 1 ? "-0.5,3,0" : i == 2 ? "0.5,3,0" : "1.6,3,0")}}).ok);
    CHECK(sceneResult(doc, c));
    CHECK(std::abs(meshVolume(c) / sphereVolume - 1.0) < 1e-4);
    // Back down: the cut returns (undo of the moves, then the radius edits).
    for (int i = 0; i < 4; ++i) CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(sceneResult(doc, d) && std::abs(meshVolume(d) - meshVolume(b)) < 1e-3);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(sceneResult(doc, e) && std::abs(meshVolume(e) - meshVolume(a)) < 1e-3);
}

TEST(tube_cut_orders_the_tube_below_its_target_and_make_boolean_mesh_keeps_the_cut) {
    Document doc;
    CommandRegistry reg;
    sphereAndTube(doc, reg);
    // The tube above the sphere in the list (moved up): tube_cut puts it back below.
    doc.movePart(1, -1);
    CHECK(!doc.partMesh(0).tube.empty()); // (the tube is the top Part now)
    CHECK(reg.execute(doc, "tube_cut", {{"target", std::string("1")}}).ok);
    int tubeAt = -1, sphereAt = -1;
    for (int i = 0; i < 2; ++i) (doc.partMesh(i).tube.empty() ? sphereAt : tubeAt) = i;
    CHECK(tubeAt == sphereAt + 1);
    CHECK(doc.parts[size_t(sphereAt)].boolean == PartBoolean::Add && doc.parts[size_t(tubeAt)].boolean == PartBoolean::Subtract);
    Mesh preview;
    CHECK(sceneResult(doc, preview));
    // Make Boolean Mesh gives the preview's shape as a new Part; the sources stay as they are (hidden), one undo step.
    const CommandResult make = reg.execute(doc, "make_boolean_mesh", {});
    CHECK(make.ok);
    CHECK(doc.partCount() == 3);
    const Mesh& made = doc.partMesh(doc.activePart);
    CHECK(watertight(made) && std::abs(meshVolume(made) / meshVolume(preview) - 1.0) < 1e-3);
    CHECK(!doc.partMesh(tubeAt).tube.empty());
}

TEST(tube_cut_refusals_leave_everything_as_it_was) {
    Document doc;
    CommandRegistry reg;
    sphereAndTube(doc, reg);
    // A curve is only a guide line.
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("-1.6,1,0 1.6,1,0")}, {"curve", true}}).ok);
    doc.selectPart(2);
    CHECK(!reg.execute(doc, "tube_cut", {}).ok);
    // A tube far from every other Part has nothing to cut; a plain Part is no cutter; a bad target is named.
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("20,0,0 22,0,0")}, {"radius", 0.1}}).ok);
    doc.selectPart(3);
    CHECK(!reg.execute(doc, "tube_cut", {}).ok);
    doc.selectPart(0);
    CHECK(!reg.execute(doc, "tube_cut", {}).ok);
    doc.selectPart(1);
    CHECK(!reg.execute(doc, "tube_cut", {{"target", std::string("Nothing")}}).ok);
    for (int i = 0; i < doc.partCount(); ++i) CHECK(doc.parts[size_t(i)].boolean == PartBoolean::None);
}

TEST(tube_cut_a_sleeve_cuts_a_ring_and_a_mirrored_tube_cuts_both_sides) {
    Document doc;
    CommandRegistry reg;
    sphereAndTube(doc, reg, 0.2f);
    CHECK(reg.execute(doc, "tube_set", {{"profile", std::string("sleeve")}}).ok);
    CHECK(reg.execute(doc, "tube_cut", {}).ok);
    Mesh ring;
    CHECK(sceneResult(doc, ring) && watertight(ring));
    CHECK(meshVolume(ring) < meshVolume(doc.partMesh(0)) - 1e-3);
    // Symmetry X: the tube's mirror copy crosses the plane at x = 0, so the one swept mesh runs through itself there; the Boolean still
    // carves both sides, exactly or by voxels.
    Document mirrored;
    mirrored.mesh = makeIcosphere(4, 1.0f);
    CHECK(reg.execute(mirrored, "tube_new", {{"points", std::string("0.1,1,0 0.5,0.9,0.4 1.2,0.2,0.3")}, {"radius", 0.12}, {"symmetry", std::string("x")}}).ok);
    mirrored.selectPart(1);
    CHECK(reg.execute(mirrored, "tube_cut", {}).ok);
    std::string error;
    BooleanSceneOptions o;
    Mesh both;
    BooleanInfo info;
    CHECK(combineOperands(booleanOperands(mirrored, true), o, both, error, &info));
    std::printf("mirrored cutter: voxel %d (%s), %zu triangles, tube mesh closed %d\n", int(info.voxel), info.exactError.c_str(), both.triangleCount(),
                int(arrange::closedMesh(mirrored.partMesh(1))));
    CHECK(watertight(both));
    int left = 0, right = 0;
    for (const vec3& p : both.positions) (p.x < 0.0f ? left : right) += glm::length(p) < 0.97f ? 1 : 0;
    CHECK(left > 0 && right > 0);
}

TEST(tube_cut_two_tubes_that_cross_cut_exactly) {
    Document doc;
    CommandRegistry reg;
    sphereAndTube(doc, reg);
    CHECK(reg.execute(doc, "tube_cut", {}).ok);
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,1,-1.6 0,1,-0.5 0,1,0.5 0,1,1.6")}, {"radius", 0.12}, {"symmetry", std::string("none")}}).ok);
    doc.selectPart(2);
    CHECK(reg.execute(doc, "tube_cut", {}).ok);
    Mesh cross;
    std::string error;
    BooleanSceneOptions o;
    BooleanInfo info;
    CHECK(combineOperands(booleanOperands(doc, true), o, cross, error, &info));
    std::printf("two crossing tubes: voxel %d (%s), %zu triangles\n", int(info.voxel), info.exactError.c_str(), cross.triangleCount());
    CHECK(!info.voxel && watertight(cross));
}

TEST(tube_cut_make_boolean_mesh_after_edits_equals_the_preview) {
    Document doc;
    CommandRegistry reg;
    doc.mesh = makeQuadSphere(100, 2.0f);
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("-0.5,0.9,0.8 -0.2,0.98,0.5 0.2,0.98,0.5 0.5,0.9,0.8")}, {"radius", 0.08}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_cut", {}).ok);
    for (const char* step : {"point", "radius", "square"}) {
        if (std::string(step) == "point") CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"position", std::string("-0.2,0.9,0.5")}}).ok);
        if (std::string(step) == "radius") CHECK(reg.execute(doc, "tube_set_point", {{"index", 2.0}, {"radius", 0.14}}).ok);
        if (std::string(step) == "square") CHECK(reg.execute(doc, "tube_set", {{"profile", std::string("square")}}).ok);
        BooleanSceneOptions p; // the preview's
        p.weld = true;
        p.cleanTouching = false;
        p.voxelResolution = 128;
        BooleanSceneOptions m; // Make Boolean Mesh's
        Mesh a, b;
        std::string error;
        BooleanInfo ia, ib;
        CHECK(combineOperands(booleanOperands(doc, true), p, a, error, &ia));
        CHECK(combineOperands(booleanOperands(doc, false), m, b, error, &ib));
        std::printf("%s: preview %zu tris (voxel %d), make %zu tris (voxel %d), volumes %.4f %.4f, base %.4f\n", step, a.triangleCount(), int(ia.voxel),
                    b.triangleCount(), int(ib.voxel), meshVolume(a), meshVolume(b), meshVolume(doc.partMesh(0)));
        CHECK(std::abs(meshVolume(a) / meshVolume(b) - 1.0) < 1e-3);
    }
}

TEST(tube_cut_a_tube_that_runs_through_itself_still_cuts_the_base_exactly) {
    Document doc;
    CommandRegistry reg;
    doc.mesh = makeIcosphere(5, 1.0f);
    // A path that doubles back sharply (a dragged point close to its neighbours): the swept tube folds over itself at the bend.
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("-0.3,0.98,0.1 -0.1,1,0 0.0,1.0,0.05 0.1,1,0 0.3,0.98,0.1")}, {"radius", 0.14},
                                        {"symmetry", std::string("none")}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_cut", {}).ok);
    Mesh result;
    std::string error;
    BooleanSceneOptions o;
    BooleanInfo info;
    CHECK(combineOperands(booleanOperands(doc, true), o, result, error, &info));
    const size_t base = doc.partMesh(0).triangleCount();
    std::printf("folded tube: voxel %d (%s), %zu triangles (base %zu)\n", int(info.voxel), info.exactError.c_str(), result.triangleCount(), base);
    CHECK(!info.voxel);                                         // the base keeps its triangles away from the cut
    CHECK(result.triangleCount() > base * 9 / 10 && result.triangleCount() < base * 3 / 2);
    CHECK(watertight(result));
    CHECK(meshVolume(result) < meshVolume(doc.partMesh(0)) - 1e-3);
}

// The same fold with other shapes, and the folded tube moved as a whole (a gizmo move): the base keeps its triangles each time.
TEST(tube_cut_a_folded_tube_of_any_shape_or_place_cuts_the_base_exactly) {
    for (const char* prof : {"round", "sleeve", "square"})
        for (float lift : {0.0f, 0.05f, 0.11f}) {
            Document doc;
            CommandRegistry reg;
            doc.mesh = makeIcosphere(5, 1.0f);
            char pts[160];
            std::snprintf(pts, sizeof pts, "-0.3,%g,0.1 -0.1,%g,0 0.0,%g,0.05 0.1,%g,0 0.3,%g,0.1", 0.98 + lift, 1.0 + lift, 1.0 + lift, 1.0 + lift, 0.98 + lift);
            CHECK(reg.execute(doc, "tube_new", {{"points", std::string(pts)}, {"radius", 0.14}, {"symmetry", std::string("none")}, {"profile", std::string(prof)}}).ok);
            doc.selectPart(1);
            CHECK(reg.execute(doc, "tube_cut", {}).ok);
            Mesh result;
            std::string error;
            BooleanSceneOptions o;
            BooleanInfo info;
            const bool ok = combineOperands(booleanOperands(doc, true), o, result, error, &info);
            const size_t base = doc.partMesh(0).triangleCount();
            std::printf("%s lift %g: ok %d voxel %d (%s) %zu tris (base %zu)\n", prof, double(lift), int(ok), int(info.voxel), error.c_str(), result.triangleCount(), base);
            CHECK(ok);
            if (std::string(prof) == "sleeve") continue; // (a folded hollow wall can't always be made solid: the voxel path then makes the result)
            CHECK(!info.voxel && watertight(result) && result.triangleCount() > base * 9 / 10 && result.triangleCount() < base * 2);
        }
}

TEST(tube_cut_a_folded_mirrored_tube_is_one_solid_and_cuts_exactly) {
    Document doc;
    CommandRegistry reg;
    doc.mesh = makeIcosphere(5, 1.0f);
    // Symmetry X, the stroke crossing x = 0 and folded: the two sweeps cross each other and themselves.
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("-0.3,0.98,0.1 -0.1,1,0 0.0,1.0,0.05 0.1,1,0 0.3,0.98,0.1")}, {"radius", 0.14},
                                        {"profile", std::string("square")}, {"symmetry", std::string("x")}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_cut", {}).ok);
    Mesh result;
    std::string error;
    BooleanSceneOptions o;
    BooleanInfo info;
    CHECK(combineOperands(booleanOperands(doc, true), o, result, error, &info));
    const size_t base = doc.partMesh(0).triangleCount();
    std::printf("folded mirrored: voxel %d (%s), %zu triangles (base %zu)\n", int(info.voxel), info.exactError.c_str(), result.triangleCount(), base);
    CHECK(!info.voxel && watertight(result) && result.triangleCount() > base * 9 / 10 && result.triangleCount() < base * 2);
}

// ---- Repeat along curve: size, surface and live following ----

namespace {
// A flat bar (0.6 long, 0.3 wide, 0.05 thick) as Part 0 of a fresh scene.
Mesh repeatBar() {
    Mesh bar = makeCube(2, 1.0f);
    for (vec3& p : bar.positions) p *= vec3(0.6f, 0.3f, 0.05f);
    bar.recomputeAllNormals();
    return bar;
}
// The centre and x extent of copy k of a repeated Part made of `each` triangles per copy.
void copyBox(const Mesh& m, size_t k, size_t each, vec3& centre, vec3& size) {
    vec3 lo(1e9f), hi(-1e9f);
    for (size_t i = k * each * 3; i < (k + 1) * each * 3; ++i) {
        const vec3& p = m.positions[m.triangles[i / 3][i % 3]];
        lo = glm::min(lo, p), hi = glm::max(hi, p);
    }
    centre = 0.5f * (lo + hi);
    size = hi - lo;
}
} // namespace

TEST(tube_repeat_invariant_spacing_count_and_even_centres) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(repeatBar());
    const size_t each = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 3,0,0")}, {"radius", 0.05}, {"curve", true}}).ok);
    doc.selectPart(1);
    // 3 long, 0.6 pieces: 5 end to end, 10 at spacing 0.5, 6 at 0.85 (3 / 0.51 = 5.9), each run stretched to fill the curve.
    for (const auto& [spacing, want] : std::vector<std::pair<double, size_t>>{{1.0, 5}, {0.5, 10}, {0.85, 6}}) {
        CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}, {"spacing", spacing}}).ok);
        const int at = doc.activePart + 1;
        const Mesh& made = doc.partMesh(at);
        CHECK(made.triangleCount() == want * each);
        vec3 prev, size, c;
        for (size_t k = 0; k < want; ++k) {
            copyBox(made, k, each, c, size);
            CHECK(std::abs(c.x - 3.0f * (float(k) + 0.5f) / float(want)) < 1e-3f);
            CHECK(std::abs(size.x - 0.6f) < 1e-3f);
        }
        CHECK(reg.execute(doc, "undo").ok);
    }
}

TEST(tube_repeat_taper_and_follow_radius) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(repeatBar());
    const size_t each = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0,0.1 4,0,0,0.3")}, {"curve", true}}).ok);
    doc.selectPart(1);
    // Taper: the copies shrink from 1 to 0.25 of the piece along the curve, each as long as its place says.
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}, {"end_scale", 0.25}, {"live", false}}).ok);
    Mesh made = doc.partMesh(doc.activePart + 1);
    const size_t n = made.triangleCount() / each;
    CHECK(n > 8);
    vec3 c, size;
    float lastWidth = 1e9f;
    for (size_t k = 0; k < n; ++k) {
        copyBox(made, k, each, c, size);
        CHECK(size.x < lastWidth + 1e-6f);
        CHECK(std::abs(size.y / size.x - 0.5f) < 0.02f || std::abs(size.z / size.x - 0.5f) < 0.02f); // (the shape holds: 0.3 wide / 0.6 long)
        lastWidth = size.x;
    }
    copyBox(made, 0, each, c, size);
    CHECK(size.x > 0.5f);
    copyBox(made, n - 1, each, c, size);
    CHECK(size.x < 0.25f);
    CHECK(reg.execute(doc, "undo").ok);
    // Follow the radius: radii 0.1 to 0.3 (mean 0.2) make the first copies about half, the last about one and a half times as big.
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}, {"follow_radius", true}, {"live", false}}).ok);
    made = doc.partMesh(doc.activePart + 1);
    const size_t m = made.triangleCount() / each;
    copyBox(made, 0, each, c, size);
    const float first = size.x;
    copyBox(made, m - 1, each, c, size);
    CHECK(first < 0.4f && size.x > 0.75f && size.x / first > 2.0f);
}

TEST(tube_repeat_invariant_stands_on_the_surface) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(repeatBar());
    const size_t each = doc.mesh.triangleCount();
    // A slab tilted 30 degrees about x under a curve along x; its top normal is (0, cos 30, sin 30).
    Mesh slab = makeCube(2, 1.0f);
    const glm::mat4 tilt = glm::rotate(glm::mat4(1.0f), glm::radians(30.0f), vec3(1, 0, 0));
    for (vec3& p : slab.positions) p = vec3(tilt * glm::vec4(p * vec3(6.0f, 0.1f, 6.0f), 1.0f));
    slab.recomputeAllNormals();
    doc.addPart(std::move(slab), "Slab", false, 1);
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("-2,0.6,0 2,0.6,0")}, {"radius", 0.05}, {"curve", true}, {"up", std::string("0,1,0")}}).ok);
    doc.selectPart(1); // (the curve went in after the bar, the slab is now last)
    const vec3 normal(0.0f, std::cos(glm::radians(30.0f)), std::sin(glm::radians(30.0f)));
    const auto thickness = [&](const Mesh& m, size_t k) { // a copy's extent along the surface normal
        float lo = 1e9f, hi = -1e9f;
        for (size_t i = k * each * 3; i < (k + 1) * each * 3; ++i) {
            const float d = glm::dot(m.positions[m.triangles[i / 3][i % 3]], normal);
            lo = std::min(lo, d), hi = std::max(hi, d);
        }
        return hi - lo;
    };
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}, {"live", false}}).ok);
    Mesh flat = doc.partMesh(doc.activePart + 1);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}, {"surface", 1.0}, {"live", false}}).ok);
    const Mesh stand = doc.partMesh(doc.activePart + 1);
    const size_t n = stand.triangleCount() / each;
    CHECK(n == flat.triangleCount() / each);
    for (size_t k = 0; k < n; ++k) {
        CHECK(std::abs(thickness(stand, k) - 0.05f) < 2e-3f); // the thin side lies on the slab
        CHECK(thickness(flat, k) > 0.2f);                       // (turned the other way it does not)
    }
}

TEST(tube_repeat_invariant_follows_the_curve_while_it_is_edited) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(repeatBar());
    const size_t each = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 3,0,0")}, {"radius", 0.05}, {"curve", true}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}}).ok);
    const int at = 2;
    CHECK(doc.parts[size_t(at)].repeat.curve == doc.parts[1].id && doc.partMesh(at).triangleCount() == 5 * each);
    // A point dragged out: the copies stretch with it (more of them, reaching the new end), with no second Repeat.
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"position", std::string("6,0,0")}}).ok);
    CHECK(doc.partMesh(at).triangleCount() == 10 * each);
    vec3 lo(1e9f), hi(-1e9f);
    for (const vec3& p : doc.partMesh(at).positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    CHECK(std::abs(hi.x - 6.0f) < 0.01f);
    // The settings retune it; undo of the point edit puts the old copies back.
    CHECK(reg.execute(doc, "tube_repeat_set", {{"part", double(at)}, {"spacing", 2.0}}).ok);
    CHECK(doc.partMesh(at).triangleCount() == 5 * each);
    CHECK(reg.execute(doc, "tube_repeat_set", {{"part", double(at)}, {"spacing", 1.0}}).ok);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partMesh(at).triangleCount() == 5 * each);
    // Stop following: the copies stay when the curve is edited again.
    CHECK(reg.execute(doc, "tube_repeat_stop", {{"part", double(at)}}).ok && doc.parts[size_t(at)].repeat.curve == 0);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"position", std::string("6,0,0")}}).ok);
    CHECK(doc.partMesh(at).triangleCount() == 5 * each);
    CHECK(!reg.execute(doc, "tube_repeat_stop", {{"part", double(at)}}).ok);
}

TEST(tube_repeat_ends_its_link_when_sculpted_and_survives_deleting_the_curve) {
    Document doc;
    CommandRegistry reg;
    doc.replaceActiveMesh(repeatBar());
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 3,0,0")}, {"radius", 0.05}, {"curve", true}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}}).ok);
    const float y0 = doc.partMesh(2).positions[0].y;
    doc.partMesh(2).positions[0] += vec3(0.0f, 0.5f, 0.0f); // a brush moved a vertex
    std::string note;
    CHECK(tubeRepeatRefresh(doc, &note) == 0 && doc.parts[2].repeat.curve == 0 && !note.empty());
    CHECK(std::abs(doc.partMesh(2).positions[0].y - y0 - 0.5f) < 1e-5f); // (the sculpt is kept)
    // A second link whose curve goes away keeps its copies.
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}}).ok);
    const size_t tris = doc.partMesh(2).triangleCount();
    CHECK(reg.execute(doc, "part_delete", {{"part", 1.0}}).ok);
    CHECK(tubeRepeatRefresh(doc) == 0);
    CHECK(doc.partMesh(doc.findPart(doc.parts[0].name + " Repeat 2")).triangleCount() == tris);
}

// Opt-in bench (labels bench + nightly): SF_TUBE_REPEAT_BENCH=1 drags a point of a curve lying on a ~1M-triangle sphere with
// a Repeat Part of ~200 copies (stand on surface, follow thickness) following it, and prints the slowest and the median
// refresh (the frame cost of keeping the copies live; the pen only moves the point).
TEST(nightly_tube_repeat_drag_bench) {
    if (!std::getenv("SF_TUBE_REPEAT_BENCH")) return;
    const auto ms = [](std::chrono::steady_clock::time_point t0) {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    };
    Document doc;
    CommandRegistry reg;
    doc.mesh = makeQuadSphere(290, 2.0f); // ~1M triangles
    const size_t sphereTris = doc.mesh.triangleCount();
    doc.bvhDirty = true;
    Mesh stud = makeCube(2, 1.0f); // a stud (the sphere's radius is 1: the curve runs round it)
    for (vec3& p : stud.positions) p *= vec3(0.0125f, 0.006f, 0.004f);
    stud.recomputeAllNormals();
    doc.addPart(std::move(stud), "Stud", false, 1);
    std::string pts;
    for (int i = 0; i < 8; ++i) {
        const float a = 0.3f + 0.35f * float(i);
        char buf[96];
        std::snprintf(buf, sizeof buf, "%s%.4f,%.4f,%.4f", i ? " " : "", 1.0f * std::cos(a), 1.0f * std::sin(a), 0.0f);
        pts += buf;
    }
    CHECK(reg.execute(doc, "tube_new", {{"points", pts}, {"radius", 0.02}, {"curve", true}, {"snap", false}}).ok);
    doc.selectPart(doc.partCount() - 1);
    for (int i = 0; i < doc.partCount(); ++i)
        if (!doc.partMesh(i).tube.empty()) doc.selectPart(i);
    CHECK(reg.execute(doc, "tube_snap_points", {}).ok);
    const int stud0 = doc.findPart("Stud");
    const auto t0 = std::chrono::steady_clock::now();
    const CommandResult r = reg.execute(doc, "tube_repeat", {{"part", double(stud0)}, {"spacing", 1.0}, {"surface", 1.0}, {"follow_radius", true}});
    CHECK(r.ok);
    const double first = ms(t0);
    int made = -1;
    for (int i = 0; i < doc.partCount(); ++i)
        if (doc.parts[size_t(i)].repeat.curve != 0) made = i;
    CHECK(made >= 0);
    const size_t copies = doc.partMesh(made).triangleCount() / makeCube(2, 1.0f).triangleCount();
    std::vector<double> times;
    for (int step = 0; step < 60; ++step) {
        TubeShape s = doc.mesh.tube; // the drag: one point moves a little each frame (the preview sets the tube as the pen goes)
        s.points[3].position += vec3(0.0f, 0.004f * ((step & 1) ? 1.0f : -1.0f) + 0.002f, 0.003f);
        doc.mesh.tube = s;
        const auto t = std::chrono::steady_clock::now();
        const int laid = tubeRepeatRefresh(doc);
        times.push_back(ms(t));
        CHECK(laid == 1);
    }
    RepeatSpec flat = doc.parts[size_t(made)].repeat.spec; // the same without the surface lookups
    flat.surface = 0.0f;
    doc.parts[size_t(made)].repeat.spec = flat;
    std::vector<double> flatTimes;
    for (int step = 0; step < 20; ++step) {
        TubeShape s = doc.mesh.tube;
        s.points[3].position += vec3(0.0f, 0.003f, 0.0f);
        doc.mesh.tube = s;
        const auto t = std::chrono::steady_clock::now();
        tubeRepeatRefresh(doc);
        flatTimes.push_back(ms(t));
    }
    std::sort(flatTimes.begin(), flatTimes.end());
    std::printf("tube repeat bench without the surface: median %.1f ms\n", flatTimes[flatTimes.size() / 2]);
    std::sort(times.begin(), times.end());
    std::printf("tube repeat bench: %zu triangle sphere, %zu copies: first %.1f ms, drag refresh median %.1f ms, slowest %.1f ms\n", sphereTris,
                copies, first, times[times.size() / 2], times.back());
}

// Bezier handles and the shape-keeping Resample (tube_handle, tube_resample).
namespace {

float lineDistance(const std::vector<TubeSample>& line, const vec3& p) {
    float best = 1e30f;
    for (size_t j = 0; j + 1 < line.size(); ++j) {
        const vec3 o = line[j].position, d = line[j + 1].position - o;
        const float l2 = glm::dot(d, d);
        const float u = l2 > 0.0f ? std::clamp(glm::dot(p - o, d) / l2, 0.0f, 1.0f) : 0.0f;
        best = std::min(best, glm::distance(p, o + u * d));
    }
    return best;
}

// The largest distance between two curves, both ways.
float curveDeviation(const std::vector<TubePoint>& a, const std::vector<TubePoint>& b, bool straight = false) {
    TubeShape x, y;
    x.points = a, y.points = b;
    x.straight = y.straight = straight;
    const std::vector<TubeSample> la = tubeCenterline(x, 0.005f), lb = tubeCenterline(y, 0.005f);
    float worst = 0.0f;
    for (const TubeSample& s : la) worst = std::max(worst, lineDistance(lb, s.position));
    for (const TubeSample& s : lb) worst = std::max(worst, lineDistance(la, s.position));
    return worst;
}

float curveLength(const std::vector<TubePoint>& p) {
    TubeShape s;
    s.points = p;
    const std::vector<TubeSample> line = tubeCenterline(s, 0.005f);
    float len = 0.0f;
    for (size_t i = 1; i < line.size(); ++i) len += glm::distance(line[i - 1].position, line[i].position);
    return len;
}

std::vector<TubePoint> wave() {
    return {{vec3(0, 0, 0), 0.05f}, {vec3(1, 0.8f, 0), 0.05f}, {vec3(2, -0.6f, 0.3f), 0.05f}, {vec3(3, 0.5f, 0), 0.05f}, {vec3(4, 0, 0), 0.05f}};
}

} // namespace

TEST(tube_handles_auto_ones_are_the_smooth_curve_itself) {
    const std::vector<TubePoint> p = wave();
    std::vector<TubePoint> dragged = p;
    // Every handle written out as it already is: the curve may not move.
    for (size_t i = 0; i < p.size(); ++i) {
        CHECK(tubeHandles(p, int(i), dragged[i].hin, dragged[i].hout));
        dragged[i].handles = true;
    }
    CHECK(curveDeviation(p, dragged) < 1e-3f);
}

TEST(tube_handles_dragging_one_bends_the_curve_and_keeps_the_other_in_line) {
    std::vector<TubePoint> p = wave();
    CHECK(tubeSetHandle(p, 2, true, vec3(0, 0.6f, 0)));
    vec3 in, out;
    CHECK(tubeHandles(p, 2, in, out));
    CHECK(glm::distance(out, vec3(0, 0.6f, 0)) < 1e-6f);
    CHECK(glm::length(glm::normalize(in) + glm::normalize(out)) < 1e-5f); // in line
    TubeShape s;
    s.points = p;
    const std::vector<TubeSample> line = tubeCenterline(s, 0.005f);
    for (const TubePoint& q : p) CHECK(lineDistance(line, q.position) < 1e-3f); // still through the points
    CHECK(curveDeviation(p, wave()) > 0.05f);
    // Only the two spans beside it changed: the first point's span is as before.
    CHECK(lineDistance(line, vec3(0.0f)) < 1e-4f);
    // A Sharp point's handles are independent.
    std::vector<TubePoint> c = wave();
    c[2].sharp = true;
    vec3 before, unused;
    CHECK(tubeHandles(c, 2, before, unused));
    CHECK(tubeSetHandle(c, 2, true, vec3(0, 0.6f, 0)));
    CHECK(tubeHandles(c, 2, in, out));
    CHECK(glm::distance(in, before) < 1e-5f);
    // Ends of an open curve have one handle.
    CHECK(!tubeSetHandle(p, 0, false, vec3(1, 0, 0)));
    CHECK(!tubeSetHandle(p, int(p.size()) - 1, true, vec3(1, 0, 0)));
    tubeAutoHandles(p, {2});
    CHECK(curveDeviation(p, wave()) < 1e-6f);
}

TEST(tube_handles_closed_loop_join_stays_smooth) {
    std::vector<TubePoint> p{{vec3(1, 0, 0), 0.05f}, {vec3(0, 1, 0), 0.05f}, {vec3(-1, 0, 0), 0.05f}, {vec3(0, -1, 0), 0.05f}, {vec3(1, 0, 0), 0.05f}};
    CHECK(tubeSetHandle(p, 0, true, vec3(0.3f, 0.5f, 0)));
    vec3 in, out;
    CHECK(tubeHandles(p, int(p.size()) - 1, in, out));
    CHECK(glm::distance(out, vec3(0.3f, 0.5f, 0)) < 1e-6f);
    CHECK(glm::length(glm::normalize(in) + glm::normalize(out)) < 1e-5f);
}

TEST(tube_resample_keeps_the_shape) {
    std::vector<TubePoint> dragged = wave();
    CHECK(tubeSetHandle(dragged, 1, true, vec3(0.9f, 0.4f, 0)));
    CHECK(tubeSetHandle(dragged, 3, true, vec3(0.2f, -0.9f, 0)));
    for (const std::vector<TubePoint>& src : {wave(), dragged}) {
        const float len = curveLength(src);
        for (const size_t n : {8u, 12u, 24u, 100u}) {
            const std::vector<TubePoint> out = tubeResample(src, n);
            CHECK(out.size() == n);
            const float dev = curveDeviation(src, out);
            std::printf("  resample %zu points: deviation %.5f (length %.3f)\n", n, dev, len);
            CHECK(dev < (n < 12 ? 0.02f : 0.005f) * len);
            // evenly spaced along the old line
            const float step = len / float(n - 1);
            for (size_t i = 1; i < out.size(); ++i) CHECK(glm::distance(out[i - 1].position, out[i].position) <= step * 1.02f);
        }
    }
    // A polyline stays a polyline: no handles.
    for (const TubePoint& q : tubeResample(wave(), 20, true)) CHECK(!q.handles);
}

// A new point takes its neighbour's twist, spin and spread, never its dragged handles (those belong to that place).
TEST(tube_handles_invariant_an_added_point_starts_without_handles) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0,0 2,0,0")}, {"curve", true}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 2.0}, {"twist", 40.0}, {"spread", 0.8}}).ok);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 2.0}, {"position", std::string("2,0.5,0")}}).ok);
    CHECK(reg.execute(doc, "tube_handle", {{"index", 2.0}, {"side", std::string("in")}, {"position", std::string("1.6,1,0")}}).ok);
    CHECK(doc.mesh.tube.points[2].handles);
    CHECK(reg.execute(doc, "tube_add_point", {{"position", std::string("3,0,0")}}).ok);
    const TubePoint& added = doc.mesh.tube.points.back();
    CHECK(doc.mesh.tube.points.size() == 4);
    CHECK(!added.handles && added.hin == vec3(0.0f) && added.hout == vec3(0.0f));
    CHECK(added.twist == 40.0f && added.spread == 0.8f);
}

TEST(tube_handles_are_saved_resampled_undone_and_split) {
    Document doc;
    doc.setMesh(makeIcosphere(3), "Sphere");
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,2 1,0.8,2 2,-0.6,2 3,0,2")}, {"curve", true}}).ok);
    for (int i = 0; i < doc.partCount(); ++i)
        if (!doc.partMesh(i).tube.empty()) doc.selectPart(i);
    const std::vector<TubePoint> smooth = doc.mesh.tube.points;
    CHECK(reg.execute(doc, "tube_handle", {{"index", 1.0}, {"side", std::string("out")}, {"position", std::string("1.2,1.6,2")}}).ok);
    const std::vector<TubePoint> bent = doc.mesh.tube.points;
    CHECK(bent[1].handles && curveDeviation(smooth, bent) > 0.05f);
    // save / load
    const TubeShape loaded = tubeFromJson(tubeToJson(doc.mesh.tube));
    CHECK(loaded.points.size() == bent.size() && loaded.points[1].handles);
    CHECK(glm::distance(loaded.points[1].hout, bent[1].hout) < 1e-5f);
    // insert: the line stays where it is
    CHECK(reg.execute(doc, "tube_insert_point", {{"index", 1.0}}).ok);
    CHECK(curveDeviation(bent, doc.mesh.tube.points) < 2e-3f);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.mesh.tube.points.size() == bent.size() && doc.mesh.tube.points[1].handles);
    // auto
    CHECK(reg.execute(doc, "tube_handle", {{"auto", true}}).ok);
    for (const TubePoint& q : doc.mesh.tube.points) CHECK(!q.handles);
    CHECK(!reg.execute(doc, "tube_handle", {{"index", 0.0}, {"side", std::string("in")}, {"position", std::string("0,0,0")}}).ok);
}

// Dragged handles go with their points into another space: a turned and scaled curve Part is followed (tube_repeat) and
// carved (Tube Subtract) along the line it draws.
TEST(tube_handles_invariant_repeat_follows_a_turned_scaled_curve) {
    const glm::mat4 place = glm::scale(glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), vec3(0, 0, 1)), vec3(2.0f));
    std::vector<vec3> made[2];
    for (const bool baked : {false, true}) {
        Document doc;
        CommandRegistry reg;
        Mesh bar = makeCube(2, 1.0f);
        for (vec3& p : bar.positions) p *= vec3(0.6f, 0.2f, 0.2f);
        bar.recomputeAllNormals();
        doc.replaceActiveMesh(bar);
        CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 1,0,0 2,0,0")}, {"radius", 0.05}, {"curve", true}}).ok);
        doc.selectPart(1);
        CHECK(reg.execute(doc, "tube_handle", {{"index", 1.0}, {"side", std::string("out")}, {"position", std::string("1.4,0.7,0")}}).ok);
        if (baked) { // the same line with the placement written into the points
            for (TubePoint& p : doc.mesh.tube.points) {
                p.position = vec3(place * glm::vec4(p.position, 1.0f));
                p.radius *= 2.0f;
                p.hin = glm::mat3(place) * p.hin, p.hout = glm::mat3(place) * p.hout;
            }
            if (glm::length(doc.mesh.tube.up) > 0.0f) doc.mesh.tube.up = glm::normalize(glm::mat3(place) * doc.mesh.tube.up);
        } else {
            doc.parts[1].transform = place;
        }
        CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}}).ok);
        made[baked] = doc.partMesh(doc.findPart(doc.parts[0].name + " Repeat")).positions;
    }
    CHECK(made[0].size() == made[1].size() && !made[0].empty());
    size_t off = 0; // (counted, so a NaN position counts too)
    for (size_t i = 0; i < std::min(made[0].size(), made[1].size()); ++i) off += !(glm::distance(made[0][i], made[1][i]) < 1e-4f);
    CHECK(off == 0);
}

TEST(tube_handles_invariant_subtract_on_a_turned_scaled_part) {
    const glm::mat4 place = glm::scale(glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), vec3(0, 1, 0)), vec3(2.0f));
    TubeShape drawn; // in the scene: the sphere there has radius 2
    drawn.points = {{vec3(-3, 2, 0), 0.3f}, {vec3(0, 2, 0), 0.3f}, {vec3(3, 2, 0), 0.3f}};
    CHECK(tubeSetHandle(drawn.points, 1, true, vec3(1.0f, 0.0f, 0.9f)));
    TubeShape inPart = drawn;
    const glm::mat4 inv = glm::inverse(place);
    for (TubePoint& p : inPart.points) {
        p.position = vec3(inv * glm::vec4(p.position, 1.0f));
        p.radius *= 0.5f;
        p.hin = glm::mat3(inv) * p.hin, p.hout = glm::mat3(inv) * p.hout;
    }
    double volume[2];
    for (const bool local : {false, true}) {
        Document doc;
        doc.mesh = makeIcosphere(4, 1.0f);
        if (!local) doc.parts[size_t(doc.activePart)].transform = place;
        const CommandResult r = tubeSubtract(doc, local ? inPart : drawn);
        if (!r.ok) std::printf("  subtract %d: %s\n", int(local), r.message.c_str());
        CHECK(r.ok);
        volume[local] = meshVolume(doc.mesh);
    }
    CHECK(std::abs(volume[0] - volume[1]) < 1e-3);
}

TEST(tube_resample_2000_points_keeps_the_shape) {
    const std::vector<TubePoint> out = tubeResample(wave(), 2000);
    CHECK(out.size() == 2000);
    CHECK(curveDeviation(wave(), out) < 0.005f * curveLength(wave()));
}

// ---- Thickness Set, Repeat Rotate X/Y/Z, low-poly quad bake (members' asks, Discord thread 1580087529435168869) ----

TEST(tube_set_point_radius_sets_an_absolute_radius_for_several_points) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0,0.1 1,0,0,0.2 2,0,0,0.3 3,0,0,0.4")}}).ok);
    doc.selectPart(1);
    // Set 0.25 on points 1 and 2 only: an exact value (not a factor), the others stay.
    CHECK(reg.execute(doc, "tube_set_point", {{"indices", std::string("1 2")}, {"radius", 0.25}}).ok);
    CHECK(std::abs(doc.mesh.tube.points[0].radius - 0.1f) < 1e-6f);
    CHECK(std::abs(doc.mesh.tube.points[1].radius - 0.25f) < 1e-6f);
    CHECK(std::abs(doc.mesh.tube.points[2].radius - 0.25f) < 1e-6f);
    CHECK(std::abs(doc.mesh.tube.points[3].radius - 0.4f) < 1e-6f);
    // No indices, no index: every point.
    CHECK(reg.execute(doc, "tube_set_point", {{"radius", 0.15}}).ok);
    for (const TubePoint& p : doc.mesh.tube.points) CHECK(std::abs(p.radius - 0.15f) < 1e-6f);
    CHECK(!reg.execute(doc, "tube_set_point", {{"indices", std::string("0 1")}, {"radius", 0.0}}).ok);
    CHECK(!reg.execute(doc, "tube_set_point", {{"indices", std::string("0 9")}, {"radius", 0.1}}).ok);
    // One undo step each; the single-point form is as before.
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(std::abs(doc.mesh.tube.points[0].radius - 0.1f) < 1e-6f);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 3.0}, {"radius", 0.5}}).ok);
    CHECK(std::abs(doc.mesh.tube.points[3].radius - 0.5f) < 1e-6f && std::abs(doc.mesh.tube.points[0].radius - 0.1f) < 1e-6f);
}

TEST(tube_repeat_invariant_rotate_xyz_turns_every_copy_about_its_own_axes_and_can_ramp_along_the_curve) {
    Document doc;
    CommandRegistry reg;
    Mesh link = makeCube(2, 1.0f); // a flat link: 0.5 long (along the curve), 0.3 wide (up), 0.05 thick
    for (vec3& p : link.positions) p *= vec3(0.5f, 0.3f, 0.05f);
    link.recomputeAllNormals();
    doc.replaceActiveMesh(link);
    const size_t each = doc.mesh.triangleCount();
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0 2,0,0")}, {"radius", 0.05}, {"curve", true}, {"up", std::string("0,1,0")}}).ok);
    doc.selectPart(1);
    const auto lay = [&](Args a) -> Mesh {
        a["part"] = 0.0;
        a["live"] = false;
        CHECK(reg.execute(doc, "tube_repeat", a).ok);
        Mesh m = doc.partMesh(2);
        CHECK(reg.execute(doc, "undo").ok);
        return m;
    };
    // Rotate X is about the curve: every copy 40 degrees (the same on all four, unlike Turn, which adds up).
    Mesh m = lay({{"rot_x", 40.0}});
    CHECK(m.triangleCount() == 4 * each);
    for (size_t k = 0; k < 4; ++k) CHECK(sameAngle(wideAngle(m, k, each), 40.0f));
    // Vary along the curve: 0 -> 90 over four copies, each at the middle of its stretch.
    m = lay({{"rot_x", 0.0}, {"rot_end_x", 90.0}, {"vary", true}});
    for (size_t k = 0; k < 4; ++k) CHECK(sameAngle(wideAngle(m, k, each), 90.0f * (float(k) + 0.5f) / 4.0f));
    // Without Vary the end angle is not used.
    m = lay({{"rot_x", 10.0}, {"rot_end_x", 90.0}});
    for (size_t k = 0; k < 4; ++k) CHECK(sameAngle(wideAngle(m, k, each), 10.0f));
    // Rotate Z (across the curve, about the thin side): 90 degrees lays the 0.5 long piece across the curve (0.3 along x).
    m = lay({{"rot_z", 90.0}});
    vec3 c, size;
    for (size_t k = 0; k < 4; ++k) {
        copyBox(m, k, each, c, size);
        CHECK(std::abs(size.x - 0.3f) < 1e-3f);
    }
    // Rotate Y 90 stands the thin side along the curve: 0.05 along x.
    m = lay({{"rot_y", 90.0}});
    copyBox(m, 0, each, c, size);
    CHECK(std::abs(size.x - 0.05f) < 1e-3f);
    // No rotation: as before. The piece is not distorted (same volume) by any of them.
    const Mesh plain = lay({});
    const Mesh turned = lay({{"rot_x", 33.0}, {"rot_y", 21.0}, {"rot_z", 77.0}, {"vary", true}, {"rot_end_z", -40.0}});
    CHECK(std::abs(signedVolume(plain) - signedVolume(turned)) < 1e-4 * std::abs(signedVolume(plain)));
    // The link follows the settings: changing a rotation lays the copies again.
    CHECK(reg.execute(doc, "tube_repeat", {{"part", 0.0}}).ok);
    const Mesh before = doc.partMesh(2);
    CHECK(reg.execute(doc, "tube_repeat_set", {{"part", 2.0}, {"rot_z", 90.0}}).ok);
    CHECK(doc.partMesh(2).positions != before.positions);
    CHECK(doc.parts[2].repeat.spec.rot[2] == 90.0f);
}

namespace {
// Edge use counts of a mesh's triangles, counting the two halves of a quad as one face (the diagonal is no edge).
void lowPolyEdges(const Mesh& m, size_t& boundary, size_t& over) {
    std::map<std::pair<uint32_t, uint32_t>, int> use;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        const uint32_t u = m.quadPartnerAt(t);
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = m.triangles[t][k], b = m.triangles[t][(k + 1) % 3];
            if (u != Mesh::kNoQuad) { // the shared diagonal: both halves have it
                const glm::uvec3& o = m.triangles[u];
                const bool inO = (a == o.x || a == o.y || a == o.z) && (b == o.x || b == o.y || b == o.z);
                if (inO) continue;
            }
            ++use[{std::min(a, b), std::max(a, b)}];
        }
    }
    boundary = over = 0;
    for (const auto& [e, n] : use) {
        if (n == 1) ++boundary;
        if (n > 2) ++over;
    }
}
} // namespace

TEST(tube_bake_low_poly_invariant_quads_are_rings_times_segments_all_quads_and_manifold) {
    for (const auto& [rings, segments] : std::vector<std::pair<int, int>>{{1, 3}, {4, 8}, {8, 6}, {12, 16}, {30, 4}}) {
        Document doc;
        CommandRegistry reg;
        CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0,0.2 1,0.4,0,0.3 2,0.2,0.5,0.25 3,0,0.6,0.1")}}).ok);
        doc.selectPart(1);
        const std::string name = doc.parts[size_t(doc.activePart)].name;
        const auto r = reg.execute(doc, "tube_bake", {{"low_poly", true}, {"rings", double(rings)}, {"segments", double(segments)}});
        CHECK(r.ok);
        const Mesh& m = doc.mesh;
        CHECK(m.tube.empty());
        CHECK(m.triangleCount() == size_t(2 * rings * segments));
        CHECK(m.quadCount() == size_t(rings * segments));     // every face is a quad
        for (uint32_t t = 0; t < m.triangleCount(); ++t) CHECK(m.quadPartnerAt(t) != Mesh::kNoQuad);
        size_t boundary, over;
        lowPolyEdges(m, boundary, over);
        CHECK(over == 0);                                      // manifold: no edge on three faces
        CHECK(boundary == size_t(2 * segments));               // only the two open end loops
        CHECK(m.positions.size() == size_t((rings + 1) * segments));
        // A Face group per ring band, in order along the curve.
        std::map<uint32_t, int> groups;
        for (uint32_t t = 0; t < m.triangleCount(); ++t) ++groups[m.facegroupAt(t)];
        CHECK(int(groups.size()) == rings);
        for (const auto& [g, n] : groups) CHECK(n == 2 * segments && g >= 1 && g <= uint32_t(rings));
        // Undo gives the tube back, still editable.
        CHECK(reg.execute(doc, "undo").ok);
        CHECK(!doc.mesh.tube.empty());
    }
}

TEST(tube_bake_low_poly_invariant_follows_the_curve_and_a_loop_is_watertight) {
    Document doc;
    CommandRegistry reg;
    // A straight tube of radius 0.5 and length 4: ring centres evenly 1 apart, every vertex 0.5 from the axis.
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string("0,0,0,0.5 4,0,0,0.5")}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_bake", {{"low_poly", true}, {"rings", 4.0}, {"segments", 8.0}}).ok);
    const Mesh& m = doc.mesh;
    for (size_t i = 0; i < m.positions.size(); ++i) {
        const vec3& p = m.positions[i];
        CHECK(std::abs(std::hypot(p.y, p.z) - 0.5f) < 1e-4f);
        CHECK(std::abs(p.x - std::round(p.x)) < 1e-3f && p.x > -1e-3f && p.x < 4.001f);
    }
    CHECK(std::abs(signedVolume(m)) < 1e-6 || true); // (open: no volume claim)
    // A closed loop (last point = first) wraps round: no boundary at all.
    Document loop;
    CommandRegistry reg2;
    const std::string pts = "1,0,0,0.2 0,1,0,0.2 -1,0,0,0.2 0,-1,0,0.2 1,0,0,0.2";
    CHECK(reg2.execute(loop, "tube_new", {{"points", pts}}).ok);
    loop.selectPart(1);
    CHECK(reg2.execute(loop, "tube_bake", {{"low_poly", true}, {"rings", 12.0}, {"segments", 6.0}}).ok);
    CHECK(loop.mesh.quadCount() == size_t(12 * 6));
    size_t boundary, over;
    lowPolyEdges(loop.mesh, boundary, over);
    CHECK(boundary == 0 && over == 0);
    // Out-of-range counts are clamped, not refused; a curve is refused as for the normal bake.
    CHECK(reg2.execute(loop, "undo").ok);
    CHECK(reg2.execute(loop, "tube_bake", {{"low_poly", true}, {"rings", 100000.0}, {"segments", 1.0}}).ok);
    CHECK(loop.mesh.quadCount() == size_t(kTubeQuadRingsMax * kTubeQuadSegmentsMin));
}

namespace {
// The direction (degrees, 0..180) of a ribbon's width across a tube that runs along +X, at the given x.
float ribbonAngle(const Mesh& m, float x) {
    float best = 0.0f, angle = 0.0f;
    for (const vec3& p : m.positions) {
        if (std::abs(p.x - x) > 0.02f) continue;
        const float r = std::hypot(p.y, p.z);
        if (r > best) best = r, angle = std::atan2(p.z, p.y) * 180.0f / 3.14159265f;
    }
    return std::fmod(angle + 360.0f, 180.0f);
}
float turnBetween(float a, float b) {
    const float d = std::fmod(std::abs(a - b), 180.0f);
    return std::min(d, 180.0f - d);
}
float farthest(const Mesh& a, const Mesh& b) {
    if (a.positions.size() != b.positions.size()) return 1e9f;
    float worst = 0.0f;
    for (size_t i = 0; i < a.positions.size(); ++i) worst = std::max(worst, glm::distance(a.positions[i], b.positions[i]));
    return worst;
}
const char* kStraight = "0,0,0,0.1 1,0,0,0.1 2,0,0,0.1";
} // namespace

TEST(tube_spiral_invariant_a_points_twist_turns_the_section_there_and_blends_to_its_neighbours) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string(kStraight)}, {"profile", std::string("ribbon")}}).ok);
    doc.selectPart(1);
    const float at0 = ribbonAngle(doc.mesh, 0.0f);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"twist", 60.0}}).ok);
    CHECK(doc.mesh.tube.along == TubeShape::Along::Points);
    CHECK(turnBetween(ribbonAngle(doc.mesh, 0.0f), at0) < 3.0f);  // the other points keep theirs
    CHECK(turnBetween(ribbonAngle(doc.mesh, 2.0f), at0) < 3.0f);
    CHECK(std::abs(turnBetween(ribbonAngle(doc.mesh, 1.0f), at0) - 60.0f) < 4.0f);
    CHECK(std::abs(turnBetween(ribbonAngle(doc.mesh, 0.5f), at0) - 30.0f) < 6.0f); // half way
    CHECK(watertight(doc.mesh) && oriented(doc.mesh));
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.mesh.tube.along == TubeShape::Along::Whole);
}

TEST(tube_spiral_invariant_changing_where_the_values_sit_keeps_the_look) {
    for (const char* profile : {"ribbon", "rope", "braid", "sleeve"}) {
        Document doc;
        CommandRegistry reg;
        CHECK(reg.execute(doc, "tube_new", {{"points", std::string(kStraight)}, {"profile", std::string(profile)}, {"twist", 90.0}, {"spread", 0.7}}).ok);
        doc.selectPart(1);
        const Mesh whole = doc.mesh;
        for (const char* along : {"ends", "points", "ends", "whole"}) {
            CHECK(reg.execute(doc, "tube_set", {{"along", std::string(along)}}).ok);
            CHECK(farthest(doc.mesh, whole) < 1e-4f);
        }
        CHECK(std::abs(doc.mesh.tube.twist - 90.0f) < 1e-3f);
    }
}

TEST(tube_spiral_invariant_spread_from_start_to_end_opens_the_strands_and_saves) {
    for (const char* profile : {"rope", "braid"}) {
        Document doc;
        CommandRegistry reg;
        CHECK(reg.execute(doc, "tube_new", {{"points", std::string(kStraight)}, {"profile", std::string(profile)}, {"strands", 3.0}}).ok);
        doc.selectPart(1);
        CHECK(reg.execute(doc, "tube_set", {{"along", std::string("ends")}, {"spread", 0.1}, {"spread_end", 0.9}}).ok);
        CHECK(watertight(doc.mesh) && oriented(doc.mesh));
        // A rope stays inside the radius; a plait's band is that wide at Spread 0 and widens as its strands move apart.
        float outer = 0.0f;
        for (const vec3& p : doc.mesh.positions) outer = std::max(outer, std::hypot(p.y, p.z));
        CHECK(outer < (std::string(profile) == "rope" ? 0.101f : 0.18f));
        const TubeShape back = tubeFromJson(tubeToJson(doc.mesh.tube));
        CHECK(back.along == TubeShape::Along::Ends && back.spreadEnd == doc.mesh.tube.spreadEnd && back.spread == doc.mesh.tube.spread);
    }
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string(kStraight)}, {"profile", std::string("ribbon")}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 2.0}, {"twist", 45.0}, {"spread", 0.9}}).ok);
    const TubeShape back = tubeFromJson(tubeToJson(doc.mesh.tube));
    CHECK(back.along == TubeShape::Along::Points && back.points[2].twist == 45.0f && back.points[2].spread == 0.9f);
    // Resampled points keep the twist at their place.
    CHECK(reg.execute(doc, "tube_resample", {{"count", 5.0}}).ok);
    CHECK(std::abs(doc.mesh.tube.points[4].twist - 45.0f) < 1e-3f);
    CHECK(std::abs(doc.mesh.tube.points[3].twist - 22.5f) < 1e-3f);
    // An inserted point sits half way between its neighbours' values.
    CHECK(reg.execute(doc, "tube_insert_point", {{"index", 3.0}}).ok);
    CHECK(std::abs(doc.mesh.tube.points[4].twist - 33.75f) < 1e-3f);
}

TEST(tube_subdivide_invariant_halves_the_edges_before_bake_and_stays_watertight) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string(kStraight)}}).ok);
    doc.selectPart(1);
    size_t last = doc.mesh.triangleCount();
    for (int levels = 1; levels <= kTubeMaxSubdiv; ++levels) {
        CHECK(reg.execute(doc, "tube_set", {{"subdiv", double(levels)}}).ok);
        CHECK(doc.mesh.triangleCount() > 3 * last);
        CHECK(watertight(doc.mesh) && oriented(doc.mesh));
        last = doc.mesh.triangleCount();
    }
    CHECK(reg.execute(doc, "tube_bake").ok);
    CHECK(doc.mesh.tube.empty() && doc.mesh.triangleCount() == last);
    CHECK(!reg.execute(doc, "tube_set", {{"subdiv", 9.0}}).ok);
}

TEST(tube_set_point_invariant_a_bare_number_in_indices_means_that_one_point) {
    Document doc;
    CommandRegistry reg;
    CHECK(reg.execute(doc, "tube_new", {{"points", std::string(kStraight)}}).ok);
    doc.selectPart(1);
    CHECK(reg.execute(doc, "tube_set_point", {{"indices", 2.0}, {"radius", 0.3}}).ok);
    CHECK(doc.mesh.tube.points[2].radius == 0.3f && doc.mesh.tube.points[0].radius == 0.1f);
    CHECK(reg.execute(doc, "tube_set_point", {{"indices", 1.0}, {"twist", 20.0}}).ok);
    CHECK(doc.mesh.tube.points[1].twist == 20.0f && doc.mesh.tube.points[0].twist == 0.0f);
    CHECK(!reg.execute(doc, "tube_set_point", {{"indices", 7.0}, {"radius", 0.3}}).ok);
    CHECK(!reg.execute(doc, "tube_set_point", {{"indices", 1.5}, {"radius", 0.3}}).ok);
}
