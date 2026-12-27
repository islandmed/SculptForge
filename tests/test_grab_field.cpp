// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A Move drag on the graphics card (core/GrabField.h): what it draws from the mesh at the press, the weights and one vector is the mesh
// the pen leaves behind, with every option of Move, in position and in shading.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/AutoMask.h"
#include "core/Commands.h"
#include "core/GrabField.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

using namespace sf;

namespace {
// A sphere with folds: a wavy, partly overhanging surface.
Mesh folded(int level) {
    Mesh m = makeIcosphere(level);
    for (glm::vec3& p : m.positions) p *= 1.0f + 0.06f * std::sin(9.0f * p.x + 2.0f) * std::sin(8.0f * p.y) + 0.04f * std::sin(11.0f * p.z);
    m.recomputeAllNormals();
    return m;
}
// A second, smaller sphere inside the first: only what is joined to it, or seen, may move.
void twoSheets(Mesh& m) {
    const uint32_t n = uint32_t(m.positions.size());
    const std::vector<glm::uvec3> t = m.triangles;
    for (uint32_t v = 0; v < n; ++v) m.positions.push_back(m.positions[v] * 0.85f);
    for (const glm::uvec3& q : t) m.triangles.push_back(q + glm::uvec3(n));
    m.rebuildTopology();
    m.recomputeAllNormals();
}
struct Case {
    const char* name;
    std::function<void(DabParams&, Symmetry&, Mesh&)> set;
};
} // namespace

TEST(grab_field_entries_survive_packing) {
    for (const GrabEntry& e : {GrabEntry{0.37f, 5, {1.5f, -0.2f, 0.7f}}, GrabEntry{1.0f, 63, {-0.01f, -0.02f, -2.0f}}, GrabEntry{0.0f, 0, {0, 0, 0}}, GrabEntry{1e-3f, 1, {0, -300.0f, 0}}}) {
        uint32_t w[2];
        packGrabEntry(e, w);
        const GrabEntry b = unpackGrabEntry(w[0], w[1]);
        CHECK(std::abs(b.weight - e.weight) < 1e-6f);
        CHECK(b.copy == e.copy);
        CHECK(glm::length(b.slope - e.slope) <= 2e-3f * glm::length(e.slope));
    }
}

TEST(grab_field_draws_the_laid_mesh_with_every_option) {
    AutoMask mask;
    mask.channel[AutoMask::ViewAngle].on = true;
    const std::vector<Case> cases = {
        {"plain", [](DabParams&, Symmetry&, Mesh&) {}},
        {"Falloff", [](DabParams& p, Symmetry&, Mesh&) { p.focal = 0.5f; }},
        {"mirror on the line", [](DabParams& p, Symmetry& s, Mesh& m) {
             s.x = true;
             p.center = m.positions[0];
             for (const glm::vec3& q : m.positions)
                 if (q.z > 0.0f && std::abs(q.x) + std::abs(q.y - 0.2f) < std::abs(p.center.x) + std::abs(p.center.y - 0.2f) + (p.center.z > 0.0f ? 0.0f : 9.0f)) p.center = q;
         }},
        {"mirror X Y Z", [](DabParams&, Symmetry& s, Mesh&) { s.x = s.y = s.z = true; }},
        {"radial 12", [](DabParams&, Symmetry& s, Mesh&) { s.radialEnabled = true, s.radial = 12, s.radialAxis = 2; }},
        {"Connected only", [](DabParams& p, Symmetry&, Mesh& m) { p.connectedOnly = true, twoSheets(m); }},
        {"View falloff", [](DabParams& p, Symmetry&, Mesh&) { p.viewFalloff = true; }},
        {"Surface distance", [](DabParams& p, Symmetry&, Mesh&) { p.surfaceDistance = true; }},
        {"Front faces only", [](DabParams& p, Symmetry&, Mesh&) { p.frontFacesOnly = true, p.radius = 0.9f; }},
        {"Visible only", [](DabParams& p, Symmetry&, Mesh& m) { p.visibleOnly = true, p.hasEye = true, p.eye = p.center * 4.0f, twoSheets(m); }},
        {"Auto-masking", [&](DabParams& p, Symmetry&, Mesh&) { p.autoMask = &mask, p.radius = 0.9f; }},
        {"mask", [](DabParams&, Symmetry&, Mesh& m) {
             m.mask.resize(m.positions.size());
             for (size_t i = 0; i < m.mask.size(); ++i) m.mask[i] = glm::smoothstep(-0.2f, 0.3f, m.positions[i].x);
         }},
        {"mask, hard edge", [](DabParams&, Symmetry&, Mesh& m) {
             m.mask.resize(m.positions.size());
             for (size_t i = 0; i < m.mask.size(); ++i) m.mask[i] = m.positions[i].x > 0.1f ? 1.0f : 0.0f;
         }},
        {"mask, mirror and View falloff", [](DabParams& p, Symmetry& s, Mesh& m) {
             s.x = true, p.viewFalloff = true;
             m.mask.resize(m.positions.size());
             for (size_t i = 0; i < m.mask.size(); ++i) m.mask[i] = glm::smoothstep(0.0f, 0.4f, m.positions[i].y);
         }},
    };
    const Mesh start = folded(6);
    std::printf("  %-30s %8s %10s %10s | shading, degrees off the laid mesh: p99, worst; (left as at the press: p99)\n", "option", "points", "entries", "position");
    size_t plain = 0;
    for (const Case& c : cases) {
        for (float pull : {0.3f, 1.0f}) {
            Mesh mesh = start;
            DabParams p;
            p.center = glm::normalize(glm::vec3(0.35f, 0.25f, 1.0f));
            p.radius = 0.5f;
            p.strength = 0.5f;
            Symmetry sym{false, false, false};
            c.set(p, sym, mesh);
            float nearest = 1e9f;
            glm::vec3 at = p.center;
            for (const glm::vec3& q : mesh.positions)
                if (const float d = glm::distance(q, p.center); d < nearest) nearest = d, at = q;
            p.center = at;
            p.viewDir = -glm::normalize(p.center);
            Document d = makeDoc(mesh);
            const std::vector<glm::vec3> before = d.mesh.positions, normals = d.mesh.normals;
            d.sculptor.beginStroke(d.mesh, "Move");
            d.sculptor.beginGrab(d.mesh, d.bvh, p, sym);
            GrabField f;
            const bool ok = d.sculptor.grabField(d.mesh, f);
            CHECK(ok);
            if (!ok) continue;
            const glm::vec3 delta = glm::normalize(p.center + glm::vec3(0.2f, 0.5f, 0.0f)) * (pull * p.radius);
            d.sculptor.grab(d.mesh, d.bvh, delta);
            d.sculptor.endStroke();
            // (each option must bite here, or its row says nothing)
            if (std::string(c.name) == "plain") plain = f.words.size();
            else if (p.connectedOnly || p.visibleOnly) CHECK(*std::max_element(f.verts.begin(), f.verts.end()) < before.size() / 2);
            else if (p.autoMask) { // (against the same grab without it: weights that differ, not only fewer points)
                Document without = makeDoc(mesh);
                DabParams q = p;
                q.autoMask = nullptr;
                without.sculptor.beginStroke(without.mesh, "Move");
                without.sculptor.beginGrab(without.mesh, without.bvh, q, sym);
                GrabField g;
                CHECK(without.sculptor.grabField(without.mesh, g));
                float most = 0.0f;
                for (uint32_t v : g.verts) most = std::max(most, glm::distance(grabFieldPosition(g, v, before[v], delta), grabFieldPosition(f, v, before[v], delta)));
                CHECK(most > 0.02f * p.radius);
            } else if (std::string(c.name) != "Falloff") CHECK(f.words.size() != plain);
            float worst = 0.0f;
            std::vector<float> off, stale;
            size_t left = 0;
            for (uint32_t v = 0; v < before.size(); ++v) {
                worst = std::max(worst, glm::distance(grabFieldPosition(f, v, before[v], delta), d.mesh.positions[v]));
                if (f.code[v] == 0) {
                    left += before[v] != d.mesh.positions[v] || glm::dot(normals[v], d.mesh.normals[v]) < 0.99999f;
                    continue;
                }
                const auto degrees = [&](const glm::vec3& n) { return glm::degrees(std::acos(std::clamp(glm::dot(n, d.mesh.normals[v]), -1.0f, 1.0f))); };
                off.push_back(degrees(grabFieldNormal(f, v, before[v], normals[v], delta)));
                stale.push_back(degrees(normals[v]));
            }
            std::sort(off.begin(), off.end());
            std::sort(stale.begin(), stale.end());
            const auto p99 = [](const std::vector<float>& a) { return a[size_t(double(a.size() - 1) * 0.99)]; };
            std::printf("  %-26s %.1f %8zu %10zu %10.1e | %6.2f %6.2f (%.1f)\n", c.name, pull, f.verts.size(), f.words.size() / 2, worst / p.radius, p99(off), off.back(), p99(stale));
            CHECK(worst < 1e-5f * p.radius);
            CHECK(left == 0); // every point the drag moves or turns is on the card's list
            CHECK(p99(off) < 0.25f * p99(stale) + 0.5f);
        }
    }
}

TEST(grab_field_big_grab_turns_as_the_laid_mesh) {
    // A big grab shaped by its falloff alone takes its slopes from the falloff's formula, not from the faces around each point: the same
    // shading as the laid mesh, and no point the drag moves or turns left out. (Mirrors that overlap: the shared points take the faces.)
    struct Big {
        const char* name;
        float focal;
        bool connected, mirror;
    };
    const Mesh start = folded(7);
    for (const Big& c : {Big{"plain", 0.0f, false, false}, Big{"Falloff 0.5", 0.5f, false, false}, Big{"Falloff -0.5", -0.5f, false, false},
                         Big{"Connected only", 0.0f, true, false}, Big{"mirror, overlapping", 0.0f, false, true}}) {
        Mesh mesh = start;
        if (c.connected) twoSheets(mesh);
        DabParams p;
        const glm::vec3 aim = glm::normalize(glm::vec3(0.35f, 0.25f, 1.0f));
        float nearest = 1e9f;
        for (const glm::vec3& q : mesh.positions)
            if (const float d = glm::distance(q, aim); d < nearest) nearest = d, p.center = q;
        p.viewDir = -aim;
        p.radius = 0.9f;
        p.strength = 0.4f;
        p.focal = c.focal;
        p.connectedOnly = c.connected;
        Document d = makeDoc(mesh);
        const std::vector<glm::vec3> before = d.mesh.positions, normals = d.mesh.normals;
        d.sculptor.beginStroke(d.mesh, "Move");
        d.sculptor.beginGrab(d.mesh, d.bvh, p, Symmetry{c.mirror, false, false});
        GrabField f;
        CHECK(d.sculptor.grabField(d.mesh, f));
        CHECK(f.verts.size() > d.sculptor.grabVertices()); // (and the points round the rim, which turn)
        CHECK(std::is_sorted(f.verts.begin(), f.verts.end()));
        const glm::vec3 delta = glm::normalize(p.center + glm::vec3(0.2f, 0.5f, 0.0f)) * 0.7f;
        d.sculptor.grab(d.mesh, d.bvh, delta);
        d.sculptor.endStroke();
        float worst = 0.0f;
        size_t left = 0;
        std::vector<float> off, stale;
        for (uint32_t v = 0; v < before.size(); ++v) {
            worst = std::max(worst, glm::distance(grabFieldPosition(f, v, before[v], delta), d.mesh.positions[v]));
            const auto degrees = [&](const glm::vec3& n) { return glm::degrees(std::acos(std::clamp(glm::dot(n, d.mesh.normals[v]), -1.0f, 1.0f))); };
            if (f.code[v] == 0) {
                left += before[v] != d.mesh.positions[v] || degrees(normals[v]) > 0.3f;
                continue;
            }
            off.push_back(degrees(grabFieldNormal(f, v, before[v], normals[v], delta)));
            stale.push_back(degrees(normals[v]));
        }
        std::sort(off.begin(), off.end());
        std::sort(stale.begin(), stale.end());
        const size_t at = (off.size() - 1) * 99 / 100;
        std::printf("  %-20s %7zu points, position %.1e of the radius, shading off by p99 %.2f, worst %.2f degrees (left as at the press: %.1f)\n", c.name, f.verts.size(), worst / p.radius, off[at], off.back(), stale[at]);
        CHECK(worst < 1e-5f * p.radius);
        CHECK(left == 0);
        CHECK(off[at] < 0.1f * stale[at] + 0.5f);
    }
}

TEST(grab_field_formula_is_the_laid_mesh) {
    // A big grab that only its falloff shapes is drawn from the formula, no list: the laid mesh again, overlapping copies too.
    struct Big {
        const char* name;
        float focal;
        int copies; // 0: none, 1: X, 2: X Y Z, 3: radial 12
    };
    const Mesh start = folded(7);
    for (const Big& c : {Big{"plain", 0.0f, 0}, Big{"Falloff 0.5", 0.5f, 0}, Big{"mirror X, overlapping", 0.0f, 1}, Big{"mirror X Y Z", 0.3f, 2}, Big{"radial 12", 0.0f, 3}}) {
        DabParams p;
        const glm::vec3 aim = glm::normalize(glm::vec3(0.35f, 0.25f, 1.0f));
        float nearest = 1e9f;
        for (const glm::vec3& q : start.positions)
            if (const float d = glm::distance(q, aim); d < nearest) nearest = d, p.center = q;
        p.viewDir = -aim;
        p.radius = 0.9f;
        p.strength = 0.4f;
        p.focal = c.focal;
        Symmetry sym{c.copies == 1 || c.copies == 2, c.copies == 2, c.copies == 2};
        if (c.copies == 3) sym.radialEnabled = true, sym.radial = 12, sym.radialAxis = 2;
        Document d = makeDoc(start);
        const std::vector<glm::vec3> before = d.mesh.positions, normals = d.mesh.normals;
        d.sculptor.beginStroke(d.mesh, "Move");
        d.sculptor.beginGrab(d.mesh, d.bvh, p, sym);
        GrabField f;
        f.formulaFrom = 1;
        CHECK(d.sculptor.grabField(d.mesh, f));
        CHECK(f.formula && f.words.empty());
        const glm::vec3 delta = glm::normalize(p.center + glm::vec3(0.2f, 0.5f, 0.0f)) * 0.5f;
        d.sculptor.grab(d.mesh, d.bvh, delta);
        d.sculptor.endStroke();
        float worst = 0.0f;
        std::vector<float> off, stale;
        for (uint32_t v = 0; v < before.size(); ++v) {
            worst = std::max(worst, glm::distance(grabFieldPosition(f, v, before[v], delta), d.mesh.positions[v]));
            const auto degrees = [&](const glm::vec3& n) { return glm::degrees(std::acos(std::clamp(glm::dot(n, d.mesh.normals[v]), -1.0f, 1.0f))); };
            off.push_back(degrees(grabFieldNormal(f, v, before[v], normals[v], delta)));
            if (before[v] != d.mesh.positions[v]) stale.push_back(degrees(normals[v]));
        }
        std::sort(off.begin(), off.end());
        std::sort(stale.begin(), stale.end());
        const float p99 = off[(off.size() - 1) * 99 / 100], was = stale[(stale.size() - 1) * 99 / 100];
        std::printf("  %-22s position %.1e of the radius, shading off by p99 %.2f, worst %.2f degrees (left as at the press: %.1f)\n", c.name, worst / p.radius, p99, off.back(), was);
        CHECK(worst < 1e-5f * p.radius);
        CHECK(p99 < 0.1f * was + 0.5f);
        // The next grab with an option has its list again, and no formula.
        p.connectedOnly = true;
        d.sculptor.beginStroke(d.mesh, "Move");
        d.sculptor.beginGrab(d.mesh, d.bvh, p, sym);
        CHECK(d.sculptor.grabField(d.mesh, f));
        CHECK(!f.formula && !f.words.empty());
        d.sculptor.endStroke();
    }
}

TEST(grab_field_with_dynamic_is_the_plain_grab) {
    // Move never remeshes, with Dynamic on either (docs/guide/sculpting.md): the card draws it, the same bits, the same triangles.
    std::vector<glm::vec3> laid[2];
    for (int dynamic = 0; dynamic < 2; ++dynamic) {
        Document d = makeDoc(folded(5));
        const size_t faces = d.mesh.triangles.size();
        d.sculptor.dyntopo.enabled = dynamic == 1;
        DabParams p;
        p.center = d.mesh.positions[0];
        p.viewDir = -glm::normalize(p.center);
        p.radius = 0.5f;
        p.strength = 0.5f;
        d.sculptor.beginStroke(d.mesh, "Move");
        d.sculptor.beginGrab(d.mesh, d.bvh, p, Symmetry{false, false, false});
        GrabField f;
        CHECK(d.sculptor.grabField(d.mesh, f));
        d.sculptor.grab(d.mesh, d.bvh, glm::normalize(p.center) * 0.8f);
        d.sculptor.endStroke();
        CHECK(d.mesh.triangles.size() == faces);
        laid[dynamic] = d.mesh.positions;
    }
    CHECK(laid[0] == laid[1]);
}

TEST(grab_field_is_empty_again_for_the_next_grab) {
    Document d = makeDoc(folded(4));
    GrabField f;
    DabParams p;
    p.radius = 0.4f, p.strength = 0.5f;
    for (const glm::vec3 c : {glm::vec3(0, 0, 1), glm::vec3(0, 1, 0)}) {
        p.center = c;
        d.sculptor.beginStroke(d.mesh, "Move");
        d.sculptor.beginGrab(d.mesh, d.bvh, p, Symmetry{});
        CHECK(d.sculptor.grabField(d.mesh, f));
        d.sculptor.endStroke();
        size_t set = 0;
        for (uint32_t code : f.code) set += code != 0;
        CHECK(set == f.verts.size());
    }
}

// The promise on a dense curved mesh, for the drag as the card draws it and for the mesh it leaves: across the X mirror, with the options
// that fade the pull, no spike at the edge, nothing past the reach, no face inside out, two mirror images; and undo takes it all back.
TEST(grab_field_invariant_dense_sphere_mirror_drag) {
    using namespace sf::geom;
    const std::vector<uint32_t> twin = mirrorMapX(denseSphereFixture().mesh);
    const float edge = meanEdge(denseSphereFixture().mesh);
    for (int option = 0; option < 4; ++option) {
        Document d = denseSphere();
        const std::vector<glm::vec3> before = d.mesh.positions, normals = d.mesh.normals;
        DabParams p;
        p.center = glm::normalize(glm::vec3(0.06f, 0.25f, 0.97f)); // (the mirror's region overlaps this one)
        p.viewDir = glm::vec3(0, 0, -1);
        p.radius = 0.3f;
        p.strength = 0.5f;
        p.frontFacesOnly = option == 1;
        p.surfaceDistance = option == 2;
        p.viewFalloff = option == 3;
        const glm::vec3 delta(0.02f, 0.05f, 0.14f);
        d.sculptor.beginStroke(d.mesh, "Move");
        d.sculptor.beginGrab(d.mesh, d.bvh, p, Symmetry{true, false, false});
        GrabField f;
        CHECK(d.sculptor.grabField(d.mesh, f));
        CHECK(d.mesh.positions == before); // (asking for the weights moves nothing)
        Mesh drawn = d.mesh;
        for (uint32_t v = 0; v < before.size(); ++v) drawn.positions[v] = grabFieldPosition(f, v, before[v], delta);
        d.sculptor.grab(d.mesh, d.bvh, delta);
        UndoRecord undo = d.sculptor.endStroke();
        const std::vector<glm::vec3> centers = {p.center, glm::vec3(-p.center.x, p.center.y, p.center.z)};
        for (const Mesh* m : {&drawn, &d.mesh}) {
            const EdgeReport e = edgeOutliers(*m, before, centers, p.radius, edge);
            CHECK(maxMove(before, *m) > 0.1f);
            CHECK(nonFinite(*m) == 0);
            if (!p.viewFalloff) CHECK(maxMoveOutside(before, *m, centers, 1.05f * p.radius) == 0.0f); // (View falloff reaches through the model)
            CHECK(symmetryError(*m, twin) < 1e-5f);
            CHECK(invertedFaces(before, *m) == 0);
            CHECK(e.spikes == 0);
        }
        d.undo.push(std::move(undo));
        CHECK(d.undo.undo(d.mesh, d.bvh));
        CHECK(d.mesh.positions == before);
        CHECK(d.mesh.normals == normals);
    }
}
