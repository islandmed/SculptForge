// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quad Remesh gives the same mesh on every platform. The same groove came out as 60240 quads on macOS and 60538 on
// Linux. Two causes: libc++ and libstdc++ order equal sort keys differently, so every sort by a partial key now breaks
// ties by index or keeps insertion order; and the standard libraries round the last bit of their transcendentals their
// own way, which the field solve amplified into a different mesh, so every atan2, exp, log, pow, acos, sin and cos
// (and std::polar / abs / arg on complex numbers, which call them) goes through core/StableMath.h, built only from
// operations IEEE rounds alike. The fixture is carved with plain arithmetic (no sculpt brush, no libm), so the input
// itself is bit-identical everywhere.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/QRemesh.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace sf;

namespace {

// A sphere with a deep narrow groove down its +z side along x = 0 (y in [-0.6, 0.6]), like a Crease stroke with symmetry.
Mesh grooveSphere() {
    Mesh m = makeIcosphere(6);
    for (glm::vec3& p : m.positions) {
        if (p.z <= 0.0f || std::abs(p.y) > 0.6f) continue;
        const float w = 0.07f, t = std::abs(p.x) / w;
        if (t >= 1.0f) continue;
        const float f = (1.0f - t * t) * (1.0f - t * t);
        const float end = std::abs(p.y) > 0.5f ? (0.6f - std::abs(p.y)) * 10.0f : 1.0f; // fade out over the last 0.1
        p *= 1.0f - 0.08f * f * end;
    }
    m.recomputeAllNormals();
    return m;
}

// FNV-1a over the position bits: equal on two platforms only if every coordinate is bit-identical.
uint64_t positionHash(const Mesh& m) {
    uint64_t h = 1469598103934665603ull;
    for (const glm::vec3& p : m.positions)
        for (int k = 0; k < 3; ++k) {
            uint32_t b;
            std::memcpy(&b, &p[k], 4);
            for (int i = 0; i < 4; ++i) h = (h ^ ((b >> (8 * i)) & 0xffu)) * 1099511628211ull;
        }
    return h;
}

struct Counts {
    size_t quads, vertices, triangles;
    uint64_t hash;
};

Counts remesh(const Mesh& src, int target, int axis) {
    QRemeshOptions o;
    o.method = QRemeshMethod::V2;
    o.targetQuads = target;
    o.adaptive = 0.5f;
    o.symmetryAxis = axis;
    o.measureQuality = false;
    Mesh quad;
    std::string err;
    QRemeshStats st;
    CHECK(qremesh(src, o, quad, err, {}, &st));
    std::printf("qremesh deterministic: target %d axis %d -> %zu quads, %u vertices, %zu triangles, hash %016llx\n", target, axis,
                st.quads, unsigned(quad.vertexCount()), quad.triangleCount(), (unsigned long long)positionHash(quad));
    return {st.quads, quad.vertexCount(), quad.triangleCount(), positionHash(quad)};
}

} // namespace

TEST(qremesh_groove_counts_match_on_every_platform) {
    const Mesh src = grooveSphere();
    std::printf("qremesh deterministic: input %zu vertices, hash %016llx\n", src.positions.size(), (unsigned long long)positionHash(src));
    CHECK(positionHash(src) == 0x1dd241b05da13c44ull); // the input itself is bit-identical everywhere
    // Exact counts and position hashes (Linux, macOS and Windows alike): a change here is a real remesh change, not noise.
    const Counts sym = remesh(src, 20000, 0);
    CHECK(sym.quads == size_t(20068) && sym.vertices == size_t(20070));
    CHECK(sym.hash == 0x1a961648a44a2d9dull);
    const Counts plain = remesh(src, 8000, -1);
    CHECK(plain.quads == size_t(7953) && plain.vertices == size_t(7955));
    CHECK(plain.hash == 0x9e6983d01194cb28ull);
    const Counts dense = remesh(src, 60000, 0); // the size where macOS and Linux parted
    CHECK(dense.quads == size_t(59864) && dense.vertices == size_t(59866));
    CHECK(dense.hash == 0xc69dab351d94d6daull);
}
