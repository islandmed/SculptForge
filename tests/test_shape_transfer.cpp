// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Transfer Shape (core/ShapeTransfer.h): geometric invariants on dense curved meshes. The promises: the masked surface stays
// bit for bit; the unmasked area takes the source's shape; the blend into the mask has no ridge or spike (hard or soft
// mask); a symmetric mask on a symmetric Part gives a symmetric result; the same shape as the source changes nothing; Auto-scale
// carries a bigger or smaller copy's detail over at the target's size; a source that is not the same mesh is refused with
// the reason.
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/Primitives.h"
#include "core/ShapeTransfer.h"

#include <chrono>
#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

// A bump of height `h` along the unit sphere's normals, `sigma` radians wide, centred on direction `c`.
Mesh withBump(const Mesh& m, glm::vec3 c, float sigma, float h) {
    Mesh out = m;
    c = glm::normalize(c);
    for (glm::vec3& p : out.positions) {
        const glm::vec3 n = glm::normalize(p);
        const float a = std::acos(std::clamp(glm::dot(n, c), -1.0f, 1.0f));
        p += n * (h * std::exp(-(a * a) / (sigma * sigma)));
    }
    out.recomputeAllNormals();
    return out;
}

// Protects everything farther than `angle` radians from direction `c` (the cap around `c` is the area that changes); `soft` > 0
// ramps the mask over that many radians across the edge.
void maskOutsideCap(Mesh& m, glm::vec3 c, float angle, float soft = 0.0f) {
    c = glm::normalize(c);
    m.ensureMask();
    for (size_t v = 0; v < m.vertexCount(); ++v) {
        const float a = std::acos(std::clamp(glm::dot(glm::normalize(m.positions[v]), c), -1.0f, 1.0f));
        m.mask[v] = soft > 0.0f ? std::clamp((a - (angle - soft * 0.5f)) / soft, 0.0f, 1.0f) : (a > angle ? 1.0f : 0.0f);
    }
}

struct Run {
    std::vector<glm::vec3> out;
    ShapeTransferStats stats;
    bool ok = false;
    std::string error;
};
Run transfer(const Mesh& target, const Mesh& source, bool autoScale = true) {
    Run r;
    ShapeTransferInput in;
    if (!buildShapeTransferInput(target, source, in, r.error)) return r;
    ShapeTransferOptions o;
    o.autoScale = autoScale;
    r.ok = solveShapeTransfer(in, o, r.out, r.stats, r.error);
    return r;
}

// The largest umbrella of the displacement (out - before) over the vertices within `rings` edge rings of a vertex with a
// different mask than a neighbour (the mask's edge), in mean edges: a ridge or a spike where the blend meets the protected
// surface shows as a vertex whose move differs from its neighbours'.
float edgeUmbrella(const Mesh& m, const std::vector<glm::vec3>& before, const std::vector<glm::vec3>& out, int rings, float edge) {
    std::vector<int> dist(m.vertexCount(), 1 << 20);
    std::vector<uint32_t> frontier;
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        for (uint32_t u : m.neighbors(v))
            if (std::abs(m.maskAt(u) - m.maskAt(v)) > 1e-6f) {
                dist[v] = 0;
                frontier.push_back(v);
                break;
            }
    for (int d = 1; d <= rings; ++d) {
        std::vector<uint32_t> next;
        for (uint32_t v : frontier)
            for (uint32_t u : m.neighbors(v))
                if (dist[u] > d) {
                    dist[u] = d;
                    next.push_back(u);
                }
        frontier = std::move(next);
    }
    float worst = 0.0f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (dist[v] > rings) continue;
        glm::vec3 mean(0.0f);
        for (uint32_t u : m.neighbors(v)) mean += out[u] - before[u];
        mean /= float(m.neighbors(v).size());
        worst = std::max(worst, glm::length((out[v] - before[v]) - mean) / edge);
    }
    return worst;
}

} // namespace

TEST(shape_transfer_masked_vertices_stay_bit_for_bit_and_the_free_area_takes_the_source) {
    Mesh target = makeIcosphere(6);
    const float edge = geom::meanEdge(target);
    const glm::vec3 c(0.0f, 1.0f, 0.0f);
    maskOutsideCap(target, c, 1.1f); // the cap around the north pole changes; the bump (0.25 rad wide) sits well inside it
    const Mesh source = withBump(makeIcosphere(6), c, 0.25f, 0.08f);
    const Run r = transfer(target, source);
    CHECK(r.ok);
    size_t masked = 0, changed = 0;
    float worst = 0.0f, bump = 0.0f;
    for (uint32_t v = 0; v < target.vertexCount(); ++v) {
        if (target.mask[v] >= 1.0f) {
            ++masked;
            CHECK(r.out[v] == target.positions[v]);
        } else {
            changed += r.out[v] != target.positions[v];
            worst = std::max(worst, glm::distance(r.out[v], source.positions[v]));
        }
        bump = std::max(bump, glm::distance(r.out[v], target.positions[v]));
    }
    std::printf("shape transfer: %zu masked, %zu changed, max distance to the source %.5f edges, bump %.3f edges, %d steps, %.0f ms\n",
                masked, changed, double(worst / edge), double(bump / edge), r.stats.iterations, r.stats.ms);
    CHECK(masked > 0 && changed > 0);
    CHECK(worst < 0.02f * edge); // the unmasked area equals the source (the source matches the target where the mask begins)
    CHECK(bump > 1.0f * edge);   // and it is a real change
    CHECK(r.stats.converged && geom::nonFinite(target) == 0);
}

TEST(shape_transfer_no_spikes_or_ridge_at_the_mask_edge_hard_or_soft) {
    const float kEdgeSpike = 0.25f; // (geom::kSpike: the displacement's umbrella over a mean edge)
    for (int soft = 0; soft < 2; ++soft) {
        Mesh target = makeIcosphere(6);
        const float edge = geom::meanEdge(target);
        const glm::vec3 c(0.3f, 1.0f, 0.2f), edgeDir(1.0f, 0.2f, 0.0f);
        // The bump sits ON the mask's edge: the source differs from the target right where the protected surface begins.
        maskOutsideCap(target, c, 0.9f, soft ? 0.5f : 0.0f);
        const Mesh source = withBump(makeIcosphere(6), c + 0.9f * edgeDir, 0.35f, 0.1f);
        const Run r = transfer(target, source);
        CHECK(r.ok && r.stats.converged);
        const float worst = edgeUmbrella(target, target.positions, r.out, 3, edge);
        std::printf("shape transfer (%s mask): edge umbrella %.3f of a mean edge (limit %.2f), %d steps\n", soft ? "soft" : "hard",
                    double(worst), double(kEdgeSpike), r.stats.iterations);
        CHECK(worst < kEdgeSpike);
        // Inside the area the solution has the source's differential coordinates (what the solve promises), whatever the edge does.
        float resid = 0.0f;
        for (uint32_t v = 0; v < target.vertexCount(); ++v) {
            bool inside = target.maskAt(v) == 0.0f;
            for (uint32_t u : target.neighbors(v)) inside = inside && target.maskAt(u) == 0.0f;
            if (!inside) continue;
            glm::vec3 lo(0.0f), ls(0.0f);
            for (uint32_t u : target.neighbors(v)) {
                lo += r.out[v] - r.out[u];
                ls += source.positions[v] - source.positions[u];
            }
            resid = std::max(resid, glm::length(lo - float(r.stats.scale) * ls) / edge);
        }
        std::printf("shape transfer (%s mask): equation residual %.5f edges\n", soft ? "soft" : "hard", double(resid));
        CHECK(resid < 0.01f);
        // No face turned inside out by the blend.
        Mesh after = target;
        after.positions = r.out;
        after.recomputeAllNormals();
        CHECK(geom::flippedFaces(target.positions, after) == 0);
        CHECK(geom::nonFinite(after) == 0);
    }
}

TEST(shape_transfer_a_change_far_from_the_back_leaves_the_back_alone) {
    // A copy moved aside with a bigger nose; the mask covers the face loosely and leaves the nose's edge and the whole back free.
    // The back is the source's shape already: it must not take a hollow from the nose (a surface Laplacian spreads far).
    Mesh target = makeIcosphere(6);
    const float edge = geom::meanEdge(target);
    const glm::vec3 face(0.0f, 0.0f, 1.0f), nose = glm::normalize(glm::vec3(std::sin(1.15f), 0.0f, std::cos(1.15f)));
    target.ensureMask();
    for (size_t v = 0; v < target.vertexCount(); ++v) {
        const float a = std::acos(std::clamp(glm::dot(glm::normalize(target.positions[v]), face), -1.0f, 1.0f));
        target.mask[v] = a < 1.0f ? 1.0f : 0.0f;
    }
    Mesh source = withBump(makeIcosphere(6), nose, 0.3f, 0.12f);
    for (glm::vec3& p : source.positions) p += glm::vec3(3.0f, 0.5f, -1.0f); // moved aside
    for (bool autoScale : {true, false}) {
        const Run r = transfer(target, source, autoScale);
        CHECK(r.ok && r.stats.converged);
        float farMove = 0.0f, topMove = 0.0f;
        for (uint32_t v = 0; v < target.vertexCount(); ++v) {
            const glm::vec3 n = glm::normalize(target.positions[v]);
            const float a = std::acos(std::clamp(glm::dot(n, nose), -1.0f, 1.0f));
            const float moved = glm::length(r.out[v] - target.positions[v]);
            if (a > 1.3f) farMove = std::max(farMove, moved);
            if (a < 0.1f && target.mask[v] == 0.0f) topMove = std::max(topMove, moved);
        }
        std::printf("shape transfer (a far change, auto-scale %d): back moves %.5f edges, nose top %.3f of its height, %zu of %zu solved\n",
                    int(autoScale), double(farMove / edge), double(topMove / 0.12f), r.stats.solved, r.stats.vertices);
        CHECK(farMove < 0.01f * edge);   // the back stays
        CHECK(topMove > 0.5f * 0.12f);   // and the nose does take the source's height
        CHECK(r.stats.solved < r.stats.vertices / 2);
    }
}

TEST(shape_transfer_soft_mask_is_a_soft_blend) {
    // Half masked vertices take half of the source's change (about): the move rises smoothly from the protected side to the free side.
    Mesh target = makeIcosphere(6);
    const float edge = geom::meanEdge(target);
    const glm::vec3 c(0.0f, 1.0f, 0.0f);
    maskOutsideCap(target, c, 0.5f, 0.6f);
    const Mesh source = withBump(makeIcosphere(6), c, 0.5f, 0.1f);
    const Run r = transfer(target, source);
    CHECK(r.ok);
    // The displacement along the normal against the angle from the pole: never climbs outward (a ring or a terrace).
    const int bins = 24;
    std::vector<double> sum(size_t(bins), 0.0);
    std::vector<int> count(size_t(bins), 0);
    for (uint32_t v = 0; v < target.vertexCount(); ++v) {
        const glm::vec3 n = glm::normalize(target.positions[v]);
        const float a = std::acos(std::clamp(glm::dot(n, c), -1.0f, 1.0f));
        const int b = std::min(bins - 1, int(a / 1.2f * float(bins)));
        sum[size_t(b)] += double(glm::dot(r.out[v] - target.positions[v], n));
        ++count[size_t(b)];
    }
    int climbs = 0;
    double peak = 0.0;
    for (int b = 0; b < bins; ++b) peak = std::max(peak, count[size_t(b)] ? sum[size_t(b)] / count[size_t(b)] : 0.0);
    for (int b = 1; b < bins; ++b)
        if (count[size_t(b)] && count[size_t(b - 1)] &&
            sum[size_t(b)] / count[size_t(b)] > sum[size_t(b - 1)] / count[size_t(b - 1)] + 0.02 * peak)
            ++climbs;
    std::printf("shape transfer soft blend: peak %.4f (%.2f edges), climbing bins %d\n", peak, peak / double(edge), climbs);
    CHECK(peak > 0.02);
    CHECK(climbs == 0);
    // Fully masked vertices (mask 1) did not move at all, partly masked ones moved less than free ones.
    for (uint32_t v = 0; v < target.vertexCount(); ++v)
        if (target.mask[v] >= 1.0f) CHECK(r.out[v] == target.positions[v]);
}

TEST(shape_transfer_symmetric_mask_gives_a_symmetric_result) {
    Mesh target = makeIcosphere(6);
    const float edge = geom::meanEdge(target);
    const glm::vec3 c(0.0f, 1.0f, 0.0f); // on the mirror plane x = 0
    maskOutsideCap(target, c, 1.0f, 0.2f);
    const Mesh source = withBump(makeIcosphere(6), c + glm::vec3(0.0f, 0.0f, 0.4f), 0.4f, 0.09f); // symmetric in X too
    const Run r = transfer(target, source);
    CHECK(r.ok);
    Mesh after = target;
    after.positions = r.out;
    const std::vector<uint32_t> map = geom::mirrorMapX(target);
    const float err = geom::symmetryError(after, map);
    std::printf("shape transfer symmetry: %.5f edges off\n", double(err / edge));
    CHECK(err < 0.02f * edge);
}

TEST(shape_transfer_the_same_shape_changes_nothing) {
    Mesh target = makeIcosphere(6);
    maskOutsideCap(target, glm::vec3(1.0f, 0.5f, 0.0f), 1.0f, 0.3f);
    Mesh source = target;
    source.clearMask();
    const Run r = transfer(target, source);
    CHECK(r.ok);
    CHECK(r.stats.moved == 0);
    for (uint32_t v = 0; v < target.vertexCount(); ++v) CHECK(r.out[v] == target.positions[v]);
    // With no mask at all, a bumped source becomes the whole Part (up to where it floats: the mean is the target's).
    Mesh bare = makeIcosphere(5);
    const Mesh bumped = withBump(makeIcosphere(5), glm::vec3(0.0f, 1.0f, 0.0f), 0.4f, 0.1f);
    const Run all = transfer(bare, bumped, false); // (Auto-scale reads the whole surface when nothing is masked: the bump stretches it)
    CHECK(all.ok && all.stats.converged);
    float worst = 0.0f;
    glm::vec3 shift(0.0f);
    for (uint32_t v = 0; v < bare.vertexCount(); ++v) shift += all.out[v] - bumped.positions[v];
    shift /= float(bare.vertexCount());
    for (uint32_t v = 0; v < bare.vertexCount(); ++v) worst = std::max(worst, glm::distance(all.out[v] - shift, bumped.positions[v]));
    CHECK(worst < 0.02f * geom::meanEdge(bare));
}

TEST(shape_transfer_auto_scale_carries_a_bigger_copys_detail_over_at_the_target_size) {
    Mesh target = makeIcosphere(6);
    const float edge = geom::meanEdge(target);
    const glm::vec3 c(0.0f, 1.0f, 0.0f);
    maskOutsideCap(target, c, 1.1f);
    const Mesh wanted = withBump(makeIcosphere(6), c, 0.25f, 0.08f);
    Mesh source = wanted; // the same sculpt, made at twice the size
    for (glm::vec3& p : source.positions) p *= 2.0f;
    const Run scaled = transfer(target, source, true), plain = transfer(target, source, false);
    CHECK(scaled.ok && plain.ok);
    CHECK(std::abs(scaled.stats.scale - 0.5) < 0.01 && plain.stats.scale == 1.0);
    float worst = 0.0f, worstPlain = 0.0f;
    for (uint32_t v = 0; v < target.vertexCount(); ++v)
        if (target.mask[v] < 1.0f) {
            worst = std::max(worst, glm::distance(scaled.out[v], wanted.positions[v]));
            worstPlain = std::max(worstPlain, glm::distance(plain.out[v], wanted.positions[v]));
        }
    std::printf("shape transfer auto-scale: factor %.3f, off by %.3f edges (without: %.1f edges)\n", scaled.stats.scale,
                double(worst / edge), double(worstPlain / edge));
    CHECK(worst < 0.1f * edge);
    CHECK(worstPlain > 5.0f * worst);
}

TEST(shape_transfer_a_flat_scaled_copy_keeps_auto_scale) {
    // A flat grid made twice as big about its centre: the centre vertex sits at the median offset, and it alone once
    // switched Auto-scale off, pasting the copy at its own size.
    constexpr uint32_t side = 41;
    Mesh target;
    for (uint32_t y = 0; y < side; ++y)
        for (uint32_t x = 0; x < side; ++x)
            target.positions.emplace_back(float(x) / float(side - 1) - 0.5f, float(y) / float(side - 1) - 0.5f, 0.0f);
    for (uint32_t y = 0; y + 1 < side; ++y)
        for (uint32_t x = 0; x + 1 < side; ++x) {
            const uint32_t a = y * side + x, b = a + 1, c = a + side, d = c + 1;
            target.triangles.emplace_back(a, b, d);
            target.triangles.emplace_back(a, d, c);
        }
    target.rebuildTopology();
    Mesh source = target;
    for (glm::vec3& p : source.positions) p *= 2.0f;
    const Run r = transfer(target, source);
    CHECK(r.ok);
    CHECK(std::abs(r.stats.scale - 0.5) < 0.01);
    float worst = 0.0f;
    for (uint32_t v = 0; v < target.vertexCount(); ++v) worst = std::max(worst, glm::distance(r.out[v], target.positions[v]));
    CHECK(worst < 0.1f * geom::meanEdge(target));
}

TEST(shape_transfer_a_layer_weight_changed_while_solving_is_not_overwritten) {
    Document doc;
    doc.mesh = makeIcosphere(4);
    maskOutsideCap(doc.mesh, glm::vec3(0.0f, 1.0f, 0.0f), 1.0f);
    doc.mesh.addLayer("Shape");
    for (size_t v = 0; v < doc.mesh.vertexCount(); ++v) doc.mesh.layers[0].delta[v] = 0.1f * doc.mesh.base[v];
    doc.mesh.setLayerWeight(0, 0.0f);
    Mesh source = doc.mesh;
    for (glm::vec3& p : source.positions) p.y *= 1.5f;
    ShapeTransferInput in;
    std::string error;
    CHECK(buildShapeTransferInput(doc.mesh, source, in, error));
    std::vector<glm::vec3> out;
    ShapeTransferStats stats;
    CHECK(solveShapeTransfer(in, {}, out, stats, error));
    doc.mesh.setLayerWeight(0, 1.0f); // the slider, while the solve ran: no undo step
    const std::vector<glm::vec3> now = doc.mesh.positions;
    const CommandResult r = commitShapeTransfer(doc, in.target, out, stats, "Source");
    CHECK(!r.ok && r.message.find("changed") != std::string::npos);
    CHECK(doc.mesh.positions == now);
}

TEST(shape_transfer_hidden_faces_stay_and_a_source_must_be_the_same_mesh) {
    Mesh target = makeIcosphere(5);
    target.ensureHidden();
    for (size_t t = 0; t < target.triangleCount(); ++t) target.hidden[t] = target.positions[target.triangles[t].x].y < -0.2f;
    const Mesh source = withBump(makeIcosphere(5), glm::vec3(0.0f, -1.0f, 0.0f), 0.5f, 0.1f);
    const Run r = transfer(target, source);
    CHECK(r.ok);
    for (uint32_t v = 0; v < target.vertexCount(); ++v)
        if (target.vertexHidden(v)) CHECK(r.out[v] == target.positions[v]);

    CHECK(shapeTransferMismatch(target, source).empty());
    const Mesh bigger = makeIcosphere(6);
    CHECK(shapeTransferMismatch(target, bigger).find("vertex counts") != std::string::npos);
    Mesh other = source;
    other.triangles.resize(other.triangles.size() - 1);
    CHECK(shapeTransferMismatch(target, other).find("triangle counts") != std::string::npos);
    Mesh reordered = source;
    std::swap(reordered.triangles[3], reordered.triangles[7]);
    CHECK(shapeTransferMismatch(target, reordered).find("join their vertices differently") != std::string::npos);
    // Everything masked: nothing to take the shape.
    Mesh all = makeIcosphere(5);
    all.ensureMask(1.0f);
    ShapeTransferInput in;
    std::string error;
    CHECK(!buildShapeTransferInput(all, source, in, error) && error.find("masked") != std::string::npos);
}

TEST(shape_transfer_command_is_one_undo_step_and_says_why_it_refuses) {
    Document d;
    d.setMesh(makeIcosphere(5), "Sculpt");
    CHECK(registry().execute(d, "part_duplicate").ok);
    const std::string copy = d.activePartInfo().name;
    d.mesh = withBump(d.mesh, glm::vec3(0.0f, 1.0f, 0.0f), 0.4f, 0.12f); // the copy is the "after"
    d.selectPart(0);
    const std::vector<glm::vec3> before = d.mesh.positions;
    CommandResult none = registry().execute(d, "part_transfer_shape");
    CHECK(!none.ok && none.message.find("source") != std::string::npos);
    CommandResult self = registry().execute(d, "part_transfer_shape", {{"source", d.activePartInfo().name}});
    CHECK(!self.ok && self.message.find("Part itself") != std::string::npos);
    CHECK(!registry().execute(d, "part_transfer_shape", {{"source", std::string("nope")}}).ok);

    d.mesh.ensureMask();
    for (size_t v = 0; v < d.mesh.vertexCount(); ++v) d.mesh.mask[v] = d.mesh.positions[v].y < 0.0f ? 1.0f : 0.0f;
    d.syncBvh();
    const CommandResult ok = registry().execute(d, "part_transfer_shape", {{"source", copy}});
    CHECK(ok.ok);
    CHECK(ok.message.find("took the shape of") != std::string::npos);
    CHECK(d.mesh.positions != before);
    for (size_t v = 0; v < before.size(); ++v)
        if (d.mesh.mask[v] >= 1.0f) CHECK(d.mesh.positions[v] == before[v]);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(d.mesh.positions == before); // one step back
    CHECK(registry().execute(d, "redo").ok);
    CHECK(d.mesh.positions != before);

    // A Part of another size is refused with the reason, and nothing changed.
    CHECK(registry().execute(d, "part_append", {{"type", std::string("cube")}}).ok);
    const std::string stranger = d.activePartInfo().name;
    d.selectPart(0);
    const std::vector<glm::vec3> now = d.mesh.positions;
    const CommandResult refused = registry().execute(d, "part_transfer_shape", {{"source", stranger}});
    CHECK(!refused.ok && refused.message.find("different vertex counts") != std::string::npos);
    CHECK(d.mesh.positions == now);
}

TEST(shape_transfer_on_a_dense_mesh_solves_only_the_unmasked_area_fast) {
    Mesh target = geom::denseSphereFixture().mesh; // 1.31M triangles
    const float edge = geom::meanEdge(target);
    const glm::vec3 c(0.0f, 1.0f, 0.0f);
    maskOutsideCap(target, c, 0.6f); // the cap around the pole (about a fifth of the sphere)
    const Mesh source = withBump(geom::denseSphereFixture().mesh, c, 0.2f, 0.06f);
    ShapeTransferInput in;
    std::string error;
    const auto t0 = std::chrono::steady_clock::now();
    CHECK(buildShapeTransferInput(target, source, in, error));
    const double buildMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    ShapeTransferOptions o;
    std::vector<glm::vec3> out;
    ShapeTransferStats stats;
    CHECK(solveShapeTransfer(in, o, out, stats, error));
    std::printf("shape transfer dense: %zu vertices, %zu unknowns, input %.0f ms, solve %.0f ms in %d steps (converged %d)\n",
                stats.vertices, stats.solved, buildMs, stats.ms, stats.iterations, int(stats.converged));
    CHECK(stats.solved < stats.vertices / 3);
    CHECK(stats.converged);
    float worst = 0.0f;
    for (uint32_t v = 0; v < target.vertexCount(); ++v)
        if (target.mask[v] < 1.0f) worst = std::max(worst, glm::distance(out[v], source.positions[v]));
        else CHECK(out[v] == target.positions[v]);
    CHECK(worst < 0.05f * edge);
    CHECK(stats.ms + buildMs < timeLimit(15000.0));

    // The worst case: the whole upper half is free, and the source differs along the mask's edge (the solve has to spread it).
    Mesh half = geom::denseSphereFixture().mesh;
    maskOutsideCap(half, c, 1.5708f);
    const Mesh hard = withBump(geom::denseSphereFixture().mesh, glm::vec3(1.0f, 0.1f, 0.0f), 0.5f, 0.05f);
    ShapeTransferInput in2;
    CHECK(buildShapeTransferInput(half, hard, in2, error));
    std::vector<glm::vec3> out2;
    ShapeTransferStats stats2;
    CHECK(solveShapeTransfer(in2, o, out2, stats2, error));
    std::printf("shape transfer dense half: %zu unknowns, solve %.0f ms in %d steps (converged %d)\n", stats2.solved, stats2.ms,
                stats2.iterations, int(stats2.converged));
    CHECK(stats2.converged);
    CHECK(stats2.ms < timeLimit(20000.0));
}

TEST(shape_transfer_cancel_stops_the_solve) {
    Mesh target = makeIcosphere(6);
    maskOutsideCap(target, glm::vec3(0.0f, 1.0f, 0.0f), 1.2f);
    const Mesh source = withBump(makeIcosphere(6), glm::vec3(0.0f, 1.0f, 0.0f), 0.3f, 0.1f);
    ShapeTransferInput in;
    std::string error;
    CHECK(buildShapeTransferInput(target, source, in, error));
    std::atomic<bool> cancel{true};
    ShapeTransferOptions o;
    o.cancel = &cancel;
    std::vector<glm::vec3> out;
    ShapeTransferStats stats;
    CHECK(!solveShapeTransfer(in, o, out, stats, error));
    CHECK(error == "cancelled");
}
