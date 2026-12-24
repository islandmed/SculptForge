// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quad Remesh at a high Target with Symmetry, at the size a member hit it (a 2.8M-triangle sculpt, 1.46M quads): the legacy
// method's graph was cut off at 4 million triangles a half and came out full of holes, so both methods' results were torn.
// Nightly: it needs the real size.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/QRemesh.h"
#include "core/QRemeshInternal.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

using namespace sf;

// The graph's limit follows the free memory: unknown or plenty gives the whole 16M, little keeps the old 4M.
TEST(qremesh_refine_limit_follows_the_free_memory) {
    const size_t gb = 1'000'000'000;
    CHECK(qr::refineLimit(0) == 16'000'000);
    CHECK(qr::refineLimit(32 * gb) == 16'000'000);
    CHECK(qr::refineLimit(3 * gb) == 10'000'000);
    CHECK(qr::refineLimit(gb / 2) == 4'000'000);
}

TEST(nightly_qremesh_invariant_a_high_target_with_symmetry_is_whole_and_mirrored) {
    Document d;
    CommandRegistry reg;
    CHECK(reg.execute(d, "new_starter_mesh", {{"name", std::string("human-head")}, {"levels", 5.0}}).ok);
    QRemeshOptions o;
    o.targetQuads = 1'460'000;
    o.symmetryAxis = 0;
    o.measureQuality = false;
    QRemeshStats st;
    Mesh out;
    std::string error;
    const bool ok = qremesh(d.mesh, o, out, error, {}, &st);
    const TopologyReport t = topologyReport(out);
    std::printf("quads %zu, open edges %zu, non-manifold %zu+%zu, %.0f s %s\n", st.quads, t.boundaryEdges, t.nonManifoldEdges,
                t.nonManifoldVertices, st.seconds, error.c_str());
    std::ifstream status("/proc/self/status"); // (Linux; prints nothing elsewhere)
    for (std::string line; std::getline(status, line);)
        if (line.rfind("VmHWM:", 0) == 0) std::printf("peak %s\n", line.c_str() + 6);
    CHECK(ok);
    CHECK(t.nonManifoldEdges == 0);
    CHECK(t.boundaryEdges < 1500); // the neck's rim alone (about 900); a torn result has thousands
    // Symmetry holds: every vertex has its mirror image.
    std::vector<glm::vec3> byY = out.positions;
    std::sort(byY.begin(), byY.end(), [](const glm::vec3& a, const glm::vec3& b) { return a.y < b.y; });
    size_t alone = 0;
    for (const glm::vec3& p : out.positions) {
        const glm::vec3 m(-p.x, p.y, p.z);
        auto it = std::lower_bound(byY.begin(), byY.end(), p.y - 1e-4f, [](const glm::vec3& a, float y) { return a.y < y; });
        bool found = false;
        for (; it != byY.end() && it->y <= p.y + 1e-4f && !found; ++it) found = glm::distance(*it, m) < 1e-4f;
        alone += !found;
    }
    CHECK(alone == 0);
}
