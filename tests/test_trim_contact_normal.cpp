// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Trim's normal agreement (DabParams::planeFacing, planeAgree in core/Sculpt.h): each point's weight follows how much its normal
// agrees with the contact normal (full within 20 degrees, none from 45), the plane stays the whole region's. What it promises:
//  - a narrow slot (vertical walls): the far wall stays (< 1% of the brush radius), on a mesh and on a micro level;
//  - a groove in a sphere (the QA repro: Gaussian, sigma 0.045, 2.5% shallow and 7.5% deep, Trim 3x wider than the groove, the
//    pen on its wall): the deep groove's far wall and the sphere beside it drop less; the shallow one (walls under 18 degrees,
//    inside the cone) cuts as any plane cut does: printed, held only as unchanged;
//  - ordinary Trim unchanged: a plane bit for bit, a sphere within a hair, a saddle (curved both ways) within a few percent;
//  - the invariants of a cut (nothing rises, symmetry holds, no new spikes at the edge).
#include "TestHarness.h"

#include "GeomInvariants.h"

#include <chrono>
#include <cstdio>
#include <cstring>

using namespace sf;

namespace {

constexpr float kSigma = 0.045f, kRadius = 0.3f;

Mesh grooveSphere(int level, float depth) {
    Mesh m = makeIcosphere(level);
    for (glm::vec3& p : m.positions) p *= 1.0f - depth * std::exp(-p.x * p.x / (2.0f * kSigma * kSigma)) * (p.z > 0.0f ? 1.0f : 0.0f);
    m.recomputeAllNormals();
    return m;
}

struct Result {
    float far = 0.0f, near = 0.0f, beside = 0.0f, besideMean = 0.0f; // % of the brush radius
    float rise = 0.0f;
    std::vector<glm::vec3> end;
};

// A stroke along the groove (z > 0, x = x0 off its middle) of 12 dabs, the cursor on the surface as the stroke left it.
Result trimAlong(const Mesh& start, float x0, bool agree, float strength = 0.5f) {
    geom::Fixture f;
    f.mesh = start;
    f.bvh.build(f.mesh);
    Document d = geom::docFrom(f);
    const std::vector<glm::vec3> before = d.mesh.positions;
    CHECK(d.sculptor.beginStroke(d.mesh, "Trim"));
    for (int i = 0; i < 12; ++i) {
        const float a = (float(i) - 5.5f) * 0.03f;
        DabParams p;
        const glm::vec3 dir = glm::normalize(glm::vec3(x0, std::sin(a), std::cos(a)));
        RayHit hit;
        CHECK(d.bvh.raycast(d.mesh, dir * 1.5f, -dir, hit));
        p.center = hit.position, p.pickNormal = hit.normal, p.viewDir = -dir;
        p.radius = kRadius, p.strength = strength, p.planeFacing = agree;
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Trim, p, Symmetry{false, false, false});
    }
    d.undo.push(d.sculptor.endStroke());
    Result r;
    double sum = 0.0;
    size_t n = 0;
    const float sgn = x0 >= 0.0f ? 1.0f : -1.0f;
    for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
        const glm::vec3& b = before[v];
        if (b.z <= 0.0f || std::abs(b.y) > 0.1f) continue; // the middle of the stroke
        const float mv = glm::distance(b, d.mesh.positions[v]) / kRadius * 100.0f;
        const float across = (b.x - x0) * sgn; // > 0: further from the groove's middle than the cursor
        if (b.x * sgn < -0.3f * kSigma && b.x * sgn > -3.0f * kSigma) r.far = std::max(r.far, mv); // the other wall
        if (std::abs(b.x) > 3.0f * kSigma && std::abs(b.x) < 0.2f) r.beside = std::max(r.beside, mv), sum += mv, ++n;
        if (b.x * sgn >= -0.3f * kSigma && b.x * sgn < 3.0f * kSigma) r.near = std::max(r.near, mv);
        (void)across;
        r.rise = std::max(r.rise, glm::dot(d.mesh.positions[v] - b, glm::normalize(b)));
    }
    r.besideMean = n ? float(sum / double(n)) : 0.0f;
    r.end = d.mesh.positions;
    return r;
}



// A unit sphere with a slot of width `gap` and depth `depth` round its equator (the walls straight down, a round floor).
Mesh slotSphere(int level, float gap = 0.04f, float depth = 0.35f, float band = 0.25f) {
    Mesh m = makeIcosphere(level);
    const float half = gap * 0.5f, rim = std::sqrt(1.0f - half * half), floorShare = 0.15f;
    for (glm::vec3& p : m.positions) {
        const float s = p.y < 0.0f ? -1.0f : 1.0f, ay = std::abs(p.y);
        glm::vec2 h(p.x, p.z);
        h = glm::length(h) > 1e-6f ? glm::normalize(h) : glm::vec2(1.0f, 0.0f);
        float y, rho;
        if (ay >= band) {
            y = s * (half + (ay - band) * (1.0f - half) / (1.0f - band));
            rho = std::sqrt(std::max(0.0f, 1.0f - y * y));
        } else {
            const float t = ay / band;
            if (t >= floorShare) {
                y = s * half;
                rho = rim - depth * (1.0f - t) / (1.0f - floorShare);
            } else {
                const float a = t / floorShare * 1.5707963f;
                y = s * half * std::sin(a);
                rho = rim - depth - half * std::cos(a);
            }
        }
        p = glm::vec3(h.x * rho, y, h.y * rho);
    }
    m.recomputeAllNormals();
    return m;
}

struct Spill {
    float nearMax = 0.0f, farMax = 0.0f; // the largest move, in scene units
};

// Trim along the slot's upper wall just inside the rim (the cursor on the wall, its normal the wall's), seen from the front and a
// little above, radius 0.2: how far the far (lower) wall moves against the upper side. Micro: the same on a level over the base.
Spill slotTrim(const Mesh& start, bool micro, bool agree) {
    geom::Fixture f;
    f.mesh = start;
    if (micro) {
        std::string err;
        CHECK(microDivide(f.mesh, 2, err, 0));
    }
    f.bvh.build(f.mesh);
    Document d = geom::docFrom(f);
    const std::vector<glm::vec3> before = d.mesh.positions;
    geom::MicroSnapshot mb;
    if (micro) mb = geom::microSnapshot(d.mesh, glm::vec3(0, 0, 1), 0.5f);
    const float radius = 0.2f, y0 = 0.02f, rho = std::sqrt(1.0f - 0.02f * 0.02f) - 0.03f;
    const glm::vec3 view = glm::normalize(glm::vec3(0.0f, -0.35f, -1.0f)), c0(0.0f, y0, rho);
    CHECK(d.sculptor.beginStroke(d.mesh, "Trim"));
    for (int i = 0; i < 12; ++i) {
        const float a = (float(i) - 5.5f) * 0.02f;
        DabParams p;
        p.center = glm::vec3(std::sin(a) * rho, y0, std::cos(a) * rho);
        p.viewDir = view, p.radius = radius, p.strength = 0.5f, p.pickNormal = glm::vec3(0, -1, 0), p.planeFacing = agree;
        d.sculptor.dab(d.mesh, d.bvh, BrushType::Trim, p, Symmetry{false, false, false});
    }
    d.undo.push(d.sculptor.endStroke());
    Spill s;
    const auto side = [&](const glm::vec3& x) -> float* {
        return x.y < -0.005f && glm::length(x) < 0.985f ? &s.farMax : x.y > 0.005f ? &s.nearMax : nullptr;
    };
    if (!micro) {
        for (uint32_t v = 0; v < d.mesh.vertexCount(); ++v) {
            if (glm::distance(before[v], c0) > radius * 1.5f) continue;
            if (float* slot = side(before[v])) *slot = std::max(*slot, glm::distance(before[v], d.mesh.positions[v]));
        }
        return s;
    }
    const geom::MicroSnapshot ma = geom::microSnapshot(d.mesh, glm::vec3(0, 0, 1), 0.5f);
    for (size_t i = 0; i < mb.points.size(); ++i) {
        if (glm::distance(mb.points[i], c0) > radius * 1.5f) continue;
        if (float* slot = side(mb.points[i])) *slot = std::max(*slot, glm::distance(mb.points[i], ma.points[i]));
    }
    return s;
}

// Trim over `mesh` (a stroke of 12 dabs along an arc of the sphere, or straight down over a plane or saddle) with the agreement
// on against off: the largest difference between the end positions, as a share of the peak cut.
struct Same {
    float diffShare = 0.0f; // %
    float peak = 0.0f;
    bool identical = true;
};
Same trimBothWays(const Mesh& mesh, bool sphere, float radius) {
    geom::Fixture f;
    f.mesh = mesh;
    f.bvh.build(f.mesh);
    std::vector<glm::vec3> end[2];
    for (int on = 0; on < 2; ++on) {
        Document d = geom::docFrom(f);
        CHECK(d.sculptor.beginStroke(d.mesh, "Trim"));
        for (int i = 0; i < 12; ++i) {
            const float a = (float(i) - 5.5f) * 0.03f;
            DabParams p;
            RayHit hit;
            glm::vec3 from, to;
            if (sphere) {
                const glm::vec3 dir = glm::normalize(glm::vec3(0.0f, std::sin(a), std::cos(a)));
                from = dir * 1.5f, to = -dir;
            } else {
                from = glm::vec3(0.0f, 1.0f, a * 2.0f), to = glm::vec3(0, -1, 0);
            }
            CHECK(d.bvh.raycast(d.mesh, from, to, hit));
            p.center = hit.position, p.pickNormal = hit.normal, p.viewDir = to;
            p.radius = radius, p.strength = 0.5f, p.planeFacing = on == 1;
            d.sculptor.dab(d.mesh, d.bvh, BrushType::Trim, p, Symmetry{false, false, false});
        }
        d.undo.push(d.sculptor.endStroke());
        end[on] = d.mesh.positions;
    }
    Same r;
    float diff = 0.0f;
    for (size_t v = 0; v < end[0].size(); ++v) {
        diff = std::max(diff, glm::distance(end[0][v], end[1][v]));
        r.peak = std::max(r.peak, glm::distance(f.mesh.positions[v], end[0][v]));
        r.identical = r.identical && std::memcmp(&end[0][v], &end[1][v], sizeof(glm::vec3)) == 0;
    }
    r.diffShare = r.peak > 0.0f ? 100.0f * diff / r.peak : 0.0f;
    return r;
}

} // namespace

// A narrow slot: the pen on its upper wall, the far wall stays, on a mesh and on a micro level over a base with the slot.
TEST(trim_contact_normal_slot_far_wall_stays) {
    const Mesh plain = slotSphere(7), base = slotSphere(6);
    for (int micro = 0; micro < 2; ++micro) {
        const Mesh& m = micro ? base : plain;
        const Spill off = slotTrim(m, micro == 1, false), on = slotTrim(m, micro == 1, true);
        std::printf("trim slot %s: far wall %.4f -> %.4f (%.2f%% of the radius), upper side %.4f -> %.4f\n", micro ? "micro" : "mesh", off.farMax,
                    on.farMax, on.farMax / 0.2f * 100.0f, off.nearMax, on.nearMax);
        CHECK(off.farMax > 0.01f);              // (today it cuts the far wall)
        CHECK(on.farMax < 0.01f * 0.2f);        // < 1% of the radius
        CHECK(on.nearMax > 0.3f * off.nearMax); // (the side under the pen is still cut: the outer surface above the slot faces across it, and fades)
    }
}

// The QA groove: the deep one's far wall and the sphere beside it drop less with the pen on its wall; the shallow one is held
// unchanged (its walls are inside the cone). Numbers printed for each cursor place.
TEST(trim_contact_normal_groove) {
    for (float depth : {0.025f, 0.075f}) {
        const Mesh g = grooveSphere(7, depth);
        for (float x0 : {0.0f, 0.5f * kSigma, 1.0f * kSigma, 2.0f * kSigma}) {
            const Result off = trimAlong(g, x0, false), on = trimAlong(g, x0, true);
            std::printf("trim groove %.1f%% cursor x %.3f: far %.1f -> %.1f  near %.1f -> %.1f  beside max %.1f -> %.1f mean %.2f -> %.2f (%% of the radius)\n",
                        depth * 100.0f, x0, off.far, on.far, off.near, on.near, off.beside, on.beside, off.besideMean, on.besideMean);
            CHECK(on.rise <= off.rise + 1e-6f); // (cut only)
            if (depth < 0.05f) {
                CHECK(std::abs(on.beside - off.beside) < 0.5f);
                CHECK(std::abs(on.far - off.far) < 0.5f);
            } else if (std::abs(x0 - 0.5f * kSigma) < 1e-6f) {
                CHECK(on.far < 0.9f * off.far);
                CHECK(on.besideMean < 0.85f * off.besideMean);
            } else if (x0 > 0.0f) {
                CHECK(on.besideMean <= off.besideMean);
            }
        }
    }
}

// Ordinary Trim unchanged: a plane bit for bit, a sphere under a big brush within 0.5% of the peak cut, a saddle within 5%.
TEST(trim_contact_normal_ordinary_trim_unchanged) {
    const Same plane = trimBothWays(makePlane(200, 2.0f), false, 0.3f);
    const Same sphere = trimBothWays(makeIcosphere(7), true, 0.3f);
    const Same saddle = trimBothWays(geom::saddle(200), false, 0.3f);
    std::printf("trim unchanged: plane %s (peak %.4f), sphere differs by %.2f%% of the peak, saddle by %.2f%%\n", plane.identical ? "identical" : "DIFFERENT",
                plane.peak, sphere.diffShare, saddle.diffShare);
    CHECK(plane.peak > 0.0f && plane.identical);
    CHECK(sphere.peak > 0.0f && sphere.diffShare < 0.5f);
    CHECK(saddle.peak > 0.0f && saddle.diffShare < 5.0f);
}

// A cut keeps its promises on the dense sphere: nothing rises, mirror symmetry holds, no new spikes at the falloff edge.
TEST(trim_contact_normal_dense_sphere_invariants) {
    const float edge = geom::meanEdge(geom::denseSphereFixture().mesh);
    const std::vector<uint32_t> mirror = geom::mirrorMapX(geom::denseSphereFixture().mesh);
    const Symmetry sym{true, false, false};
    float rise[2] = {}, asym[2] = {};
    geom::EdgeReport rep[2];
    for (int on = 0; on < 2; ++on) {
        Document d = geom::denseSphere();
        const std::vector<glm::vec3> before = d.mesh.positions, normals = d.mesh.normals;
        const auto strokes = geom::overlapStrokes(glm::vec3(0.5f, 0.2f, 0.84f), 0.15f);
        CHECK(d.sculptor.beginStroke(d.mesh, "Trim"));
        for (const auto& s : strokes)
            for (DabParams p : s) {
                p.planeFacing = on == 1;
                d.sculptor.dab(d.mesh, d.bvh, BrushType::Trim, p, sym);
            }
        d.undo.push(d.sculptor.endStroke());
        rep[on] = geom::edgeOutliers(d.mesh, before, geom::centersOf(strokes), 0.15f, edge);
        rise[on] = geom::maxRise(before, d.mesh, normals);
        asym[on] = geom::symmetryError(d.mesh, mirror);
        CHECK(geom::nonFinite(d.mesh) == 0);
    }
    CHECK(rise[1] <= std::max(rise[0], 1e-6f));
    CHECK(rep[1].spikes <= rep[0].spikes);
    CHECK(asym[1] <= std::max(asym[0], 1e-5f) + 1e-5f);
}

// Cost: a stroke of Trim at a big radius on the dense sphere (1.3M triangles; normals within 20 degrees: the weights are skipped)
// and on a refined slot sphere (a wall turned away: the weights apply), best of three, with the agreement on against off. Printed;
// held only to no more than 1.5x + 5 ms of the plain stroke (a timing is noisy; the bench rows are the gate).
TEST(trim_contact_normal_cost) {
    const auto stroke = [](const geom::Fixture& f, bool slot, bool agree) {
        double best = 1e9;
        for (int rep = 0; rep < 3; ++rep) {
            Document d = geom::docFrom(f);
            CHECK(d.sculptor.beginStroke(d.mesh, "Trim"));
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < 12; ++i) {
                const float a = (float(i) - 5.5f) * 0.02f;
                DabParams p;
                const float rho = std::sqrt(1.0f - 0.02f * 0.02f) - 0.03f;
                p.center = slot ? glm::vec3(std::sin(a) * rho, 0.02f, std::cos(a) * rho) : glm::normalize(glm::vec3(0.0f, std::sin(a * 1.5f), std::cos(a * 1.5f)));
                p.pickNormal = slot ? glm::vec3(0, -1, 0) : p.center;
                p.viewDir = glm::normalize(glm::vec3(0.0f, -0.35f, -1.0f));
                p.radius = slot ? 0.2f : 0.3f, p.strength = 0.5f, p.planeFacing = agree;
                d.sculptor.dab(d.mesh, d.bvh, BrushType::Trim, p, Symmetry{false, false, false});
            }
            best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            d.undo.push(d.sculptor.endStroke());
        }
        return best;
    };
    geom::Fixture slot;
    slot.mesh = slotSphere(8);
    slot.bvh.build(slot.mesh);
    for (int s = 0; s < 2; ++s) {
        const geom::Fixture& f = s ? slot : geom::denseSphereFixture();
        const double off = stroke(f, s == 1, false), on = stroke(f, s == 1, true);
        std::printf("trim cost %s: %.1f ms -> %.1f ms for 12 dabs\n", s ? "slot sphere (weights apply)" : "dense sphere (weights skipped)", off, on);
        CHECK(on < 1.5 * off + 5.0);
    }
}
