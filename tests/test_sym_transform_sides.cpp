// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A masked transform with symmetry mirrors per side (core/MeshTransform.h, TransformSession): with the pivot ON a
// mirror plane (mask both halves of a jaw, invert, move) each half takes its own mirror image of the move, the
// vertices on the plane stay on it, a pivot off the plane gives what it always gave, and the turned Local frame
// mirrors across its own plane. And the Falloff ramp fits small free areas (transformWeights): a narrow strip at
// 50% still moves all the way in its middle, a large area's weights are what they were, Falloff 0 is the mask.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/MeshTransform.h"
#include "core/Primitives.h"
#include "core/Project.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <limits>
#include <queue>

using namespace sf;

namespace {

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

// A jaw-like free area across the X plane: everything above y = -0.4 masked (an icosphere is X-mirror symmetric).
Mesh jawSphere(int level = 5) {
    Mesh m = makeIcosphere(level, 1.0f);
    m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].y > -0.4f ? 1.0f : 0.0f;
    return m;
}

// Runs one transform through a session and returns the moved positions (the mesh is restored).
std::vector<glm::vec3> moved(Mesh& m, const std::vector<float>& w, Symmetry sym, const MeshTransform& t,
                             const glm::vec3* toward = nullptr) {
    TransformSession s;
    CHECK(s.begin(m, w, sym, t.pivot));
    if (toward) s.towards(*toward);
    s.apply(m, t);
    std::vector<glm::vec3> out = m.positions;
    s.restore(m);
    return out;
}

// Worst |p'_v - mirror(p'_u)| over mirror pairs (u, v) found on the original, and the most a vertex on the
// plane left it.
void mirrorError(const Mesh& m, const std::vector<glm::vec3>& after, float& pairs, float& plane) {
    const std::vector<uint32_t> map = geom::mirrorMapX(m, 1e-5f);
    pairs = plane = 0.0f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (map[v] == ~0u) continue;
        const glm::vec3 q = after[map[v]];
        pairs = std::max(pairs, glm::distance(after[v], glm::vec3(-q.x, q.y, q.z)));
        if (std::abs(m.positions[v].x) < 1e-6f) plane = std::max(plane, std::abs(after[v].x));
    }
}

// transformWeights as it was before the per-area cap (the band = falloff x the Part's diagonal everywhere).
std::vector<float> oldWeights(const Mesh& mesh, float falloff) {
    const size_t nv = mesh.vertexCount();
    std::vector<float> w(nv, 1.0f);
    for (size_t v = 0; v < nv; ++v) w[v] = std::clamp(1.0f - mesh.mask[v], 0.0f, 1.0f);
    const float reach = falloff * glm::length(mesh.bounds().extent());
    constexpr float kFar = std::numeric_limits<float>::max();
    std::vector<float> dist(nv, kFar);
    using Item = std::pair<float, uint32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> heap;
    for (uint32_t v = 0; v < nv; ++v) {
        if (mesh.mask[v] < 0.5f) continue;
        dist[v] = 0.0f;
        for (uint32_t n : mesh.neighbors(v))
            if (mesh.mask[n] < 0.5f) {
                heap.push({0.0f, v});
                break;
            }
    }
    while (!heap.empty()) {
        const auto [d, v] = heap.top();
        heap.pop();
        if (d > dist[v]) continue;
        for (uint32_t n : mesh.neighbors(v)) {
            const float nd = d + glm::length(mesh.positions[n] - mesh.positions[v]);
            if (nd < dist[n] && nd < reach) {
                dist[n] = nd;
                heap.push({nd, n});
            }
        }
    }
    for (size_t v = 0; v < nv; ++v) {
        if (dist[v] == kFar) continue;
        const float t = std::clamp(dist[v] / reach, 0.0f, 1.0f);
        w[v] *= t * t * (3.0f - 2.0f * t);
    }
    return w;
}

} // namespace

TEST(sym_transform_invariant_pivot_on_plane_mirrors_each_side) {
    // The _wacom repro: both halves free, the pivot at x = 0. Move, turn and scale (hard mask and a soft rim):
    // the halves mirror each other within 1e-5, the middle stays on the plane, and the far half moves its own way.
    Mesh m = jawSphere();
    const Symmetry symX{true, false, false};
    for (float falloff : {0.0f, 0.1f}) {
        const std::vector<float> w = transformWeights(m, true, falloff);
        CHECK(w.size() == m.vertexCount());
        const glm::vec3 pivot(0.0f, -0.8f, 0.0f);
        MeshTransform moveX, turn, scale;
        moveX.pivot = turn.pivot = scale.pivot = pivot;
        moveX.translate = glm::vec3(0.06f, 0.02f, 0.01f);
        turn.rotate = glm::angleAxis(glm::radians(25.0f), glm::normalize(glm::vec3(0.2f, 0.3f, 1.0f)));
        scale.scale = glm::vec3(1.3f, 0.8f, 1.1f);
        for (const MeshTransform* t : {&moveX, &turn, &scale}) {
            const std::vector<glm::vec3> after = moved(m, w, symX, *t);
            float pairs, plane;
            mirrorError(m, after, pairs, plane);
            CHECK(pairs < 1e-5f);
            CHECK(plane < 1e-6f);
        }
        // The far jaw is not pulled along: the + half moved +X, the - half -X, by the drag (deepest points).
        const std::vector<glm::vec3> after = moved(m, w, symX, moveX);
        float plus = 0.0f, minus = 0.0f;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            const float dx = after[v].x - m.positions[v].x;
            if (m.positions[v].x > 1e-4f) plus = std::max(plus, dx);
            if (m.positions[v].x < -1e-4f) minus = std::min(minus, dx);
        }
        CHECK(std::abs(plus - 0.06f) < 1e-5f);
        CHECK(std::abs(minus + 0.06f) < 1e-5f);
    }
}

TEST(sym_transform_reference_side_follows_the_drag) {
    // Pivot on the plane: a move toward -X leads with the - half (it follows the drag, the + half mirrors), a turn
    // takes the side of the grabbed ring point, and a move along the plane needs no mirror (every vertex the same).
    Mesh m = jawSphere(4);
    const std::vector<float> w = transformWeights(m, true, 0.0f);
    const Symmetry symX{true, false, false};
    MeshTransform t;
    t.pivot = glm::vec3(0.0f, -0.8f, 0.0f);
    t.translate = glm::vec3(-0.05f, 0.0f, 0.0f);
    std::vector<glm::vec3> after = moved(m, w, symX, t);
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (w[v] < 1.0f) continue;
        const float dx = after[v].x - m.positions[v].x, x = m.positions[v].x;
        CHECK(x < -1e-4f ? std::abs(dx + 0.05f) < 1e-6f : x > 1e-4f ? std::abs(dx - 0.05f) < 1e-6f : std::abs(dx) < 1e-6f);
    }
    // In-plane: identical motion everywhere.
    t.translate = glm::vec3(0.0f, 0.03f, 0.02f);
    after = moved(m, w, symX, t);
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (w[v] >= 1.0f) CHECK(glm::distance(after[v] - m.positions[v], t.translate) < 1e-6f);
    // A turn about Z grabbed on the - side: the - half turns by T, the + half by its mirror image.
    t.translate = glm::vec3(0.0f);
    t.rotate = glm::angleAxis(glm::radians(20.0f), glm::vec3(0, 0, 1));
    const glm::vec3 grab(-1.0f, 0.0f, 0.0f);
    after = moved(m, w, symX, t, &grab);
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (w[v] >= 1.0f && m.positions[v].x < -1e-4f) CHECK(glm::distance(after[v], t.apply(m.positions[v])) < 1e-5f);
    // Without a grab the + side leads.
    after = moved(m, w, symX, t);
    for (uint32_t v = 0; v < m.vertexCount(); ++v)
        if (w[v] >= 1.0f && m.positions[v].x > 1e-4f) CHECK(glm::distance(after[v], t.apply(m.positions[v])) < 1e-5f);
}

TEST(sym_transform_pivot_off_plane_unchanged) {
    // Today's case (the pivot clearly on one side, the plane masked): the near side takes T, the far side M T M,
    // exactly as before the per-side rule.
    Mesh bar = makeIcosphere(4, 1.0f);
    for (auto& p : bar.positions) p *= glm::vec3(3.0f, 0.6f, 0.6f);
    bar.ensureMask();
    for (uint32_t v = 0; v < bar.vertexCount(); ++v) bar.mask[v] = std::abs(bar.positions[v].x) < 1.0f ? 1.0f : 0.0f;
    const std::vector<float> w = transformWeights(bar, true, 0.0f);
    MeshTransform t;
    t.pivot = glm::vec3(1.2f, 0.1f, 0.0f);
    t.rotate = glm::angleAxis(glm::radians(30.0f), glm::vec3(0, 0, 1));
    t.translate = glm::vec3(0.1f, 0.2f, 0.0f);
    const std::vector<glm::vec3> after = moved(bar, w, Symmetry{true, false, false}, t);
    const glm::mat3 D(glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 1));
    glm::mat3 L;
    glm::vec3 o;
    t.at(1.0f, L, o);
    float worst = 0.0f;
    for (uint32_t v = 0; v < bar.vertexCount(); ++v) {
        const glm::vec3 p = bar.positions[v];
        const glm::vec3 want = w[v] <= 0.0f ? p : p.x > 0.0f ? L * p + o : (D * L * D) * p + D * o;
        worst = std::max(worst, glm::distance(after[v], want));
    }
    CHECK(worst < 1e-6f);
}

TEST(sym_transform_turned_local_frame) {
    // Local symmetry on a turned, moved ellipsoid: the pivot on its own X plane, a move along its own X: the halves
    // mirror across that plane, the plane's vertices stay on it.
    Mesh m = makeIcosphere(4, 1.0f);
    for (auto& p : m.positions) p = glm::vec3(p.x * 1.6f, p.y, p.z * 0.7f);
    const glm::mat3 F = glm::mat3_cast(eulerRotation(glm::vec3(5.0f, 15.0f, 0.0f)));
    const glm::vec3 c(3.0f, -1.0f, 0.5f);
    std::vector<glm::vec3> local = m.positions;
    for (auto& p : m.positions) p = F * p + c;
    m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = local[v].y > -0.4f ? 1.0f : 0.0f;
    Symmetry sym{true, false, false};
    sym.local = true;
    sym.pivot = c;
    sym.frame = F;
    const std::vector<float> w = transformWeights(m, true, 0.0f);
    MeshTransform t;
    t.pivot = c + F * glm::vec3(0.0f, -0.9f, 0.0f);
    t.translate = F * glm::vec3(0.05f, 0.02f, 0.0f);
    for (int turn = 0; turn < 2; ++turn) {
        if (turn) t.rotate = glm::angleAxis(glm::radians(15.0f), F[2]);
        const std::vector<glm::vec3> after = moved(m, w, sym, t);
        const std::vector<uint32_t> map = [&] {
            Mesh l = m;
            l.positions = local;
            return geom::mirrorMapX(l, 1e-4f);
        }();
        float pairs = 0.0f, plane = 0.0f;
        int n = 0;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            if (map[v] == ~0u) continue;
            glm::vec3 a = glm::transpose(F) * (after[v] - c), b = glm::transpose(F) * (after[map[v]] - c);
            pairs = std::max(pairs, glm::distance(a, glm::vec3(-b.x, b.y, b.z)));
            if (std::abs(local[v].x) < 1e-6f) plane = std::max(plane, std::abs(a.x));
            ++n;
        }
        CHECK(n > 100);
        CHECK(pairs < 1e-4f);
        CHECK(plane < 1e-5f);
    }
}

TEST(sym_transform_command_is_one_undo_step) {
    const Mesh orig = jawSphere(4);
    Document d = makeDoc(orig);
    const std::vector<glm::vec3> before = d.mesh.positions;
    const size_t steps = d.undo.undoCount();
    CHECK(registry().execute(d, "transform", {{"translate", std::string("0.05,0,0")}, {"pivot", std::string("0,-0.8,0")},
                                             {"symmetry", std::string("x")}}).ok);
    CHECK(d.undo.undoCount() == steps + 1);
    float pairs, plane;
    mirrorError(orig, d.mesh.positions, pairs, plane);
    CHECK(pairs < 1e-5f);
    CHECK(plane < 1e-6f);
    CHECK(geom::maxMove(before, d.mesh) > 0.049f);
    CHECK(registry().execute(d, "undo").ok);
    CHECK(d.mesh.positions == before);
}

TEST(transform_falloff_fits_a_narrow_strip) {
    // A strip around the equator (|y| < 0.05) free, Falloff 50%: its middle moves by the whole drag.
    Mesh m = makeIcosphere(6, 1.0f);
    m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = std::abs(m.positions[v].y) < 0.05f ? 0.0f : 1.0f;
    const std::vector<float> w = transformWeights(m, true, 0.5f);
    MeshTransform t;
    t.translate = glm::vec3(0.0f, 0.0f, 0.06f);
    const std::vector<glm::vec3> after = moved(m, w, Symmetry{false, false, false}, t);
    float most = 0.0f, middle = 0.0f;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const float d = glm::distance(after[v], m.positions[v]);
        most = std::max(most, d);
        if (std::abs(m.positions[v].y) < 0.01f) middle = std::max(middle, d);
        if (m.mask[v] >= 0.5f) CHECK(d == 0.0f);
    }
    CHECK(std::abs(most - 0.06f) < 1e-5f);
    CHECK(std::abs(middle - 0.06f) < 1e-5f);
    // The old ramp moved it by a few thousandths.
    const std::vector<float> old = oldWeights(m, 0.5f);
    CHECK(*std::max_element(old.begin(), old.end()) < 0.1f);
}

TEST(transform_falloff_large_area_unchanged) {
    // Half a sphere free: deeper than twice the ramp, so every weight is what the old code gave (to rounding).
    Mesh m = makeIcosphere(6, 1.0f);
    m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].x < -0.2f ? 1.0f : 0.0f;
    for (float falloff : {0.05f, 0.15f}) {
        const std::vector<float> w = transformWeights(m, true, falloff), old = oldWeights(m, falloff);
        CHECK(w.size() == old.size());
        float worst = 0.0f; // (the wider search may sum an equally short path in another order: last-bit rounding)
        for (size_t v = 0; v < w.size(); ++v) worst = std::max(worst, std::abs(w[v] - old[v]));
        CHECK(worst < 1e-6f);
    }
    // Falloff 0: the mask as it is.
    const std::vector<float> w0 = transformWeights(m, true, 0.0f);
    for (uint32_t v = 0; v < m.vertexCount(); ++v) CHECK(w0[v] == 1.0f - m.mask[v]);
}

TEST(sym_transform_perf_big_mesh) {
    // SF_TRANSFORM_PERF_PROJECT=<.sfproj> (Lucy 28M): the X half masked, pivot on the plane. The weights at Falloff 10%
    // (today's vs the old ramp) and a drag frame with X symmetry (per side) vs without it (what the old code did there).
    const char* path = std::getenv("SF_TRANSFORM_PERF_PROJECT");
    if (!path) return;
    Document d;
    std::string error;
    CHECK(loadProject(path, d, error));
    Mesh& m = d.mesh;
    const AABB box = m.bounds();
    const glm::vec3 c = box.center();
    m.ensureMask();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].y > c.y ? 1.0f : 0.0f;
    using clock = std::chrono::steady_clock;
    auto ms = [](clock::time_point a) { return std::chrono::duration<double, std::milli>(clock::now() - a).count(); };
    auto t0 = clock::now();
    const std::vector<float> w = transformWeights(m, true, 0.1f);
    const double now = ms(t0);
    t0 = clock::now();
    const std::vector<float> was = oldWeights(m, 0.1f);
    const double before = ms(t0);
    std::printf("  %zu tris: weights at 10%% %.0f ms (old ramp %.0f ms)\n", m.triangleCount(), now, before);
    for (int sym = 0; sym < 2; ++sym) {
        MeshTransform t;
        t.pivot = glm::vec3(c.x, box.min.y, c.z);
        t0 = clock::now();
        TransformSession s;
        CHECK(s.begin(m, w, Symmetry{sym != 0, false, false}, t.pivot));
        const double begin = ms(t0);
        t0 = clock::now();
        for (int i = 1; i <= 10; ++i) {
            t.translate = glm::vec3(0.002f * float(i), 0.001f * float(i), 0.0f);
            s.apply(m, t);
        }
        std::printf("  %s: begin %.0f ms, %.1f ms per drag frame (%zu verts)\n", sym ? "X per side" : "no symmetry", begin,
                    ms(t0) / 10.0, s.movingVertices());
        s.cancel(m, d.bvh);
    }
}
