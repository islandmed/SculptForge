// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// How often does the app's own search (BVH::raycast, floats) pass a surface the ray must meet? Two faces side by side are each asked for themselves; near
// their shared edge both can say no. The judge: the same test in doubles on the same corners, eye and direction, over every triangle near the ray (and, for
// some rays, over every triangle there is). Neighbours count: a ray slips only where no face near the judge's first hit is met. Measures; cures nothing.
#include "TestHarness.h"

#include "core/BVH.h"
#include "core/Benchmark.h"
#include "core/Mesh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <chrono>
#include <random>
#include <utility>
#include <vector>

using namespace sf;

namespace {

// BVH.cpp's rayTriangle, in the type T.
template <class T>
bool meets(const glm::vec3& of, const glm::vec3& df, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, double& t) {
    using V = glm::vec<3, T>;
    const V o(of), d(df), A(a), e1 = V(b) - A, e2 = V(c) - A, p = glm::cross(d, e2);
    const T det = glm::dot(e1, p);
    if (std::abs(det) < T(1e-12)) return false;
    const T inv = T(1) / det;
    const V s = o - A;
    const T u = glm::dot(s, p) * inv;
    if (u < T(0) || u > T(1)) return false;
    const V q = glm::cross(s, e1);
    const T v = glm::dot(d, q) * inv;
    if (v < T(0) || u + v > T(1)) return false;
    t = double(glm::dot(e2, q) * inv);
    return t > 0.0;
}

struct Hit {
    double t = 0.0, facing = 0.0; // (facing: face normal . ray, in doubles)
    uint32_t triangle = ~0u;
};

double facingOf(const Mesh& m, uint32_t i, const glm::vec3& dir) {
    const glm::uvec3& t = m.triangles[i];
    const glm::dvec3 a(m.positions[t.x]), n = glm::cross(glm::dvec3(m.positions[t.y]) - a, glm::dvec3(m.positions[t.z]) - a);
    const double len = glm::length(n);
    return len > 0.0 ? glm::dot(n / len, glm::normalize(glm::dvec3(dir))) : 0.0;
}

template <class T, class List>
std::vector<Hit> all(const Mesh& m, const List& list, const glm::vec3& eye, const glm::vec3& dir) {
    std::vector<Hit> hits;
    for (const uint32_t i : list) {
        const glm::uvec3& t = m.triangles[i];
        double at;
        if (meets<T>(eye, dir, m.positions[t.x], m.positions[t.y], m.positions[t.z], at)) hits.push_back({at, facingOf(m, i, dir), i});
    }
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.t != b.t ? a.t < b.t : a.triangle < b.triangle; });
    return hits;
}

// The app's pick (App.cpp): what looks away from the eye is looked through. Negative: nothing.
double pickFront(const BVH& tree, const Mesh& m, const glm::vec3& eye, const glm::vec3& dir) {
    RayHit hit;
    if (!tree.raycast(m, eye, dir, hit)) return -1.0;
    for (int i = 0; i < 16 && glm::dot(hit.normal, dir) > 0.0f; ++i) {
        const glm::vec3 d = glm::normalize(dir), o = hit.position + d * std::max(1e-6f, 1e-5f * glm::distance(eye, hit.position));
        if (!tree.raycast(m, o, dir, hit)) return -1.0;
    }
    return glm::dot(hit.normal, dir) <= 0.0f ? double(glm::distance(eye, hit.position)) : -1.0;
}

constexpr std::array<double, 5> kBins = {0.004, 0.02, 0.1, 0.3, 1.01}; // (abs(normal . ray) under)

struct Bin {
    size_t rays = 0, slips = 0, none = 0, back = 0, box = 0, away = 0, early = 0;
};

struct Case {
    const char* what;
    double distance; // (in units of the model's half height)
    bool edges;      // (rays through a shared edge, 0.1 to 5 degrees off its faces; else rays all over the view)
    int rays;
};

} // namespace

TEST(nightly_measure_rays_that_slip_between_two_faces) {
    std::vector<size_t> sizes = {1'000'000, 4'000'000};
    if (const char* big = std::getenv("SLIP_TRIANGLES")) sizes = {size_t(std::atoll(big))};
    for (const size_t size : sizes)
        for (const float scale : {1.0f, 800.0f, 0.01f}) { // (a scan in millimetres; a tiny import)
            if (scale == 0.01f && size > 1'000'000) continue;
            Mesh m;
            {
                Mesh from = makeBenchHead(size);
                m.positions = std::move(from.positions), m.triangles = std::move(from.triangles);
            }
            for (glm::vec3& p : m.positions) p *= scale;
            m.rebuildTopology();
            BVH tree;
            tree.build(m);
            AABB box;
            for (const glm::vec3& p : m.positions) box.expand(p);
            const glm::vec3 middle = 0.5f * (box.min + box.max), half = 0.5f * (box.max - box.min);
            double edge = 0.0;
            for (size_t i = 0; i < 1000; ++i) {
                const glm::uvec3& t = m.triangles[i * (m.triangles.size() / 1000)];
                edge += double(glm::distance(m.positions[t.x], m.positions[t.y])) / 1000.0;
            }
            std::printf("SLIP %zu triangles, half height %.4g, mean edge %.4g\n", m.triangles.size(), double(half.y), edge);
            const std::vector<float> pad(tree.nodeCount(), 0.0f);
            std::vector<uint32_t> near, every(m.triangles.size());
            for (size_t i = 0; i < every.size(); ++i) every[i] = uint32_t(i);
            for (const Case& c : {Case{"all over the view, normal zoom", 4.0, false, 200000}, Case{"all over the view, close", 1.6, false, 200000}, Case{"along shared edges, normal zoom", 4.0, true, 100000},
                                  Case{"along shared edges, close", 1.6, true, 100000}}) {
                std::mt19937 dice(11);
                std::uniform_real_distribution<float> unit(0.0f, 1.0f);
                const float distance = float(c.distance) * half.y;
                std::array<Bin, kBins.size()> bins;
                size_t outside = 0, treeOff = 0, asked = 0;
                for (int r = 0; r < c.rays; ++r) {
                    glm::vec3 eye, at;
                    if (c.edges) {
                        const uint32_t tri = uint32_t(unit(dice) * float(m.triangles.size() - 1));
                        const glm::uvec3 t = m.triangles[tri];
                        const glm::vec3 a = m.positions[t.x], b = m.positions[t.y], n = glm::normalize(glm::cross(b - a, m.positions[t.z] - a));
                        const float turn = unit(dice) < 0.5f ? 0.0f : 6.2831853f * unit(dice), slope = glm::radians(0.1f * std::pow(50.0f, unit(dice))); // (half of them run along the edge itself)
                        const glm::vec3 e = glm::normalize(b - a), side = glm::cross(n, e), along = e * std::cos(turn) + side * std::sin(turn);
                        at = a + (b - a) * unit(dice);
                        eye = at - (along * std::cos(slope) - n * std::sin(slope)) * distance;
                    } else {
                        const float yaw = 6.2831853f * unit(dice), tangent = std::tan(glm::radians(17.5f));
                        const glm::vec3 forward(std::sin(yaw), 0.0f, std::cos(yaw)), right(forward.z, 0.0f, -forward.x);
                        eye = middle - forward * distance;
                        at = eye + forward + right * (tangent * 1.6f * (2.0f * unit(dice) - 1.0f)) + glm::vec3(0.0f, tangent * (2.0f * unit(dice) - 1.0f), 0.0f);
                    }
                    const glm::vec3 dir = glm::normalize(at - eye);
                    tree.rayTrianglesPadded(m, eye, dir, pad, 2e-5f * (distance + glm::length(eye)), near);
                    const std::vector<Hit> judge = all<double>(m, near, eye, dir);
                    if (r % (c.rays / 25) == 0) { // (the judge itself, over every triangle)
                        const std::vector<Hit> whole = all<double>(m, every, eye, dir);
                        ++asked, treeOff += whole.size() != judge.size() || (!whole.empty() && whole.front().triangle != judge.front().triangle);
                    }
                    if (judge.empty()) {
                        ++outside;
                        continue;
                    }
                    const Hit& first = judge.front();
                    Bin& bin = bins[size_t(std::find_if(kBins.begin(), kBins.end(), [&](double b) { return std::abs(first.facing) < b; }) - kBins.begin())];
                    ++bin.rays;
                    RayHit hit;
                    const bool met = tree.raycast(m, eye, dir, hit);
                    const std::vector<Hit> plain = all<float>(m, near, eye, dir); // (no boxes: the triangle test alone)
                    const double gap = 2.0 * edge;
                    const bool slipped = !met || double(hit.t) > first.t + gap;
                    bin.early += met && double(hit.t) < first.t - gap;
                    bin.box += slipped && !plain.empty() && plain.front().t <= first.t + gap; // (met without the tree: the boxes lost it)
                    if (!slipped) continue;
                    ++bin.slips;
                    bin.none += !met;
                    bin.back += met && facingOf(m, hit.triangle, dir) > 0.0;
                    double want = -1.0;
                    for (const Hit& h : judge)
                        if (h.facing <= 0.0) {
                            want = h.t;
                            break;
                        }
                    const double got = pickFront(tree, m, eye, dir);
                    bin.away += (want < 0.0) != (got < 0.0) || std::abs(want - got) > 0.02 * double(half.y);
                }
                Bin sum;
                std::printf("SLIP  %s: distance %.4g, %zu rays past the model; the judge near the ray against the judge over every triangle: %zu of %zu differ\n", c.what, double(distance), outside, treeOff, asked);
                double from = 0.0;
                for (size_t b = 0; b < bins.size(); ++b) {
                    const Bin& x = bins[b];
                    std::printf("SLIP   abs(normal . ray) %.3f to %.3f: %7zu rays, %5zu slip (%.4f %%): %zu meet nothing, %zu a back first; lost by the boxes %zu; the pick over 1 %% of the height off or gone %zu; met too early %zu\n", from,
                                kBins[b], x.rays, x.slips, 100.0 * double(x.slips) / double(std::max<size_t>(1, x.rays)), x.none, x.back, x.box, x.away, x.early);
                    from = kBins[b];
                    sum.rays += x.rays, sum.slips += x.slips, sum.away += x.away, sum.box += x.box;
                }
                std::printf("SLIP   all: %zu rays, %zu slip = 1 in %.0f; the pick lands elsewhere %zu\n", sum.rays, sum.slips, double(sum.rays) / double(std::max<size_t>(1, sum.slips)), sum.away);
                std::fflush(stdout);
                // SLIP_DUMP=file: every pick of the views to the bit, so that two builds can be laid side by side; and what a pick costs.
                if (!c.edges) {
                    std::vector<std::pair<glm::vec3, glm::vec3>> rays;
                    for (int r = 0; r < 100000; ++r) {
                        const float yaw = 6.2831853f * unit(dice), tangent = std::tan(glm::radians(17.5f));
                        const glm::vec3 forward(std::sin(yaw), 0.0f, std::cos(yaw)), right(forward.z, 0.0f, -forward.x), eye = middle - forward * distance;
                        rays.push_back({eye, glm::normalize(forward + right * (tangent * (2.0f * unit(dice) - 1.0f)) + glm::vec3(0.0f, tangent * (2.0f * unit(dice) - 1.0f), 0.0f))});
                    }
                    double least = 1e30;
                    std::vector<float> got(rays.size());
                    for (int round = 0; round < 9; ++round) {
                        const auto began = std::chrono::steady_clock::now();
                        for (size_t i = 0; i < rays.size(); ++i) {
                            RayHit h;
                            got[i] = tree.raycast(m, rays[i].first, rays[i].second, h) ? h.t : -1.0f;
                        }
                        least = std::min(least, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - began).count() / double(rays.size()));
                    }
                    std::printf("SLIP   price: %.4f us a ray, the least of nine\n", least);
                    if (const char* file = std::getenv("SLIP_DUMP"))
                        if (std::FILE* f = std::fopen(file, "ab")) std::fwrite(got.data(), sizeof(float), got.size(), f), std::fclose(f);
                }
                CHECK(treeOff == 0);
                CHECK(sum.rays > 1000);
            }
        }
}
