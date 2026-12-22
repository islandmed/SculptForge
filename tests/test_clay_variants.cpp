// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The four Clay brushes (Clay, Clay Slab, Clay Block, Clay Strip) share one plane code path; what keeps them different is their
// tip, falloff and plane settings. This measures each one's stroke on a flat test plane (height profile across the stroke,
// plateau width, edge width, volume, single-stamp footprint) and keeps them measurably apart.
//
// SF_CLAY_PROFILE_OUT=1  also prints the numbers as CLAYCSV lines (tools/qa/clay_profile.py draws the charts from it); the same
// file builds against an older tag (tests/test_main.cpp + this file + the core library) to compare versions.
#include "TestHarness.h"

#include "core/BrushAlpha.h"
#include "core/BVH.h"
#include "core/BrushRecipe.h"
#include "core/Commands.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace sf;

namespace {

constexpr Symmetry kNoSym{false, false, false};
constexpr float kRadius = 0.12f;
constexpr float kPlane = 2.0f; // the plane's side
constexpr int kRes = 160;      // quads a side: an edge is 1/10 of the radius

struct ClayMetrics {
    std::string name, scene;
    std::vector<float> z, h;  // the height profile across the stroke, at its middle (z in radii, h in radii)
    float peak = 0.0f;        // the highest point of the profile, in radii
    float w10 = 0.0f, w50 = 0.0f, w90 = 0.0f; // the profile's width at 10 / 50 / 90 % of the peak, in radii
    float edge = 0.0f;        // the edge's width, (w10 - w90) / 2: how far out the wall of the stroke leans, in radii
    float flat = 0.0f;        // the top's flatness: the lowest height inside the middle half of w50, over the peak
    float volume = 0.0f;      // the area under the profile (radii squared)
    float corner = 0.0f;      // one stamp: the height at the stamp's corner (0.8 radii out on both axes) over its height at the
                              // centre (a round tip: 0; a square one: most of it)
    float stampReach = 0.0f;  // one stamp: how far along the x axis it reaches (radii, height over 5 % of its peak)
};

struct Scene {
    std::string name = "plane";
    bool bumpy = false;     // a gentle wave (about a radius long, a quarter radius high) instead of flat ground
    bool shells = false;    // a second sheet a little above the ground: two shells of one Part (the brush sees the upper one)
    bool dyntopo = false;   // Dynamic topology on (the stroke remeshes under the brush)
};

struct Variant {
    std::string name;
    BrushType type = BrushType::Clay;
    const BrushRecipe* recipe = nullptr;
    const BrushAlpha* alpha = nullptr;
    float spacing = 0.1f; // of the radius
};

BrushRecipe recipeNamed(const std::string& name, bool* found = nullptr) {
    BrushRecipe out;
    bool ok = false;
    for (const BrushRecipe& r : builtinBrushRecipes()) {
        if (r.name == name) out = r, ok = true;
    }
    if (found) *found = ok;
    return out;
}

void apply(Document& d, const Variant& v, const DabParams& p) {
    if (v.recipe) d.sculptor.dabRecipe(d.mesh, d.bvh, *v.recipe, p, kNoSym);
    else d.sculptor.dab(d.mesh, d.bvh, v.type, p, kNoSym);
}

DabParams baseDab(const Variant& v) {
    DabParams p;
    p.viewDir = glm::vec3(0, -1, 0);
    p.radius = kRadius;
    p.strength = 0.5f;
    p.alpha = v.alpha;
    p.alphaUp = glm::vec3(1, 0, 0); // (along the stroke: the alpha follows it)
    return p;
}

// The surface's height at (x, z): a ray from above (the topology may have changed under Dynamic topology).
float heightAt(const Document& d, float x, float z) {
    RayHit hit;
    return d.bvh.raycast(d.mesh, glm::vec3(x, 2.0f, z), glm::vec3(0, -1, 0), hit) ? hit.position.y : 0.0f;
}

Document sceneDoc(const Scene& sc) {
    Mesh m = makePlane(kRes, kPlane);
    if (sc.bumpy)
        for (glm::vec3& v : m.positions) v.y = 0.25f * kRadius * std::sin(v.x / (1.3f * kRadius) * 6.2831853f) * std::cos(v.z / (1.7f * kRadius) * 6.2831853f);
    if (sc.shells) {
        Mesh top = makePlane(80, 1.0f);
        const uint32_t base = uint32_t(m.positions.size());
        for (const glm::vec3& v : top.positions) m.positions.push_back(glm::vec3(v.x, v.y + 0.6f * kRadius, v.z));
        for (const glm::uvec3& t : top.triangles) m.triangles.push_back(glm::uvec3(t.x + base, t.y + base, t.z + base));
        m.rebuildTopology();
        m.recomputeAllNormals();
    }
    Document d = makeDoc(std::move(m));
    d.sculptor.dyntopo.enabled = sc.dyntopo;
    return d;
}

ClayMetrics measure(const Variant& v, const Scene& sc) {
    ClayMetrics m;
    m.name = v.name;
    m.scene = sc.name;
    // A stroke along x, 0.8 long, from -0.4: the profile is read at x = 0.
    {
        Document d = sceneDoc(sc);
        std::vector<float> before;
        const float sz = kPlane / kRes;
        for (float z = -2.0f * kRadius; z <= 2.0f * kRadius + 1e-5f; z += sz) before.push_back(heightAt(d, 0.0f, z));
        d.sculptor.beginStroke(d.mesh, v.name);
        const float step = std::max(v.spacing, 0.02f) * kRadius;
        glm::vec3 last(-0.4f, heightAt(d, -0.4f, 0.0f), 0);
        for (float x = -0.4f; x <= 0.4f + 1e-4f; x += step) {
            DabParams p = baseDab(v);
            p.center = glm::vec3(x, heightAt(d, x, 0.0f), 0);
            p.strokeDelta = p.center - last;
            last = p.center;
            apply(d, v, p);
        }
        d.undo.push(d.sculptor.endStroke());
        size_t k = 0;
        for (float z = -2.0f * kRadius; z <= 2.0f * kRadius + 1e-5f; z += sz, ++k) {
            m.z.push_back(z / kRadius);
            m.h.push_back((heightAt(d, 0.0f, z) - before[k]) / kRadius);
        }
    }
    for (float h : m.h) m.peak = std::max(m.peak, h);
    const float dz = (m.z.size() > 1 ? m.z[1] - m.z[0] : 1.0f);
    auto width = [&](float frac) {
        float w = 0.0f;
        for (float h : m.h)
            if (h >= frac * m.peak) w += dz;
        return w;
    };
    if (m.peak > 1e-6f) {
        m.w10 = width(0.1f), m.w50 = width(0.5f), m.w90 = width(0.9f);
        m.edge = 0.5f * (m.w10 - m.w90);
        float low = m.peak;
        for (size_t i = 0; i < m.z.size(); ++i)
            if (std::abs(m.z[i]) <= 0.25f * m.w50) low = std::min(low, m.h[i]);
        m.flat = low / m.peak;
    }
    for (float h : m.h) m.volume += std::max(h, 0.0f) * dz;
    // One stamp.
    {
        Document d = sceneDoc(sc);
        const float c0 = heightAt(d, 0.0f, 0.0f), k0 = heightAt(d, 0.8f * kRadius, 0.8f * kRadius);
        std::vector<float> xs0;
        for (float x = 0.0f; x < 2.0f * kRadius; x += kPlane / kRes) xs0.push_back(heightAt(d, x, 0.0f));
        d.sculptor.beginStroke(d.mesh, v.name);
        DabParams p = baseDab(v);
        p.center = glm::vec3(0, c0, 0);
        apply(d, v, p);
        d.undo.push(d.sculptor.endStroke());
        const float centre = heightAt(d, 0.0f, 0.0f) - c0;
        const float c = heightAt(d, 0.8f * kRadius, 0.8f * kRadius) - k0;
        m.corner = centre > 1e-6f ? c / centre : 0.0f;
        size_t k = 0;
        for (float x = 0.0f; x < 2.0f * kRadius; x += kPlane / kRes, ++k)
            if (heightAt(d, x, 0.0f) - xs0[k] > 0.05f * centre) m.stampReach = x / kRadius;
    }
    return m;
}

std::vector<ClayMetrics> measureAll(const BrushAlpha& square, const Scene& sc) {
    bool ok = false;
    const BrushRecipe slab = recipeNamed("Clay Slab", &ok), strip = recipeNamed("Clay Strip");
    std::vector<ClayMetrics> out;
    out.push_back(measure({"Clay", BrushType::Clay, nullptr, nullptr, 0.1f}, sc));
    out.push_back(measure({"Clay Slab", BrushType::Clay, &slab, nullptr, slab.spacing}, sc));
    out.push_back(measure({"Clay Block", BrushType::ClayBlock, nullptr, nullptr, 0.1f}, sc));
    out.push_back(measure({"Clay Strip", BrushType::Clay, &strip, &square, strip.spacing}, sc));
    return out;
}

void report(const std::vector<ClayMetrics>& all) {
    std::printf("  [%s]\n  %-11s %6s %6s %6s %6s %6s %6s %7s %7s %6s\n", all.empty() ? "" : all[0].scene.c_str(), "brush", "peak", "w10", "w50", "w90", "edge", "flat", "volume", "corner", "reach");
    for (const ClayMetrics& m : all)
        std::printf("  %-11s %6.3f %6.2f %6.2f %6.2f %6.2f %6.2f %7.3f %7.2f %6.2f\n", m.name.c_str(), m.peak, m.w10, m.w50, m.w90, m.edge, m.flat,
                    m.volume, m.corner, m.stampReach);
    if (std::getenv("SF_CLAY_PROFILE_OUT")) { // the numbers as CSV on stdout (CLAYCSV lines; tools/qa/clay_profile.py reads them)
        for (const ClayMetrics& m : all) {
            std::printf("CLAYCSV,%s/%s,%.5f,%.4f,%.4f,%.4f,%.4f,%.4f,%.5f,%.4f,%.4f,", m.scene.c_str(), m.name.c_str(), m.peak, m.w10, m.w50, m.w90, m.edge, m.flat,
                        m.volume, m.corner, m.stampReach);
            for (size_t i = 0; i < m.z.size(); ++i) std::printf("%s%.4f", i ? " " : "", m.z[i]);
            std::printf(",");
            for (size_t i = 0; i < m.h.size(); ++i) std::printf("%s%.5f", i ? " " : "", m.h[i]);
            std::printf("\n");
        }
    }
}

const ClayMetrics& pick(const std::vector<ClayMetrics>& all, const char* name) {
    for (const ClayMetrics& m : all)
        if (m.name == name) return m;
    return all.front();
}

} // namespace

// The four brushes stay apart (numbers measured on 0.16.14 and 0.16.17, which agree: nothing in the Clay kernel or the four
// definitions has changed since 0.13.0). Peaks are heights of one stroke at Intensity 50 in brush radii.
TEST(clay_variants_stay_distinct) {
    BrushAlpha square;
    CHECK(BrushAlpha::builtin("square", square));
    Scene plane, bumpy, dyn, shells;
    bumpy.name = "bumpy", bumpy.bumpy = true;
    dyn.name = "plane+dyntopo", dyn.dyntopo = true;
    shells.name = "shells", shells.shells = true;
    std::vector<ClayMetrics> flat, onShells;
    for (const Scene& sc : {plane, bumpy, dyn, shells}) {
        const std::vector<ClayMetrics> all = measureAll(square, sc);
        report(all);
        for (const ClayMetrics& m : all) CHECK(m.peak > 0.01f); // each builds something, on every ground
        if (sc.name == "plane") flat = all;
        if (sc.name == "shells") onShells = all;
        if (sc.name == "bumpy" || sc.name == "plane+dyntopo") { // the same order on a wave and with Dynamic topology
            CHECK(pick(all, "Clay Slab").peak > 1.3f * pick(all, "Clay").peak);
            CHECK(pick(all, "Clay Block").peak > 2.5f * pick(all, "Clay").peak);
        }
    }
    const ClayMetrics &clay = pick(flat, "Clay"), &slab = pick(flat, "Clay Slab"), &block = pick(flat, "Clay Block"), &strip = pick(flat, "Clay Strip");
    // Clay: the soft default. Slab and Strip lay 1.6 to 1.7 times as much clay in a stroke; Block lays four times as much.
    CHECK(slab.peak > 1.3f * clay.peak);
    CHECK(strip.peak > 1.3f * clay.peak);
    CHECK(block.peak > 2.5f * clay.peak);
    CHECK(block.peak > 1.8f * slab.peak);
    // Block: a square stamp with a flat top: its corner stands up (the others' round tips leave none), the top is as wide as the
    // brush and level.
    CHECK(block.corner > 0.15f);
    CHECK(clay.corner < 0.05f && slab.corner < 0.05f);
    CHECK(block.w90 > 1.5f * clay.w90);
    CHECK(block.flat > 0.97f);
    CHECK(block.edge < 0.6f * clay.edge); // a steeper wall
    // Two shells of one Part (0.16.17: cf676d235): the stroke builds on the sheet the camera sees, as much as on open ground.
    // 0.16.14, before it, measured Clay at 0.021 there (0.171 on open ground): the hidden sheet pulled the plane.
    for (const char* name : {"Clay", "Clay Slab", "Clay Block", "Clay Strip"})
        CHECK(pick(onShells, name).peak > 0.9f * pick(flat, name).peak);
}
