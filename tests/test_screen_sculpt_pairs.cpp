// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mirrored strokes on a Part away from the origin, or turned: the image is rounded there, and the points keep their twins all the same. Beside it each time what
// it would be without (each point reckoned by itself, a pair only at each other's image both ways), so that it shows.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptAhead.h"
#include "core/Symmetry.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <span>
#include <vector>

using namespace sf;

namespace {

constexpr int kSize = 384;
using Twins = ScreenSculpt::Twins;

struct Place {
    const char* name;
    glm::vec3 pivot;
    float turned = 0.0f; // degrees
    bool local = true;
};

// A ball round the pivot, alike on both sides as far as numbers go, and the view turned and moved along with it.
struct Model {
    Mesh mesh = makeQuadSphere(96, 2.0f);
    SymCopy copy;
    ScreenSculpt::View v;
    std::vector<float> depth = std::vector<float>(size_t(kSize) * kSize, 1.0f);
    explicit Model(const Place& at) {
        const glm::dmat4 turn = glm::rotate(glm::dmat4(1.0), glm::radians(double(at.turned)), glm::normalize(glm::dvec3(0.3, 1.0, 0.5)));
        Symmetry sym{true, false, false};
        sym.local = at.local, sym.pivot = at.pivot, sym.frame = glm::mat3(turn);
        copy = symmetryCopies(sym).at(1);
        for (glm::vec3& p : mesh.positions) p = glm::vec3(glm::dvec3(turn * glm::dvec4(glm::dvec3(p), 0.0)) + glm::dvec3(at.pivot));
        mesh.recomputeAllNormals();
        mesh.clearDirty();
        const glm::dmat4 there = glm::translate(glm::dmat4(1.0), glm::dvec3(at.pivot)) * turn;
        const glm::mat4 view = glm::lookAt(glm::vec3(0.4f, 0.3f, 4.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        v.proj = glm::perspective(2.0f * std::atan(1.3f / 4.0f), 1.0f, 0.1f, 10.0f), v.width = v.height = kSize;
        const glm::mat4 back = glm::inverse(v.proj * view);
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                const glm::vec2 ndc((float(x) + 0.5f) / kSize * 2.0f - 1.0f, (float(y) + 0.5f) / kSize * 2.0f - 1.0f);
                const glm::vec4 a = back * glm::vec4(ndc, -1.0f, 1.0f), b = back * glm::vec4(ndc, 1.0f, 1.0f);
                const glm::vec3 o = glm::vec3(a) / a.w, d = glm::normalize(glm::vec3(b) / b.w - o);
                const float od = glm::dot(o, d), q = od * od - glm::dot(o, o) + 1.0f;
                if (q < 0.0f) continue;
                const glm::vec4 c = v.proj * view * glm::vec4(o + d * (-od - std::sqrt(q)), 1.0f);
                depth[size_t(y) * kSize + size_t(x)] = c.z / c.w * 0.5f + 0.5f;
            }
        v.view = glm::mat4(glm::dmat4(view) * glm::inverse(there));
    }
};

float off(const glm::vec3& a, const glm::vec3& b) { return std::max({std::abs(a.x - b.x), std::abs(a.y - b.y), std::abs(a.z - b.z)}); }

struct Count {
    size_t twins = 0, plane = 0, strict = 0, written = 0; // points with a twin by the list; on the plane; with one if it had to be to the bit both ways; and one way
    float aside = 0.0f; // the farthest a point of the plane is off it, in last bits
};
Count count(const Mesh& m, const Twins& list, const SymCopy& copy) {
    Count c;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 &p = m.positions[v], q = copy.point(p);
        if (const uint32_t t = list.at(m, v); t != v) {
            CHECK(list.at(m, t) == v);
            const bool there = m.positions[t] == q, back = copy.point(m.positions[t]) == p;
            ++c.twins, c.strict += there && back, c.written += there || back;
        } else if (off(p, q) <= 4.0f * Twins::within(p, q, copy.pivot)) ++c.plane, c.aside = std::max(c.aside, off(p, q) / Twins::within(p, q, copy.pivot) * Twins::kBits);
    }
    return c;
}

struct Pen {
    BrushType brush;
    bool carves;
    float x; // pixels beside the middle: 0 across the plane
};

// One stroke. -> the moves, laid whole; `alone`: each point by itself, as it was before twins were written.
void stroke(const Model& part, const Mesh& m, const Twins& list, const Pen& pen, int number, std::vector<uint32_t>& points, std::vector<glm::vec3>& moves, std::vector<uint32_t>& alonePoints,
            std::vector<glm::vec3>& alone, std::span<const float> weights = {}) {
    ScreenSculpt pic;
    CHECK(pic.begin(part.v, part.depth));
    CHECK(pic.mirror(part.copy));
    pic.ground(m, 1, nullptr, weights.empty() ? ScreenSculpt::Weight() : ScreenSculpt::Weight([=](uint32_t v) { return weights[v]; }), false, {}, nullptr, &list);
    ScreenSculpt::Dab d;
    d.radius = 40.0f, d.strength = 0.25f, d.brush = pen.brush, d.invert = pen.carves;
    for (int i = 0; i < 16; ++i) {
        const float t = float(i) / 15.0f;
        d.x = kSize * 0.5f + pen.x + 12.0f * std::sin(5.0f * t + float(number)), d.y = kSize * (0.35f + 0.25f * t);
        CHECK(pic.dab(d));
    }
    CHECK(pic.stand());
    ScreenSculpt::Scratch scratch;
    scratch.twins = &list, scratch.weights = weights;
    pic.lay(m, scratch, points, moves);
    CHECK(points.size() > 300 && !pic.needsTwins());
    // Laid ahead, however it is cut: the same, to the bit.
    const std::vector<ScreenSculpt::OnMesh> all = pic.onMesh(nullptr, nullptr);
    for (const size_t cut : {size_t(1), size_t(5), all.size()}) {
        LayAhead ahead;
        ahead.begin(m, scratch, &part.copy);
        for (size_t k = 0; k < all.size();) k = std::min(k + cut, all.size()), ahead.add({all.begin(), all.begin() + std::ptrdiff_t(k)});
        std::vector<uint32_t> p;
        std::vector<glm::vec3> by;
        const size_t bytes = ahead.bytes();
        pic.lay(m, scratch, p, by, &ahead);
        CHECK(p == points && by == moves && ahead.bytes() == bytes);
        if (cut == 1) ahead.hand(alonePoints, alone);
    }
}

void add(Mesh& m, const std::vector<uint32_t>& points, const std::vector<glm::vec3>& moves) {
    for (size_t i = 0; i < points.size(); ++i) m.positions[points[i]] += moves[i], m.markDirty(points[i]);
    m.recomputeAllNormals();
    m.clearDirty();
}

} // namespace

TEST(screen_sculpt_mirrored_points_keep_their_twins_away_from_the_origin) {
    const Place places[] = {{"at the origin", {0.0f, 0.0f, 0.0f}, 0.0f, false}, {"at the origin, local", {0.0f, 0.0f, 0.0f}}, {".25 off", {0.25f, 0.0f, 0.0f}}, {".37 off", {0.37f, 0.21f, -0.11f}},
                            {"1.7 off", {1.7f, -0.6f, 0.9f}}, {"37.5 off", {37.5f, 3.1f, -8.3f}}, {"turned, at the origin", {0.0f, 0.0f, 0.0f}, 30.0f}, {"turned, .37 off", {0.37f, 0.21f, -0.11f}, 30.0f}};
    const Pen pens[] = {{BrushType::Standard, false, 0.0f}, {BrushType::Clay, false, 20.0f}, {BrushType::Standard, true, 60.0f}, {BrushType::Clay, true, 0.0f}};
    size_t lost = 0; // without the cure
    for (const Place& at : places) {
        const Model part(at);
        const auto list = ScreenSculpt::twins(part.mesh, part.copy);
        const Count before = count(part.mesh, *list, part.copy);
        const size_t all = part.mesh.vertexCount();
        CHECK(before.twins + before.plane == all); // (each found, a few last bits off or not)
        for (const Pen& pen : pens) {
            Mesh m = part.mesh, without = part.mesh;
            Count one, ten, bare;
            float most = 0.0f, uneven = 0.0f;
            size_t followed = 0, besides = 0;
            for (int n = 1; n <= 10; ++n) {
                std::vector<uint32_t> points, alonePoints, other, otherPoints;
                std::vector<glm::vec3> moves, alone, by, otherBy;
                stroke(part, m, *list, pen, n, points, moves, alonePoints, alone);
                // Of two twins one goes just where it goes by itself; the other as far from that as the two were uneven by themselves, and no farther.
                std::vector<glm::vec3> where(all, glm::vec3(0.0f)), self = where;
                for (size_t i = 0; i < alonePoints.size(); ++i) self[alonePoints[i]] = alone[i];
                for (size_t i = 0; i < points.size(); ++i) where[points[i]] = moves[i];
                for (size_t i = 0; i < alonePoints.size(); ++i) where[alonePoints[i]] -= alone[i];
                for (uint32_t v = 0; v < all; ++v) most = std::max(most, off(where[v], glm::vec3(0.0f)) / Twins::within(m.positions[v], m.positions[v], part.copy.pivot) * Twins::kBits);
                size_t wrong = 0;
                const auto bits = [&](uint32_t v) { return Twins::within(m.positions[v], m.positions[v], part.copy.pivot) / Twins::kBits; };
                for (uint32_t v = 0; v < all; ++v) {
                    const uint32_t t = list->at(m, v);
                    if (t < v) continue;
                    const float a = off(where[v], glm::vec3(0.0f)), b = off(where[t], glm::vec3(0.0f)); // (from where each goes by itself)
                    if (t == v) { wrong += a > 48.0f * bits(v); continue; }
                    const float apart = off(part.copy.point(m.positions[v] + self[v]), m.positions[t] + self[t]);
                    wrong += std::min(a, b) != 0.0f || std::max(a, b) > 2.0f * apart + 48.0f * bits(v);
                    followed += std::max(a, b) != 0.0f, uneven = std::max(uneven, apart / bits(v));
                }
                CHECK(wrong == 0);
                if (list->exact) CHECK(points == alonePoints && moves == alone); // (as it always was, to the bit)
                add(m, points, moves);
                const Count now = count(m, *list, part.copy);
                if (n == 1) one = now;
                ten = now;
                CHECK(now.twins == before.twins && now.plane == before.plane && now.aside <= before.aside + 2.0f);
                for (uint32_t v : points)
                    if (const uint32_t t = list->at(m, v); t != v && m.positions[t] != part.copy.point(m.positions[v]) && m.positions[v] != part.copy.point(m.positions[t])) {
                        ++besides; // (a coordinate that passed 0: Pairs.h, onto())
                        CHECK(std::min(off(m.positions[t], part.copy.point(m.positions[v])), off(m.positions[v], part.copy.point(m.positions[t]))) <= bits(v));
                    }
                // The same strokes with every point by itself.
                stroke(part, without, *list, pen, n, otherPoints, otherBy, other, by);
                add(without, other, by);
            }
            bare = count(without, *list, part.copy);
            if (!list->exact) lost += before.twins - bare.strict;
            std::printf("  %-22s %s %s %2.0f px beside: twins %zu, after 1 stroke %zu, after 10 %zu of %zu | without: to the bit %zu before, %zu after 10 | followed the other: %zu, up to %.0f last bits, the two by themselves up to %.0f apart | a last bit beside the image: %zu | plane: %zu, up to %.1f last bits off, %.1f before\n", at.name,
                        pen.brush == BrushType::Clay ? "Clay    " : "Standard", pen.carves ? "in " : "out", double(pen.x), before.twins, one.twins, ten.twins, all, before.strict, bare.strict, followed, double(most), double(uneven), besides, ten.plane, double(ten.aside), double(before.aside));
            CHECK(most <= 64.0f && (!list->exact || most == 0.0f)); // (each side leaning on its own normals: up to 631)
            CHECK(besides <= 100 && (!list->exact || besides == 0));
        }
        // A twin held otherwise, or none: every point is reckoned, and as it is by itself.
        std::vector<float> weights(all, 1.0f);
        const glm::vec3 up = glm::vec3(part.v.view[0][1], part.v.view[1][1], part.v.view[2][1]);
        size_t held = 0;
        for (uint32_t v = 0; v < all; ++v)
            if (const uint32_t t = list->at(part.mesh, v); t > v && glm::dot(part.mesh.positions[v] - at.pivot, up) > 0.0f) weights[v] = 0.0f, ++held;
        std::vector<uint32_t> points, alonePoints;
        std::vector<glm::vec3> moves, alone;
        stroke(part, part.mesh, *list, pens[0], 1, points, moves, alonePoints, alone, weights);
        std::vector<glm::vec3> where(all, glm::vec3(0.0f)), by = where;
        for (size_t i = 0; i < points.size(); ++i) where[points[i]] = moves[i];
        for (size_t i = 0; i < alonePoints.size(); ++i) by[alonePoints[i]] = alone[i];
        size_t moved = 0;
        for (uint32_t v = 0; v < all; ++v)
            if (const uint32_t t = list->at(part.mesh, v); weights[v] != weights[t]) {
                CHECK(where[v] == by[v]);
                moved += by[v] != glm::vec3(0.0f);
            }
        CHECK(held > 100 && moved > 50);
    }
    CHECK(lost > 1000); // (it would show)
}

// Two points a hair apart are two points: neither may have the other's twin.
TEST(screen_sculpt_twins_a_hair_apart_are_nobodys) {
    const Place at{"", {0.37f, 0.21f, -0.11f}};
    Model part(at);
    Mesh& m = part.mesh;
    const auto list = ScreenSculpt::twins(m, part.copy);
    uint32_t v = 0;
    while (list->at(m, v) == v || std::abs(m.positions[v].x - at.pivot.x) < 0.3f) ++v;
    const uint32_t t = list->at(m, v);
    // Another point of a triangle beside v, a few last bits away; and one at the very same place.
    for (const float hair : {3.0e-7f, 0.0f}) {
        Mesh more = m;
        const uint32_t w = uint32_t(more.vertexCount());
        more.positions.push_back(m.positions[v] + glm::vec3(0.0f, hair, 0.0f));
        more.positions.push_back({5.0f, 5.0f, 5.0f}), more.positions.push_back({5.0f, 6.0f, 5.0f});
        more.triangles.push_back({w, w + 1, w + 2});
        more.rebuildTopology();
        more.recomputeAllNormals();
        more.clearDirty();
        const auto anew = ScreenSculpt::twins(more, part.copy);
        if (hair > 0.0f) CHECK(more.positions[w] != more.positions[v] && anew->at(more, v) == v && anew->at(more, w) == w && anew->at(more, t) == t);
        else CHECK(anew->at(more, v) == t && anew->at(more, t) == v && anew->at(more, w) == w); // (several at one place: the first with the first)
        size_t others = 0;
        for (uint32_t i = 0; i < w; ++i) others += i != v && i != t && anew->at(more, i) != list->at(m, i);
        CHECK(others == 0);
    }
    // Where the edges are as short as that, a last bit is a way off: only what is there to the bit counts.
    Mesh tiny = m;
    for (glm::vec3& p : tiny.positions) p = at.pivot + (p - at.pivot) * 2.0e-4f;
    tiny.recomputeAllNormals();
    tiny.clearDirty();
    const auto few = ScreenSculpt::twins(tiny, part.copy);
    for (uint32_t i = 0; i < tiny.vertexCount(); ++i)
        if (const uint32_t o = few->at(tiny, i); o != i) CHECK(tiny.positions[o] == part.copy.point(tiny.positions[i]) || tiny.positions[i] == part.copy.point(tiny.positions[o]));
}
