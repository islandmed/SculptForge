// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A mirrored stroke by the middle line: the copy laid second reads the normals the first one's move gave the surface. A masked point or a hidden face
// anywhere in the model, or a mask of nothing but zeros, must not switch that off (Sculptor::dabSingle, analyticEarly).
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/Document.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace sf;

namespace {

enum class Far { Nothing, ZeroMask, MaskedPoint, HiddenFace };

// Three passes up the front of the head, a quarter of the radius beside the middle line, so that the two copies overlap.
std::vector<glm::vec3> stroke(const Mesh& head, BrushType type, Far far, bool mirror) {
    Document d;
    d.setMesh(head);
    d.syncBvh();
    const auto behind = [&](const glm::vec3& a, const glm::vec3& b) { return a.z < b.z; };
    const size_t back = size_t(std::min_element(head.positions.begin(), head.positions.end(), behind) - head.positions.begin());
    if (far == Far::ZeroMask || far == Far::MaskedPoint) d.mesh.ensureMask(0.0f);
    if (far == Far::MaskedPoint) d.mesh.mask[back] = 1.0f;
    if (far == Far::HiddenFace) {
        d.mesh.hidden.assign(d.mesh.triangleCount(), 0);
        d.mesh.hidden[d.mesh.vertexTriangles(uint32_t(back))[0]] = 1;
    }
    constexpr float kRadius = 0.25f;
    for (int pass = 0; pass < 3; ++pass) {
        d.sculptor.beginStroke(d.mesh, "stroke");
        glm::vec3 last(0.0f);
        bool first = true;
        for (float y = -0.30f; y <= 0.30f; y += 0.15f * kRadius) {
            RayHit hit;
            if (!d.bvh.raycast(d.mesh, glm::vec3(0.25f * kRadius, y, 5.0f), glm::vec3(0.0f, 0.0f, -1.0f), hit)) continue;
            DabParams p;
            p.center = hit.position, p.pickNormal = glm::normalize(hit.normal), p.viewDir = p.pickDir = glm::vec3(0.0f, 0.0f, -1.0f);
            p.radius = kRadius, p.strength = 0.5f;
            if (!first) p.strokeDelta = p.center - last;
            last = p.center, first = false;
            d.sculptor.dab(d.mesh, d.bvh, type, p, Symmetry{mirror, false, false});
        }
        d.sculptor.endStroke();
    }
    return d.mesh.positions;
}

} // namespace

// (Clay is not in here: its start weights hang on the same switch, and it has a cure of its own to come.)
TEST(mirror_far_mask_changes_no_stroke) {
    Mesh head = makeBenchHead(300'000);
    head.recomputeAllNormals();
    for (const BrushType type : {BrushType::Standard, BrushType::Flatten, BrushType::Crease, BrushType::Pinch})
        for (const bool mirror : {true, false}) {
            const std::vector<glm::vec3> plain = stroke(head, type, Far::Nothing, mirror);
            float largest = 0.0f;
            for (size_t v = 0; v < plain.size(); ++v) largest = std::max(largest, glm::distance(plain[v], head.positions[v]));
            CHECK(largest > 0.0f);
            for (const Far far : {Far::ZeroMask, Far::MaskedPoint, Far::HiddenFace}) {
                const std::vector<glm::vec3> with = stroke(head, type, far, mirror);
                float off = 0.0f;
                for (size_t v = 0; v < plain.size(); ++v) off = std::max(off, glm::distance(plain[v], with[v]));
                std::printf("FAR MASK %s, %s, %s: %.2f %% of the largest move from the stroke with nothing masked or hidden\n", brushName(type), mirror ? "mirror" : "no mirror",
                            far == Far::ZeroMask ? "a mask of zeros" : far == Far::MaskedPoint ? "one masked point behind" : "one hidden face behind", double(100.0f * off / largest));
                CHECK(std::memcmp(plain.data(), with.data(), plain.size() * sizeof(glm::vec3)) == 0);
            }
        }
}
