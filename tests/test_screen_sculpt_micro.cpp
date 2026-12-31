// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture (core/ScreenSculpt.h) on a Micro level: they move the base's points and the heights ride along. Beside the brush on
// the mesh, which moves the same base for a dab this wide: no height changes, nothing opens, folds over or stretches more than under that
// brush, detail doesn't change how high a stroke stands, and the mesh stands where the picture showed it.
// SF_SCREEN_MICRO=<folder>: every shape, width, Intensity and count on a heavy base, with pictures. SF_SCREEN_MICRO_FILE=<.sfproj>: a real model.
#include "GeomInvariants.h"
#include "ScreenSculptLevel.h"
#include "TestHarness.h"

#include "core/AtomicRef.h"
#include "core/BVH.h"
#include "core/Image.h"
#include "core/Micro.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptRay.h"
#include "core/ScreenSculptRide.h"
#include "core/Sculpt.h"
#include "core/Stroke.h"
#include "core/ThreadPool.h"
#include "core/Undo.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>

using namespace sf;

namespace {

struct Look { // a view and its picture's size
    ScreenSculpt::View v;
    glm::vec3 eye{0.0f}, forward{0.0f};
    float f = 1.0f; // pixels a unit is wide at distance 1
    glm::mat4 vp{1.0f}, back{1.0f};
    void set(const glm::vec3& from, const glm::vec3& at, const glm::vec3& up, float fov, int w, int h, float nearest, float farthest) {
        eye = from, forward = glm::normalize(at - from);
        v.view = glm::lookAt(from, at, up), v.proj = glm::perspective(fov, float(w) / float(h), nearest, farthest);
        v.width = w, v.height = h;
        f = v.proj[1][1] * 0.5f * float(h), vp = v.proj * v.view, back = glm::inverse(vp);
    }
    float distance(float depth) const { return v.proj[3][2] / ((2.0f * depth - 1.0f) + v.proj[2][2]); }
    glm::vec3 pixel(const glm::vec3& p) const { // x, y in pixels, the depth buffer's value
        const glm::vec4 c = vp * glm::vec4(p, 1.0f);
        return {(c.x / c.w * 0.5f + 0.5f) * float(v.width), (c.y / c.w * 0.5f + 0.5f) * float(v.height), c.z / c.w * 0.5f + 0.5f};
    }
    glm::vec3 ray(float x, float y) const {
        const glm::vec4 b = back * glm::vec4(x / float(v.width) * 2.0f - 1.0f, y / float(v.height) * 2.0f - 1.0f, 1.0f, 1.0f);
        return glm::normalize(glm::vec3(b) / b.w - eye);
    }
};

// A base triangle's fine points, all of them.
// `detail`: the mesh whose normals the heights stand on, when not m itself.
void finePoints(const Mesh& m, uint32_t t, std::vector<glm::vec3>& out, const Mesh* detail = nullptr) {
    const MicroMesh& mm = *m.micro;
    const uint32_t n = mm.n;
    MicroTriangle T;
    T.set(m, t, n);
    MicroTriangle D;
    if (detail) D.set(*detail, t, n);
    const int16_t* d = mm.tileDisp(t);
    out.resize(mm.samples);
    uint32_t k = 0;
    for (uint32_t j = 0; j <= n; ++j)
        for (uint32_t i = 0; i + j <= n; ++i, ++k) {
            glm::vec3 s, nn;
            T.eval(i, j, s, nn);
            if (glm::vec3 unused; detail) D.eval(i, j, unused, nn);
            out[k] = s + nn * (float(d[k]) * mm.step);
        }
}

template <class Fn> void eachFine(uint32_t n, Fn&& fn) {
    for (uint32_t j = 0; j < n; ++j)
        for (uint32_t i = 0; i + j < n; ++i) {
            fn(MicroMesh::index(i, j, n), MicroMesh::index(i + 1, j, n), MicroMesh::index(i, j + 1, n));
            if (i + j + 2 <= n) fn(MicroMesh::index(i + 1, j, n), MicroMesh::index(i + 1, j + 1, n), MicroMesh::index(i, j + 1, n));
        }
}

// The view's depth buffer, every fine triangle by hand.
std::vector<float> depthOf(const Mesh& m, const Look& look, const Mesh* detail = nullptr, std::vector<uint32_t>* face = nullptr) { // face: the base triangle a pixel shows
    const int w = look.v.width, h = look.v.height;
    // (depth and triangle in one word: the nearest wins, whichever thread draws it)
    std::vector<uint64_t> word(size_t(w) * size_t(h), uint64_t(std::bit_cast<uint32_t>(1.0f)) << 32 | 0xffffffffu);
    poolFor(m.triangleCount(), [&](size_t from, size_t to) {
        std::vector<glm::vec3> p;
        for (size_t t = from; t < to; ++t) {
            finePoints(m, uint32_t(t), p, detail);
            bool before = true;
            for (glm::vec3& q : p) {
                before = before && glm::dot(q - look.eye, look.forward) > 1e-4f;
                q = look.pixel(q);
            }
            if (!before) continue;
            eachFine(m.micro->n, [&](uint32_t a, uint32_t b, uint32_t c) {
                const glm::vec3 &A = p[a], &B = p[b], &C = p[c];
                const float area = (B.x - A.x) * (C.y - A.y) - (B.y - A.y) * (C.x - A.x);
                if (std::abs(area) < 1e-9f) return;
                const int x0 = std::max(0, int(std::floor(std::min({A.x, B.x, C.x})))), x1 = std::min(w - 1, int(std::max({A.x, B.x, C.x})));
                const int y0 = std::max(0, int(std::floor(std::min({A.y, B.y, C.y})))), y1 = std::min(h - 1, int(std::max({A.y, B.y, C.y})));
                for (int y = y0; y <= y1; ++y)
                    for (int x = x0; x <= x1; ++x) {
                        const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                        const float u = ((B.x - px) * (C.y - py) - (B.y - py) * (C.x - px)) / area, v = ((C.x - px) * (A.y - py) - (C.y - py) * (A.x - px)) / area;
                        if (u < 0.0f || v < 0.0f || u + v > 1.0f) continue;
                        const float z = u * A.z + v * B.z + (1.0f - u - v) * C.z;
                        const uint64_t mine = uint64_t(std::bit_cast<uint32_t>(std::max(z, 0.0f))) << 32 | uint32_t(t);
                        AtomicRef<uint64_t> at(word[size_t(y) * size_t(w) + size_t(x)]);
                        uint64_t old = at.load(std::memory_order_relaxed);
                        while (mine < old && !at.compare_exchange_weak(old, mine, std::memory_order_relaxed)) {}
                    }
            });
        }
    }, 1024);
    std::vector<float> depth(word.size());
    if (face) face->resize(word.size());
    for (size_t i = 0; i < word.size(); ++i) {
        depth[i] = std::bit_cast<float>(uint32_t(word[i] >> 32));
        if (face) (*face)[i] = uint32_t(word[i]);
    }
    return depth;
}

struct Path { // a stroke, in pixels
    glm::vec2 from{0.0f}, to{0.0f};
};

struct Result {
    double p99 = 0, longest = 0, turned = 0; // fine edges after / before, share of the fine triangles turned over
    size_t triangles = 0;
};

// What the strokes did to the fine triangles of the base triangles they reached.
Result compare(const Mesh& a, const Mesh& b) {
    constexpr int kBins = 20000;
    constexpr float kBin = 0.001f;
    std::vector<uint64_t> bins(kBins, 0);
    Result r;
    std::mutex lock;
    uint64_t turned = 0;
    poolFor(a.triangleCount(), [&](size_t from, size_t to) {
        std::vector<glm::vec3> p, q;
        std::vector<uint64_t> mine(kBins, 0);
        double most = 0;
        uint64_t over = 0, all = 0;
        for (size_t t = from; t < to; ++t) {
            bool reached = false;
            for (int k = 0; k < 3; ++k) {
                const uint32_t v = a.triangles[t][k];
                reached = reached || a.positions[v] != b.positions[v] || a.normals[v] != b.normals[v];
            }
            if (!reached) continue;
            finePoints(a, uint32_t(t), p), finePoints(b, uint32_t(t), q);
            eachFine(a.micro->n, [&](uint32_t i, uint32_t j, uint32_t k) {
                const uint32_t c[3] = {i, j, k};
                for (int e = 0; e < 3; ++e) {
                    const float was = glm::distance(p[c[e]], p[c[(e + 1) % 3]]), is = glm::distance(q[c[e]], q[c[(e + 1) % 3]]);
                    if (!(was > 0.0f)) continue;
                    most = std::max(most, double(is / was));
                    ++mine[size_t(std::min(is / was / kBin, float(kBins - 1)))];
                }
                if (glm::dot(glm::cross(p[j] - p[i], p[k] - p[i]), glm::cross(q[j] - q[i], q[k] - q[i])) < 0.0f) ++over;
                ++all;
            });
        }
        std::lock_guard<std::mutex> hold(lock);
        for (int i = 0; i < kBins; ++i) bins[size_t(i)] += mine[size_t(i)];
        r.longest = std::max(r.longest, most), turned += over, r.triangles += all;
    }, 4096);
    uint64_t sum = 0, seen = 0;
    for (uint64_t n : bins) sum += n;
    for (int i = kBins; i-- > 0;)
        if ((seen += bins[size_t(i)]) * 100 >= sum) {
            r.p99 = double(i + 1) * double(kBin);
            break;
        }
    r.turned = r.triangles ? double(turned) / double(r.triangles) : 0.0;
    return r;
}

// Both sides of every base edge show the same fine points, to the last bit.
size_t openEdges(const Mesh& m) {
    const MicroMesh& mm = *m.micro;
    std::atomic<size_t> open{0};
    poolFor(m.triangleCount(), [&](size_t from, size_t to) {
        for (size_t t = from; t < to; ++t)
            for (int e = 0; e < 3; ++e) {
                const uint32_t o = mm.edgeNeighbor[t * 3 + size_t(e)];
                if (o == MicroMesh::kNone || (o >> 2) < t) continue;
                for (uint32_t k = 0; k <= mm.n; ++k) {
                    uint32_t i, j, i2, j2;
                    MicroMesh::edgePoint(e, k, mm.n, i, j);
                    const glm::uvec3 &T = m.triangles[t], &O = m.triangles[o >> 2];
                    const bool same = T[e] == O[int(o & 3)];
                    MicroMesh::edgePoint(int(o & 3), same ? k : mm.n - k, mm.n, i2, j2);
                    const glm::vec3 a = microPoint(m, uint32_t(t), i, j), b = microPoint(m, o >> 2, i2, j2);
                    if (std::memcmp(&a, &b, sizeof a) != 0) ++open;
                }
            }
    }, 4096);
    return open;
}

struct Stroked { // the picture's way: what the pen saw at the end, and the mesh with the strokes on it
    std::vector<float> moved;
    float perDepth = 1.0f;
    bool exact = true; // heights untouched, undo and redo to the last bit
};

bool sameBits(const Mesh& a, const Mesh& b) {
    return a.positions.size() == b.positions.size() && std::memcmp(a.positions.data(), b.positions.data(), a.positions.size() * sizeof(glm::vec3)) == 0 &&
           std::memcmp(a.normals.data(), b.normals.data(), a.normals.size() * sizeof(glm::vec3)) == 0;
}
bool sameHeights(const Mesh& a, const Mesh& b) {
    return a.micro->step == b.micro->step && a.micro->disp.size() == b.micro->disp.size() &&
           std::memcmp(a.micro->disp.data(), b.micro->disp.data(), a.micro->disp.size() * sizeof(int16_t)) == 0;
}

// `sampled`: whole dabs with their planes from points that go along, as the app has them; else a pen that lays a fifth of a dab at a time, planes at lay().
Stroked onPicture(Mesh& m, const Mesh& was, const Look& look, const std::vector<float>& depth, const Path& path, float radius, float strength, int strokes, int pieces = 1, bool sampled = true) {
    Stroked out;
    BVH bvh;
    bvh.build(m);
    Sculptor sc;
    UndoStack undo;
    ScreenSculpt::Scratch scratch;
    ScreenSculpt pics[2];
    const float step = sampled ? 1.0f : 0.2f, spacing = radius * 0.15f * step, length = glm::distance(path.from, path.to);
    strokes *= pieces; // (`pieces`: each stroke is laid in so many parts, its normals new after each)
    for (int k = 0; k < strokes; ++k) {
        ScreenSculpt& pic = pics[k % 2];
        if (k == 0) {
            CHECK(pic.begin(look.v, depth));
            if (sampled) {
                size_t each = 1; // (as the app: about a million of the mesh's points, more of them round the brush)
                while (m.vertexCount() / each > (size_t(1) << 20)) each *= 2;
                ScreenSculpt::Dab d;
                d.x = path.from.x, d.y = path.from.y, d.radius = radius;
                pic.ground(m, each, &d);
            }
        }
        else pic.beginOn(pics[(k + 1) % 2]);
        const int all = int(length / spacing) + 1, from = all * (k % pieces) / pieces, to = all * (k % pieces + 1) / pieces;
        for (int i = from; i < to; ++i) {
            const float at = float(i) * spacing;
            const glm::vec2 p = glm::mix(path.from, path.to, (k / pieces % 2 ? length - at : at) / length);
            ScreenSculpt::Dab d;
            d.x = p.x, d.y = p.y, d.radius = radius, d.strength = strength, d.share = at > 0.0f ? step : 1.0f;
            pic.dab(d);
        }
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(m, scratch, points, moves);
        CHECK(!points.empty());
        CHECK(pic.beyond() == 0);
        CHECK(sc.beginStroke(m, "Sculpt"));
        sc.layMoves(m, bvh, points, moves);
        undo.push(sc.endStroke());
        if (k + 1 == strokes) out.moved.assign(pic.moved().begin(), pic.moved().end()), out.perDepth = pic.pixelsPerDepth();
    }
    const std::vector<glm::vec3> laidAt = m.positions, laidNormals = m.normals;
    for (int k = 0; k < strokes; ++k) CHECK(undo.undo(m, bvh));
    out.exact = sameBits(m, was) && sameHeights(m, was);
    for (int k = 0; k < strokes; ++k) CHECK(undo.redo(m, bvh));
    out.exact = out.exact && sameHeights(m, was) && std::memcmp(m.positions.data(), laidAt.data(), laidAt.size() * sizeof(glm::vec3)) == 0 &&
                std::memcmp(m.normals.data(), laidNormals.data(), laidNormals.size() * sizeof(glm::vec3)) == 0;
    return out;
}

// `shift`: the dabs lie this much of a step farther on, the same stroke to anyone's eye. Returns how many dabs moved the base (a stroke whose
// first dab is under Sculptor::kMicroBaseSpan base edges writes heights instead), and how many there were.
glm::ivec2 onMesh(Mesh& m, const Look& look, const Path& path, float radius, float strength, int strokes, float shift = 0.0f) {
    BVH bvh;
    bvh.build(m);
    Sculptor sc;
    const float spacing = radius * 0.15f, length = glm::distance(path.from, path.to);
    glm::ivec2 dabs(0);
    for (int k = 0; k < strokes; ++k) {
        CHECK(sc.beginStroke(m, "Sculpt"));
        int base = -1;
        for (float at = shift * spacing; at <= length; at += spacing) {
            const glm::vec2 p = glm::mix(path.from, path.to, (k % 2 ? length - at : at) / length);
            RayHit hit;
            if (!pickNearCursor(p.x, p.y, radius, [&](float x, float y, RayHit& h) { return microRaycast(m, bvh, look.eye, look.ray(x, y), h); }, hit)) continue;
            DabParams d;
            d.center = hit.position, d.viewDir = look.forward, d.eye = look.eye, d.hasEye = true, d.pickDir = hit.position - look.eye;
            d.radius = radius * glm::dot(hit.position - look.eye, look.forward) / look.f, d.strength = strength;
            if (base < 0) base = m.micro && d.radius >= Sculptor::kMicroBaseSpan * m.micro->baseEdge; // (as the brush does: the first dab decides for its stroke)
            dabs += glm::ivec2(base, 1);
            sc.dab(m, bvh, BrushType::Standard, d, Symmetry{false, false, false});
        }
        sc.endStroke();
    }
    return dabs;
}

// The mean way toward the eye, in pixels, of what lies under the middle of the path (`flat`: the base both are measured on).
double heightOf(const Mesh& flat, const Mesh& was, const Mesh& is, const Look& look, const Path& path, float radius, const std::vector<float>& depth) {
    const glm::vec2 mid = 0.5f * (path.from + path.to);
    double sum = 0;
    size_t n = 0;
    std::vector<glm::vec3> f, p, q;
    for (uint32_t t = 0; t < flat.triangleCount(); ++t) {
        const glm::vec3 c = look.pixel(flat.positions[flat.triangles[t].x]);
        if (glm::distance(glm::vec2(c), mid) > 0.15f * radius + 4.0f) continue;
        finePoints(flat, t, f), finePoints(was, t, p), finePoints(is, t, q);
        for (size_t k = 0; k < f.size(); ++k) {
            const glm::vec3 s = look.pixel(f[k]);
            if (glm::distance(glm::vec2(s), mid) > 0.15f * radius || !(s.x >= 0 && s.y >= 0 && s.x < float(look.v.width) && s.y < float(look.v.height))) continue;
            const float seen = look.distance(depth[size_t(int(s.y)) * size_t(look.v.width) + size_t(int(s.x))]), at = look.distance(s.z);
            if (at > seen + 0.1f * radius * at / look.f + 1e-6f) continue; // (hidden)
            sum += double(glm::dot(p[k] - q[k], look.forward) * look.f / glm::dot(p[k] - look.eye, look.forward)), ++n;
        }
    }
    return n ? sum / double(n) : 0.0;
}

// Whether two base triangles are the same piece of surface: within three rings of each other. (Heights go up to about one base edge, so
// detail that turns shifts by two edges at the most.)
bool sameSurface(const Mesh& m, uint32_t from, uint32_t to) {
    std::vector<uint32_t> seen{from};
    for (size_t ring = 0, begin = 0; ring < 3; ++ring) {
        const size_t end = seen.size();
        for (; begin < end; ++begin)
            for (int k = 0; k < 3; ++k)
                for (uint32_t t : m.vertexTriangles(m.triangles[seen[begin]][k]))
                    if (std::find(seen.begin(), seen.end(), t) == seen.end()) seen.push_back(t);
    }
    return std::find(seen.begin(), seen.end(), to) != seen.end();
}

struct Lift { // the mesh against the picture, in pixels of depth
    double p99 = 0, most = 0; // p99 of all pixels; the largest where the same surface is shown as before
    size_t pixels = 0, far = 0; // far: more than 3 pixels off, on the same surface
    size_t other = 0;           // ... and where another surface has come in front (or gone)
};
// `was`, `is`: the base triangles shown before and after; without them every pixel counts as the same surface.
Lift lift(const Look& look, const std::vector<float>& before, const Stroked& s, const std::vector<float>& after, const Mesh* m = nullptr, const std::vector<uint32_t>* was = nullptr,
          const std::vector<uint32_t>* is = nullptr) {
    std::vector<float> off;
    Lift l;
    for (size_t i = 0; i < before.size(); ++i)
        if (s.moved[i] != 0.0f && before[i] < 1.0f && after[i] < 1.0f) {
            const float d = std::abs(s.perDepth * std::log(look.distance(after[i]) / look.distance(before[i])) + s.moved[i]);
            off.push_back(d);
            if (d > 3.0f && m && !sameSurface(*m, (*was)[i], (*is)[i])) ++l.other;
            else l.most = std::max(l.most, double(d)), l.far += d > 3.0f;
        }
    l.pixels = off.size();
    if (off.empty()) return l;
    std::sort(off.begin(), off.end());
    l.p99 = off[off.size() * 99 / 100];
    return l;
}

// Lit from its depths alone, so that a picture and a mesh are looked at the same way.
void light(Image& img, int at, const Look& look, const std::vector<float>& depth, const std::vector<float>* moved, float perDepth, glm::ivec4 box) {
    const int w = look.v.width, W = box.z - box.x, H = box.w - box.y;
    const auto z = [&](int x, int y) {
        const size_t i = size_t(std::clamp(y, 0, look.v.height - 1)) * size_t(w) + size_t(std::clamp(x, 0, w - 1));
        return depth[i] >= 1.0f ? -1e6f : -look.f * std::log(look.distance(depth[i])) + (moved ? (*moved)[i] * look.f / perDepth : 0.0f);
    };
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const int px = box.x + x, py = box.w - 1 - y;
            const float c = z(px, py);
            glm::vec3 col(0.13f);
            if (c > -1e5f) {
                const float a = c - z(px - 1, py), b = z(px + 1, py) - c, d = c - z(px, py - 1), e = z(px, py + 1) - c;
                const glm::vec3 n = glm::normalize(glm::vec3(-(std::abs(a) < std::abs(b) ? a : b), -(std::abs(d) < std::abs(e) ? d : e), 1.0f));
                col = glm::vec3(0.16f + 0.8f * std::max(glm::dot(n, glm::normalize(glm::vec3(-0.5f, 0.6f, 0.6f))), 0.0f));
            }
            uint8_t* o = &img.rgba[(size_t(y) * size_t(img.width) + size_t(at * (W + 4) + x)) * 4];
            for (int k = 0; k < 3; ++k) o[k] = uint8_t(std::clamp(col[k], 0.0f, 1.0f) * 255.0f);
            o[3] = 255;
        }
}

enum class Shape { Skin, Folds, Rim };
constexpr const char* kShapes[] = {"skin", "folds", "rim"};

struct Scene {
    Mesh plain, rough; // without heights, and with some up to one base edge high
    Look look;
    std::vector<float> depth[2];
    std::vector<uint32_t> face; // depth[1]'s
    Path path;
    float outline = 0.0f; // Rim: where it is, in pixels across
    float edge = 0.0f;    // the base's, in pixels at the stroke
    std::string name;
};

Scene makeScene(Shape shape, int resolution, int level, int size) {
    Scene s;
    s.name = kShapes[int(shape)];
    Mesh& m = s.plain;
    m = makePlane(resolution, 2.0f);
    const glm::vec3 n = m.normals[0], up = std::abs(n.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), side = glm::normalize(glm::cross(up, n));
    for (glm::vec3& p : m.positions) {
        const float a = glm::dot(p, side), b = glm::dot(p, up);
        if (shape == Shape::Skin) p += n * (0.03f * std::sin(a * 4.0f) * std::cos(b * 3.0f));
        else if (shape == Shape::Folds) { // (some lean over the next)
            const float fold = std::sin(a * 28.0f + 0.6f * std::sin(b * 5.0f));
            p += n * (0.05f * fold) + side * (0.05f * std::cos(a * 28.0f) * fold);
        } else { // round an outline, and on behind it
            constexpr float R = 0.5f;
            const float turn = a * 2.4f;
            p = side * (R * std::sin(turn)) + n * (R * std::cos(turn) - R) + up * b;
        }
    }
    m.recomputeAllNormals();
    std::string error;
    CHECK(microDivide(m, level, error));
    s.rough = m;
    const float edge = m.micro->baseEdge;
    microNoise(s.rough, edge, 0.25f / edge);
    mutableMicro(s.rough).ensureTopology(s.rough), mutableMicro(m).ensureTopology(m);
    s.look.set(n * 3.0f, glm::vec3(0.0f), up, 0.5f, size, size, 0.1f, 10.0f);
    s.depth[0] = depthOf(m, s.look), s.depth[1] = depthOf(s.rough, s.look, nullptr, &s.face);
    s.path.from = glm::vec2(s.look.pixel(side * -0.3f + up * -0.04f)), s.path.to = glm::vec2(s.look.pixel(side * 0.3f + up * -0.04f));
    if (shape == Shape::Rim) { // along the outline; how far inside it: see one()
        CHECK(std::abs(s.path.to.y - s.path.from.y) < 1.0f && s.path.to.x > s.path.from.x);
        const size_t row = size_t(size / 2) * size_t(size);
        for (int x = 0; x < size; ++x)
            if (s.depth[0][row + size_t(x)] < 1.0f) s.outline = float(x + 1);
        CHECK(s.outline > 0.55f * float(size) && s.outline < 0.95f * float(size));
        const float half = 0.3f * s.look.f / 3.0f;
        s.path.from = {s.outline, 0.5f * float(size) - half}, s.path.to = {s.outline, 0.5f * float(size) + half};
    }
    s.edge = edge * s.look.f / 3.0f;
    return s;
}

// What a case misses: the shape the mesh is left with, the lift (the picture against that mesh), or both.
enum : int { kShapeMissed = 1, kLiftMissed = 2 };

// `inside`: how far the pen stays from the outline, in radii (Rim only).
int one(const Scene& s, float edges, float strength, int strokes, const char* folder, float inside = 0.0f) {
    const float r = edges * s.edge;
    Path path = s.path;
    std::string shape = s.name;
    if (s.outline > 0.0f) {
        path.from.x = path.to.x = s.outline - inside * r;
        shape += inside >= 1.0f ? "-1.0r" : "-0.3r";
    }
    // (one after the other: a real model's copies are gigabytes each)
    std::vector<float> depthA, afterB, afterF;
    Result ra, rb;
    double ha, hb, hf, hp;
    Stroked F;
    {
        Mesh a = s.rough;
        onMesh(a, s.look, path, r, strength, strokes);
        ra = compare(s.rough, a), ha = heightOf(s.plain, s.rough, a, s.look, path, r, s.depth[0]);
        if (folder) depthA = depthOf(a, s.look);
    }
    {
        Mesh flat = s.plain;
        onMesh(flat, s.look, path, r, strength, strokes);
        hp = heightOf(s.plain, s.plain, flat, s.look, path, r, s.depth[0]);
    }
    {
        Mesh flat = s.plain;
        F = onPicture(flat, s.plain, s.look, s.depth[0], path, r, strength, strokes);
        hf = heightOf(s.plain, s.plain, flat, s.look, path, r, s.depth[0]), afterF = depthOf(flat, s.look);
    }
    std::vector<uint32_t> faceB;
    Mesh b = s.rough;
    const Stroked B = onPicture(b, s.rough, s.look, s.depth[1], path, r, strength, strokes);
    rb = compare(s.rough, b), hb = heightOf(s.plain, s.rough, b, s.look, path, r, s.depth[0]), afterB = depthOf(b, s.look, nullptr, &faceB);
    const Lift lb = lift(s.look, s.depth[1], B, afterB, &s.rough, &s.face, &faceB), lf = lift(s.look, s.depth[0], F, afterF);
    const size_t open = openEdges(b);
    std::string miss;
    if (!B.exact) miss += " HEIGHTS/UNDO";
    if (open) miss += " OPEN";
    if (rb.p99 > 1.10 * ra.p99) miss += " edge-p99";
    if (rb.longest > 1.10 * ra.longest) miss += " edge-max";
    if (rb.turned > ra.turned + 0.0001) miss += " turned";
    if (!(std::abs(hb / hf - ha / hp) <= 0.08)) miss += " height"; // (what the heights take of it, beside what they take of the brush's own on the mesh: at a rim both lose)
    int missed = miss.empty() ? 0 : kShapeMissed;
    if (lb.p99 > 1.0) miss += " lift-p99";
    if (lb.most > 3.0) miss += " lift-max";
    if (double(lb.other) > std::max(1.0, 0.0001 * double(lb.pixels))) miss += " lift-other";
    if (miss.find("lift") != std::string::npos) missed |= kLiftMissed;
    std::printf("  %-8s r %3.0f edges (%5.1f px) I %2.0f x%-2d | edge p99 A %.3f B %.3f max A %.2f B %.2f | turned %% A %.4f B %.4f | high px A %.2f B %.2f plain %.2f (%+.1f %%, A %+.1f %%) | lift p99 %.2f max %.1f (%zu of %zu px over 3, %zu where another surface shows), "
                "plain %.2f %.1f (%zu) | %s\n",
                shape.c_str(), double(edges), double(r), double(strength * 100.0f), strokes, ra.p99, rb.p99, ra.longest, rb.longest, ra.turned * 100, rb.turned * 100, ha, hb, hf, (hb / hf - 1) * 100, (ha / hp - 1) * 100, lb.p99,
                lb.most, lb.far, lb.pixels, lb.other, lf.p99, lf.most, lf.far, miss.empty() ? "ok" : ("MISS" + miss).c_str());
    if (std::getenv("SF_SCREEN_MICRO_SPLIT")) { // which part has the misses: the brush on the picture (the plain base has them too), or the detail that turns with the base
        Mesh a = s.plain, flat = s.plain;
        onMesh(a, s.look, path, r, strength, strokes), onPicture(flat, s.plain, s.look, s.depth[0], path, r, strength, strokes);
        const Result pa = compare(s.plain, a), pb = compare(s.plain, flat);
        const auto off = [&](const Mesh& after, const Mesh* detail, const Stroked& S, const std::vector<float>& before, const std::vector<uint32_t>& was) {
            std::vector<uint32_t> is;
            const std::vector<float> z = depthOf(after, s.look, detail, &is);
            return lift(s.look, before, S, z, &s.rough, &was, &is);
        };
        const Lift still = off(b, &s.rough, B, s.depth[1], s.face);
        std::printf("    split: plain base edge p99 A %.3f B %.3f max A %.2f B %.2f turned %% A %.4f B %.4f high A %.2f | detail not turned: lift p99 %.2f max %.1f (%zu, other %zu)\n", pa.p99, pb.p99, pa.longest, pb.longest,
                    pa.turned * 100, pb.turned * 100, heightOf(s.plain, s.plain, a, s.look, path, r, s.depth[0]), still.p99, still.most, still.far, still.other);
        if (strokes > 1) { // from which stroke on: all on the one standing picture, and each on a picture drawn from the mesh it finds
            for (const int k : {1, 2, 3, 5, 10}) {
                Mesh m = s.rough;
                const Stroked S = onPicture(m, s.rough, s.look, s.depth[1], path, r, strength, k);
                const Lift l = off(m, nullptr, S, s.depth[1], s.face);
                std::printf("    standing picture, %2d strokes: p99 %.2f max %.1f (%zu of %zu, other %zu)\n", k, l.p99, l.most, l.far, l.pixels, l.other);
            }
            Mesh m = s.rough;
            for (int k = 1; k <= strokes; ++k) {
                const Mesh was = m;
                std::vector<uint32_t> face;
                const std::vector<float> before = depthOf(was, s.look, nullptr, &face);
                const Stroked S = onPicture(m, was, s.look, before, k % 2 ? path : Path{path.to, path.from}, r, strength, 1);
                if (k > 3 && k != 5 && k != 10) continue;
                const Lift t = off(m, nullptr, S, before, face), u = off(m, &was, S, before, face);
                std::printf("    fresh picture, stroke %2d alone: p99 %.2f max %.1f (%zu of %zu, other %zu) | detail not turned: p99 %.2f max %.1f (%zu, other %zu)\n", k, t.p99, t.most, t.far, t.pixels, t.other, u.p99, u.most,
                            u.far, u.other);
            }
        }
    }
    std::fflush(stdout);
    if (folder) {
        const glm::vec2 lo = glm::min(path.from, path.to) - r * 1.3f - 8.0f, hi = glm::max(path.from, path.to) + r * 1.3f + 8.0f;
        const glm::ivec4 box(std::max(0, int(lo.x)), std::max(0, int(lo.y)), std::min(s.look.v.width, int(hi.x)), std::min(s.look.v.height, int(hi.y)));
        Image img;
        img.width = 4 * (box.z - box.x) + 12, img.height = box.w - box.y;
        img.rgba.assign(size_t(img.width) * size_t(img.height) * 4, 255);
        light(img, 0, s.look, s.depth[1], nullptr, 1.0f, box);
        light(img, 1, s.look, depthA, nullptr, 1.0f, box);
        light(img, 2, s.look, s.depth[1], &B.moved, B.perDepth, box);
        light(img, 3, s.look, afterB, nullptr, 1.0f, box);
        char name[128];
        std::snprintf(name, sizeof name, "/%s-r%.0f-i%.0f-x%d.png", shape.c_str(), double(edges), double(strength * 100.0f), strokes);
        std::string error;
        CHECK(img.savePng(std::string(folder) + name, error));
    }
    return missed;
}

// Must the picture turn the detail? One stroke's lift on the heights, the same with the detail on the normals it had before, and on the plain base.
void turning(const Scene& s, float edges, float strength) {
    const float r = edges * s.edge;
    Lift plain;
    {
        Mesh flat = s.plain;
        const Stroked F = onPicture(flat, s.plain, s.look, s.depth[0], s.path, r, strength, 1);
        plain = lift(s.look, s.depth[0], F, depthOf(flat, s.look));
    }
    Mesh b = s.rough;
    const Stroked B = onPicture(b, s.rough, s.look, s.depth[1], s.path, r, strength, 1);
    std::vector<uint32_t> face;
    std::vector<float> after = depthOf(b, s.look, nullptr, &face);
    const Lift turned = lift(s.look, s.depth[1], B, after, &s.rough, &s.face, &face);
    after = depthOf(b, s.look, &s.rough, &face);
    const Lift still = lift(s.look, s.depth[1], B, after, &s.rough, &s.face, &face);
    std::printf("  %-8s r %3.0f edges I %2.0f x1 | plain base: p99 %.2f max %.1f | with heights: p99 %.2f max %.1f (%zu of %zu, other %zu) | detail not turned: p99 %.2f max %.1f (%zu, other %zu)\n", s.name.c_str(), double(edges),
                double(strength * 100.0f), plain.p99, plain.most, turned.p99, turned.most, turned.far, turned.pixels, turned.other, still.p99, still.most, still.far, still.other);
    std::fflush(stdout);
}

double p99(std::vector<float>& v) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    return v[v.size() * 99 / 100];
}

// Where the lift comes from, one stroke, the detail on its old normals: how far the picture is from the bare base under the same pixel, how far the
// surface with its detail goes differently from that bare base (the detail carried along), and how far sideways the mesh went, all in pixels.
void carried(const Scene& s, float edges, float strength) {
    const float r = edges * s.edge;
    Mesh b = s.rough;
    const Stroked B = onPicture(b, s.rough, s.look, s.depth[1], s.path, r, strength, 1);
    Mesh bare = s.plain;
    bare.positions = b.positions, bare.normals = b.normals;
    const std::vector<float> after = depthOf(b, s.look, &s.rough), base = depthOf(bare, s.look);
    const std::vector<float>&was = s.depth[1], &baseWas = s.depth[0];
    std::vector<float> all, picture, detail, side;
    for (size_t i = 0; i < was.size(); ++i) {
        if (B.moved[i] == 0.0f || was[i] >= 1.0f || after[i] >= 1.0f || base[i] >= 1.0f || baseWas[i] >= 1.0f) continue;
        const float shown = -B.perDepth * std::log(s.look.distance(after[i]) / s.look.distance(was[i])), under = -B.perDepth * std::log(s.look.distance(base[i]) / s.look.distance(baseWas[i]));
        all.push_back(std::abs(shown - B.moved[i])), picture.push_back(std::abs(under - B.moved[i])), detail.push_back(std::abs(shown - under));
        const glm::uvec3 t = b.triangles[s.face[i]];
        glm::vec3 m(0.0f), at(0.0f);
        for (int k = 0; k < 3; ++k) m += (b.positions[t[k]] - s.rough.positions[t[k]]) / 3.0f, at += s.rough.positions[t[k]] / 3.0f;
        const glm::vec3 sight = glm::normalize(at - s.look.eye);
        side.push_back(glm::length(m - glm::dot(m, sight) * sight) * s.look.f / glm::dot(at - s.look.eye, s.look.forward));
    }
    const size_t n = all.size();
    std::printf("  %-8s r %3.0f edges I %2.0f x1 | detail not turned: p99 %.2f | picture to bare base %.2f | detail to bare base %.2f | sideways %.2f (%zu px)\n", s.name.c_str(), double(edges), double(strength * 100.0f), p99(all), p99(picture),
                p99(detail), p99(side), n);
    std::fflush(stdout);
}

// Ten strokes stretch the edges more than the brush on the mesh does, and only with heights: is it that a stroke is laid with the normals it began with?
void pieces(const Scene& s, float edges, float strength, int strokes) {
    const float r = edges * s.edge;
    for (const int n : {0, 1, 2, 4, 8}) { // (0: the brush on the mesh)
        Mesh m = s.rough;
        if (n) onPicture(m, s.rough, s.look, s.depth[1], s.path, r, strength, strokes, n);
        else onMesh(m, s.look, s.path, r, strength, strokes);
        const Result c = compare(s.rough, m);
        std::printf("  %-8s r %3.0f edges I %2.0f x%-2d | %s %d | edge p99 %.3f max %.2f turned %% %.4f high %.2f\n", s.name.c_str(), double(edges), double(strength * 100.0f), strokes, n ? "laid in" : "mesh", n, c.p99, c.longest,
                    c.turned * 100, heightOf(s.plain, s.rough, m, s.look, s.path, r, s.depth[0]));
        std::fflush(stdout);
    }
}

// What the brush on the mesh differs by from itself, its dabs shifted within a step, beside what the picture's stroke differs by: with heights and on the plain base.
void controls(const Scene& s, float edges, float strength, int strokes) {
    const float r = edges * s.edge;
    for (const bool rough : {true, false}) {
        const Mesh& was = rough ? s.rough : s.plain;
        for (const float shift : {0.0f, 0.2f, 0.4f, 0.6f, 0.8f, -1.0f}) { // (-1: the picture's stroke)
            Mesh m = was;
            glm::ivec2 dabs(0);
            if (shift < 0.0f) onPicture(m, was, s.look, s.depth[rough], s.path, r, strength, strokes);
            else dabs = onMesh(m, s.look, s.path, r, strength, strokes, shift);
            const Result c = compare(was, m);
            std::printf("  %-8s r %3.0f edges I %2.0f x%-2d | %s | %-11s | edge p99 %.3f max %.2f turned %% %.4f high %.2f | %d of %d dabs on the base, %zu fine triangles\n", s.name.c_str(), double(edges), double(strength * 100.0f), strokes,
                        rough ? "heights" : "plain  ", shift < 0.0f ? "picture" : shift == 0.0f ? "mesh" : ("mesh +" + std::to_string(shift).substr(0, 3)).c_str(), c.p99, c.longest, c.turned * 100,
                        heightOf(s.plain, was, m, s.look, s.path, r, s.depth[0]), dabs.x, dabs.y, c.triangles);
            std::fflush(stdout);
        }
    }
}

// A real model: places picked on its picture by what lies under the brush (`round` pixels).
struct Place {
    float score = 1e30f;
    int x = 0, y = 0;
};
Place findPlace(Shape shape, const Look& look, const std::vector<float>& depth, int round) {
    const int w = look.v.width, h = look.v.height, step = std::max(round / 8, 1);
    Place best;
    for (int y = round; y < h - round; y += round / 2)
        for (int x = round; x < w - round; x += round / 2) {
            if (depth[size_t(y) * size_t(w) + size_t(x)] >= 1.0f) continue;
            int off = 0, all = 0;
            double rough = 0;
            for (int j = -round; j < round; j += step)
                for (int i = -round; i < round; i += step) {
                    if (i * i + j * j > round * round) continue;
                    const size_t at = size_t(y + j) * size_t(w) + size_t(x + i);
                    ++all;
                    if (depth[at] >= 1.0f || depth[at + 1] >= 1.0f || depth[at + size_t(w)] >= 1.0f) {
                        ++off;
                        continue;
                    }
                    const float z = look.distance(depth[at]), a = (look.distance(depth[at + 1]) - z) / z * look.f, b = (look.distance(depth[at + size_t(w)]) - z) / z * look.f;
                    rough += std::min(double(a * a + b * b), 100.0);
                }
            const float share = float(off) / float(all), slope = float(std::sqrt(rough / double(std::max(all - off, 1))));
            float score;
            if (shape == Shape::Rim) score = std::abs(share - 0.4f);
            else if (share > 0.0f) continue;
            else score = shape == Shape::Skin ? slope : -slope;
            if (score < best.score) best = {score, x, y};
        }
    return best;
}

} // namespace

// Heights up to one base edge high, a brush of 16 and one of 40 base edges.
// The cases small enough for every run, and how many of them miss `what`.
int small(int what) {
    int missed = 0;
    for (const Shape shape : {Shape::Skin, Shape::Folds, Shape::Rim}) {
        const Scene s = makeScene(shape, 400, 2, 512);
        missed += (one(s, 16.0f, 0.5f, 2, nullptr, 1.0f) & what) != 0;
        missed += (one(s, 40.0f, 0.25f, 1, nullptr, 1.0f) & what) != 0;
    }
    return missed;
}

// The mesh a big brush leaves: edges, turned triangles and height as from the brush on the mesh, the heights bit for bit, no holes, undo and redo exact.
// The pen's place asked of the level (MeshRay), with the brush on the mesh's own search beside an outline, so that only the ray is another (as app/PicturePick.h).
class LookPick : public ScreenSculpt::Picker {
public:
    LookPick(const Look& look, const Mesh& mesh, const BVH& tree) : look_(look), mesh_(mesh), tree_(tree) { ray_.begin(mesh, tree); }
    bool holds() const override { return true; }
    bool pick(const ScreenSculpt::Dab& d, bool, ScreenSculpt::Picked& out) override {
        RayHit hit;
        const auto t0 = std::chrono::steady_clock::now();
        straight.push_back(ray_.cast(look_.eye, look_.ray(d.x, d.y), hit));
        casts.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        if (!pickNearCursor(d.x, d.y, d.radius, [&](float x, float y, RayHit& h) { return ray_.cast(look_.eye, look_.ray(x, y), h); }, hit)) return false;
        out.at = hit.position, out.radius = d.radius * glm::dot(hit.position - look_.eye, look_.forward) / look_.f;
        return true;
    }
    void laid(const ScreenSculpt::OnMesh& dab) override { ray_.add(dab); }
    void mirrored(const SymCopy& copy) override { ray_.mirror(copy); }
    void within(const glm::vec3& centre, float radius, const std::function<bool(uint32_t)>& keep, std::vector<uint32_t>& points, float) override {
        tree_.queryVertices(mesh_, centre, radius, points);
        std::erase_if(points, [&](uint32_t v) { return !keep(v); });
    }
    float moved(const glm::vec3& centre, float radius, size_t since = 0) const override { return ray_.moved(centre, radius, since); }
    size_t dabsLaid() const override { return ray_.dabsLaid(); }
    Stands point(uint32_t v) override {
        const MeshRay::At& at = ray_.at(v);
        return {at.x, at.normal, at.lean, at.weight, at.otherWeight, at.otherLean};
    }
    glm::vec3 place(uint32_t v) override { return ray_.place(v); }
    void ask(std::span<const uint32_t> points, const glm::vec3& centre, float radius) override { ray_.ask(points, centre, radius); }
    void normals(std::span<const uint32_t> points, glm::vec3* out) override { ray_.normals(points, out); }
    bool weighs() const override { return false; }
    std::vector<double> casts; // ms of each pen's own line
    std::vector<char> straight; // each dab: the pen's own line of sight met something (else a place beside it was looked for)

private:
    const Look& look_;
    const Mesh& mesh_;
    const BVH& tree_;
    MeshRay ray_;
};

void groundFor(ScreenSculpt& pic, const Scene& s, const ScreenSculpt::Dab& d) {
    size_t each = 1;
    while (s.rough.vertexCount() / each > (size_t(1) << 20)) each *= 2;
    pic.ground(s.rough, each, &d);
}

// One stroke's places, from the picture and asked of the level, each laid by the brush on the mesh with planes of its own: so only where the dabs stand differs.
void places(const Scene& s, float edges, float strength) {
    const float r = edges * s.edge;
    BVH tree;
    tree.build(s.rough);
    using Stood = std::vector<std::pair<glm::vec3, float>>;
    std::vector<char> straight, bare; // today's, each dab: the pen's own line of sight meets the level, and the bare base
    const auto stroke = [&](const Stood* at, Stood* kept) { // at: null, picked as the brush on the mesh does
        Mesh m = s.rough;
        BVH bvh;
        bvh.build(m);
        Sculptor sc;
        CHECK(sc.beginStroke(m, "Sculpt"));
        const float spacing = r * 0.15f, length = glm::distance(s.path.from, s.path.to);
        for (size_t k = 0; at ? k < at->size() : float(k) * spacing <= length; ++k) {
            DabParams d;
            if (at) d.center = (*at)[k].first, d.radius = (*at)[k].second;
            else {
                const glm::vec2 p = glm::mix(s.path.from, s.path.to, float(k) * spacing / length);
                RayHit hit;
                if (kept) straight.push_back(microRaycast(m, bvh, s.look.eye, s.look.ray(p.x, p.y), hit)), bare.push_back(bvh.raycast(m, s.look.eye, s.look.ray(p.x, p.y), hit));
                if (!pickNearCursor(p.x, p.y, r, [&](float x, float y, RayHit& h) { return microRaycast(m, bvh, s.look.eye, s.look.ray(x, y), h); }, hit)) continue;
                d.center = hit.position, d.radius = r * glm::dot(hit.position - s.look.eye, s.look.forward) / s.look.f;
            }
            if (kept) kept->emplace_back(d.center, d.radius);
            d.viewDir = s.look.forward, d.eye = s.look.eye, d.hasEye = true, d.pickDir = d.center - s.look.eye, d.strength = strength;
            sc.dab(m, bvh, BrushType::Standard, d, Symmetry{false, false, false});
        }
        sc.endStroke();
        return m;
    };
    const auto show = [&](const char* name, const Mesh& m) {
        const Result c = compare(s.rough, m);
        std::printf("  PLACES %-26s | edge p99 %.3f max %.2f turned %% %.6f of %zu\n", name, c.p99, c.longest, c.turned * 100, size_t(c.triangles));
        std::fflush(stdout);
    };
    std::printf("  %-8s r %3.0f edges I %2.0f x1, a pixel is %.2f base edges\n", s.name.c_str(), double(edges), double(strength * 100.0f), 1.0 / double(s.edge));
    Stood today;
    const Mesh real = stroke(nullptr, &today);
    show("today", real);
    CHECK(sameBits(stroke(&today, nullptr), real)); // (the control: today's places given back are today's stroke)
    for (const bool asks : {false, true}) {
        ScreenSculpt pic;
        CHECK(pic.begin(s.look.v, s.depth[1]));
        const auto picker = std::make_shared<LookPick>(s.look, s.rough, tree);
        if (asks) pic.pickWith(picker);
        ScreenSculpt::Dab d;
        d.x = s.path.from.x, d.y = s.path.from.y, d.radius = r, d.strength = strength;
        groundFor(pic, s, d);
        const float spacing = r * 0.15f, length = glm::distance(s.path.from, s.path.to);
        for (int k = 0; float(k) * spacing <= length; ++k) {
            const glm::vec2 p = glm::mix(s.path.from, s.path.to, float(k) * spacing / length);
            d.x = p.x, d.y = p.y;
            pic.dab(d);
        }
        Stood ours;
        for (const ScreenSculpt::OnMesh& one : pic.onMesh(nullptr, nullptr)) ours.emplace_back(one.kernel.center, one.kernel.r);
        std::printf("    %s: %zu dabs, today %zu, doubted %d, let go %d\n", asks ? "asked of the level" : "from the picture", ours.size(), today.size(), int(pic.doubted()), int(pic.letGo()));
        CHECK(ours.size() == today.size());
        for (size_t k = 0; k < std::min(ours.size(), today.size()); ++k) {
            const glm::vec3 way = ours[k].first - today[k].first, sight = glm::normalize(today[k].first - s.look.eye);
            const float deep = glm::dot(way, sight), edge = s.rough.micro->baseEdge;
            std::printf("      dab %2zu: off by %.2f edges (%.4f r), %+.2f in depth, %.2f sideways; radius %+.3f %%%s\n", k + 1, double(glm::length(way) / edge), double(glm::length(way) / today[k].second), double(deep / edge),
                        double(glm::length(way - sight * deep) / edge), double(ours[k].second / today[k].second - 1.0f) * 100.0,
                        !asks || k >= straight.size() || k >= picker->straight.size() || (straight[k] && bare[k] && picker->straight[k]) ? "" :
                        (std::string(" | the pen's own line meets: the bare base ") + (bare[k] ? "yes" : "no") + ", today's level " + (straight[k] ? "yes" : "no") + ", our ray " + (picker->straight[k] ? "yes" : "no")).c_str());
        }
        show(asks ? "asked of the level" : "from the picture", stroke(&ours, nullptr));
        ScreenSculpt::Scratch scratch;
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(s.rough, scratch, points, moves);
        Mesh m = s.rough;
        BVH bvh;
        bvh.build(m);
        Sculptor sc;
        CHECK(sc.beginStroke(m, "Sculpt"));
        sc.layMoves(m, bvh, points, moves);
        sc.endStroke();
        show(asks ? "asked, laid by us" : "picture, laid by us", m); // (places, planes and the laying all ours)
        std::printf("    %s\n", pic.layLog().c_str());
    }
}

// Whole strokes with asked places, ours altogether, each begun on a picture drawn from the mesh it finds (as one that waited is done again when it is laid).
void asked(const Scene& s, float edges, float strength, int strokes) {
    const float r = edges * s.edge, spacing = r * 0.15f, length = glm::distance(s.path.from, s.path.to);
    const auto show = [&](const char* name, const Mesh& m) {
        const Result c = compare(s.rough, m);
        std::printf("  ASKED %-8s r %3.0f edges I %2.0f x%-2d | %-20s | edge p99 %.3f max %.2f turned %% %.6f of %zu\n", s.name.c_str(), double(edges), double(strength * 100.0f), strokes, name, c.p99, c.longest, c.turned * 100,
                    size_t(c.triangles));
        std::fflush(stdout);
    };
    Mesh today = s.rough;
    onMesh(today, s.look, s.path, r, strength, strokes);
    show("today", today);
    Mesh m = s.rough;
    BVH bvh;
    bvh.build(m);
    Sculptor sc;
    ScreenSculpt::Scratch scratch;
    for (int k = 0; k < strokes; ++k) {
        BVH tree; // (the picker's own: the stroke before has moved the mesh)
        tree.build(m);
        const std::vector<float> depth = depthOf(m, s.look);
        ScreenSculpt pic;
        CHECK(pic.begin(s.look.v, depth));
        const auto picker = std::make_shared<LookPick>(s.look, m, tree);
        pic.pickWith(picker);
        ScreenSculpt::Dab d;
        const glm::vec2 first = k % 2 ? s.path.to : s.path.from;
        d.x = first.x, d.y = first.y, d.radius = r, d.strength = strength;
        size_t each = 1;
        while (m.vertexCount() / each > (size_t(1) << 20)) each *= 2;
        pic.ground(m, each, &d);
        for (int i = 0; float(i) * spacing <= length; ++i) {
            const float at = float(i) * spacing;
            const glm::vec2 p = glm::mix(s.path.from, s.path.to, (k % 2 ? length - at : at) / length);
            d.x = p.x, d.y = p.y;
            pic.dab(d);
        }
        CHECK(!pic.letGo());
        std::vector<uint32_t> points;
        std::vector<glm::vec3> moves;
        pic.lay(m, scratch, points, moves);
        CHECK(!points.empty());
        CHECK(sc.beginStroke(m, "Sculpt"));
        sc.layMoves(m, bvh, points, moves);
        sc.endStroke();
    }
    show("asked, laid by us", m);
}

// Clay on the level, ours altogether (places asked, planes and laying our own) with its memory and without, beside today's brush there, which has none.
// How high: the mean way toward the eye under the middle, and the farthest any base point went.
void clay(const Scene& s, float edges, float strength) {
    const float r = edges * s.edge;
    const glm::vec2 mid = 0.5f * (s.path.from + s.path.to), way = glm::normalize(s.path.to - s.path.from);
    struct Kind {
        const char* name;
        int strokes, dabs;
        float half; // the dabs go to and fro over this many radii to each side
    };
    for (const Kind& kind : {Kind{"one stroke", 1, 17, 1.2f}, Kind{"ten strokes", 10, 17, 1.2f}, Kind{"200 dabs", 1, 200, 0.6f}, Kind{"600 dabs", 1, 600, 0.6f}})
        for (const bool invert : {false, true}) {
            const auto placeOf = [&](int stroke, int k) {
                const float wide = 2.0f * kind.half, gone = std::fmod(0.15f * float(k), 2.0f * wide), at = (gone < wide ? gone : 2.0f * wide - gone) - kind.half;
                return mid + way * (r * (stroke % 2 ? -at : at));
            };
            double high[3] = {}, far[3] = {};
            int none[3] = {};
            for (int which = 0; which < 3; ++which) { // today's; with the memory; without
                Mesh m = s.rough;
                BVH bvh;
                bvh.build(m);
                Sculptor sc;
                for (int stroke = 0; stroke < kind.strokes; ++stroke) {
                    if (which == 0) {
                        CHECK(sc.beginStroke(m, "Sculpt"));
                        for (int k = 0; k < kind.dabs; ++k) {
                            const glm::vec2 p = placeOf(stroke, k);
                            RayHit hit;
                            if (!pickNearCursor(p.x, p.y, r, [&](float x, float y, RayHit& h) { return microRaycast(m, bvh, s.look.eye, s.look.ray(x, y), h); }, hit)) {
                                ++none[which];
                                continue;
                            }
                            DabParams d;
                            d.center = hit.position, d.viewDir = s.look.forward, d.eye = s.look.eye, d.hasEye = true, d.pickDir = hit.position - s.look.eye;
                            d.radius = r * glm::dot(hit.position - s.look.eye, s.look.forward) / s.look.f, d.strength = strength, d.invert = invert;
                            sc.dab(m, bvh, BrushType::Clay, d, Symmetry{false, false, false});
                        }
                        sc.endStroke();
                        continue;
                    }
                    ScreenSculpt::OnMesh::tryKeep = which == 1;
                    BVH tree;
                    tree.build(m);
                    const std::vector<float> depth = depthOf(m, s.look);
                    ScreenSculpt pic;
                    CHECK(pic.begin(s.look.v, depth));
                    pic.pickWith(std::make_shared<LookPick>(s.look, m, tree));
                    ScreenSculpt::Dab d;
                    const glm::vec2 first = placeOf(stroke, 0);
                    d.brush = BrushType::Clay, d.invert = invert, d.x = first.x, d.y = first.y, d.radius = r, d.strength = strength;
                    size_t each = 1;
                    while (m.vertexCount() / each > (size_t(1) << 20)) each *= 2;
                    pic.ground(m, each, &d);
                    for (int k = 0; k < kind.dabs; ++k) {
                        const glm::vec2 p = placeOf(stroke, k);
                        d.x = p.x, d.y = p.y;
                        none[which] += !pic.dab(d);
                    }
                    CHECK(!pic.letGo());
                    ScreenSculpt::Scratch scratch;
                    std::vector<uint32_t> points;
                    std::vector<glm::vec3> moves;
                    pic.lay(m, scratch, points, moves);
                    CHECK(sc.beginStroke(m, "Sculpt"));
                    sc.layMoves(m, bvh, points, moves);
                    sc.endStroke();
                }
                ScreenSculpt::OnMesh::tryKeep = true;
                high[which] = heightOf(s.plain, s.rough, m, s.look, {mid - way * r, mid + way * r}, r, s.depth[1]) / double(r);
                for (size_t v = 0; v < m.vertexCount(); ++v) far[which] = std::max(far[which], double(glm::distance(m.positions[v], s.rough.positions[v])));
                far[which] /= double(edges * s.rough.micro->baseEdge);
            }
            const auto off = [](double ours, double todays) { return (ours / todays - 1.0) * 100.0; };
            std::printf("  CLAY %-6s r %3.0f edges I %2.0f %s %-11s | middle, r: today's %.4f, memory %.4f (%+.1f %%), none %.4f (%+.1f %%) | farthest, r: %.4f, %.4f (%+.1f %%), %.4f (%+.1f %%) | dabs that met nothing %d %d %d\n", s.name.c_str(), double(edges),
                        double(strength * 100.0f), invert ? "carved" : "raised", kind.name, high[0], high[1], off(high[1], high[0]), high[2], off(high[2], high[0]), far[0], far[1], off(far[1], far[0]), far[2], off(far[2], far[0]), none[0], none[1], none[2]);
            std::fflush(stdout);
        }
}

// 200 dabs to and fro over one radius: which are refused beside the brush on the mesh, and what the stroke costs if it has to be done again.
void onePlace(const Scene& s, float edges, float strength) {
    const float r = edges * s.edge, step = 0.15f * r;
    const glm::vec2 middle = (s.path.from + s.path.to) * 0.5f, half = glm::normalize(s.path.to - s.path.from) * (0.5f * r), from = middle - half;
    const int once = int(r / step) + 1;
    BVH tree;
    tree.build(s.rough);
    const auto ms = [](std::chrono::steady_clock::time_point t0) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
    for (const bool asks : {false, true}) {
        ScreenSculpt pic;
        CHECK(pic.begin(s.look.v, s.depth[1]));
        const auto picker = std::make_shared<LookPick>(s.look, s.rough, tree);
        if (asks) pic.pickWith(picker);
        ScreenSculpt::Dab d;
        d.x = from.x, d.y = from.y, d.radius = r, d.strength = strength;
        groundFor(pic, s, d);
        Mesh today = s.rough;
        BVH bvh;
        bvh.build(today);
        Sculptor sc;
        CHECK(sc.beginStroke(today, "Sculpt"));
        int count[2][2] = {}, first = 0, doubted = 0;
        double pen = 0.0;
        for (int k = 0; k < 200; ++k) {
            const int lap = k / once, in = k % once;
            const glm::vec2 p = from + 2.0f * half * (float(lap % 2 ? once - 1 - in : in) * step / r);
            d.x = p.x, d.y = p.y;
            const auto t0 = std::chrono::steady_clock::now();
            const bool on = pic.dab(d);
            pen += ms(t0);
            if (pic.doubted() && !doubted) doubted = k + 1;
            RayHit hit;
            const bool onToday = pickNearCursor(p.x, p.y, r, [&](float x, float y, RayHit& h) { return microRaycast(today, bvh, s.look.eye, s.look.ray(x, y), h); }, hit);
            if (onToday) {
                DabParams q;
                q.center = hit.position, q.viewDir = s.look.forward, q.eye = s.look.eye, q.hasEye = true, q.pickDir = hit.position - s.look.eye;
                q.radius = r * glm::dot(hit.position - s.look.eye, s.look.forward) / s.look.f, q.strength = strength;
                sc.dab(today, bvh, BrushType::Standard, q, Symmetry{false, false, false});
            }
            ++count[!on][!onToday];
            if (on != onToday && !first) first = k + 1;
        }
        sc.endStroke();
        std::printf("  %-8s r %3.0f edges I %3.0f, 200 dabs on one place, %s: both lay %d, only we %d, only today %d, neither %d; first one apart: dab %d | doubted from dab %d on | the pen's dabs %.1f ms in all\n", s.name.c_str(), double(edges),
                    double(strength * 100.0f), asks ? "asked of the level" : "from the picture", count[0][0], count[0][1], count[1][0], count[1][1], first, doubted, pen);
        if (!picker->casts.empty()) {
            std::vector<double>& c = picker->casts;
            const double one = c[0], at43 = c[42];
            std::sort(c.begin(), c.end());
            std::printf("      the pen's own line: first %.2f ms, dab 43 %.2f, median %.2f, 95th %.2f, most %.2f\n", one, at43, c[c.size() / 2], c[c.size() * 95 / 100], c.back());
        }
        if (doubted) {
            ScreenSculpt anew;
            size_t each = 1;
            while (s.rough.vertexCount() / each > (size_t(1) << 20)) each *= 2;
            const auto t0 = std::chrono::steady_clock::now();
            const ScreenSculpt::Again how = pic.again(anew, s.rough, ScreenSculpt::Press{each, d, {}, false, {}, {}, {}, {}, {}}, [&](const glm::vec3& o, const glm::vec3& way, glm::vec3& at) {
                RayHit hit;
                if (!surfaceRaycast(s.rough, tree, o, way, hit)) return false;
                at = hit.position;
                return true;
            }, std::make_shared<LookPick>(s.look, s.rough, tree));
            std::printf("      done again: %s, %zu dabs, %.1f ms, doubted once more %d\n", how == ScreenSculpt::Again::Done ? "yes" : "NO", anew.dabs(), ms(t0), int(anew.doubted()));
        }
        std::fflush(stdout);
        if (asks) CHECK(count[1][0] == 0 && count[0][1] == 0);
    }
}

TEST(screen_sculpt_on_a_micro_level_moves_the_base_as_the_brush_does) {
    if (std::getenv("SF_SCREEN_MICRO") || std::getenv("SF_SCREEN_MICRO_LIFT")) return;
    CHECK(small(kShapeMissed) == 0);
}

// A stroke laid again gives the same bits: the normals are made new by the dab's number in the stroke, not by how many threads there are or what was laid before.
// A point held wholly stays where it is.
TEST(screen_sculpt_on_a_micro_level_laid_again_gives_the_same_bits) {
    if (std::getenv("SF_SCREEN_MICRO") || std::getenv("SF_SCREEN_MICRO_LIFT")) return;
    const Scene s = makeScene(Shape::Folds, 400, 2, 512);
    const auto draw = [&](ScreenSculpt& pic, float edges, int dabs) {
        CHECK(pic.begin(s.look.v, s.depth[1]));
        ScreenSculpt::Dab d;
        d.x = s.path.from.x, d.y = s.path.from.y, d.radius = edges * s.edge, d.strength = 0.5f;
        pic.ground(s.rough, 1, &d);
        const glm::vec2 way = glm::normalize(s.path.to - s.path.from);
        for (int k = 0; k < dabs; ++k) {
            const glm::vec2 p = s.path.from + way * (0.15f * d.radius * float(k));
            d.x = p.x, d.y = p.y;
            pic.dab(d);
        }
    };
    struct Moves {
        std::vector<uint32_t> points;
        std::vector<glm::vec3> by;
        bool operator==(const Moves&) const = default;
    };
    ScreenSculpt other;
    draw(other, 30.0f, 7);
    std::vector<float> held(s.rough.vertexCount());
    for (size_t v = 0; v < held.size(); ++v) held[v] = float(v % 1000) < 500.0f ? 0.0f : float(v % 1000 - 500) / 499.0f;
    for (const int dabs : {1, 4, 5, 13})
        for (const bool mask : {false, true}) {
            ScreenSculpt pic;
            draw(pic, 20.0f, dabs);
            const auto lay = [&](ScreenSculpt& what, ScreenSculpt::Scratch& scratch) {
                Moves out;
                if (mask) scratch.weights = held;
                what.lay(s.rough, scratch, out.points, out.by);
                CHECK(what.beyond() == 0);
                return out;
            };
            ScreenSculpt::Scratch fresh, used;
            const Moves first = lay(pic, fresh);
            CHECK(first.points.size() > 500);
            lay(other, used);
            CHECK(lay(pic, used) == first);
            ThreadPool::shared().setSerial(true);
            const Moves alone = lay(pic, used);
            ThreadPool::shared().setSerial(false);
            CHECK(alone == first);
            const std::vector<ScreenSculpt::OnMesh> dabbed = pic.onMesh(&s.rough, &used); // (a normal is made when a dab is about to ask for it: the same as all of them before every dab)
            const std::span<const float> weights = mask ? std::span<const float>(held) : std::span<const float>();
            Ride some(s.rough, weights, used.reached), every(s.rough, weights, used.reached);
            some.through(dabbed), every.through(dabbed, true);
            CHECK(some.feet == every.feet);
            if (mask)
                for (uint32_t v : first.points) CHECK(held[v] > 0.0f);
        }
}

// What a raising stroke laid on a Micro level promises on a round form: the base only rises, no spike or stair at the brush's edge, no face turned over.
TEST(screen_sculpt_on_a_micro_level_invariants_on_a_sphere) {
    if (std::getenv("SF_SCREEN_MICRO") || std::getenv("SF_SCREEN_MICRO_LIFT")) return;
    Mesh was = makeIcosphere(7);
    std::string error;
    CHECK(microDivide(was, 1, error));
    const float edge = was.micro->baseEdge;
    microNoise(was, edge, 0.25f / edge);
    mutableMicro(was).ensureTopology(was);
    Look look;
    look.set(glm::vec3(0.0f, 0.0f, 3.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), 0.8f, 512, 512, 0.1f, 10.0f);
    const std::vector<float> depth = depthOf(was, look);
    const float a = 0.3f, pixels = look.f / 2.0f; // (a unit where the sphere is nearest)
    const Path path{glm::vec2(look.pixel(glm::vec3(-a, 0.0f, std::sqrt(1.0f - a * a)))), glm::vec2(look.pixel(glm::vec3(a, 0.0f, std::sqrt(1.0f - a * a))))};
    for (const float edges : {20.0f, 40.0f}) {
        for (const bool sampled : {true, false}) {
            Mesh m = was;
            const Stroked s = onPicture(m, was, look, depth, path, edges * edge * pixels, 0.5f, 3, 1, sampled);
            std::vector<glm::vec3> centers;
            for (int k = 0; k <= 200; ++k) {
                const float x = glm::mix(-a, a, float(k) / 200.0f);
                centers.push_back(glm::vec3(x, 0.0f, std::sqrt(1.0f - x * x)));
            }
            const geom::EdgeReport e = geom::edgeOutliers(m, was.positions, centers, edges * edge, edge);
            const float rise = geom::maxRise(was.positions, m, was.normals), sink = geom::maxSink(was.positions, m, was.normals);
            std::printf("  sphere r %2.0f edges x3, planes %s: rises %.2f edges, sinks %.4f; at the brush's edge %d spikes of %d (worst %.3f), inside %.3f; turned %zu, against their neighbours %zu\n", double(edges), sampled ? "as the pen draws" : "at the end", double(rise / edge),
                        double(sink / edge), e.spikes, e.ring, double(e.worst), double(e.interior), geom::flippedFaces(was.positions, m), geom::invertedFaces(was.positions, m));
            CHECK(s.exact);
            CHECK(rise > edge);
            CHECK(sink < 0.001f * edge);
            CHECK(e.ring > 500 && e.spikes == 0);
            CHECK(geom::nonFinite(m) == 0);
            CHECK(geom::flippedFaces(was.positions, m) == 0);
            CHECK(geom::invertedFaces(was.positions, m) == 0);
        }
    }
}

// OPEN: what the picture showed when the pen lifts against that mesh (p99 1 px, 3 px at most, another surface at 0.01 % of the pixels). It misses: the picture
// goes along the line of sight, the mesh doesn't. The app keeps such strokes off the picture until this holds; then it belongs with the test above.
TEST(screen_sculpt_on_a_micro_level_shows_what_it_lays) {
    if (!std::getenv("SF_SCREEN_MICRO_LIFT")) return;
    CHECK(small(kLiftMissed) == 0);
}

TEST(screen_sculpt_on_a_micro_level_all_of_them) {
    const char* folder = std::getenv("SF_SCREEN_MICRO");
    if (!folder || !*folder) return;
    int missed = 0, all = 0;
    for (const Shape shape : {Shape::Skin, Shape::Folds, Shape::Rim}) {
        const Scene s = makeScene(shape, 1200, 2, 1024);
        for (const float edges : {16.0f, 40.0f, 120.0f})
            for (const float strength : {0.25f, 0.5f})
                for (const int strokes : {1, 10})
                    for (const float inside : {1.0f, 0.3f}) {
                        if (shape != Shape::Rim && inside < 1.0f) continue;
                        missed += one(s, edges, strength, strokes, folder, inside) != 0, ++all;
                    }
    }
    std::printf("  %d of %d missed\n", missed, all);
}

// Which way the brush on the mesh takes at 16 base edges, ten strokes on one place.
TEST(screen_sculpt_on_a_micro_level_at_the_narrowest_big_brush) {
    const char* folder = std::getenv("SF_SCREEN_MICRO");
    if (!folder || !*folder) return;
    for (const Shape shape : {Shape::Skin, Shape::Folds}) {
        const Scene s = makeScene(shape, 1200, 2, 1024);
        for (const float edges : {16.0f, 20.0f}) controls(s, edges, 0.5f, 10);
    }
}

// A model with real detail (lucy-sculpt450m), at places picked by rule: the whole model in view, and close enough to see its base's points.
TEST(screen_sculpt_on_a_real_micro_level) {
    const char* folder = std::getenv("SF_SCREEN_MICRO");
    const char* file = std::getenv("SF_SCREEN_MICRO_FILE");
    if (!folder || !*folder || !file || !*file) return;
    Scene s;
    {
        Document doc;
        std::string error;
        if (!loadProject(file, doc, error) || !doc.mesh.micro) {
            std::printf("  can't open %s: %s\n", file, error.c_str());
            CHECK(false);
            return;
        }
        s.rough = std::move(doc.mesh);
    }
    std::string error;
    s.plain = s.rough;
    microDelete(s.plain);
    CHECK(microDivide(s.plain, s.rough.micro->level, error));
    mutableMicro(s.rough).ensureTopology(s.rough), mutableMicro(s.plain).ensureTopology(s.plain);
    glm::vec3 lo(1e30f), hi(-1e30f);
    for (const glm::vec3& p : s.rough.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
    const glm::vec3 size = hi - lo, middle = 0.5f * (lo + hi);
    int tall = 0, thin = 0;
    for (int k = 1; k < 3; ++k) tall = size[k] > size[tall] ? k : tall, thin = size[k] < size[thin] ? k : thin;
    glm::vec3 up(0.0f), to(0.0f);
    up[tall] = to[thin] = 1.0f;
    const float edge = s.rough.micro->baseEdge, fov = 0.6f, back = size[tall] * 0.55f / std::tan(fov * 0.5f) + size[thin] * 0.5f;
    std::printf("  %zu base points, Micro %d, %zu fine triangles, heights up to %.2f base edges\n", s.rough.vertexCount(), s.rough.micro->level, microTriangleCount(s.rough),
                double(float(s.rough.micro->rangeMax) * s.rough.micro->step / edge));
    Look whole;
    whole.set(middle + to * back, middle, up, fov, 1920, 1080, back * 0.05f, back * 4.0f);
    const std::vector<float> seen = depthOf(s.rough, whole);
    int missed = 0, all = 0;
    const char* only = std::getenv("SF_SCREEN_MICRO_PART"); // turning, carried, controls, pieces; else the table
    const std::string part = only ? only : "";
    for (const Shape shape : {Shape::Skin, Shape::Folds, Shape::Rim}) {
        const Place far = findPlace(shape, whole, seen, 60);
        CHECK(far.score < 1e29f);
        const glm::vec3 ray = whole.ray(float(far.x) + 0.5f, float(far.y) + 0.5f);
        const float away = whole.distance(seen[size_t(far.y) * 1920 + size_t(far.x)]);
        const glm::vec3 on = whole.eye + ray * (away / glm::dot(ray, whole.forward));
        const auto run = [&](const Look& look, int x, int y, const char* name, std::initializer_list<glm::vec3> cases) { // edges, Intensity, strokes
            s.look = look, s.depth[0] = depthOf(s.plain, look), s.depth[1] = depthOf(s.rough, look, nullptr, &s.face);
            const float z = look.distance(s.depth[1][size_t(y) * size_t(look.v.width) + size_t(x)]);
            s.edge = edge * look.f / z, s.name = std::string(kShapes[int(shape)]) + name;
            for (const glm::vec3& c : cases) {
                const float half = 1.2f * c.x * s.edge;
                s.path.from = {float(x) + 0.5f - half, float(y) + 0.5f}, s.path.to = {float(x) + 0.5f + half, float(y) + 0.5f};
                if (!part.empty()) {
                    if (part == "turning" && c.z == 1.0f) turning(s, c.x, c.y);
                    if (part == "carried" && c.z == 1.0f) carried(s, c.x, c.y);
                    if (part == "pieces" && c.z > 1.0f) pieces(s, c.x, c.y, int(c.z));
                    if (part == "controls") controls(s, c.x, c.y, int(c.z));
                    if (part == "places" && c.z == 1.0f && c.x > 300.0f && shape != Shape::Folds) places(s, c.x, c.y);
                    if (part == "asked" && c.x < 300.0f) asked(s, c.x, c.y, int(c.z));
                    if (part == "clay" && c.z == 1.0f && c.x == 40.0f && shape != Shape::Rim) clay(s, c.x, c.y);
                    if (part == "oneplace" && c.z == 1.0f && c.x == 40.0f && shape == Shape::Rim) onePlace(s, c.x, 0.5f), onePlace(s, c.x, 1.0f);
                    continue;
                }
                missed += one(s, c.x, c.y, int(c.z), folder) != 0, ++all;
            }
        };
        const float perEdge = edge * whole.f / away;
        run(whole, far.x, far.y, "", {{120.0f / perEdge, 0.5f, 1.0f}});
        Look close;
        const float d = edge * whole.f / 2.0f; // (a base edge is 2 pixels wide)
        close.set(on - ray * d, on, up, fov, 1920, 1080, d * 0.05f, d + 2.0f * glm::length(size));
        run(close, 960, 540, "+", {{16.0f, 0.5f, 1.0f}, {20.0f, 0.5f, 1.0f}, {40.0f, 0.5f, 1.0f}, {40.0f, 0.25f, 10.0f}, {120.0f, 0.5f, 1.0f}});
    }
    std::printf("  %d of %d missed\n", missed, all);
}

namespace {

// Clay's dab where a line straight down meets the level, with the plane Sculptor::microBaseKernel takes there.
bool clayDab(const Mesh& m, const BVH& tree, const glm::vec3& from, float radius, bool invert, DabParams& p, ScreenSculpt::OnMesh& d) {
    const glm::vec3 way(0.0f, -1.0f, 0.0f);
    RayHit hit;
    if (!microRaycast(m, tree, from, way, hit)) return false;
    p.center = hit.position, p.viewDir = way, p.radius = radius, p.strength = 0.5f, p.invert = invert, p.strokeDelta = glm::vec3(0.0f, 0.0f, 1.0f);
    glm::dvec3 n(0.0), c(0.0);
    double w = 0.0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        glm::vec3 normal;
        const glm::vec3 x = microShownCorner(m, v, &normal);
        const float far = glm::distance(x, p.center);
        if (!(far < radius)) continue;
        const double f = brushFalloff(far, radius, p.focal);
        n += glm::dvec3(normal) * f, c += glm::dvec3(x) * f, w += f;
    }
    if (!(w > 0.0)) return false;
    d.kernel = PlaneKernel::forDab(BrushType::Clay, p, glm::vec3(glm::normalize(n)), glm::vec3(c / w));
    return true;
}

struct ClaySide {
    Mesh mesh;
    BVH tree;
    std::vector<glm::vec3> keeps;
    explicit ClaySide(const Mesh& level) : mesh(level) { tree.build(mesh), begin(); }
    void begin() { keeps.assign(mesh.vertexCount(), ScreenSculpt::Point{}.from); } // (a stroke's memory is its own)
    void take(const ScreenSculpt::OnMesh& d, bool keep) {
        ScreenSculpt::OnMesh::tryKeep = keep;
        dabbed(mesh, keeps, d);
        ScreenSculpt::OnMesh::tryKeep = true;
        tree.refitAll(mesh);
    }
};

float skinAt(const glm::vec3& p, float edge) { // three waves across one another, some three base edges long, half as high
    const float k = 6.2831853f / (3.0f * edge);
    return 0.5f * edge * (std::sin(k * p.x) + std::sin(k * (0.5f * p.x + 0.87f * p.z)) + std::sin(k * (0.5f * p.x - 0.87f * p.z)));
}

} // namespace

// Clay on open ground of a Micro level, against today's brush there (it weighs a point by where it is, however deep: on a level it keeps no place). With the memory a
// plain mesh's Clay has and without: fed today's own dabs, and finding places and planes on the level as its own dabs leave it, by nothing of the ray's.
// SF_CLAY_GROUND: all of it (minutes); else one stroke and 200 dabs on folds.
TEST(screen_sculpt_clay_on_a_levels_open_ground_is_as_high_as_todays) {
    const bool all = std::getenv("SF_CLAY_GROUND") != nullptr;
    const float radius = 0.2f, edge = 0.01f;
    struct Kind {
        const char* name;
        int strokes, dabs;
        float half;
    };
    const std::vector<Kind> kinds = all ? std::vector<Kind>{{"one stroke", 1, 17, 1.2f}, {"ten strokes", 10, 17, 1.2f}, {"200 dabs", 1, 200, 0.6f}, {"600 dabs", 1, 600, 0.6f}} : std::vector<Kind>{{"one stroke", 1, 17, 1.2f}, {"200 dabs", 1, 200, 0.6f}};
    for (const int ground : {0, 1, 2}) {
        if (!all && ground != 1) continue;
        Mesh level = makePlane(200, 2.0f);
        if (ground == 0) raised(level, 0.01f * radius, [](const glm::vec3&) { return 0.0f; });
        if (ground == 1) raised(level, 0.3f * radius, [&](const glm::vec3& p) { return 0.3f * radius * std::sin(6.2831853f * p.z / radius); });
        if (ground == 2) raised(level, 1.5f * edge, [&](const glm::vec3& p) { return skinAt(p, edge); });
        CHECK(radius >= Sculptor::kMicroBaseSpan * level.micro->baseEdge);
        for (const Kind& kind : kinds)
            for (const bool invert : {false, true}) {
                if (!all && invert) continue;
                ClaySide sides[5] = {ClaySide(level), ClaySide(level), ClaySide(level), ClaySide(level), ClaySide(level)}; // today's; its dabs with the memory, without; own dabs with, without
                Sculptor sc;
                int missed = 0;
                for (int stroke = 0; stroke < kind.strokes; ++stroke) {
                    CHECK(sc.beginStroke(sides[0].mesh, "Sculpt"));
                    for (ClaySide& s : sides) s.begin();
                    for (int k = 0; k < kind.dabs; ++k) {
                        const float wide = 2.0f * kind.half, gone = std::fmod(0.15f * float(k), 2.0f * wide), at = ((gone < wide ? gone : 2.0f * wide - gone) - kind.half) * (stroke % 2 ? -1.0f : 1.0f);
                        const glm::vec3 from(0.003f, 3.0f, 0.004f + at * radius);
                        DabParams p, unused;
                        ScreenSculpt::OnMesh todays, own;
                        if (!clayDab(sides[0].mesh, sides[0].tree, from, radius, invert, p, todays)) {
                            ++missed;
                            continue;
                        }
                        sc.dab(sides[0].mesh, sides[0].tree, BrushType::Clay, p, Symmetry{false, false, false});
                        for (int i = 1; i < 5; ++i) {
                            if (i > 2 && !clayDab(sides[i].mesh, sides[i].tree, from, radius, invert, unused, own)) {
                                ++missed;
                                continue;
                            }
                            sides[i].take(i > 2 ? own : todays, i % 2 == 1);
                        }
                    }
                    sc.endStroke();
                }
                double high[5] = {}, far[5] = {}, off[5] = {};
                for (int i = 0; i < 5; ++i) {
                    size_t n = 0;
                    for (size_t v = 0; v < level.vertexCount(); ++v) {
                        const glm::vec3 was = level.positions[v], is = sides[i].mesh.positions[v];
                        if (glm::length(glm::vec2(was.x, was.z)) < 0.15f * radius) high[i] += double(is.y - was.y), ++n;
                        far[i] = std::max(far[i], double(glm::distance(is, was) / radius)), off[i] = std::max(off[i], double(glm::distance(is, sides[0].mesh.positions[v]) / radius));
                    }
                    high[i] /= double(n) * double(radius);
                }
                const auto by = [](double ours, double todays) { return (ours / todays - 1.0) * 100.0; };
                std::printf("  CLAY %-5s %s %-11s | middle, r: today's %.4f, memory %.4f (%+.1f %%), none %.4f (%+.1f %%) | farthest, r: %.4f, %.4f (%+.1f %%), %.4f (%+.1f %%) | on today's dabs, off by: memory %.5f, none %.6f | %d missed\n",
                            ground == 0 ? "flat" : ground == 1 ? "folds" : "skin", invert ? "carved" : "raised", kind.name, high[0], high[3], by(high[3], high[0]), high[4], by(high[4], high[0]), far[0], far[3], by(far[3], far[0]), far[4], by(far[4], far[0]),
                            off[1], off[2], missed);
                std::fflush(stdout);
                CHECK(missed == 0);
                CHECK(std::abs(high[0]) > 0.0);
                CHECK(off[2] < 1e-3); // (the control: today's dabs, a point weighed by where it is, are today's stroke)
                CHECK(std::abs(by(high[3], high[0])) < 8.0 && std::abs(by(far[3], far[0])) < 8.0); // (no weaker than today's, nor stronger)
            }
    }
}

// Clay along a band whose walls lean out over the ground: at the foot and along the lip, 200 dabs to and fro. SF_CLAY_WALL=<folder>: pictures of it as it was, today's
// brush, ours with the memory, ours without. They are for the eye; what is held here is that the runaway a wall can bring is told in figures too.
TEST(screen_sculpt_clay_at_a_levels_steep_wall_in_pictures) {
    const char* folder = std::getenv("SF_CLAY_WALL");
    if (!folder) return;
    const float radius = 0.2f, edge = 0.01f, high = 0.3f, lean = 0.17f; // (a wall one and a half radii high, ten degrees out)
    Mesh level = makePlane(200, 2.0f);
    // x is the way along the band's outline: ground, wall, top, wall, ground; the corners rounded.
    const auto outline = [&](float s) {
        const float side = s < 0.0f ? -1.0f : 1.0f, a = std::abs(s);
        const glm::vec2 lip(0.2f, high), foot(0.2f - high * std::tan(lean), 0.0f);
        const float wall = glm::distance(lip, foot);
        const glm::vec2 at = a < 0.2f ? glm::vec2(a, high) : a < 0.2f + wall ? glm::mix(lip, foot, (a - 0.2f) / wall) : glm::vec2(foot.x + (a - 0.2f - wall), 0.0f);
        return glm::vec2(side * at.x, at.y);
    };
    for (glm::vec3& p : level.positions) {
        glm::vec2 sum(0.0f);
        for (int i = -8; i <= 8; ++i) sum += outline(p.x + 0.004f * float(i)) / 17.0f;
        p.x = sum.x, p.y = sum.y;
    }
    level.recomputeAllNormals();
    raised(level, 1.5f * edge, [&](const glm::vec3& p) { return 0.4f * skinAt(p, edge); });
    CHECK(radius >= Sculptor::kMicroBaseSpan * level.micro->baseEdge);
    Look look;
    look.set(glm::vec3(1.5f, 1.1f, 1.3f), glm::vec3(0.2f, 0.1f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), 0.55f, 900, 700, 0.1f, 10.0f);
    const std::vector<float> was = depthOf(level, look);
    for (const bool lip : {false, true})
        for (const bool invert : {false, true}) {
            ClaySide sides[3] = {ClaySide(level), ClaySide(level), ClaySide(level)}; // today's; with the memory; without
            Sculptor sc;
            CHECK(sc.beginStroke(sides[0].mesh, "Sculpt"));
            int missed = 0;
            for (int k = 0; k < 200; ++k) {
                const float gone = std::fmod(0.15f * float(k), 4.0f), at = (gone < 2.0f ? gone : 4.0f - gone) - 1.0f;
                const glm::vec3 from(lip ? 0.2f - 0.25f * radius : 0.2f + 0.35f * radius, 3.0f, 0.004f + at * radius);
                for (int i = 0; i < 3; ++i) {
                    DabParams p;
                    ScreenSculpt::OnMesh d;
                    if (!clayDab(sides[i].mesh, sides[i].tree, from, radius, invert, p, d)) ++missed;
                    else if (i == 0) sc.dab(sides[0].mesh, sides[0].tree, BrushType::Clay, p, Symmetry{false, false, false});
                    else sides[i].take(d, i == 1);
                }
            }
            sc.endStroke();
            const glm::ivec4 box(0, 0, look.v.width, look.v.height);
            Image img;
            img.width = 4 * box.z + 12, img.height = box.w;
            img.rgba.assign(size_t(img.width) * size_t(img.height) * 4, 255);
            light(img, 0, look, was, nullptr, 1.0f, box);
            std::printf("  CLAY wall, %s %s:", lip ? "lip" : "foot", invert ? "carved" : "raised");
            const char* names[3] = {"today's", "memory", "none"};
            for (int i = 0; i < 3; ++i) {
                const Mesh& m = sides[i].mesh;
                light(img, i + 1, look, depthOf(m, look), nullptr, 1.0f, box);
                float far = 0.0f;
                size_t turned = 0;
                for (size_t v = 0; v < m.vertexCount(); ++v) far = std::max(far, glm::distance(m.positions[v], level.positions[v]));
                for (size_t t = 0; t < m.triangleCount(); ++t) {
                    const auto normal = [&](const Mesh& of) { return glm::cross(of.positions[of.triangles[t].y] - of.positions[of.triangles[t].x], of.positions[of.triangles[t].z] - of.positions[of.triangles[t].x]); };
                    turned += glm::dot(normal(m), normal(level)) < 0.0f;
                }
                std::printf(" %s farthest %.3f r, %zu base triangles turned;", names[i], double(far / radius), turned);
            }
            std::printf(" %d missed\n", missed);
            std::fflush(stdout);
            std::string error;
            CHECK(img.savePng(std::string(folder) + "/clay-wall-" + (lip ? "lip" : "foot") + (invert ? "-carved" : "-raised") + ".png", error));
        }
}
