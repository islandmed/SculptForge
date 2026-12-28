// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture on a Part that was moved, turned, scaled or mirrored: seen through Camera::inSpaceOf, as App::screenFirstHold hands it over, they leave
// what the brush on the mesh leaves there, and the same as on the Part before it was moved.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/Sculpt.h"
#include "render/Camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>

using namespace sf;

namespace {

constexpr int kSize = 400;
constexpr float kPixels = 50.0f; // the brush

struct Placed { // a plane somewhere in the scene, seen a little from the side, always at the same size on the screen
    Mesh mesh = makePlane(300, 2.0f);
    glm::vec3 n = mesh.normals[0], up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), on = n * glm::dot(mesh.positions[0], n);
    Camera scene, here;
    ScreenSculpt::View v;
    std::vector<float> depth;

    Placed(const glm::mat4& place, bool ortho) {
        const float s = glm::length(glm::vec3(place[0]));
        // The same view of the Part wherever it stands: the camera goes with it.
        const glm::mat3 r = glm::mat3(place) / s;
        const glm::vec3 to = glm::normalize(glm::cross(up, n)) * 0.3f + n;
        scene.target = glm::vec3(place * glm::vec4(on, 1.0f)), scene.distance = 3.0f * s, scene.ortho = ortho;
        const glm::mat3 look = glm::mat3(glm::lookAt(glm::normalize(r * to), glm::vec3(0.0f), r * up));
        scene.setOrientation(glm::quat_cast(glm::transpose(look)));
        here = scene.inSpaceOf(place);
        v.view = here.view(), v.proj = here.projection(), v.width = v.height = kSize;
        // The depths as the card has them: of the placed Part, by the scene's own camera.
        depth.assign(size_t(kSize) * kSize, 1.0f);
        const glm::mat4 all = scene.projection() * scene.view(), back = glm::inverse(place);
        const glm::vec3 wn = glm::normalize(glm::transpose(glm::mat3(back)) * n), won = glm::vec3(place * glm::vec4(on, 1.0f));
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                glm::vec3 o, d;
                scene.screenRay(float(x) + 0.5f, float(kSize) - float(y) - 0.5f, float(kSize), float(kSize), o, d);
                const glm::vec3 hit = o + d * (glm::dot(won - o, wn) / glm::dot(d, wn)), in = glm::vec3(back * glm::vec4(hit, 1.0f)) - on;
                if (std::max({std::abs(in.x), std::abs(in.y), std::abs(in.z)}) > 0.99f) continue;
                const glm::vec4 c = all * glm::vec4(hit, 1.0f);
                depth[size_t(y) * kSize + size_t(x)] = c.z / c.w * 0.5f + 0.5f;
            }
    }
    glm::vec3 at(int i) const { return on + up * (-0.4f + 0.05f * float(i)); }
    static constexpr int kDabs = 17;

    Mesh onPicture(BrushType brush) const {
        ScreenSculpt pic;
        CHECK(pic.begin(v, depth));
        pic.ground(mesh, 1);
        for (int i = 0; i < kDabs; ++i) {
            const glm::vec4 c = v.proj * v.view * glm::vec4(at(i), 1.0f);
            ScreenSculpt::Dab d;
            d.x = (c.x / c.w * 0.5f + 0.5f) * kSize, d.y = (c.y / c.w * 0.5f + 0.5f) * kSize, d.radius = kPixels, d.brush = brush;
            CHECK(pic.dab(d));
        }
        ScreenSculpt::Scratch scratch;
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(mesh, scratch, points, moves);
        CHECK(pic.beyond() == 0 && !points.empty());
        Mesh m = mesh;
        for (size_t i = 0; i < points.size(); ++i) m.positions[points[i]] += moves[i];
        return m;
    }
    Mesh onMesh(BrushType brush) const { // as App::dabAt has it
        Mesh m = mesh;
        BVH bvh;
        bvh.build(m);
        Sculptor sc;
        CHECK(sc.beginStroke(m, "Sculpt"));
        for (int i = 0; i < kDabs; ++i) {
            const glm::vec4 c = v.proj * v.view * glm::vec4(at(i), 1.0f);
            glm::vec3 o, d;
            here.screenRay((c.x / c.w * 0.5f + 0.5f) * kSize, (0.5f - c.y / c.w * 0.5f) * kSize, float(kSize), float(kSize), o, d);
            RayHit hit;
            CHECK(bvh.raycast(m, o, d, hit));
            DabParams p;
            p.center = hit.position, p.viewDir = d, p.radius = kPixels * here.worldPerPixel(hit.position, float(kSize)), p.strength = 0.5f;
            sc.dab(m, bvh, brush, p, Symmetry{false, false, false});
        }
        sc.endStroke();
        return m;
    }
    float height(const Mesh& m) const {
        float most = 0.0f;
        for (size_t i = 0; i < m.positions.size(); ++i) most = std::max(most, glm::distance(m.positions[i], mesh.positions[i]));
        return most;
    }
};

float apart(const Mesh& a, const Mesh& b) {
    float most = 0.0f;
    for (size_t i = 0; i < a.positions.size(); ++i) most = std::max(most, glm::distance(a.positions[i], b.positions[i]));
    return most;
}

} // namespace

TEST(screen_sculpt_on_a_placed_part_is_the_brush_on_the_mesh) {
    const glm::mat4 one(1.0f);
    const glm::mat4 turned = glm::rotate(glm::translate(one, glm::vec3(3.0f, -1.0f, 0.5f)), 1.1f, glm::normalize(glm::vec3(0.3f, 1.0f, -0.5f)));
    const struct {
        const char* name;
        glm::mat4 place;
    } places[] = {{"as made", one},
                  {"moved and turned", turned},
                  {"scaled by 0.02", glm::scale(turned, glm::vec3(0.02f))},
                  {"scaled by 40", glm::scale(turned, glm::vec3(40.0f))},
                  {"mirrored, scaled by 1.7", glm::scale(turned, glm::vec3(-1.7f, 1.7f, 1.7f))}};
    for (const bool ortho : {false, true})
        for (const BrushType brush : {BrushType::Standard, BrushType::Clay}) {
            Mesh first;
            for (const auto& p : places) {
                const Placed s(p.place, ortho);
                const Mesh got = s.onPicture(brush), want = s.onMesh(brush);
                if (first.positions.empty()) first = got;
                const float high = s.height(want);
                std::printf("  %s, %s, %s: %.4f high, on the mesh %.4f, apart %.4f, from the Part as made %.4f (of the height)\n", ortho ? "ortho" : "perspective",
                            brush == BrushType::Clay ? "Clay" : "Standard", p.name, double(s.height(got)), double(high), double(apart(got, want) / high), double(apart(got, first) / high));
                CHECK(high > 0.001f);
                CHECK(apart(got, want) < 0.05f * high);
                CHECK(apart(got, first) < 0.01f * high);
            }
        }
}
