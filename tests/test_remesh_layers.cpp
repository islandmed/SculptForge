// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sculpt layers across a remesh (core/LayerTransfer.h, Keep Sculpt Layers): Remesh after each stroke, Quick Remesh and
// Voxel Remesh. The promises: the shown shape is the plain remesh's to the bit; at any other weight the new Part has the
// shape the old one had there; no spikes in the base; the two sides of a thin sheet don't trade offsets; an area a stroke
// left alone keeps its layers however often the Part is remeshed.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/LayerTransfer.h"
#include "core/Primitives.h"
#include "core/QuickRemesh.h"
#include "core/SurfaceQuery.h"
#include "core/Voxel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace sf;

namespace {

float bump(glm::vec3 p, glm::vec3 at, float radius) {
    const float d = glm::distance(p, at) / radius;
    return d < 1.0f ? (1.0f - d * d) * (1.0f - d * d) : 0.0f;
}

// A dense unit sphere with two layers: a smile-like bulge at +Z (weight 1) and a dent on top (weight 0.5).
Mesh layeredSphere(int level = 6) {
    Mesh m = makeIcosphere(level);
    const int a = m.addLayer("Bulge"), b = m.addLayer("Dent");
    for (size_t v = 0; v < m.positions.size(); ++v) {
        const glm::vec3 n = glm::normalize(m.base[v]);
        m.layers[size_t(a)].delta[v] = n * 0.25f * bump(n, {0, 0, 1}, 0.8f);
        m.layers[size_t(b)].delta[v] = n * -0.2f * bump(n, {0, 1, 0}, 0.7f);
    }
    m.setLayerWeight(b, 0.5f);
    return m;
}

Mesh atWeights(Mesh m, std::vector<float> w) {
    for (size_t i = 0; i < w.size(); ++i) m.layers[i].weight = w[i];
    m.evaluateAll();
    m.recomputeAllNormals();
    return m;
}

Mesh remeshed(const Mesh& m, int resolution) {
    std::string error;
    Mesh out = voxelRemesh(m, resolution, &error);
    CHECK(out.triangleCount() > 0);
    return out;
}

float cellOf(const Mesh& m, int resolution) {
    const glm::vec3 e = m.bounds().extent();
    return std::max({e.x, e.y, e.z}) / float(resolution);
}

} // namespace

TEST(remesh_layers_invariant_shape_same_at_every_weight) {
    const Mesh source = layeredSphere();
    const Mesh plain = remeshed(source, 128);
    Mesh kept = plain;
    CHECK(transferSculptLayers(source, kept));
    CHECK(kept.positions == plain.positions); // the shown shape: the remesh's own, to the bit
    CHECK(kept.layers.size() == 2);
    CHECK(kept.layers[0].name == "Bulge" && kept.layers[1].name == "Dent");
    CHECK(kept.layers[0].weight == 1.0f && kept.layers[1].weight == 0.5f);
    const float cell = cellOf(source, 128);
    for (const std::vector<float>& w : {std::vector<float>{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0.3f, 0.8f}, {1, 0.5f}}) {
        const Mesh now = atWeights(kept, w), was = atWeights(source, w);
        const SurfaceDeviation d = measureDeviation(now, was);
        std::printf("  weights %.1f %.1f: max %.3f mean %.4f cells, %zu inverted\n", double(w[0]), double(w[1]), double(d.max / cell),
                    double(d.mean / cell), geom::inwardFaces(now));
        CHECK(d.max < 0.5f * cell);
        CHECK(geom::nonFinite(now) == 0);
        CHECK(geom::inwardFaces(now) == 0);
    }
}

// A horn pulled out of a coarse sphere into a layer (a long Move pull), then remeshed: with the layer off, the base is the
// sphere again, not crumpled where the horn's many new vertices sit close together.
TEST(remesh_layers_invariant_long_pull_leaves_a_clean_base) {
    for (const int level : {4, 6}) {
        Mesh m = makeIcosphere(level);
        const int l = m.addLayer("Horn");
        for (size_t v = 0; v < m.positions.size(); ++v)
            m.layers[size_t(l)].delta[v] = glm::vec3(1.2f, 0.5f, 0.0f) * bump(m.base[v], {1, 0, 0}, 0.35f);
        m.evaluateAll();
        m.recomputeAllNormals();
        Mesh out = remeshed(m, 200);
        const std::vector<glm::vec3> shown = out.positions;
        CHECK(transferSculptLayers(m, out));
        CHECK(out.positions == shown);
        const Mesh off = atWeights(out, {0});
        const float cell = cellOf(m, 200);
        const size_t folds = geom::inwardFaces(off);
        size_t steep = 0; // triangles more than 45 degrees off the sphere's own surface
        for (const glm::uvec3& t : off.triangles) {
            const glm::vec3 a = off.positions[t.x], n = glm::cross(off.positions[t.y] - a, off.positions[t.z] - a);
            steep += glm::dot(n, a) < 0.7f * glm::length(n) * glm::length(a);
        }
        const float dev = measureDeviation(off, atWeights(m, {0}), false).max;
        const float half = measureDeviation(atWeights(out, {0.5f}), atWeights(m, {0.5f}), false).max;
        const Mesh back = atWeights(off, {1});
        float moved = 0.0f;
        for (size_t v = 0; v < shown.size(); ++v) moved = std::max(moved, glm::distance(shown[v], back.positions[v]));
        std::printf("  level %d: %zu triangles, with the layer off %zu inward, %zu steep; off %.3f half %.3f cells, back on %.7f\n",
                    level, off.triangleCount(), folds, steep, double(dev / cell), double(half / cell), double(moved));
        CHECK(folds == 0);
        CHECK(steep * 200 < off.triangleCount());
        CHECK(dev < 0.5f * cell);
        CHECK(half < 0.5f * cell);
        CHECK(moved < 1e-5f);
    }
}

// A pull along the surface that folds the skin over itself, into a layer: the remesh closes the fold and the buried skin is
// gone. With the layer off the base is still the whole sphere: no tear spanned by long flat triangles, no scar.
TEST(remesh_layers_invariant_folded_pull_leaves_no_scar) {
    Mesh m = makeIcosphere(6);
    const int l = m.addLayer("Slide");
    for (size_t v = 0; v < m.positions.size(); ++v) {
        const glm::vec3 slid = glm::normalize(m.base[v] + glm::vec3(0.0f, 0.45f * bump(m.base[v], {1, 0, 0}, 0.35f), 0.0f));
        m.layers[size_t(l)].delta[v] = slid * (1.0f + 0.08f * bump(m.base[v], {1, 0, 0}, 0.35f)) - m.base[v];
    }
    m.evaluateAll();
    m.recomputeAllNormals();
    CHECK(geom::inwardFaces(m) > 20); // (it does fold)
    Mesh out = remeshed(m, 200);
    const std::vector<glm::vec3> shown = out.positions;
    CHECK(transferSculptLayers(m, out));
    CHECK(out.positions == shown);
    const Mesh off = atWeights(out, {0});
    const float cell = cellOf(m, 200);
    float longest = 0.0f, dent = 0.0f;
    for (const glm::uvec3& t : off.triangles) {
        for (int k = 0; k < 3; ++k) longest = std::max(longest, glm::distance(off.positions[t[k]], off.positions[t[(k + 1) % 3]]));
        dent = std::max(dent, std::abs(1.0f - glm::length((off.positions[t.x] + off.positions[t.y] + off.positions[t.z]) / 3.0f)));
    }
    const size_t inward = geom::inwardFaces(off);
    const Mesh back = atWeights(off, {1});
    float moved = 0.0f;
    for (size_t v = 0; v < shown.size(); ++v) moved = std::max(moved, glm::distance(shown[v], back.positions[v]));
    std::printf("  layer off: longest edge %.1f cells, deepest dent %.3f cells, %zu inward; back on %.7f\n", double(longest / cell),
                double(dent / cell), inward, double(moved));
    CHECK(dent < 0.3f * cell);
    CHECK(longest < 8.0f * cell);
    CHECK(inward < 20);
    CHECK(moved < 1e-5f);
}

// Both faces of a sheet two voxels thick, a layer on the upper one alone: the lower one gets none of it.
TEST(remesh_layers_invariant_thin_sheet_sides_stay_apart) {
    Mesh m = makeCube(64, 2.0f);
    for (glm::vec3& p : m.positions) p.y *= 0.02f; // 2 x 0.04 x 2
    m.recomputeAllNormals();
    const int l = m.addLayer("Top");
    for (size_t v = 0; v < m.positions.size(); ++v)
        if (m.base[v].y > 0.0f) m.layers[size_t(l)].delta[v] = {0.0f, 0.3f * bump({m.base[v].x, 0, m.base[v].z}, {0, 0, 0}, 0.7f), 0.0f};
    m.setLayerWeight(l, 0.0f);
    Mesh out = remeshed(m, 100);
    CHECK(transferSculptLayers(m, out));
    float below = 0.0f, above = 0.0f;
    for (size_t v = 0; v < out.positions.size(); ++v) {
        if (std::max(std::abs(out.positions[v].x), std::abs(out.positions[v].z)) > 0.9f) continue; // (the rim)
        float& side = out.normals[v].y < 0.0f ? below : above;
        side = std::max(side, glm::length(out.layers[0].delta[v]));
    }
    std::printf("  largest offset: upper %.4f, lower %.6f\n", double(above), double(below));
    CHECK(above > 0.29f);
    CHECK(below == 0.0f);
}

// Five long pulls at -X, a remesh after each: the layer at +Z is what it was, and the base under it has no layer leaked in.
TEST(remesh_layers_invariant_untouched_layer_survives_many_remeshes) {
    Mesh m = remeshed(layeredSphere(), 128);
    CHECK(transferSculptLayers(layeredSphere(), m));
    const auto peak = [](const Mesh& x) {
        float p = 0.0f;
        for (const glm::vec3& d : x.layers[0].delta) p = std::max(p, glm::length(d));
        return p;
    };
    const auto bumpOff = [](const Mesh& x) { // the base's distance from the unit sphere around +Z
        float worst = 0.0f;
        for (const glm::vec3& p : x.base)
            if (p.z > 0.8f && p.y < 0.2f) worst = std::max(worst, std::abs(glm::length(p) - 1.0f));
        return worst;
    };
    const float peak0 = peak(m), off0 = bumpOff(m);
    for (int k = 0; k < 5; ++k) {
        for (glm::vec3& b : m.base) b.x -= 0.12f * bump(b, {-1.0f - 0.1f * float(k), 0, 0}, 0.5f);
        m.evaluateAll();
        m.recomputeAllNormals();
        Mesh next = remeshed(m, 128);
        CHECK(transferSculptLayers(m, next));
        m = std::move(next);
    }
    std::printf("  layer peak %.5f -> %.5f, base off the sphere %.5f -> %.5f\n", double(peak0), double(peak(m)), double(off0), double(bumpOff(m)));
    CHECK(std::abs(peak(m) - peak0) < 0.01f * peak0);
    CHECK(bumpOff(m) < off0 + 0.004f);
}

// X symmetry holds: mirrored layers on a mirrored shape give mirrored offsets.
TEST(remesh_layers_invariant_symmetry) {
    const Mesh source = layeredSphere();
    Mesh out = remeshed(source, 96);
    CHECK(transferSculptLayers(source, out));
    // (the remesher's own mirror pairs are up to about 1e-3 apart: what counts is what the layers add to that)
    const std::vector<uint32_t> map = geom::mirrorMapX(out, 1e-3f);
    const size_t paired = size_t(std::count_if(map.begin(), map.end(), [](uint32_t v) { return v != ~0u; }));
    const float shown = geom::symmetryError(out, map);
    const float hidden = geom::symmetryError(atWeights(out, {0, 0}), map);
    std::printf("  %zu of %zu paired, symmetry error: shown %.6f, layers off %.6f\n", paired, map.size(), double(shown), double(hidden));
    CHECK(paired > map.size() / 2);
    CHECK(hidden < shown + 2e-4f);
}

// The stretch of a stroke is measured on the shown surface, whichever array the stroke wrote to.
TEST(remesh_layers_stroke_stretch_in_base_and_layer) {
    for (const int layer : {-1, 0, 1}) {
        Mesh m = layeredSphere(5);
        const Mesh before = m;
        std::vector<uint32_t> moved;
        std::vector<glm::vec3> old;
        std::vector<glm::vec3>& target = m.layerTarget(layer);
        for (uint32_t v = 0; v < m.positions.size(); ++v) {
            const float f = bump(m.positions[v], {-1, 0, 0}, 0.4f);
            if (f <= 0.0f) continue;
            moved.push_back(v);
            old.push_back(target[v]);
            target[v].x -= 1.5f * f / m.layerTargetWeight(layer);
        }
        m.evaluateAll();
        const std::vector<glm::vec3> was = strokePositionsBefore(m, layer, moved, old);
        float worst = 0.0f;
        for (size_t i = 0; i < moved.size(); ++i) worst = std::max(worst, glm::distance(was[i], before.positions[moved[i]]));
        CHECK(worst < 1e-5f);
        CHECK(stretchWantsRemesh(strokeStretch(m, moved, was)));
        // A layer at weight 0 shows nothing of the stroke: nothing stretched.
        if (layer >= 0) {
            m.setLayerWeight(layer, 0.0f);
            CHECK(!stretchWantsRemesh(strokeStretch(m, moved, strokePositionsBefore(m, layer, moved, old))));
        }
    }
    const Mesh plain = makeIcosphere(2);
    const std::vector<uint32_t> one{3};
    const std::vector<glm::vec3> at{{1, 2, 3}};
    CHECK(strokePositionsBefore(plain, -1, one, at) == at);
}

TEST(remesh_layers_command_keeps_bakes_and_undoes) {
    CommandRegistry reg;
    Document doc;
    doc.mesh = layeredSphere(5);
    doc.bvhDirty = true;
    doc.activeLayer = 1;
    const size_t before = doc.mesh.triangleCount();
    CommandResult r = reg.execute(doc, "remesh", {{"resolution", 64.0}});
    CHECK(r.ok);
    CHECK(r.message.find("2 sculpt layers kept") != std::string::npos);
    CHECK(doc.mesh.layers.size() == 2 && doc.activeLayer == 1);
    CHECK(hasSculptLayers(doc.mesh));
    CHECK(doc.mesh.triangleCount() != before);
    CHECK(reg.execute(doc, "undo", {}).ok);
    CHECK(doc.mesh.triangleCount() == before && doc.mesh.layers.size() == 2);
    r = reg.execute(doc, "remesh", {{"resolution", 64.0}, {"keep_layers", false}});
    CHECK(r.ok && r.message.find("baked") != std::string::npos);
    CHECK(doc.mesh.layers.empty() && doc.activeLayer == -1);

    // With Keep masked the stitched surface carries them too.
    CHECK(reg.execute(doc, "undo", {}).ok);
    std::vector<float>& mask = doc.mesh.ensureMask();
    for (size_t v = 0; v < mask.size(); ++v) mask[v] = doc.mesh.positions[v].x > 0.3f ? 1.0f : 0.0f;
    r = reg.execute(doc, "remesh", {{"resolution", 64.0}, {"keep_masked", true}});
    std::printf("  %s\n", r.message.c_str());
    CHECK(r.ok && hasSculptLayers(doc.mesh) && doc.mesh.layers.size() == 2);
}

TEST(remesh_layers_nothing_to_carry_and_cancel) {
    const Mesh plain = makeIcosphere(3);
    Mesh out = plain;
    CHECK(!transferSculptLayers(plain, out) && out.layers.empty() && out.base.empty());
    CHECK(carryLayersNote(plain, out, true).empty());
    const Mesh source = layeredSphere(4);
    CHECK(!transferSculptLayers(source, out, [] { return false; }));
    CHECK(out.layers.empty() && out.base.empty());
}

// A weight moved while the remesh ran in the background stays as the person left it.
TEST(remesh_layers_adopts_weights_moved_meanwhile) {
    const Mesh source = layeredSphere(4);
    Mesh out = remeshed(source, 48);
    CHECK(transferSculptLayers(source, out));
    const Mesh now = atWeights(source, {0.25f, 1.0f});
    adoptLayerWeights(now, out);
    CHECK(out.layers[0].weight == 0.25f && out.layers[1].weight == 1.0f);
    CHECK(measureDeviation(out, now).max < cellOf(source, 48));
    Mesh other = now;
    other.layers[0].name = "Else";
    other.layers[1].weight = 0.0f;
    adoptLayerWeights(other, out);
    CHECK(out.layers[1].weight == 1.0f);
}
