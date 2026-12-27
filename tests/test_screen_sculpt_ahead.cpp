// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stroke's dabs laid beside the mesh while the pen draws (ScreenSculptAhead): wherever the stroke is cut, the same points and the same moves as laid at once, to the bit.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptAhead.h"
#include "core/ScreenSculptWeights.h"
#include "core/Sculpt.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace sf;

namespace {

constexpr int kSize = 512;

// All a rule can ask for: the normal gone along, the stroke's start, a note.
struct Asks final : ScreenSculpt::Rule {
    Asks() { normals = true, remembers = true; }
    glm::vec3 offset(const ScreenSculpt::OnMesh& d, const ScreenSculpt::Point& p) const override {
        const float f = brushFalloff(glm::distance(p.x, d.kernel.center), d.kernel.r, d.kernel.focal);
        p.note += f;
        return (p.normal * (0.02f * d.kernel.r * f) + (p.x - p.from) * (0.01f * f)) / (1.0f + 0.1f * p.note);
    }
};

struct Ball {
    Mesh mesh = makeQuadSphere(160, 2.0f);
    ScreenSculpt::View v;
    std::vector<float> depth = std::vector<float>(size_t(kSize) * kSize, 1.0f);
    Ball() {
        mesh.clearDirty();
        v.view = glm::lookAt(glm::vec3(0.4f, 0.3f, 4.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        v.proj = glm::perspective(2.0f * std::atan(1.3f / 4.0f), 1.0f, 0.1f, 10.0f), v.width = v.height = kSize;
        const glm::mat4 back = glm::inverse(v.proj * v.view);
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                const glm::vec2 ndc((float(x) + 0.5f) / kSize * 2.0f - 1.0f, (float(y) + 0.5f) / kSize * 2.0f - 1.0f);
                const glm::vec4 a = back * glm::vec4(ndc, -1.0f, 1.0f), b = back * glm::vec4(ndc, 1.0f, 1.0f);
                const glm::vec3 o = glm::vec3(a) / a.w, d = glm::normalize(glm::vec3(b) / b.w - o);
                const float od = glm::dot(o, d), q = od * od - glm::dot(o, o) + 1.0f;
                if (q < 0.0f) continue;
                const glm::vec4 c = v.proj * v.view * glm::vec4(o + d * (-od - std::sqrt(q)), 1.0f);
                depth[size_t(y) * kSize + size_t(x)] = c.z / c.w * 0.5f + 0.5f;
            }
    }
};

struct Way {
    const char* name;
    BrushType brush = BrushType::Standard;
    bool invert = false, asks = false, held = false, mirrored = false;
};

void cuts(const Ball& ball, const Way& way) {
    const Mesh& mesh = ball.mesh;
    const SymCopy copy = symmetryCopies(Symmetry{true, false, false}).at(1);
    std::vector<float> weights;
    if (way.held) // a mask's slope, a hidden stripe, a covered one
        for (const glm::vec3& p : mesh.positions) weights.push_back(std::abs(p.y - 0.12f) < 0.02f ? PictureWeights::kNotThere : std::abs(p.y + 0.1f) < 0.02f ? PictureWeights::kCovered : glm::clamp(0.5f + 2.0f * p.y, 0.0f, 1.0f));
    ScreenSculpt pic;
    CHECK(pic.begin(ball.v, ball.depth));
    if (way.mirrored) CHECK(pic.mirror(copy));
    const auto twins = way.mirrored ? ScreenSculpt::twins(mesh, copy) : nullptr;
    pic.ground(mesh, 1, nullptr, way.held ? ScreenSculpt::Weight([&](uint32_t v) { return weights[v]; }) : ScreenSculpt::Weight(), false, {}, nullptr, twins.get());
    ScreenSculpt::Dab d;
    d.radius = 70.0f, d.strength = 0.5f, d.brush = way.brush, d.invert = way.invert;
    if (way.asks) d.rule = std::make_shared<Asks>();
    for (int i = 0; i < 120; ++i) { // to and fro in one place, so points are carried from dab to dab, and slowly on
        const float t = float(i) / 119.0f;
        d.x = kSize * (0.5f + 0.17f * std::sin(9.0f * t)), d.y = kSize * (0.4f + 0.2f * t);
        CHECK(pic.dab(d));
    }
    CHECK(pic.stand());
    ScreenSculpt::Scratch scratch;
    scratch.weights = weights, scratch.twins = twins.get();
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    pic.lay(mesh, scratch, points, moves);
    CHECK(points.size() > 1000);
    const size_t deep = pic.keptDeep();
    float most = 0.0f;
    for (const glm::vec3& m : moves) most = std::max(most, glm::length(m));
    const std::vector<ScreenSculpt::OnMesh> all = pic.onMesh(nullptr, nullptr);
    const auto same = [&](const std::vector<uint32_t>& p, const std::vector<glm::vec3>& m) { return p == points && m == moves; };
    size_t unlike = 0, kept = 0;
    for (const size_t cut : {size_t(1), size_t(7), size_t(64), all.size()}) // so many dabs at a time
        for (const bool rest : {false, true}) { // the last third by lay()
            LayAhead ahead;
            ahead.begin(mesh, scratch, way.mirrored ? &copy : nullptr);
            const size_t until = rest ? all.size() * 2 / 3 : all.size();
            for (size_t k = 0; k < until;) {
                k = std::min(k + cut, until);
                ahead.add({all.begin(), all.begin() + std::ptrdiff_t(k)});
            }
            CHECK(ahead.dabs() == until);
            std::vector<uint32_t> p;
            std::vector<glm::vec3> m;
            if (rest) {
                pic.lay(mesh, scratch, p, m, &ahead);
                CHECK(pic.keptDeep() == deep);
            } else CHECK(ahead.hand(p, m) == 0);
            unlike += !same(p, m), kept = std::max(kept, ahead.bytes());
        }
    std::printf("  %s: %zu points, up to %.3f of the radius; %zu ways of cutting unlike; %.1f MB kept\n", way.name, points.size(), double(most / all[0].kernel.r), unlike, double(kept) * 1e-6);
    CHECK(unlike == 0);
    // (it would show: without the stroke's first dab)
    LayAhead less;
    less.begin(mesh, scratch, way.mirrored ? &copy : nullptr);
    less.add({all.begin() + 1, all.end()});
    std::vector<uint32_t> p;
    std::vector<glm::vec3> m;
    less.hand(p, m);
    CHECK(!same(p, m));
}

} // namespace

TEST(screen_sculpt_laid_ahead_is_laid_at_once) {
    const Ball ball;
    for (const Way& way : {Way{"Standard"}, Way{"Standard carved", BrushType::Standard, true}, Way{"Clay", BrushType::Clay}, Way{"Clay carved", BrushType::Clay, true}, Way{"Crease", BrushType::Crease},
                           Way{"Pinch", BrushType::Pinch}, Way{"Flatten", BrushType::Flatten}, Way{"a rule that asks all", BrushType::Standard, false, true}})
        for (const bool held : {false, true})
            for (const bool mirrored : {false, true}) {
                Way w = way;
                w.held = held, w.mirrored = mirrored;
                const std::string name = std::string(way.name) + (held ? ", held" : "") + (mirrored ? ", mirrored" : "");
                w.name = name.c_str();
                cuts(ball, w);
            }
}
