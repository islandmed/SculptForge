// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stamp alpha over 2048 px is sampled at its full resolution by the brush (BrushAlpha::full, a tiled copy at the file's own
// bit depth) while the picker keeps a downscaled copy. The promise, as geometric invariants (GeomInvariants.h) on the dense
// sphere: a Standard dab shaped by a 4096 px smooth bump builds (nothing sinks along its normal), makes no spike or terrace
// at the falloff edge, leaves nothing non-finite or flipped, and reads the same as the downscaled preview of that bump (a smooth
// alpha loses nothing in the downscale: the two stamps agree to a small fraction of the dab's height).
#include "TestHarness.h"

#include "GeomInvariants.h"

#include "core/BigImage.h"
#include "core/BrushAlpha.h"

#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

// A smooth bump (cosine falloff to 0 at 0.9 of the half size), 16 bits.
std::string writeBump(int side) {
    const std::string p = tempPath("sf_alpha_bump_invariant.png");
    std::string err;
    BigPngWriter wr;
    CHECK(wr.open(p, side, side, 1, 16, err));
    std::vector<uint16_t> row(static_cast<size_t>(side));
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            const float u = (float(x) + 0.5f) / float(side) * 2.0f - 1.0f, v = (float(y) + 0.5f) / float(side) * 2.0f - 1.0f;
            const float r = std::sqrt(u * u + v * v) / 0.9f;
            row[size_t(x)] = uint16_t(std::lround(r >= 1.0f ? 0.0f : 0.5f * (1.0f + std::cos(r * 3.14159265f)) * 65535.0f));
        }
        CHECK(wr.writeRow(row.data(), err));
    }
    CHECK(wr.finish(err));
    return p;
}

struct Dab {
    std::vector<glm::vec3> before, normals;
    Mesh after;
};

Dab stamp(const BrushAlpha& a, float radius) {
    Document d = geom::denseSphere();
    Dab r;
    r.before = d.mesh.positions;
    r.normals = d.mesh.normals;
    DabParams p;
    p.center = glm::vec3(0.0f, 0.0f, 1.0f);
    p.viewDir = glm::vec3(0.0f, 0.0f, -1.0f);
    p.radius = radius;
    p.strength = 0.5f;
    p.alpha = &a;
    CHECK(d.sculptor.beginStroke(d.mesh, "Standard"));
    d.sculptor.dab(d.mesh, d.bvh, BrushType::Standard, p, Symmetry{false, false, false});
    d.undo.push(d.sculptor.endStroke());
    r.after = d.mesh;
    return r;
}

} // namespace

TEST(alpha_big_invariant_full_resolution_stamp_builds_cleanly_and_matches_the_preview) {
    const std::string path = writeBump(4096);
    BrushAlpha big;
    std::string err;
    CHECK(BrushAlpha::fromFile(path, "bump", false, big, err));
    CHECK(big.full != nullptr);
    BrushAlpha preview = big; // the same stamp, sampled from the downscaled copy only
    preview.full.reset();
    const float radius = 0.3f;
    const Dab a = stamp(big, radius), b = stamp(preview, radius);
    const float edge = geom::meanEdge(a.after);
    const float rise = geom::maxRise(a.before, a.after, a.normals);
    std::printf("big alpha dab: rise %.4f, sink %.6f, non-finite %zu, flipped %zu\n", rise, geom::maxSink(a.before, a.after, a.normals),
                geom::nonFinite(a.after), geom::flippedFaces(a.before, a.after));
    CHECK(rise > 0.001f);                                                    // it builds
    CHECK(geom::maxSink(a.before, a.after, a.normals) < 0.02f * rise);       // nothing sinks (a build brush)
    CHECK(geom::nonFinite(a.after) == 0);
    CHECK(geom::flippedFaces(a.before, a.after) == 0);
    const geom::EdgeReport e = geom::edgeOutliers(a.after, a.before, {glm::vec3(0.0f, 0.0f, 1.0f)}, radius, edge);
    std::printf("  falloff ring: %d vertices, worst umbrella %.3f edges (spike > %.2f), %d spikes\n", e.ring, e.worst, geom::kSpike, e.spikes);
    CHECK(e.spikes == 0);
    // The smooth bump reads the same from the full image and from its preview.
    CHECK(geom::maxMove(b.after.positions, a.after) < 0.03f * rise);
    std::remove(path.c_str());
}
