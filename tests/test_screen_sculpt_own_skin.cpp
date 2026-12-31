// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A lay asks one ray a pixel which points another shell covers (ScreenSculptCover). A shell that lies over ITSELF under the cover keeps those points free, as their own
// rays say: whichever way the skin in between faces, however small it is, and also where the stroke never reaches it. So do points under a gap in a torn cover.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptCover.h"
#include "core/Sculpt.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>

using namespace sf;

namespace {

constexpr int kSize = 512;
constexpr float kPi = 3.14159265f;
const glm::vec3 kEye{0.0f, 0.0f, 4.2f};

// A sheet of nu by nv points, a shell of its own.
void sheet(Mesh& m, uint32_t nu, uint32_t nv, const std::function<glm::vec3(float, float)>& at) {
    const uint32_t first = uint32_t(m.positions.size());
    for (uint32_t j = 0; j < nv; ++j)
        for (uint32_t i = 0; i < nu; ++i) m.positions.push_back(at(float(i) / float(nu - 1), float(j) / float(nv - 1)));
    for (uint32_t j = 0; j + 1 < nv; ++j)
        for (uint32_t i = 0; i + 1 < nu; ++i) {
            const uint32_t q = first + j * nu + i;
            m.triangles.push_back({q, q + 1, q + 1 + nu}), m.triangles.push_back({q, q + 1 + nu, q + nu});
        }
}

// A profile (radius, height) turned about the eye's axis: up is the side to the eye where the radius grows along it.
void turned(Mesh& m, const std::vector<glm::vec2>& profile, uint32_t around) {
    std::vector<glm::vec2> fine; // (no step longer than a few pixels)
    for (size_t k = 0; k + 1 < profile.size(); ++k) {
        const int steps = std::max(4, int(glm::distance(profile[k], profile[k + 1]) / 0.012f));
        for (int s = 0; s < steps; ++s) fine.push_back(glm::mix(profile[k], profile[k + 1], float(s) / float(steps)));
    }
    fine.push_back(profile.back());
    sheet(m, uint32_t(fine.size()), around, [&](float u, float v) {
        const glm::vec2 p = fine[size_t(std::lround(u * float(fine.size() - 1)))];
        return glm::vec3(p.x * std::cos(2.0f * kPi * v), p.x * std::sin(2.0f * kPi * v), p.y);
    });
}

// A sheet over it all, one shell. Torn: slits of 0.4 pixels, one every 10.3 pixels, that end short of its rim.
void cover(Mesh& m, bool torn) {
    const float pixel = 2.36f / kSize;
    std::vector<float> across;
    for (float x = -0.85f; x < 0.85f; x += 10.3f * pixel) across.push_back(x), across.push_back(x + 0.4f * pixel);
    const size_t before = m.triangles.size();
    const uint32_t nu = uint32_t(across.size()), nv = 90, first = uint32_t(m.positions.size());
    sheet(m, nu, nv, [&](float u, float v) {
        const float x = across[size_t(std::lround(u * float(nu - 1)))];
        return glm::vec3(x, 1.7f * v - 0.85f, 0.5f + 0.02f * x);
    });
    if (!torn) return;
    size_t kept = before;
    for (size_t t = before; t < m.triangles.size(); ++t) {
        const uint32_t least = std::min({m.triangles[t].x, m.triangles[t].y, m.triangles[t].z}) - first, i = least % nu, j = least / nu;
        if (i % 2 || j < 8 || j >= nv - 9) m.triangles[kept++] = m.triangles[t];
    }
    m.triangles.resize(kept);
}

struct Scene {
    const char* name;
    std::function<void(Mesh&)> skin;
    glm::vec4 asked; // a ball: only the points in it are asked, as a stroke asks only those it reaches
    bool torn = false; // the cover has slits narrower than a pixel
};

const Scene kScenes[] = {
    {"an open sheet curled over itself", [](Mesh& m) {
         sheet(m, 260, 120, [](float u, float v) {
             const float flat = 0.9f, r = 0.14f, along = u * (flat + 1.6f * kPi * r); // flat, then most of a turn upward and back over it
             if (along < flat) return glm::vec3(-0.65f + along, v - 0.5f, -0.3f);
             const float a = (along - flat) / r;
             return glm::vec3(-0.65f + flat + r * std::sin(a), v - 0.5f, -0.3f + r - r * std::cos(a));
         });
     }, {0, 0, 0, 9}},
    {"a spiral ramp, no skin of it faces away", [](Mesh& m) {
         sheet(m, 60, 700, [](float u, float v) {
             const float a = 6.0f * kPi * v, r = 0.12f + 0.45f * u;
             return glm::vec3(r * std::cos(a), r * std::sin(a), -0.4f + 0.36f * v);
         });
     }, {0, 0, 0, 9}},
    {"a wide head on a stem, its underside not asked", [](Mesh& m) {
         turned(m, {{0.001f, 0.1f}, {0.5f, 0.1f}, {0.5f, 0.02f}, {0.1f, 0.02f}, {0.1f, -0.3f}, {0.7f, -0.3f}}, 420);
     }, {0.5f, 0, -0.3f, 0.28f}}, // (the head's rim is farther than that)
    // (The wall below the lip leans in as the eye's rays do, so the lip covers what it hangs over by: less than half a pixel.)
    {"a lip half a pixel wide", [](Mesh& m) {
         turned(m, {{0.1f, -0.3f}, {0.415f, -0.3f}, {0.42f, -0.3f}, {0.4014f, -0.1f}, {0.3994f, -0.1f}, {0.3984f, -0.08f}, {0.46f, -0.08f}, {0.47f, -0.3f}, {0.7f, -0.3f}}, 900);
     }, {0, 0, 0, 9}},
    {"plain skin under a torn cover", [](Mesh& m) { sheet(m, 300, 200, [](float u, float v) { return glm::vec3(1.2f * u - 0.6f, v - 0.5f, -0.3f); }); }, {0, 0, 0, 9}, true},
};

} // namespace

TEST(screen_sculpt_skin_over_itself_under_a_cover_is_as_its_own_rays_say) {
    for (const Scene& scene : kScenes) {
        Mesh m;
        scene.skin(m);
        const size_t skin = m.positions.size();
        cover(m, scene.torn);
        m.recomputeAllNormals();
        BVH tree;
        tree.build(m);
        const std::shared_ptr<const Shells> shells = shellsIn(m);
        CHECK(shells->count == 2);
        SymCopy copy;
        copy.m = glm::mat3(1.0f), copy.m[0][0] = -1.0f;
        for (const float pixels : {60.0f, 240.0f})
            for (const bool ortho : {false, true})
                for (const bool image : {false, true}) {
                    ScreenSculpt::View v;
                    v.view = glm::lookAt(kEye, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
                    v.proj = ortho ? glm::ortho(-1.18f, 1.18f, -1.18f, 1.18f, 0.1f, 10.0f) : glm::perspective(0.55f, 1.0f, 0.1f, 10.0f);
                    v.width = v.height = kSize;
                    if (image) v = viewOfImage(v, copy);
                    const float brush = pixels * 1.18f / (0.5f * kSize);
                    const CoveredShells rays(m, tree, v, nullptr, shells, brush, false), lay(m, tree, v, nullptr, shells, brush);
                    std::vector<uint8_t> at(m.positions.size(), 0), asked(m.positions.size(), 0);
                    lay.layBegins();
                    for (uint32_t i = 0; i < m.positions.size(); ++i) {
                        asked[i] = glm::distance(m.positions[i], glm::vec3(scene.asked)) < scene.asked.w;
                        if (asked[i]) at[i] = lay.atLay(i);
                    }
                    for (const uint32_t i : lay.rest()) at[i] = 1;
                    size_t covered = 0, wrongly = 0, missed = 0;
                    for (uint32_t i = 0; i < m.positions.size(); ++i) {
                        if (!asked[i]) continue;
                        const bool is = rays(i);
                        covered += is, wrongly += at[i] && !is, missed += !at[i] && is;
                    }
                    std::printf("  %-46s %3.0f px%s%s: %zu of %zu covered; told so and free %zu, the other way %zu; freed %zu\n    %s\n", scene.name, double(pixels), ortho ? ", no perspective" : "", image ? ", image" : "",
                                covered, skin, wrongly, missed, lay.freed(), lay.counts().c_str());
                    CHECK(wrongly == 0 && missed == 0);
                    CHECK(covered > 0);
                    CHECK(lay.freed() > 0); // (else the pixels alone would do)
                }
    }
}
