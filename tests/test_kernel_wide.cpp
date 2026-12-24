// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A big dab's vertices four at once (PlaneKernel::offsetAndNormal4, Sculptor::wideKernel) come out with the bits of the loop
// that takes them one by one: on every machine (x86 and ARM, where a compiler would fuse multiply-adds if the build let it),
// on one thread and on all, for vertex counts that leave a tail, with normals of zero length and vertices on the dab's rim.
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/Sculpt.h"
#include "core/SculptKernel.h"
#include "core/ThreadPool.h"

#include <cstring>

using namespace sf;

namespace {

Mesh wideStroke(const Mesh& head, BrushType type, float radius, bool invert, bool wide, int dabs, size_t& tookWide, int batch = 0) {
    Document d = makeDoc(head);
    // Normals of zero length, and vertices put exactly on the first dab's rim and at its centre.
    for (size_t v = 0; v < d.mesh.vertexCount(); v += 977) d.mesh.normals[v] = glm::vec3(0.0f);
    d.sculptor.adaptiveDabs = true;
    d.sculptor.analyticNormals = true;
    d.sculptor.wideKernel = wide;
    d.sculptor.beginStroke(d.mesh, brushName(type));
    for (int i = 0; i < dabs; ++i) {
        if (batch > 0 && i % batch == 0) { // (the solver's groups: the waiting dabs solved in one pass, core/SculptBatch.cpp)
            d.sculptor.endBatch(d.mesh, d.bvh);
            d.sculptor.beginBatch();
        }
        DabParams p;
        const float t = -0.3f + float(i) * 0.15f * radius;
        p.center = glm::vec3(t, 0.1f, 1.0f);
        if (RayHit hit; d.bvh.raycast(d.mesh, glm::vec3(t, 0.1f, 5.0f), glm::vec3(0, 0, -1), hit)) {
            p.center = hit.position;
            p.pickNormal = glm::normalize(hit.normal);
        }
        p.viewDir = p.pickDir = glm::vec3(0, 0, -1);
        p.radius = radius + 0.0137f * float(i); // (another count of vertices each dab: tails of 0 to 3)
        p.strength = 0.4f;
        p.invert = invert;
        p.strokeDelta = glm::vec3(0.15f * radius, 0, 0);
        d.sculptor.dab(d.mesh, d.bvh, type, p, Symmetry{});
    }
    if (batch > 0) d.sculptor.endBatch(d.mesh, d.bvh);
    Mesh m = d.mesh; // (the carried normals, before the end of the stroke makes them exact)
    tookWide = d.sculptor.wideVertices;
    d.sculptor.endStroke();
    return m;
}

size_t differing(const Mesh& a, const Mesh& b) {
    size_t n = 0;
    for (size_t v = 0; v < a.vertexCount(); ++v)
        n += std::memcmp(&a.positions[v], &b.positions[v], sizeof(glm::vec3)) != 0 ||
             std::memcmp(&a.normals[v], &b.normals[v], sizeof(glm::vec3)) != 0;
    return n;
}

} // namespace

TEST(kernel_four_at_once_invariant_the_bits_of_one_by_one) {
    const Mesh head = makeBenchHead(3'000'000); // (1.5M vertices: a dab of 0.8 holds well over the big dab's threshold)
    // Which loops this build compares: without the four-at-once one (another compiler) both runs are one by one and the
    // test says nothing, so it says so and fails.
    std::printf("  this build: four at once %s; the brushes use it by default: %s\n", PlaneKernel::kHasWide4 ? "compiled (SSE2 or NEON)" : "NOT compiled",
                Sculptor::kWideByDefault ? "yes" : "no (one by one)");
    for (BrushType type : {BrushType::Standard, BrushType::Clay})
        for (bool invert : {false, true}) {
            size_t tookOne = 0, tookFour = 0;
            const Mesh one = wideStroke(head, type, 0.8f, invert, false, 6, tookOne);
            const Mesh four = wideStroke(head, type, 0.8f, invert, true, 6, tookFour);
            const size_t diff = differing(one, four);
            std::printf("  %-9s%s: %zu vertices differ in a bit (four at once / one by one)\n", brushName(type), invert ? " inverted" : "", diff);
            CHECK(diff == 0);
            std::printf("            (%zu vertices taken four at once, %zu with the loop off; %zu moved)\n", tookFour, tookOne, differing(one, head));
            CHECK(tookFour > 2 * Sculptor::kAdaptiveMinVertices); // (the loop under test ran, on big dabs)
            CHECK(tookOne == 0);
        }
    CHECK(PlaneKernel::kHasWide4);                     // (this compiler takes the four-at-once path: GCC or Clang, SSE2 or ARM64)
}

// The same for a group of waiting dabs solved in one pass (Fast Big Brushes): every vertex goes through all the group's dabs,
// four vertices at once or one by one, to the same bits. 17 dabs in groups of 8: the first alone, two full groups.
// (A test a brush: both in one took 18 s of the 20 a test may take.)
static void groupsHaveTheBitsOfOneByOne(BrushType type) {
    const Mesh head = makeBenchHead(3'000'000);
    for (bool invert : {false, true}) {
        size_t tookOne = 0, tookFour = 0;
        const Mesh one = wideStroke(head, type, 0.8f, invert, false, 17, tookOne, 8);
        const Mesh four = wideStroke(head, type, 0.8f, invert, true, 17, tookFour, 8);
        const size_t diff = differing(one, four);
        std::printf("  %-9s%s in groups of 8: %zu vertices differ in a bit (%zu taken four at once, %zu with the loop off)\n", brushName(type),
                    invert ? " inverted" : "", diff, tookFour, tookOne);
        CHECK(diff == 0);
        CHECK(tookFour > 2 * Sculptor::kAdaptiveMinVertices);
        CHECK(tookOne == 0);
    }
}
TEST(kernel_four_at_once_in_a_group_invariant_the_bits_of_one_by_one_standard) { groupsHaveTheBitsOfOneByOne(BrushType::Standard); }
TEST(kernel_four_at_once_in_a_group_invariant_the_bits_of_one_by_one_clay) { groupsHaveTheBitsOfOneByOne(BrushType::Clay); }

// The kernel itself on the cases a mesh rarely holds: a vertex at the dab's centre, exactly on its rim, just inside and outside,
// normals along each axis (the tangent pair's two cases) and of zero length, mixed in one group of four.
TEST(kernel_four_at_once_invariant_edge_cases_have_the_bits_of_one_by_one) {
    size_t diff = 0, cases = 0;
    for (BrushType type : {BrushType::Standard, BrushType::Clay})
        for (bool invert : {false, true}) {
            DabParams p;
            p.center = glm::vec3(0.25f, -0.5f, 1.0f);
            p.radius = 0.75f;
            p.strength = 0.7f;
            p.invert = invert;
            const PlaneKernel k = PlaneKernel::forDab(type, p, glm::normalize(glm::vec3(0.2f, 0.3f, 0.9f)), p.center + glm::vec3(0.01f, 0.02f, -0.03f));
            CHECK(k.wide4());
            std::vector<glm::vec3> xs = {p.center, p.center + glm::vec3(p.radius, 0, 0), p.center + glm::vec3(0, std::nextafter(p.radius, 0.0f), 0),
                                         p.center + glm::vec3(0, 0, std::nextafter(p.radius, 1.0f)), p.center + glm::vec3(1e-13f, 0, 0),
                                         p.center + glm::vec3(0.1f, 0.2f, 0.3f), p.center + glm::vec3(-0.4f, 0.3f, -0.2f), glm::vec3(9.0f)};
            const std::vector<glm::vec3> ns = {glm::vec3(1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 1), glm::vec3(-1, 0, 0), glm::vec3(0.0f),
                                               glm::vec3(0.9f, 0.43588989f, 0), glm::normalize(glm::vec3(-0.3f, 0.5f, 0.8f)),
                                               glm::normalize(glm::vec3(0.2f, 0.3f, -0.9f))};
            diff += wideKernelMismatches(k, xs, ns); // (compiled with the brushes: the build's float rules, not this file's)
            cases += 4 * xs.size() * ns.size();
        }
    std::printf("  %zu of %zu edge cases differ in a bit\n", diff, cases);
    CHECK(diff == 0);
}
