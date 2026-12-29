// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Exact parts (core/ExactPart.h): the mesh reader against damaged and hostile results, the even splitting, the pinned
// engine in its sandbox (sizes, axes, watertight), hostile and damaged recipes, the clock and Cancel against a module
// that never returns, a module that asks for something from outside, and the memory left after ten that eat it all.
// SF_EXACT_PART_MUTATIONS=10000 runs the long form of the damaged recipes (with the address sanitizer).
#include "TestHarness.h"

#include "core/ExactPart.h"
#include "core/Plugin.h"

#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <map>
#include <random>
#include <thread>
#ifdef __linux__
#include <malloc.h>
#include <unistd.h>
#endif

#include <glm/geometric.hpp>

using namespace sf;

namespace {

const char* kFlange = R"(units("mm")
_p = cyl(40, 8, segs=96, z0=0)
part = _p | add(cyl(18,18,segs=64,z0=0)) | cut(cyl(10,60)) | cut(cyl(4,40,segs=32), at=[(30*cos(i*pi/3),30*sin(i*pi/3),4) for i in range(6)])
part = part | bevel(sharp, 0.3, segs=2)
)";

std::vector<uint8_t> meshBytes(const std::vector<float>& p, const std::vector<uint32_t>& idx) {
    const uint32_t head[2] = {uint32_t(p.size() / 3), uint32_t(idx.size())};
    std::vector<uint8_t> b(8 + p.size() * 4 + idx.size() * 4);
    std::memcpy(b.data(), head, 8);
    std::memcpy(b.data() + 8, p.data(), p.size() * 4);
    std::memcpy(b.data() + 8 + p.size() * 4, idx.data(), idx.size() * 4);
    return b;
}

bool closed(const ExactPartMesh& m) {
    std::map<std::pair<uint32_t, uint32_t>, int> edges;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) ++edges[{t[k], t[(k + 1) % 3]}];
    for (const auto& [e, n] : edges)
        if (n != 1 || !edges.count({e.second, e.first})) return false;
    return !edges.empty();
}

double volume(const ExactPartMesh& m) {
    double v = 0.0;
    for (const glm::uvec3& t : m.triangles)
        v += glm::dot(glm::dvec3(m.positions[t.x]), glm::cross(glm::dvec3(m.positions[t.y]), glm::dvec3(m.positions[t.z]))) / 6.0;
    return v;
}

float longestEdge(const ExactPartMesh& m) {
    float l = 0.0f;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) l = std::max(l, glm::distance(m.positions[t[k]], m.positions[t[(k + 1) % 3]]));
    return l;
}

glm::vec3 extent(const ExactPartMesh& m) {
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (const glm::vec3& p : m.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    return hi - lo;
}

ExactPartMesh box(float s) {
    ExactPartMesh m;
    for (int i = 0; i < 8; ++i) m.positions.push_back(glm::vec3(i & 1, i >> 1 & 1, i >> 2 & 1) * s);
    m.triangles = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
    return m;
}

ExactPartMesh cylinder(int segs, float r, float h) {
    ExactPartMesh m;
    for (int i = 0; i < segs; ++i)
        for (int k = 0; k < 2; ++k) {
            const float a = 6.2831853f * float(i) / float(segs);
            m.positions.push_back({r * std::cos(a), k ? h : 0.0f, -r * std::sin(a)});
        }
    const uint32_t n = uint32_t(segs);
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t a = 2 * i, b = 2 * ((i + 1) % n);
        m.triangles.push_back({a, b, b + 1});
        m.triangles.push_back({a, b + 1, a + 1});
        if (i > 0 && i + 1 < n) m.triangles.push_back({0, b, a}), m.triangles.push_back({1, a + 1, b + 1});
    }
    return m;
}

#ifdef __linux__
double residentMb() {
    malloc_trim(0);
    long total = 0, resident = 0;
    std::ifstream("/proc/self/statm") >> total >> resident;
    return double(resident) * double(sysconf(_SC_PAGESIZE)) / 1048576.0;
}
#endif

} // namespace

TEST(exact_part_reader_refuses_damaged_meshes) {
    const std::vector<float> p = {0, 0, 0, 1000, 0, 0, 0, 0, 2000};
    ExactPartMesh m;
    std::string error;
    const std::vector<uint8_t> good = meshBytes(p, {0, 1, 2});
    CHECK(readExactPartMesh(good.data(), good.size(), m, error));
    CHECK(m.positions.size() == 3 && m.triangles.size() == 1);
    CHECK(glm::distance(m.positions[2], glm::vec3(0, 2, 0)) < 1e-6f); // millimetres, Z up -> metres, Y up
    auto refused = [&](std::vector<uint8_t> b) {
        ExactPartMesh out;
        error.clear();
        return !readExactPartMesh(b.data(), b.size(), out, error) && !error.empty() && out.positions.empty();
    };
    for (size_t n = 0; n < good.size(); ++n) CHECK(refused({good.begin(), good.begin() + ptrdiff_t(n)}));
    CHECK(refused(meshBytes(p, {0, 1, 3})));
    CHECK(refused(meshBytes(p, {0, 1})));
    CHECK(refused(meshBytes({0, 0, 0, 1, 0, 0, 0, std::numeric_limits<float>::quiet_NaN(), 0}, {0, 1, 2})));
    CHECK(refused(meshBytes({0, 0, 0, 1, 0, 0, 0, std::numeric_limits<float>::infinity(), 0}, {0, 1, 2})));
    CHECK(refused(meshBytes({0, 0, 0, 1, 0, 0, 0, 2e6f, 0}, {0, 1, 2})));
    std::vector<uint8_t> lies = good;
    std::memset(lies.data(), 0xff, 8); // counts that overflow 32 bits when multiplied
    CHECK(refused(lies));
}

TEST(exact_part_split_is_even_and_keeps_the_shape) {
    ExactPartMesh m = box(1.0f);
    CHECK(splitExactPart(m, 0.1f));
    CHECK(closed(m));
    CHECK(longestEdge(m) <= 0.1f * 1.0001f);
    CHECK(std::fabs(volume(m) - 1.0) < 1e-5);
    CHECK(m.triangles.size() < 4000);
    // A 32-sided cylinder: its new points lie on the round wall, its ends stay flat, its rims hard.
    m = cylinder(32, 1.0f, 2.0f);
    CHECK(closed(m));
    CHECK(splitExactPart(m, 0.05f));
    CHECK(closed(m));
    float worst = 0.0f;
    for (const glm::vec3& p : m.positions) {
        const float r = std::hypot(p.x, p.z);
        CHECK(p.y > -1e-5f && p.y < 2.0f + 1e-5f);
        if (p.y > 1e-5f && p.y < 2.0f - 1e-5f) worst = std::max(worst, std::fabs(r - 1.0f));
    }
    CHECK(worst < 5e-4f); // (a flat side's middle is 48e-4 inside)
    CHECK(std::fabs(volume(m) / (2.0 * 3.14159265) - 1.0) < 1e-3);
    // The bevel: closed, a little smaller, the flat faces flat, on every hard edge.
    m = box(1.0f);
    CHECK(splitExactPart(m, 0.1f, kMaxWorkedPartTriangles, 0.02f) && closed(m));
    CHECK(volume(m) < 0.9999 && volume(m) > 0.995);
    size_t onTop = 0;
    for (const glm::vec3& p : m.positions) onTop += std::fabs(p.y - 1.0f) < 1e-6f;
    CHECK(onTop > 80);
    // A plate with a needle of a triangle on its top (circles whose points don't match): still flat, still closed.
    m = cylinder(97, 1.0f, 0.2f);
    CHECK(splitExactPart(m, 0.05f, kMaxWorkedPartTriangles, 0.015f) && closed(m));
    for (const glm::vec3& p : m.positions) CHECK(p.y > -1e-5f && p.y < 0.2f + 1e-5f);
    // Not closed, or nothing to go by: untouched.
    ExactPartMesh open = box(1.0f);
    open.triangles.pop_back();
    CHECK(!splitExactPart(open, 0.1f) && open.triangles.size() == 11);
    CHECK(!splitExactPart(m, 0.0f));
    // The ceiling holds.
    m = box(1.0f);
    CHECK(splitExactPart(m, 1e-4f, 5000));
    CHECK(m.triangles.size() <= 5000 && closed(m));
}

// The splitting and the bevel work on a mesh from outside: a broken one is refused going in, one that would grow past the
// limits is refused coming out, and nothing is changed either way.
TEST(exact_part_split_refuses_broken_meshes) {
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    auto refused = [](const ExactPartMesh& broken, float edge = 0.1f, float bevel = 0.02f) {
        ExactPartMesh m = broken;
        return !splitExactPart(m, edge, kMaxWorkedPartTriangles, bevel) && m.triangles == broken.triangles && m.positions.size() == broken.positions.size() &&
               (m.positions.empty() || !std::memcmp(m.positions.data(), broken.positions.data(), m.positions.size() * sizeof(glm::vec3))); // (bytes: NaN isn't equal to itself)
    };
    const ExactPartMesh good = box(1.0f);
    CHECK(!refused(good));
    for (float v : {nan, inf, -inf, 1000.5f, -1e30f})
        for (int k = 0; k < 3; ++k) {
            ExactPartMesh m = good;
            m.positions[5][k] = v;
            CHECK(refused(m) && evenPartEdge(m) == 0.0f);
        }
    for (uint32_t i : {8u, 0x7fffffffu, 0xffffffffu}) {
        ExactPartMesh m = good;
        m.triangles[7].y = i;
        CHECK(refused(m) && evenPartEdge(m) == 0.0f);
    }
    ExactPartMesh m = good;
    m.triangles[3].y = m.triangles[3].x; // a triangle with a corner twice
    CHECK(refused(m));
    m = good;
    std::swap(m.triangles[3].x, m.triangles[3].y); // one that faces the other way
    CHECK(refused(m));
    m = good;
    m.triangles.push_back(m.triangles[0]); // three triangles on an edge
    CHECK(refused(m));
    CHECK(refused({}) && refused({good.positions, {}}) && refused({{}, good.triangles}));
    CHECK(refused(good, nan) && refused(good, 0.1f, nan) && refused(good, 0.1f, inf));
    m.positions = good.positions;
    m.triangles.assign(kMaxWorkedPartTriangles + 1u, good.triangles[0]);
    CHECK(refused(m));
    // All of it in one point: no direction, no size, no crash.
    m = good;
    for (glm::vec3& p : m.positions) p = glm::vec3(1.0f);
    CHECK(evenPartEdge(m) == 0.0f);
    CHECK(splitExactPart(m, 0.1f, kMaxWorkedPartTriangles, 0.02f));
    for (const glm::vec3& p : m.positions) CHECK(p == glm::vec3(1.0f));
    // Inside the limit going in, but the new points on the curve would lie past it.
    m = cylinder(34, 999.99f / std::cos(3.14159265f / 34.0f), 100.0f);
    for (glm::vec3& p : m.positions) p.x *= 0.9f;
    CHECK(refused(m, 60.0f, 0.0f));
    // A disc whose middle has thousands of corners is quick; a higher ceiling asked for is still this one.
    m = cylinder(10000, 1.0f, 0.2f);
    const auto start = std::chrono::steady_clock::now();
    CHECK(splitExactPart(m, 0.05f, 0xffffffffu, 0.01f) && closed(m));
    CHECK(m.triangles.size() <= kMaxWorkedPartTriangles);
    CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < timeLimit(5.0));
}

TEST(exact_part_builds_watertight_in_the_right_size) {
    if (!exactPartsAvailable()) return;
    std::string error;
    ExactPartMesh m;
    CHECK(exactPartsPrepare(error));
    CHECK(buildExactPart(kFlange, m, error) == ExactPartFailure::None);
    CHECK(closed(m));
    CHECK(volume(m) > 0.0);
    CHECK(glm::distance(extent(m), glm::vec3(0.080f, 0.018f, 0.080f)) < 1e-5f);
    const auto start = std::chrono::steady_clock::now();
    CHECK(buildExactPart(kFlange, m, error) == ExactPartFailure::None && splitExactPart(m, 0.0025f));
    CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < timeLimit(0.5));
    CHECK(closed(m));
    // The same recipe, the same mesh.
    ExactPartMesh a, b;
    CHECK(buildExactPart(kFlange, a, error) == ExactPartFailure::None && buildExactPart(kFlange, b, error) == ExactPartFailure::None);
    CHECK(a.positions == b.positions && a.triangles == b.triangles);
}

TEST(exact_part_refuses_bad_recipes_with_a_message) {
    if (!exactPartsAvailable()) return;
    const std::string bad[] = {"", "part = ", "part = cyl(", "import os", "part = nosuch(1)", "def f(n):\n return f(n)\npart = f(1)",
                               "part = cyl(sqrt(-1), 1)", "part = cyl(1e308*10, 1)", std::string("part = \xff\xfe(1)"),
                               "part = box(1e30,1e30,1e30)", std::string(40000, '('), std::string("part = \0 cyl(1,1)", 18),
                               std::string(kMaxExactPartRecipe + 1, ' ')};
    for (const std::string& r : bad) {
        ExactPartMesh m;
        std::string error;
        const ExactPartFailure f = buildExactPart(r, m, error);
        // (thousands of brackets: on ARM the sandbox's stack ends before the parser says no)
        CHECK(f == ExactPartFailure::BadRecipe || f == ExactPartFailure::BadOutput || (f == ExactPartFailure::Crashed && r.size() == 40000));
        CHECK(!error.empty() && m.positions.empty());
    }
}

TEST(exact_part_clock_and_cancel_stop_a_module_that_never_returns) {
    if (!exactPartsAvailable()) return;
    std::vector<uint8_t> loops, asks;
    std::string error;
    CHECK(pluginWatToWasm(R"((module (memory (export "memory") 1)
        (func (export "sculta_session_new") (result i32) (loop $l (br $l)) (i32.const 0))))", loops, error));
    ExactPartMesh m;
    ExactPartLimits limits;
    limits.seconds = 0.3;
    auto seconds = [start = std::chrono::steady_clock::now()] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };
    CHECK(buildExactPartWithModuleForTest(loops, "", m, error, nullptr, limits) == ExactPartFailure::Timeout);
    CHECK(seconds() < timeLimit(2.0));
    std::atomic<bool> cancel{false};
    std::thread user([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        cancel = true;
    });
    limits.seconds = 60.0;
    CHECK(buildExactPartWithModuleForTest(loops, "", m, error, &cancel, limits) == ExactPartFailure::Cancelled);
    user.join();
    CHECK(seconds() < timeLimit(4.0));
    // The real engine, cancelled in the middle of a long recipe.
    std::string slow = "a=sphere(1,segs=256,rings=48)\n";
    for (int i = 0; i < 300; ++i) slow += "a=a|cut(sphere(1,segs=256,rings=48),at=[(0.5+0.013*" + std::to_string(i) + ",0.1,0.07)])\n";
    CHECK(exactPartsPrepare(error));
    cancel = false;
    std::thread again([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        cancel = true;
    });
    const auto start = std::chrono::steady_clock::now();
    CHECK(buildExactPart(slow, m, error, &cancel) == ExactPartFailure::Cancelled);
    again.join();
    CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < timeLimit(1.0));
    // A module that wants anything from outside never starts.
    CHECK(pluginWatToWasm(R"((module (import "env" "read" (func)) (memory (export "memory") 1)))", asks, error));
    CHECK(buildExactPartWithModuleForTest(asks, "", m, error, nullptr, limits) == ExactPartFailure::Damaged);
    CHECK(m.positions.empty());
}

TEST(exact_part_gives_its_memory_back) {
    if (!exactPartsAvailable()) return;
    std::string bomb, error;
    for (int i = 0; i < 1100; ++i) bomb += "p" + std::to_string(i) + "=sphere(1,segs=256,rings=256)\n";
    ExactPartMesh m;
    CHECK(buildExactPart(kFlange, m, error) == ExactPartFailure::None);
#ifdef __linux__
    const double before = residentMb();
#endif
    ExactPartLimits limits;
    limits.memoryBytes = 128ull << 20;
    limits.seconds = 60.0;
    for (int i = 0; i < 10; ++i) {
        if (i == 9) limits.memoryBytes = 512ull << 20;
        m = {};
        CHECK(buildExactPart(bomb, m, error, nullptr, limits) == ExactPartFailure::Crashed);
        CHECK(m.positions.empty() && !error.empty());
    }
#if defined(__linux__) && !defined(__SANITIZE_ADDRESS__)
    const double after = residentMb();
    std::printf("    ten memory bombs: %.0f MB before, %.0f MB after\n", before, after);
    CHECK(after - before < 50.0);
#endif
    CHECK(buildExactPart(kFlange, m, error) == ExactPartFailure::None); // and it still works
}

TEST(exact_part_survives_damaged_recipes) {
    if (!exactPartsAvailable()) return;
    const char* env = std::getenv("SF_EXACT_PART_MUTATIONS");
    const int runs = env ? std::atoi(env) : 200;
    const std::string seeds[] = {kFlange, "units(\"mm\")\n_h = cyl(10.4, 7, segs=6, z0=0) | bevel(top_rim, 0.8)\n_s = cyl(5.6, 14, segs=48, z0=-13.8)\npart = _h | add(_s)\n",
                                 "units(\"mm\")\npart = sweep(circle2d(4, segs=12), [(0,0,0),(0,0,20),(10,0,30)])\n"};
    const std::string words[] = {"cyl(", "1e9", "-1", "0", ")", "(", "[", "|", "bevel(sharp, 5)", "for i in range(9999)", "\n", "=", ",", "\"", "part"};
    std::mt19937 rng(7);
    ExactPartLimits limits;
    limits.seconds = 1.0;
    limits.memoryBytes = 128ull << 20;
    int built = 0;
    for (int i = 0; i < runs; ++i) {
        std::string r = seeds[rng() % 3];
        for (uint32_t k = 1 + rng() % 4; k-- && !r.empty();) {
            const size_t at = rng() % r.size();
            switch (rng() % 4) {
            case 0: r[at] = char(rng() % 256); break;
            case 1: r.erase(at, 1 + rng() % 12); break;
            case 2: r.insert(at, words[rng() % std::size(words)]); break;
            default: r[at] = char('0' + rng() % 10); break;
            }
        }
        ExactPartMesh m;
        std::string error;
        const ExactPartFailure f = buildExactPart(r, m, error, nullptr, limits);
        CHECK(f != ExactPartFailure::Damaged && f != ExactPartFailure::NoRuntime);
        CHECK((f == ExactPartFailure::None) == !m.positions.empty());
        CHECK((f == ExactPartFailure::None) || !error.empty());
        if (f == ExactPartFailure::None) {
            ++built;
            splitExactPart(m, glm::length(extent(m)) / 30.0f, 20000);
            for (const glm::uvec3& t : m.triangles) CHECK(std::max({t.x, t.y, t.z}) < m.positions.size());
            for (const glm::vec3& p : m.positions) CHECK(std::isfinite(p.x + p.y + p.z));
        }
    }
    std::printf("    %d damaged recipes, %d still made a part\n", runs, built);
}
