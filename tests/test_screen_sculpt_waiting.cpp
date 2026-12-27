// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture that wait for the mesh (core/ScreenSculptWait.cpp): what a turned view moves the mesh's points by until they are
// laid is what laying them does, on the side the picture never showed too. Anything else is a jump, or a hole, when the mesh arrives.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

constexpr int kWide = 640, kHigh = 512;

void waitingIsLaying(bool ortho, float focal, bool border) {
    Mesh m = makeQuadSphere(260, 2.0f);
    ScreenSculpt::View v;
    v.view = glm::lookAt(glm::vec3(0.4f, 0.3f, 4.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    const float half = border ? 0.8f : 1.3f, aspect = float(kWide) / float(kHigh); // (border: the ball is cut off by the picture's edge)
    v.proj = ortho ? glm::ortho(-half * aspect, half * aspect, -half, half, 0.1f, 10.0f) : glm::perspective(2.0f * std::atan(half / 4.0f), aspect, 0.1f, 10.0f);
    v.width = kWide, v.height = kHigh;
    const float radius = glm::length(m.positions[0]);
    std::vector<float> depth(size_t(kWide) * kHigh, 1.0f);
    const glm::mat4 back = glm::inverse(v.proj * v.view);
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            const glm::vec2 ndc((float(x) + 0.5f) / kWide * 2.0f - 1.0f, (float(y) + 0.5f) / kHigh * 2.0f - 1.0f);
            const glm::vec4 a = back * glm::vec4(ndc, -1.0f, 1.0f), b = back * glm::vec4(ndc, 1.0f, 1.0f);
            const glm::vec3 o = glm::vec3(a) / a.w, d = glm::normalize(glm::vec3(b) / b.w - o);
            const float od = glm::dot(o, d), q = od * od - glm::dot(o, o) + radius * radius;
            if (q < 0.0f) continue;
            const glm::vec4 c = v.proj * v.view * glm::vec4(o + d * (-od - std::sqrt(q)), 1.0f);
            depth[size_t(y) * kWide + size_t(x)] = c.z / c.w * 0.5f + 0.5f;
        }
    // Three strokes on across the ball's rim, where what turns into view was never seen (off the ball a dab takes the nearest place it shows).
    std::vector<ScreenSculpt> pics(3);
    for (size_t k = 0; k < pics.size(); ++k) {
        const float r = 70.0f - 15.0f * float(k);
        if (k == 0) CHECK(pics[0].begin(v, depth, r));
        else pics[k].beginOn(pics[k - 1], r);
        for (int i = 0; i <= 90; ++i) {
            const float t = float(i) / 90.0f;
            ScreenSculpt::Dab d;
            d.x = kWide * (0.35f + 0.55f * t), d.y = kHigh * (0.35f + 0.12f * float(k) + 0.1f * t), d.radius = r, d.strength = 0.5f, d.focal = focal, d.share = 0.35f;
            pics[k].dab(d);
        }
    }
    const std::vector<const ScreenSculpt*> all{&pics[0], &pics[1], &pics[2]};
    const ScreenSculpt::Waiting three = ScreenSculpt::waiting(all), last = ScreenSculpt::waiting(std::span(all).subspan(1));
    CHECK(!three.data.empty() && ScreenSculpt::waiting({}).data.empty());
    const std::vector<glm::vec3> was = m.positions, wasNormal = m.normals;
    std::vector<glm::vec3> between, betweenNormal;
    BVH bvh;
    bvh.build(m);
    Sculptor sc;
    ScreenSculpt::Scratch scratch;
    for (size_t k = 0; k < pics.size(); ++k) {
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pics[k].lay(m, scratch, points, moves);
        CHECK(sc.beginStroke(m, "Sculpt"));
        sc.moveVertices(m, bvh, points, moves);
        sc.endStroke();
        if (k == 0) between = m.positions, betweenNormal = m.normals;
    }
    const float px = v.proj[1][1] * 0.5f * kHigh / (ortho ? 1.0f : 3.0f); // pixels per unit, about
    const glm::vec3 eye(glm::inverse(v.view)[3]);
    const auto compare = [&](const ScreenSculpt::Waiting& w, const std::vector<glm::vec3>& from, const std::vector<glm::vec3>& normals, const char* what) {
        float worst = 0.0f, top = 0.0f, hidden = 0.0f;
        double tilt = 0.0, tiltBefore = 0.0;
        size_t count = 0;
        for (size_t i = 0; i < from.size(); ++i) {
            glm::vec3 p = from[i], n = normals[i];
            ScreenSculpt::waitedMove(w, p, n);
            const float way = glm::distance(m.positions[i], from[i]) * px;
            worst = std::max(worst, glm::distance(p, m.positions[i]) * px), top = std::max(top, way);
            if (way > 1.0f) {
                if (!ortho && glm::dot(normals[i], eye - from[i]) < 0.0f) hidden = std::max(hidden, way);
                tilt += double(glm::length(n - m.normals[i])), tiltBefore += double(glm::length(normals[i] - m.normals[i])), ++count;
            }
        }
        tilt /= double(std::max<size_t>(count, 1)), tiltBefore /= double(std::max<size_t>(count, 1));
        std::printf("  %s%s, focal %.1f, %s: up to %.1f px (out of sight %.1f), at most %.4f px from the mesh, normals %.4f off (unmoved %.4f), %zu KB\n", ortho ? "flat view" : "perspective",
                    border ? ", at the border" : "", double(focal), what, double(top), double(hidden), double(worst), tilt, tiltBefore, w.data.size() / 64);
        CHECK(top > 8.0f);
        CHECK(ortho || border || hidden > 2.0f); // (at the border the rim is outside the picture)
        CHECK(worst < 0.05f);
        CHECK(tilt < 0.1 * tiltBefore + 0.004);
    };
    compare(three, was, wasNormal, "three strokes");
    compare(last, between, betweenNormal, "the last two"); // (the first is on the mesh already)
}

} // namespace

TEST(screen_sculpt_waiting_strokes_move_the_mesh_as_laying_them) {
    waitingIsLaying(false, 0.0f, false);
    waitingIsLaying(true, 0.0f, false);
    waitingIsLaying(false, 0.4f, false);
    waitingIsLaying(false, 0.0f, true);
}
