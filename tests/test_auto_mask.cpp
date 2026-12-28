// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Brush auto-masking (core/AutoMask.h, Sculpt > Brush > Auto-masking). The promises, on curved meshes:
//   Back faces          no vertex facing away from the view moves, even with the brush reaching through (View falloff)
//   View angle          no vertex turned past the Limit angle moves; the fade adds no spike at the falloff edge
//   Cavity              a convex sphere has no cavity: nothing moves; Invert (ridges) does
//   Face group          a vertex all of whose triangles are another group never moves, also when the stroke runs onto it
//   Connected surface   a separate piece inside the brush never moves
//   Strength            50% of a mask that holds back everything moves the surface half as far
// for the sculpt brushes, a recipe brush and Move; and the settings: kept per brush, a new brush starts with none.
#include "TestHarness.h"
#include "GeomInvariants.h"

#include "core/AutoMask.h"
#include "core/BrushRecipe.h"
#include "core/BrushSettings.h"
#include "core/Micro.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

using namespace sf;

namespace {

const Symmetry kNoSym{false, false, false};

Document sphereDoc(int level = 6) {
    geom::Fixture f;
    f.mesh = makeIcosphere(level);
    f.bvh.build(f.mesh);
    return geom::docFrom(f);
}

DabParams dabAt(glm::vec3 c, float radius, const AutoMask* am) {
    DabParams p;
    p.center = c;
    p.viewDir = glm::vec3(0, 0, -1);
    p.pickNormal = glm::vec3(0, 0, 1);
    p.radius = radius;
    p.strength = 0.6f;
    p.autoMask = am;
    return p;
}

AutoMask only(AutoMask::Kind k, float strength = 1.0f) {
    AutoMask am;
    am.channel[k].on = true;
    am.channel[k].strength = strength;
    return am;
}

// One stroke of `dabs` dabs from `c` (a short drag along +x) with `type` (or `recipe`), and the positions before.
std::vector<glm::vec3> stroke(Document& d, BrushType type, const BrushRecipe* recipe, DabParams p, int dabs = 4, float step = 0.01f) {
    std::vector<glm::vec3> before = d.mesh.positions;
    CHECK(d.sculptor.beginStroke(d.mesh, "auto mask"));
    for (int i = 0; i < dabs; ++i) {
        DabParams q = p;
        q.center = glm::normalize(p.center + glm::vec3(step * float(i), 0, 0));
        q.strokeDelta = glm::vec3(i ? step : 0.0f, 0, 0);
        if (recipe) d.sculptor.dabRecipe(d.mesh, d.bvh, *recipe, q, kNoSym);
        else d.sculptor.dab(d.mesh, d.bvh, type, q, kNoSym);
    }
    d.undo.push(d.sculptor.endStroke());
    return before;
}

// The largest move of a vertex `pick` selects (by its normal before the stroke).
template <class F>
float maxMoveWhere(const Document& d, const std::vector<glm::vec3>& before, const std::vector<glm::vec3>& normals, F pick) {
    float m = 0.0f;
    for (size_t v = 0; v < before.size(); ++v)
        if (pick(uint32_t(v), normals[v])) m = std::max(m, glm::distance(before[v], d.mesh.positions[v]));
    return m;
}

BrushRecipe clayRecipe() {
    BrushRecipe r;
    r.name = "Auto Mask Clay";
    r.plane = BrushRecipe::Plane::Clay;
    r.depth = 0.5f;
    return r;
}

} // namespace

TEST(auto_mask_backface_keeps_the_far_side) {
    const BrushRecipe clay = clayRecipe();
    const AutoMask am = only(AutoMask::Backface);
    for (int b = 0; b < 4; ++b) {
        const BrushType t = b == 0 ? BrushType::Standard : b == 1 ? BrushType::Inflate : b == 2 ? BrushType::Smooth : BrushType::Standard;
        const BrushRecipe* recipe = b == 3 ? &clay : nullptr;
        float back[2] = {0.0f, 0.0f}, front[2] = {0.0f, 0.0f};
        for (int on = 0; on < 2; ++on) {
            Document d = sphereDoc();
            const std::vector<glm::vec3> normals = d.mesh.normals;
            DabParams p = dabAt(glm::vec3(0, 0, 1), 0.5f, on ? &am : nullptr);
            p.viewFalloff = true; // (the cylinder reaches through to the back)
            const auto before = stroke(d, t, recipe, p);
            back[on] = maxMoveWhere(d, before, normals, [](uint32_t, glm::vec3 n) { return n.z <= 0.0f; });
            front[on] = maxMoveWhere(d, before, normals, [](uint32_t, glm::vec3 n) { return n.z > 0.5f; });
        }
        std::printf("backface %-10s back off %.5f on %.5f | front off %.5f on %.5f\n", recipe ? "recipe" : brushName(t), back[0],
                    back[1], front[0], front[1]);
        CHECK(back[1] == 0.0f);
        CHECK(front[1] > 0.5f * front[0]);
    }
}

TEST(auto_mask_view_angle_limit_and_edge) {
    const AutoMask am = [] {
        AutoMask a = only(AutoMask::ViewAngle);
        a.viewAngle = 40.0f;
        return a;
    }();
    const float cosLimit = std::cos(glm::radians(40.0f));
    for (BrushType t : {BrushType::Standard, BrushType::Clay, BrushType::Inflate}) {
        Document d = sphereDoc();
        const std::vector<glm::vec3> normals = d.mesh.normals;
        const auto before = stroke(d, t, nullptr, dabAt(glm::vec3(0, 0, 1), 0.9f, &am));
        const float past = maxMoveWhere(d, before, normals, [&](uint32_t, glm::vec3 n) { return n.z < cosLimit - 1e-3f; });
        const float centre = maxMoveWhere(d, before, normals, [](uint32_t, glm::vec3 n) { return n.z > 0.98f; });
        std::printf("view angle %-9s past the limit %.6f centre %.5f\n", brushName(t), past, centre);
        CHECK(past == 0.0f);
        CHECK(centre > 0.0f);
    }
    // The fade is smooth: no spike or step at its edge beyond the stroke without it, on the dense sphere.
    const float edge = geom::meanEdge(geom::denseSphereFixture().mesh);
    AutoMask wide = only(AutoMask::ViewAngle);
    wide.viewAngle = 20.0f; // (inside the brush, so its fade crosses the falloff)
    for (BrushType t : {BrushType::Standard, BrushType::Clay}) {
        geom::EdgeReport rep[2];
        for (int on = 0; on < 2; ++on) {
            Document d = geom::denseSphere();
            const std::vector<glm::vec3> before = d.mesh.positions;
            const auto strokes = geom::overlapStrokes(glm::vec3(0, 0, 1), 0.15f);
            CHECK(d.sculptor.beginStroke(d.mesh, brushName(t)));
            for (const auto& s : strokes)
                for (DabParams p : s) {
                    p.autoMask = on ? &wide : nullptr;
                    d.sculptor.dab(d.mesh, d.bvh, t, p, kNoSym);
                }
            d.undo.push(d.sculptor.endStroke());
            rep[on] = geom::edgeOutliers(d.mesh, before, geom::centersOf(strokes), 0.15f, edge);
            CHECK(geom::nonFinite(d.mesh) == 0);
        }
        std::printf("view angle dense %-9s spikes off %d on %d worst off %.3f on %.3f\n", brushName(t), rep[0].spikes, rep[1].spikes,
                    rep[0].worst, rep[1].worst);
        CHECK(rep[1].spikes <= rep[0].spikes);
    }
}

TEST(auto_mask_cavity_on_a_convex_sphere) {
    AutoMask cav = only(AutoMask::Cavity);
    AutoMask ridge = cav;
    ridge.cavityInvert = true;
    ridge.channel[AutoMask::Cavity].curve = 0.25f; // (a sphere's ridge reading is faint: let it through)
    float moved[3] = {};
    const AutoMask* masks[3] = {nullptr, &cav, &ridge};
    for (int i = 0; i < 3; ++i) {
        Document d = sphereDoc(4); // (coarse: the ridge reading is a share of the edge)
        const auto before = stroke(d, BrushType::Standard, nullptr, dabAt(glm::vec3(0, 0, 1), 0.5f, masks[i]));
        moved[i] = geom::maxMove(before, d.mesh);
    }
    std::printf("cavity: off %.5f cavity %.6f ridges %.5f\n", moved[0], moved[1], moved[2]);
    CHECK(moved[0] > 0.0f);
    CHECK(moved[1] == 0.0f);
    CHECK(moved[2] > 0.0f);
}

TEST(auto_mask_face_group_holds_the_other_group) {
    for (int b = 0; b < 2; ++b) {
        Document d = sphereDoc();
        auto& groups = d.mesh.ensureFaceGroups(0);
        for (uint32_t t = 0; t < d.mesh.triangleCount(); ++t) {
            const glm::uvec3 f = d.mesh.triangles[t];
            groups[t] = d.mesh.positions[f.x].x + d.mesh.positions[f.y].x + d.mesh.positions[f.z].x > 0.0f ? 1u : 0u;
        }
        // Each vertex: the share of its triangles in group 1.
        std::vector<float> share(d.mesh.vertexCount(), 0.0f);
        for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
            int all = 0, in = 0;
            for (uint32_t t : d.mesh.vertexTriangles(v)) ++all, in += d.mesh.facegroupAt(t) == 1u;
            share[v] = all ? float(in) / float(all) : 0.0f;
        }
        const AutoMask am = only(AutoMask::FaceGroup);
        const std::vector<glm::vec3> normals = d.mesh.normals;
        const BrushRecipe clay = clayRecipe();
        // (from group 1 across the border into group 0: the stroke keeps to the group it began on)
        const auto before = stroke(d, BrushType::Standard, b ? &clay : nullptr, dabAt(glm::normalize(glm::vec3(0.08f, 0, 1)), 0.4f, &am), 6, -0.06f);
        const float other = maxMoveWhere(d, before, normals, [&](uint32_t v, glm::vec3) { return share[v] == 0.0f; });
        const float mine = maxMoveWhere(d, before, normals, [&](uint32_t v, glm::vec3) { return share[v] == 1.0f; });
        std::printf("face group %s: other group %.6f own group %.5f\n", b ? "recipe" : "Standard", other, mine);
        CHECK(other == 0.0f);
        CHECK(mine > 0.0f);
    }
}

TEST(auto_mask_connected_surface_keeps_a_separate_piece) {
    // A unit sphere and a small one beside its top, 0.1 apart: a brush on the big one's top reaches into the small one.
    Mesh big = makeIcosphere(5), small = makeIcosphere(4, 0.2f);
    const glm::vec3 at(0.35f, 0.0f, 1.25f);
    const uint32_t offset = uint32_t(big.positions.size());
    for (const glm::vec3& q : small.positions) big.positions.push_back(q + at);
    for (const glm::uvec3& t : small.triangles) big.triangles.push_back(t + glm::uvec3(offset));
    big.rebuildTopology();
    big.recomputeAllNormals();
    geom::Fixture f;
    f.mesh = std::move(big);
    f.bvh.build(f.mesh);
    const AutoMask am = only(AutoMask::Topological);
    float piece[2] = {};
    for (int on = 0; on < 2; ++on) {
        Document d = geom::docFrom(f);
        const std::vector<glm::vec3> normals = d.mesh.normals;
        const auto before = stroke(d, BrushType::Standard, nullptr, dabAt(glm::vec3(0, 0, 1), 0.6f, on ? &am : nullptr), 1);
        piece[on] = maxMoveWhere(d, before, normals, [&](uint32_t v, glm::vec3) { return v >= offset; });
        CHECK(geom::maxMove(before, d.mesh) > 0.0f);
    }
    std::printf("connected surface: separate piece off %.5f on %.6f\n", piece[0], piece[1]);
    CHECK(piece[0] > 0.0f);
    CHECK(piece[1] == 0.0f);
}

TEST(auto_mask_strength_and_curve) {
    float moved[3] = {};
    AutoMask half = only(AutoMask::Cavity, 0.5f);
    AutoMask none = only(AutoMask::Cavity, 0.0f);
    const AutoMask* masks[3] = {nullptr, &half, &none};
    for (int i = 0; i < 3; ++i) {
        Document d = sphereDoc();
        const auto before = stroke(d, BrushType::Standard, nullptr, dabAt(glm::vec3(0, 0, 1), 0.3f, masks[i]), 1);
        moved[i] = geom::maxMove(before, d.mesh);
    }
    std::printf("strength: off %.5f half %.5f zero %.5f\n", moved[0], moved[1], moved[2]);
    CHECK(std::abs(moved[1] / moved[0] - 0.5f) < 0.05f);
    CHECK(moved[2] == moved[0]); // (0: as off)
    CHECK(!none.any());
}

TEST(auto_mask_move_keeps_the_far_side) {
    const AutoMask am = only(AutoMask::Backface);
    float back[2] = {}, front[2] = {};
    for (int on = 0; on < 2; ++on) {
        Document d = sphereDoc();
        const std::vector<glm::vec3> normals = d.mesh.normals, before = d.mesh.positions;
        DabParams p = dabAt(glm::vec3(0, 0, 1), 0.5f, on ? &am : nullptr);
        p.viewFalloff = true;
        CHECK(d.sculptor.beginStroke(d.mesh, "Move"));
        d.sculptor.beginGrab(d.mesh, d.bvh, p, kNoSym);
        d.sculptor.grab(d.mesh, d.bvh, glm::vec3(0.1f, 0.0f, 0.0f));
        d.undo.push(d.sculptor.endStroke());
        back[on] = maxMoveWhere(d, before, normals, [](uint32_t, glm::vec3 n) { return n.z <= 0.0f; });
        front[on] = maxMoveWhere(d, before, normals, [](uint32_t, glm::vec3 n) { return n.z > 0.5f; });
    }
    std::printf("move: back off %.5f on %.5f | front off %.5f on %.5f\n", back[0], back[1], front[0], front[1]);
    CHECK(back[0] > 0.0f);
    CHECK(back[1] == 0.0f);
    CHECK(front[1] > 0.9f * front[0]);
}

TEST(auto_mask_settings_per_brush) {
    AutoMask am = only(AutoMask::Cavity, 0.4f);
    am.cavityInvert = true;
    am.channel[AutoMask::ViewAngle] = {true, 0.7f, 2.0f};
    am.viewAngle = 35.0f;
    AutoMask back;
    back.applyJson(am.toJson());
    CHECK(back == am);
    // Kept with the brush; a brush not used yet starts with none; saved and loaded with the rest.
    BrushSettingsStore store;
    BrushToolSettings live;
    live.autoMask = am;
    const BrushToolSettings clay = store.switchBrush("builtin:Standard", "builtin:Clay", live);
    CHECK(!clay.autoMask.any());
    CHECK(store.switchBrush("builtin:Clay", "builtin:Standard", clay).autoMask == am);
    BrushToolSettings saved;
    saved.applyJson(live.toJson());
    CHECK(saved.autoMask == am);
    CHECK(!BrushToolSettings().toJson().has("auto_mask")); // (off: other brushes' entries as they were)
    // Out of range and broken values are clamped.
    Json j = Json::object();
    Json c = Json::object();
    c.set("strength", 5.0);
    c.set("curve", -1.0);
    j.set("cavity", std::move(c));
    AutoMask clamped;
    clamped.applyJson(j);
    CHECK(clamped.channel[AutoMask::Cavity].on && clamped.channel[AutoMask::Cavity].strength == 1.0f &&
          clamped.channel[AutoMask::Cavity].curve == 0.25f);
}

namespace {

// The largest umbrella of the stroke's displacement (a vertex's move less its ring's mean move), in mean edges: a smooth
// stroke scores well under 1, a spike its height.
float roughness(const Mesh& after, const std::vector<glm::vec3>& before, float edge) {
    float worst = 0.0f;
    for (uint32_t v = 0; v < after.vertexCount(); ++v) {
        auto ring = after.neighbors(v);
        if (ring.empty()) continue;
        glm::vec3 mean(0.0f);
        for (uint32_t u : ring) mean += after.positions[u] - before[u];
        worst = std::max(worst, glm::length((after.positions[v] - before[v]) - mean / float(ring.size())) / edge);
    }
    return worst;
}

// Shading noise the stroke added: over the vertices it moved, the 99th percentile of how far a vertex's normal turns from
// its ring's mean normal (1 - cosine), less the same before the stroke. Teeth along a crease edge show here first.
float normalNoise(Mesh after, const Mesh& beforeMesh) {
    after.recomputeAllNormals();
    const auto dev = [](const Mesh& m, uint32_t v) {
        glm::vec3 mean(0.0f);
        for (uint32_t u : m.neighbors(v)) mean += m.normals[u];
        const float l = glm::length(mean);
        return l > 0.0f ? 1.0f - glm::dot(m.normals[v], mean / l) : 0.0f;
    };
    std::vector<float> d;
    for (uint32_t v = 0; v < after.vertexCount(); ++v)
        if (glm::distance(after.positions[v], beforeMesh.positions[v]) > 1e-5f) d.push_back(std::max(0.0f, dev(after, v) - dev(beforeMesh, v)));
    if (d.empty()) return 0.0f;
    std::sort(d.begin(), d.end());
    return d[size_t(0.99 * double(d.size() - 1))];
}

// A line of dabs on the unit sphere's front, seen from +z, from (x0, y0) to (x1, y1).
void line(Document& d, BrushType t, float x0, float y0, float x1, float y1, float radius, float strength, const AutoMask* am) {
    const int n = int(std::ceil(glm::length(glm::vec2(x1 - x0, y1 - y0)) / (0.15f * radius))) + 1;
    glm::vec3 prev(0.0f);
    for (int i = 0; i < n; ++i) {
        const float f = float(i) / float(n - 1);
        const float x = x0 + (x1 - x0) * f, y = y0 + (y1 - y0) * f;
        DabParams p = dabAt(glm::vec3(x, y, std::sqrt(std::max(0.0f, 1.0f - x * x - y * y))), radius, am);
        p.strength = strength;
        p.strokeDelta = i ? p.center - prev : glm::vec3(0.0f);
        prev = p.center;
        d.sculptor.dab(d.mesh, d.bvh, t, p, kNoSym);
    }
}

} // namespace

// Artist QA 11-30: Cavity + Invert under two Standard passes over four creases shredded the sphere into spikes, and View
// angle under Clay across the rim left a jagged patch at the fade (each dab read the surface the stroke had just moved).
// With the stroke's first reading the strokes stay as smooth as without the auto-mask, and fold nothing.
TEST(auto_mask_no_runaway_on_creases_and_rims) {
    const float edge = geom::meanEdge(makeIcosphere(6));
    AutoMask cavity = only(AutoMask::Cavity), ridges = cavity, view = only(AutoMask::ViewAngle);
    ridges.cavityInvert = true;
    const AutoMask* cases[] = {nullptr, &cavity, &ridges};
    float rough[3] = {}, noise[3] = {};
    size_t folded[3] = {};
    for (int c = 0; c < 3; ++c) {
        Document d = sphereDoc();
        for (float y : {-0.3f, -0.1f, 0.1f, 0.3f}) {
            CHECK(d.sculptor.beginStroke(d.mesh, "Crease"));
            line(d, BrushType::Crease, -0.4f, y, 0.4f, y + 0.02f, 0.06f, 1.0f, nullptr);
            d.undo.push(d.sculptor.endStroke());
        }
        const std::vector<glm::vec3> before = d.mesh.positions;
        Mesh beforeMesh = d.mesh;
        beforeMesh.recomputeAllNormals();
        for (int pass = 0; pass < 2; ++pass) {
            CHECK(d.sculptor.beginStroke(d.mesh, "Standard"));
            line(d, BrushType::Standard, pass ? 0.5f : -0.5f, 0.0f, pass ? -0.5f : 0.5f, 0.02f, 0.3f, 1.0f, cases[c]);
            d.undo.push(d.sculptor.endStroke());
        }
        rough[c] = roughness(d.mesh, before, edge);
        folded[c] = geom::foldedFaces(before, d.mesh);
        noise[c] = normalNoise(d.mesh, beforeMesh);
    }
    std::printf("creases: normal noise p99 off %.4f cavity %.4f ridges %.4f\n", noise[0], noise[1], noise[2]);
    std::printf("creases: roughness off %.3f cavity %.3f ridges %.3f | folded off %zu cavity %zu ridges %zu\n", rough[0], rough[1],
                rough[2], folded[0], folded[1], folded[2]);
    for (int c = 1; c < 3; ++c) {
        CHECK(folded[c] <= folded[0]);
        CHECK(rough[c] < std::max(1.0f, 1.5f * rough[0]));
    }
    float rim[2] = {};
    size_t rimFolded[2] = {};
    for (int on = 0; on < 2; ++on) {
        Document d = sphereDoc();
        const std::vector<glm::vec3> before = d.mesh.positions;
        for (int pass = 0; pass < 2; ++pass) {
            CHECK(d.sculptor.beginStroke(d.mesh, "Clay"));
            line(d, BrushType::Clay, pass ? 0.95f : 0.75f, pass ? 0.4f : -0.4f, pass ? 0.75f : 0.95f, pass ? -0.4f : 0.4f, 0.3f, 1.0f,
                 on ? &view : nullptr);
            d.undo.push(d.sculptor.endStroke());
        }
        rim[on] = roughness(d.mesh, before, edge);
        rimFolded[on] = geom::foldedFaces(before, d.mesh);
    }
    std::printf("rim: roughness off %.3f view angle %.3f | folded off %zu on %zu\n", rim[0], rim[1], rimFolded[0], rimFolded[1]);
    CHECK(rimFolded[1] <= rimFolded[0]);
    CHECK(rim[1] < std::max(1.0f, 1.5f * rim[0]));
}

// Member report (0.15.1, 12-01): a mask stroke from the top view wrapped onto the steep sides of the skull and a band round the
// back, with a small brush too. From the top (looking down -y) a small-brush stroke runs from the pole down the side (the
// pointer keeps hitting the surface as it turns away). With View angle on, nothing past the Limit angle takes mask; with
// Visible surface only, a brush reaching through (View falloff) leaves the far side clear.
namespace {

// A mask stroke of small dabs from the top pole down a meridian to the equator, seen from the top; returns the mask.
std::vector<float> topViewMaskStroke(const AutoMask* am, bool visibleOnly, float radius, Symmetry sym = kNoSym) {
    Document d = sphereDoc();
    DabParams p;
    p.viewDir = glm::vec3(0, -1, 0);
    p.pickNormal = glm::vec3(0, 1, 0);
    p.radius = radius;
    p.strength = 1.0f;
    p.autoMask = am;
    p.visibleOnly = visibleOnly;
    p.viewFalloff = visibleOnly; // (the cylinder reaches through to the far side)
    CHECK(d.sculptor.beginStroke(d.mesh, "mask"));
    for (int i = 0; i <= 30; ++i) {
        const float a = glm::radians(3.0f * float(i)); // 0 (the pole) .. 90 degrees (the equator)
        p.center = glm::vec3(std::sin(a), std::cos(a), 0.0f);
        d.sculptor.dabMask(d.mesh, d.bvh, p, sym);
    }
    d.undo.push(d.sculptor.endStroke());
    std::vector<float> m(d.mesh.vertexCount());
    for (size_t v = 0; v < m.size(); ++v) m[v] = d.mesh.maskAt(uint32_t(v));
    return m;
}

} // namespace

TEST(auto_mask_mask_stroke_from_the_top_keeps_the_steep_sides) {
    Document ref = sphereDoc();
    const std::vector<glm::vec3> normals = ref.mesh.normals;
    AutoMask view = only(AutoMask::ViewAngle);
    view.viewAngle = 50.0f;
    const float cosLimit = std::cos(glm::radians(50.0f));
    for (float radius : {0.08f, 0.25f}) {
        const std::vector<float> off = topViewMaskStroke(nullptr, false, radius), on = topViewMaskStroke(&view, false, radius);
        float steepOff = 0.0f, steepOn = 0.0f, topOn = 0.0f;
        for (size_t v = 0; v < off.size(); ++v) {
            if (normals[v].y < cosLimit - 1e-3f) steepOff = std::max(steepOff, off[v]), steepOn = std::max(steepOn, on[v]);
            if (normals[v].y > 0.99f) topOn = std::max(topOn, on[v]);
        }
        std::printf("mask from the top, radius %.2f: steep side masked off %.3f on %.3f, top on %.3f\n", radius, steepOff, steepOn, topOn);
        CHECK(steepOff > 0.5f);  // (without it the stroke wraps onto the sides: the member's stripes)
        CHECK(steepOn == 0.0f);  // (View angle: nothing past the limit)
        CHECK(topOn > 0.5f);     // (and the stroke still masks what faces the view)
    }
    // Mirrored across X the copy's view angle is the mirror's: still nothing past the limit.
    const Symmetry mirrorX{true, false, false};
    const std::vector<float> sym = topViewMaskStroke(&view, false, 0.08f, mirrorX);
    float steepSym = 0.0f;
    for (size_t v = 0; v < sym.size(); ++v)
        if (normals[v].y < cosLimit - 1e-3f) steepSym = std::max(steepSym, sym[v]);
    CHECK(steepSym == 0.0f);
}

TEST(auto_mask_mask_stroke_visible_surface_and_back_faces) {
    Document ref = sphereDoc();
    const std::vector<glm::vec3> normals = ref.mesh.normals;
    // A big brush with View falloff from the top reaches the whole column: the far side (normal.y < 0) is covered by the near side.
    const AutoMask back = only(AutoMask::Backface);
    float far[3] = {}, near[3] = {};
    for (int mode = 0; mode < 3; ++mode) {
        const std::vector<float> m = mode == 0 ? topViewMaskStroke(nullptr, false, 0.6f) // (View falloff is off here: only the sphere)
                                   : mode == 1 ? topViewMaskStroke(nullptr, true, 0.6f)  // Visible surface only
                                               : topViewMaskStroke(&back, false, 0.6f);
        for (size_t v = 0; v < m.size(); ++v) {
            if (normals[v].y < -0.2f) far[mode] = std::max(far[mode], m[v]);
            if (normals[v].y > 0.9f) near[mode] = std::max(near[mode], m[v]);
        }
    }
    std::printf("mask from the top, far side: plain %.3f visible-only %.3f back faces %.3f | near side %.3f %.3f %.3f\n", far[0], far[1],
                far[2], near[0], near[1], near[2]);
    CHECK(far[1] == 0.0f);
    CHECK(far[2] == 0.0f);
    CHECK(near[1] > 0.5f);
    CHECK(near[2] > 0.5f);
}

// Dab time with auto-masking on a dense Part (cto's PERF row 12-01): ~25k vertices under the brush, 200 dabs along a line, OFF and ON
// alternated dab by dab on two copies of the Part, 3 lines. Prints p50 and max per mode; checks only that the results are finite
// (a timing CHECK would flake on a loaded CI machine).
TEST(auto_mask_dab_speed) {
    struct Mode {
        const char* name;
        AutoMask am;
    };
    AutoMask view = only(AutoMask::ViewAngle), all = only(AutoMask::Backface);
    all.channel[AutoMask::ViewAngle].on = true;
    all.channel[AutoMask::Cavity].on = true;
    all.channel[AutoMask::Topological].on = true;
    const Mode modes[] = {{"view angle", view}, {"all kinds", all}};
    for (const Mode& mode : modes) {
        Document d[2] = {geom::denseSphere(), geom::denseSphere()};
        std::vector<double> ms[2];
        for (int line = 0; line < 3; ++line) {
            for (int on = 0; on < 2; ++on) CHECK(d[on].sculptor.beginStroke(d[on].mesh, "speed"));
            for (int i = 0; i < 200; ++i) {
                const float y = -0.3f + 0.3f * float(line); // a line of dabs across the front
                glm::vec3 c = glm::normalize(glm::vec3(-0.4f + 0.004f * float(i), y, 1.0f));
                for (int on = 0; on < 2; ++on) {
                    DabParams p = dabAt(c, 0.39f, on ? &mode.am : nullptr);
                    p.strokeDelta = glm::vec3(i ? 0.004f : 0.0f, 0, 0);
                    const auto t0 = std::chrono::steady_clock::now();
                    d[on].sculptor.dab(d[on].mesh, d[on].bvh, BrushType::Standard, p, kNoSym);
                    ms[on].push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                }
            }
            for (int on = 0; on < 2; ++on) d[on].undo.push(d[on].sculptor.endStroke());
        }
        double p50[2], mx[2];
        for (int on = 0; on < 2; ++on) {
            std::sort(ms[on].begin(), ms[on].end());
            p50[on] = ms[on][ms[on].size() / 2], mx[on] = ms[on].back();
            CHECK(geom::nonFinite(d[on].mesh) == 0);
        }
        std::printf("auto_mask_dab_speed %-10s 1.31M tris, 600 dabs: p50 off %.2f ms on %.2f ms (x%.2f) | max off %.2f on %.2f (x%.2f)\n",
                    mode.name, p50[0], p50[1], p50[1] / std::max(p50[0], 1e-6), mx[0], mx[1], mx[1] / std::max(mx[0], 1e-6));
    }
}

// A member's freeze (@_wacom, 0.16.3: Move, X symmetry, Back faces Strength 100 Curve 4, "my computer froze"): Curve 4 takes a
// vertex that is nearly edge-on to the view down to a weight of 1e-10 and under; where the brush and its mirror both reach it,
// the mirror rule's fourth powers (w^5 / sum w^4) were 0 / 0 in float: NaN weights, NaN positions, and the next grab's front
// field (Dijkstra, a NaN distance never compares past the reach) pushed vertices for ever until the memory was gone. The grab
// is finite, symmetric in its mirror, and the next one ends at once, with the brush on the silhouette and across the plane.
TEST(auto_mask_curve_invariant_grab_with_mirror_stays_finite) {
    for (float curve : {1.0f, 4.0f}) {
        for (float z : {0.0f, 0.02f, 0.1f, 0.3f}) {
            Document d = sphereDoc();
            AutoMask am = only(AutoMask::Backface);
            am.channel[AutoMask::Backface].curve = curve;
            const glm::vec3 c = glm::normalize(glm::vec3(0.01f, 1.0f, z)); // (on the mirror plane's edge: both copies reach the same vertices)
            for (int press = 0; press < 2; ++press) {
                DabParams p = dabAt(c, 0.45f, &am);
                p.strength = 0.5f;
                p.frontFacesOnly = true; // (the grab's front field: the Dijkstra that never ended)
                const auto t0 = std::chrono::steady_clock::now();
                CHECK(d.sculptor.beginStroke(d.mesh, "grab"));
                d.sculptor.beginGrab(d.mesh, d.bvh, p, Symmetry{true, false, false});
                for (int i = 0; i < 5; ++i) d.sculptor.grab(d.mesh, d.bvh, glm::vec3(0.0f, 0.01f, 0.02f));
                d.undo.push(d.sculptor.endStroke());
                const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
                std::printf("  curve %.0f, z %.2f, press %d: %zu non-finite, %.0f ms\n", double(curve), double(z), press, geom::nonFinite(d.mesh), ms);
                CHECK(geom::nonFinite(d.mesh) == 0);
                CHECK(ms < timeLimit(5000.0));
            }
        }
    }
}

// grabFrontField on a mesh with a NaN position ends (it never did: a NaN distance was pushed again and again).
TEST(grab_front_field_ends_on_non_finite_positions) {
    Document d = sphereDoc(3);
    d.mesh.positions[5].x = std::nanf("");
    std::vector<uint32_t> all(d.mesh.vertexCount());
    for (uint32_t v = 0; v < all.size(); ++v) all[v] = v;
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<float> field;
    grabFrontField(d.mesh, all, glm::vec3(0, 0, -1), 0.5f, field);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    CHECK(ms < timeLimit(2000.0));
    CHECK(field.size() == all.size());
    for (float k : field) CHECK(k >= 0.0f && k <= 1.0f);
}

// Surface distance's search (keepWithinSurface) ends on non-finite positions too, and keeps the finite part.
TEST(surface_distance_search_ends_on_non_finite_positions) {
    Document d = sphereDoc(3);
    d.mesh.positions[5].x = std::nanf("");
    std::vector<uint32_t> verts(d.mesh.vertexCount());
    for (uint32_t v = 0; v < verts.size(); ++v) verts[v] = v;
    ConnectedScratch scratch;
    std::vector<float> dist;
    const auto t0 = std::chrono::steady_clock::now();
    keepWithinSurface(d.mesh, glm::vec3(0, 0, 1), 0.5f, verts, scratch, dist);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    CHECK(ms < timeLimit(2000.0));
    CHECK(verts.size() == dist.size());
    for (float v : dist) CHECK(std::isfinite(v));
}
