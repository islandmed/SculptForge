// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What Remesh after each stroke costs on a ~1M triangle Part (#244): time per stroke and the process's peak RAM,
// with hidden faces and/or face groups. Nightly, prints only (no wall-clock assert); one case per process so the peak is its own:
//   SF_CARRY_HIDDEN=1 (upper half hidden)  SF_CARRY_GROUPS=1 (two face groups)  SF_CARRY_KEEP=1 (Keep Face Groups on, as the
//   after-stroke remesh passes it when the Part has groups)  SF_CARRY_RES=330 (Resolution; about 1M triangles out)
//   sculptforge_tests --nightly remesh_after_stroke_cost
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/Voxel.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>

#if defined(__linux__)
#include <sys/resource.h>
#endif

using namespace sf;

namespace {

bool flag(const char* name) {
    const char* v = std::getenv(name);
    return v && v[0] == '1';
}

double peakMb() {
#if defined(__linux__)
    rusage u{};
    getrusage(RUSAGE_SELF, &u);
    return double(u.ru_maxrss) / 1024.0; // (KiB on Linux)
#else
    return -1.0;
#endif
}

} // namespace

TEST(nightly_voxel_remesh_after_stroke_cost) {
    const bool hidden = flag("SF_CARRY_HIDDEN"), groups = flag("SF_CARRY_GROUPS"), keep = flag("SF_CARRY_KEEP");
    const char* r = std::getenv("SF_CARRY_RES");
    const int res = r ? std::atoi(r) : 330;
    Mesh src = makeIcosphere(8);
    if (hidden) src.ensureHidden();
    std::vector<uint32_t>* g = groups ? &src.ensureFaceGroups(0u) : nullptr;
    for (uint32_t t = 0; t < src.triangleCount(); ++t) {
        const glm::uvec3 a = src.triangles[t];
        const glm::vec3 c = (src.positions[a.x] + src.positions[a.y] + src.positions[a.z]) / 3.0f;
        if (hidden) src.hidden[t] = c.y > 0.0f ? 1 : 0;
        if (g) (*g)[t] = c.x > 0.0f ? 2u : 1u;
    }
    const double before = peakMb();
    std::printf("  carry cost: source %zu triangles, hidden=%d faces_grouped=%d keep=%d res=%d, peak before %.0f MB\n",
                src.triangleCount(), hidden, groups, keep, res, before);
    for (int stroke = 1; stroke <= 3; ++stroke) {
        const auto t0 = std::chrono::steady_clock::now();
        const Mesh out = voxelRemesh(src, res, nullptr, {}, false, keep);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::printf("  carry cost: stroke %d: %.0f ms, %zu triangles out, peak RAM %.0f MB\n", stroke, ms, out.triangleCount(),
                    peakMb());
        CHECK(out.triangleCount() > 0);
    }
}
