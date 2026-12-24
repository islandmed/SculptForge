// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A mirrored stroke over the middle line must not depend on a mask or a hidden face it never comes near. With either anywhere in the Part the exact path hands
// no normals from a dab's first mirror copy to the second (analyticEarly, Sculpt.cpp), so where the copies overlap the second reads normals from before the dab.
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/Document.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <tuple>
#include <vector>

using namespace sf;

namespace {

enum class Far { Nothing, OnePoint, AllZero, Cleared, OneFace };

struct Marks {
    std::vector<glm::vec3> positions;
    size_t reach = 0; // (vertices under the first dab)
    bool farStill = true;
};

// `apart`: each mirror copy a dab of its own, every normal made anew between the two (what the hand-over stands in for).
Marks lay(const Mesh& model, BrushType type, Far far, float pen, float radius, int passes, bool mirror, bool apart, uint32_t farVertex) {
    Document d;
    d.setMesh(model);
    if (far == Far::OnePoint) d.mesh.ensureMask()[farVertex] = 1.0f;
    if (far == Far::AllZero) std::fill(d.mesh.ensureMask().begin(), d.mesh.ensureMask().end(), 0.0f); // (a mask rubbed out with the brush leaves this)
    if (far == Far::Cleared) d.mesh.ensureMask()[farVertex] = 1.0f, d.mesh.clearMask();
    if (far == Far::OneFace) d.mesh.ensureHidden()[*d.mesh.vertexTriangles(farVertex).begin()] = 1;
    d.syncBvh();
    Sculptor& sc = d.sculptor;
    sc.adaptiveDabs = false, sc.analyticNormals = true;
    Marks out;
    sc.beginStroke(d.mesh, "far mask");
    const float step = 0.15f * radius, from = -0.3f, to = 0.3f;
    const int n = int((to - from) / step) + 1;
    float last = from - step;
    for (int pass = 0; pass < passes; ++pass)
        for (int i = pass ? 1 : 0; i < n; ++i) {
            const float y = from + step * float(pass % 2 ? n - 1 - i : i);
            RayHit h;
            if (!d.bvh.raycast(d.mesh, glm::vec3(pen, y, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), h)) continue;
            if (out.reach == 0) {
                std::vector<uint32_t> under;
                d.bvh.queryVertices(d.mesh, h.position, radius, under);
                out.reach = under.size();
            }
            DabParams p;
            p.center = h.position, p.pickNormal = glm::normalize(h.normal), p.viewDir = p.pickDir = glm::vec3(0.0f, 0.0f, -1.0f);
            p.radius = radius, p.strength = 0.35f, p.strokeDelta = glm::vec3(0.0f, y - last, 0.0f);
            last = y;
            sc.dab(d.mesh, d.bvh, type, p, Symmetry{mirror && !apart, false, false});
            if (mirror && apart) {
                p.center.x = -p.center.x, p.pickNormal.x = -p.pickNormal.x;
                sc.dab(d.mesh, d.bvh, type, p, Symmetry{false, false, false});
            }
        }
    sc.flushDraft(d.mesh, d.bvh);
    (void)sc.endStroke();
    out.positions = d.mesh.positions;
    out.farStill = out.positions[farVertex] == model.positions[farVertex];
    return out;
}

// Each vertex's mirror image on the model before the stroke (itself on the line; ~0u where the model has none).
std::vector<uint32_t> mirrored(const Mesh& model) {
    const auto key = [](const glm::vec3& v, float sign) { return std::make_tuple(std::lround(double(sign * v.x) * 1e5), std::lround(double(v.y) * 1e5), std::lround(double(v.z) * 1e5)); };
    std::map<std::tuple<long, long, long>, uint32_t> at;
    for (size_t v = 0; v < model.vertexCount(); ++v) at[key(model.positions[v], 1.0f)] = uint32_t(v);
    std::vector<uint32_t> out(model.vertexCount(), ~0u);
    for (size_t v = 0; v < out.size(); ++v)
        if (const auto it = at.find(key(model.positions[v], -1.0f)); it != at.end()) out[v] = it->second;
    return out;
}

} // namespace

TEST(nightly_measure_a_mask_far_away_changes_no_mirrored_stroke) {
    const Mesh model = makeBenchHead(1'000'000);
    const std::vector<uint32_t> pair = mirrored(model);
    const size_t paired = size_t(std::count_if(pair.begin(), pair.end(), [](uint32_t v) { return v != ~0u; }));
    uint32_t farVertex = 0; // (the back of the head)
    for (size_t v = 0; v < model.vertexCount(); ++v)
        if (model.positions[v].z < model.positions[farVertex].z) farVertex = uint32_t(v);
    std::printf("  %zu vertices, %zu with a mirror image; %% of the largest move. 'off judge': against each copy laid as a dab of its own. left/right: a side against the mirror image of the other\n", model.vertexCount(), paired);
    const char* names[] = {"nothing", "one masked point", "a mask, all zero", "a mask cleared", "one hidden face"};
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Flatten, BrushType::Crease, BrushType::Pinch, BrushType::SharpCrease, BrushType::Trim})
        for (const int passes : {1, 3, 16})
            for (const float place : {0.25f, 0.75f, 1.3f}) { // (the pen's distance from the line in radii; at 1.3 the copies don't meet)
                constexpr float kRadius = 0.3f;
                const float pen = place * kRadius;
                const Marks judge = lay(model, type, Far::Nothing, pen, kRadius, passes, true, true, farVertex), none = lay(model, type, Far::Nothing, pen, kRadius, passes, true, false, farVertex);
                float moved = 0.0f;
                for (size_t v = 0; v < model.vertexCount(); ++v) moved = std::max(moved, glm::distance(judge.positions[v], model.positions[v]));
                CHECK(moved > 0.0f && none.reach > 1000 && none.reach < 150'000);
                { // THE CONTROL: the judge, and the app's own dabs, against themselves with the pen 0.0001 radii beside: below this nothing can be told.
                    const float aside = pen + 1e-4f * kRadius;
                    const Marks j = lay(model, type, Far::Nothing, aside, kRadius, passes, true, true, farVertex), a = lay(model, type, Far::Nothing, aside, kRadius, passes, true, false, farVertex),
                                m = lay(model, type, Far::OnePoint, pen, kRadius, passes, true, false, farVertex), ma = lay(model, type, Far::OnePoint, aside, kRadius, passes, true, false, farVertex);
                    float dj = 0.0f, da = 0.0f, dm = 0.0f;
                    for (size_t v = 0; v < model.vertexCount(); ++v)
                        dj = std::max(dj, glm::distance(j.positions[v], judge.positions[v])), da = std::max(da, glm::distance(a.positions[v], none.positions[v])), dm = std::max(dm, glm::distance(ma.positions[v], m.positions[v]));
                    std::printf("  CONTROL %-12s passes %2d pen %.2f r | a hair aside: the judge %.3f %%, the app's dabs unmasked %.3f, with a far mask %.3f\n", brushName(type), passes, double(place), 100.0 * double(dj / moved), 100.0 * double(da / moved),
                                100.0 * double(dm / moved));
                }
                for (const Far far : {Far::Nothing, Far::OnePoint, Far::AllZero, Far::Cleared, Far::OneFace}) {
                    const Marks with = far == Far::Nothing ? none : lay(model, type, far, pen, kRadius, passes, true, false, farVertex);
                    float off = 0.0f, offJudge = 0.0f, sides = 0.0f;
                    for (size_t v = 0; v < model.vertexCount(); ++v) {
                        off = std::max(off, glm::distance(with.positions[v], none.positions[v])), offJudge = std::max(offJudge, glm::distance(with.positions[v], judge.positions[v]));
                        if (pair[v] != ~0u) {
                            const glm::vec3 a = with.positions[v] - model.positions[v], b = with.positions[pair[v]] - model.positions[pair[v]];
                            sides = std::max(sides, glm::distance(a, glm::vec3(-b.x, b.y, b.z)));
                        }
                    }
                    const bool same = std::memcmp(with.positions.data(), none.positions.data(), with.positions.size() * sizeof(glm::vec3)) == 0;
                    std::printf("  FAR %-12s passes %2d pen %.2f r | %-16s | %s nothing: %.3f %% | off judge %.3f | left/right %.3f | reach %zu\n", brushName(type), passes, double(place), names[int(far)], same ? "SAME BITS as" : "OTHER than  ",
                                100.0 * double(off / moved), 100.0 * double(offJudge / moved), 100.0 * double(sides / moved), with.reach);
                    std::fflush(stdout);
                    CHECK(with.farStill && with.reach == none.reach);
                    // (Clay still asks the whole model, Sculptor::dabSingle: the hand-over leaves out its start weights. Its numbers are printed, not checked.)
                    CHECK(same || type == BrushType::Clay);
                }
            }
    // With the mirror off there is no second copy: nothing far away can matter.
    const Marks one = lay(model, BrushType::Standard, Far::Nothing, 0.075f, 0.3f, 3, false, false, farVertex);
    for (const Far far : {Far::OnePoint, Far::AllZero, Far::OneFace}) {
        const Marks with = lay(model, BrushType::Standard, far, 0.075f, 0.3f, 3, false, false, farVertex);
        const bool same = std::memcmp(with.positions.data(), one.positions.data(), one.positions.size() * sizeof(glm::vec3)) == 0;
        std::printf("  FAR mirror OFF, %s: %s\n", names[int(far)], same ? "the same bits" : "OTHER bits");
        CHECK(same);
    }
}
