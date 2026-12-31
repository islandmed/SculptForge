// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptCover.h"

#include "core/ScreenSculptCells.h"

#include "core/Micro.h"
#include "core/Sculpt.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>

namespace sf {

namespace {
constexpr float kFacing = 0.1f; // (cosine; these two as Sculpt.cpp's kCoveredFacing and kVisibleLift)
constexpr float kLift = 0.03f;  // radii: the hair a ray starts above its point
constexpr float kOpen = 0.5f;   // of that hair: the picture says "not behind" only where it is this clear (its depth is along the axis and at a pixel's middle, the ray is not)
constexpr float kBeyond = 1.25f; // of a dab's reach: its place on the mesh may differ this much from the picture's (ScreenSculptLay's kOff)
constexpr int kTile = 16;         // pixels: rest() looks for skin a tile at a time
constexpr uint8_t kOwn = 1, kOther = 2; // what lies over a point at its spot: its own shell, another one
constexpr float kBeside = 0.02f; // radii more than its reach where its place is settled (ScreenSculptRay's balls have the same)

// Along the view's axis, what a depth buffer's value stands for.
float along(const glm::mat4& proj, float s) {
    const float a = proj[2][2], b = proj[3][2];
    return proj[3][3] == 1.0f ? (b - (2.0f * s - 1.0f)) / a : b / ((2.0f * s - 1.0f) + a);
}
} // namespace

float brushInMesh(const ScreenSculpt::View& v, std::span<const float> depth, float x, float y, float pixels) {
    const size_t n = size_t(std::max(v.width, 0)) * size_t(std::max(v.height, 0));
    if (n == 0 || depth.size() < n) return 0.0f;
    const bool ortho = v.proj[3][3] == 1.0f;
    float s = x >= 0.0f && y >= 0.0f && x < float(v.width) && y < float(v.height) ? depth[size_t(y) * size_t(v.width) + size_t(x)] : 1.0f;
    if (s >= 1.0f)
        for (size_t i = 0; i < n; ++i) s = std::min(s, depth[i]);
    const float f = v.proj[1][1] * 0.5f * float(v.height);
    return pixels * (ortho ? 1.0f : along(v.proj, std::min(s, 1.0f))) / f;
}

CoveredShells::CoveredShells(const Mesh& mesh, const BVH& bvh, const ScreenSculpt::View& v, std::shared_ptr<const std::vector<float>> depth,
                             std::shared_ptr<const Shells> shells, float brush, bool pixels)
    : mesh_(mesh), shownAt_(mesh), bvh_(bvh), v_(v), depth_(std::move(depth)), shells_(std::move(shells)), lift_(kLift * brush), ortho_(v.proj[3][3] == 1.0f) {
    const glm::mat4 back = glm::inverse(v.view);
    eye_ = glm::vec3(back[3]), axis_ = glm::normalize(glm::vec3(back[2])); // (axis: toward an orthographic eye)
    ok_ = shells_ && shells_->id.size() == mesh.positions.size() && mesh.normals.size() == mesh.positions.size() && v.width > 0 && v.height > 0 &&
          (!depth_ || depth_->size() >= size_t(v.width) * size_t(v.height));
    pixelsWanted_ = pixels, back_ = glm::inverse(v.proj * v.view);
}

CoveredShells::CoveredShells(const CoveredShells& of, std::shared_ptr<const std::vector<float>> depth)
    : mesh_(of.mesh_), shownAt_(of.mesh_), bvh_(of.bvh_), v_(of.v_), depth_(std::move(depth)), shells_(of.shells_), eye_(of.eye_), axis_(of.axis_), lift_(of.lift_), ortho_(of.ortho_),
      ok_(of.ok_ && shells_->id.size() == of.mesh_.positions.size() && of.mesh_.normals.size() == of.mesh_.positions.size()) {
    pixelsWanted_ = of.pixelsWanted_, back_ = of.back_;
}

CoveredShells::CoveredShells(const CoveredShells& of, const ScreenSculpt::View& v, float brush) : CoveredShells(of.mesh_, of.bvh_, v, nullptr, of.shells_, brush) {}

namespace {
uint32_t myPlace() { // of 64, one a thread
    static std::atomic<uint32_t> threads{0};
    thread_local const uint32_t mine = threads.fetch_add(1, std::memory_order_relaxed) % 64u;
    return mine;
}
} // namespace

struct CoveredShells::Kept {
    struct alignas(128) Place {
        std::mutex one; // (hardly ever waited for: a place is one thread's, or two's with more than 64)
        std::vector<Told> told;
    };
    std::array<Place, 64> places;
};

void CoveredShells::count(Count c) const {
    tallies_[myPlace()].of[c].fetch_add(1, std::memory_order_relaxed);
}

size_t CoveredShells::counted(Count c) const {
    size_t all = 0;
    for (const Tally& t : tallies_) all += t.of[c].load(std::memory_order_relaxed);
    return all;
}

std::string CoveredShells::counts() const {
    char text[300];
    std::snprintf(text, sizeof(text), "%u shells, %zu points asked: %zu away, %zu not behind the picture, %zu by their own ray, %zu covered, %zu pixels asked, %zu asked again for skin of their own in between or no cover at their spot (%zu free)", shells_ ? shells_->count : 0u, counted(Asked), counted(Away),
                  counted(Open), counted(Rays), counted(Found), counted(Pixels), counted(Skin), counted(Freed));
    return text;
}

void CoveredShells::layBegins() const {
    static_assert(sizeof(std::atomic<uint64_t>) == sizeof(uint64_t));
    if (!ok_ || !pixelsWanted_ || shownAt_.micro) return; // (on a Micro level the heights lie over what rest() finds in the tree: every point asks its own ray)
    // (calloc's pages: made as they are met)
    store_.reset(static_cast<std::atomic<uint64_t>*>(std::calloc(size_t(v_.width) * size_t(v_.height), sizeof(uint64_t))), std::free);
    kept_ = std::make_shared<Kept>();
}

CoveredShells::Front CoveredShells::front(int px, int py) const {
    std::atomic<uint64_t>& kept = store_.get()[size_t(py) * size_t(v_.width) + size_t(px)];
    uint64_t word = kept.load(std::memory_order_relaxed);
    if (word == 0) { // (two threads at once find the same)
        count(Pixels);
        const float nx = (float(px) + 0.5f) / float(v_.width) * 2.0f - 1.0f, ny = (float(py) + 0.5f) / float(v_.height) * 2.0f - 1.0f;
        const glm::vec4 a = back_ * glm::vec4(nx, ny, -1.0f, 1.0f), b = back_ * glm::vec4(nx, ny, 1.0f, 1.0f);
        const glm::vec3 from = glm::vec3(a) / a.w, way = glm::normalize(glm::vec3(b) / b.w - from);
        uint32_t shell = ~0u;
        float z = 0.0f;
        RayHit hit;
        if (surfaceRaycast(mesh_, bvh_, from, way, hit)) shell = shells_->id[mesh_.triangles[hit.triangle].x], z = -(v_.view * glm::vec4(hit.position, 1.0f)).z;
        word = uint64_t(shell == ~0u ? 1u : shell + 2u) << 32 | std::bit_cast<uint32_t>(z);
        kept.store(word, std::memory_order_relaxed);
    }
    const uint32_t shell = uint32_t(word >> 32);
    return {shell == 1u ? ~0u : shell - 2u, std::bit_cast<float>(uint32_t(word))};
}

// Nothing the picture shows at that pixel or at one of the eight round it lies in front of the point. One pixel alone misses what ends beside its middle: the
// point's own ray finds it, and a stroke that asked the picture left other points alone than the same one that asked by rays.
bool CoveredShells::openInPicture(float px, float py, float z) const {
    const int x = int(px), y = int(py), x0 = std::max(x - 1, 0), x1 = std::min(x + 1, v_.width - 1);
    for (int q = std::max(y - 1, 0), to = std::min(y + 1, v_.height - 1); q <= to; ++q)
        for (int p = x0; p <= x1; ++p) {
            const float s = (*depth_)[size_t(q) * size_t(v_.width) + size_t(p)];
            if (s < 1.0f && z > along(v_.proj, s) + kOpen * lift_) return false;
        }
    return true;
}

// True only where the pixel alone can tell. The pixel's ray goes through its middle, not through the point: a point in front of what it meets, its own shell there,
// a miss, another shell or a step round about: not told. (Whether a fold of the point's own skin lies in between is rest()'s to say.)
bool CoveredShells::coveredAtPixel(float px, float py, float z, uint32_t own) const {
    if (!store_ || own == ~0u || !(px >= 1.0f && py >= 1.0f && px < float(v_.width - 1) && py < float(v_.height - 1))) return false;
    const int x = int(px), y = int(py);
    const Front at = front(x, y);
    if (at.shell == ~0u || at.shell == own || !(z > at.z + lift_)) return false;
    for (const auto [dx, dy] : {std::pair{1, 0}, {0, 1}, {1, 1}, {1, -1}}) { // (both ways: a slanted face goes on evenly, a step doesn't)
        const Front a = front(x + dx, y + dy), b = front(x - dx, y - dy);
        if (a.shell != at.shell || b.shell != at.shell || std::abs(a.z + b.z - 2.0f * at.z) > lift_ || !(z > std::max(a.z, b.z) + lift_)) return false;
    }
    return true;
}

bool CoveredShells::operator()(uint32_t i) const { return ask(i, false); }
bool CoveredShells::atLay(uint32_t i) const { return ask(i, true); }

bool CoveredShells::ask(uint32_t i, bool pixels) const {
    if (!ok_ || i >= shells_->id.size()) return false;
    count(Asked);
    const glm::vec3 x = shownAt_(i);
    const glm::vec3 toward = ortho_ ? axis_ : glm::normalize(eye_ - x);
    if (!(glm::dot(mesh_.normals[i], toward) > kFacing)) {
        count(Away);
        return false;
    }
    // The picture first: what isn't behind it isn't covered. Outside the view it says nothing.
    const glm::vec4 in = v_.view * glm::vec4(x, 1.0f), clip = v_.proj * in;
    if (depth_ && clip.w > 0.0f) {
        const float px = (clip.x / clip.w * 0.5f + 0.5f) * float(v_.width), py = (clip.y / clip.w * 0.5f + 0.5f) * float(v_.height);
        if (px >= 0.0f && py >= 0.0f && px < float(v_.width) && py < float(v_.height)) {
            if (openInPicture(px, py, -in.z)) {
                count(Open);
                return false;
            }
        }
    }
    if (pixels && store_ && clip.w > 0.0f) {
        const Told t{i, (clip.x / clip.w * 0.5f + 0.5f) * float(v_.width), (clip.y / clip.w * 0.5f + 0.5f) * float(v_.height), -in.z};
        if (coveredAtPixel(t.x, t.y, t.z, shells_->id[i])) {
            Kept::Place& mine = kept_->places[myPlace()];
            const std::lock_guard lock(mine.one);
            mine.told.push_back(t);
            return false;
        }
    }
    return coveredByRay(i);
}

bool CoveredShells::coveredByRay(uint32_t i) const {
    count(Rays);
    const glm::vec3 x = shownAt_(i), toward = ortho_ ? axis_ : glm::normalize(eye_ - x);
    if (!rayCovers(i, x, toward, ortho_ ? -(v_.view * glm::vec4(x, 1.0f)).z : glm::distance(eye_, x))) return false;
    count(Found);
    return true;
}

bool CoveredShells::rayCovers(uint32_t i, const glm::vec3& x, const glm::vec3& toward, float away) const {
    const std::vector<uint32_t>& shell = shells_->id;
    RayHit hit;
    if (!surfaceRaycast(mesh_, bvh_, x + toward * lift_, toward, hit)) {
        // On a Micro level a ray that meets no bare base meets no height either: detail in front whose base lies behind the point is met from the eye.
        if (!shownAt_.micro || !surfaceRaycast(mesh_, bvh_, x + toward * away, -toward, hit) || !(hit.t < away - lift_)) return false;
    }
    const uint32_t other = shell[mesh_.triangles[hit.triangle].x];
    return other != ~0u && shell[i] != ~0u && other != shell[i]; // (its own surface: a fold stays)
}

// The point's way to the eye is one spot on the picture. So: every triangle between what covers the tile and the tile's points, from the tree, and what lies over each
// point at its very spot. Its own shell: looked for a little too wide all round (a hundredth of a pixel, a quarter of the lift). Another one: only where it surely is, and
// in front of where the point's ray begins (a torn cover has gaps narrower than a pixel). Whatever is left open costs a ray, never a wrong answer.
void CoveredShells::overTile(std::span<const Told> tile, std::span<uint8_t> over) const {
    constexpr float kWide = 0.01f;
    const float w = float(v_.width), h = float(v_.height), least = 0.25f * lift_;
    const int x0 = int(tile[0].x) / kTile * kTile, y0 = int(tile[0].y) / kTile * kTile;
    const auto cellOf = [&](const Told& t) { return size_t(int(t.y) - y0) * kTile + size_t(int(t.x) - x0); };
    constexpr size_t kCells = size_t(kTile) * kTile;
    // The points by pixel, the deepest of each, and what lies in front of any of them.
    std::array<uint32_t, kCells + 1> from{};
    std::array<float, kCells> deepest;
    deepest.fill(-std::numeric_limits<float>::infinity());
    float lid = std::numeric_limits<float>::infinity(), far = -lid;
    glm::vec2 lo(lid), hi(far);
    uint32_t only = shells_->id[tile[0].point]; // the points' shell; ~0u: several
    for (const Told& t : tile) {
        const size_t c = cellOf(t);
        if (from[c + 1]++ == 0)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) lid = std::min(lid, front(int(t.x) + dx, int(t.y) + dy).z);
        deepest[c] = std::max(deepest[c], t.z), far = std::max(far, t.z);
        lo = glm::min(lo, glm::vec2(t.x, t.y)), hi = glm::max(hi, glm::vec2(t.x, t.y));
        if (shells_->id[t.point] != only) only = ~0u;
    }
    for (size_t c = 0; c < kCells; ++c) from[c + 1] += from[c];
    std::vector<uint32_t> at(tile.size());
    {
        std::array<uint32_t, kCells + 1> next = from;
        for (uint32_t k = 0; k < tile.size(); ++k) at[next[cellOf(tile[k])]++] = k;
    }
    lo -= kWide, hi += kWide;
    // The tile's four sides, in the mesh's space: inside where not below 0.
    const glm::mat4 vp = v_.proj * v_.view;
    const auto row = [](const glm::mat4& m, int r) { return glm::vec4(m[0][r], m[1][r], m[2][r], m[3][r]); };
    const glm::vec4 rx = row(vp, 0), ry = row(vp, 1), rw = row(vp, 3), depth = -row(v_.view, 2);
    const glm::vec4 sides[4] = {rx - (lo.x / w * 2.0f - 1.0f) * rw, (hi.x / w * 2.0f - 1.0f) * rw - rx, ry - (lo.y / h * 2.0f - 1.0f) * rw, (hi.y / h * 2.0f - 1.0f) * rw - ry};
    const auto spot = [&](const glm::vec3& p, glm::vec2& s) {
        const glm::vec4 c = vp * glm::vec4(p, 1.0f);
        if (!(c.w > 0.0f)) return false;
        s = {(c.x / c.w * 0.5f + 0.5f) * w, (c.y / c.w * 0.5f + 0.5f) * h};
        return true;
    };
    // Calls one(cell) for the tile's pixels between two spots.
    const auto pixels = [&](const glm::vec2& a, const glm::vec2& b, auto&& one) {
        const int left = std::max(int(std::floor(std::max(a.x - kWide, float(x0)))) - x0, 0), right = std::min(int(std::floor(std::min(b.x + kWide, float(x0 + kTile)))) - x0, kTile - 1);
        const int low = std::max(int(std::floor(std::max(a.y - kWide, float(y0)))) - y0, 0), top = std::min(int(std::floor(std::min(b.y + kWide, float(y0 + kTile)))) - y0, kTile - 1);
        for (int y = low; y <= top; ++y)
            for (int x = left; x <= right; ++x) one(size_t(y) * kTile + size_t(x));
    };
    const auto reached = [&](const AABB& box) {
        const glm::vec3 mid = 0.5f * (box.min + box.max), half = 0.5f * (box.max - box.min);
        const auto most = [&](const glm::vec4& p) { return glm::dot(glm::vec3(p), mid) + glm::dot(glm::abs(glm::vec3(p)), half) + p.w; };
        for (const glm::vec4& s : sides)
            if (most(s) < 0.0f) return false;
        const float nearest = -most(-depth);
        if (most(depth) < lid - lift_ || nearest > far - least) return false;
        glm::vec2 a(std::numeric_limits<float>::infinity()), b(-a);
        for (int k = 0; k < 8; ++k) {
            glm::vec2 s;
            if (!spot({k & 1 ? box.max.x : box.min.x, k & 2 ? box.max.y : box.min.y, k & 4 ? box.max.z : box.min.z}, s)) return true;
            a = glm::min(a, s), b = glm::max(b, s);
        }
        bool any = false; // (most of the skin is the points' own, no nearer than they are)
        pixels(a, b, [&](size_t c) { any = any || nearest < deepest[c] - least; });
        return any;
    };
    size_t bare = tile.size(); // points with no other shell over them yet
    const auto triangle = [&](uint32_t id) {
        const glm::uvec3& t = mesh_.triangles[id];
        const uint32_t shell = shells_->id[t.x];
        if ((only != ~0u && shell != only && bare == 0) || mesh_.triangleHidden(id)) return;
        glm::vec2 s[3];
        glm::vec3 z;
        bool seen = true;
        for (int k = 0; k < 3; ++k) {
            const glm::vec3& p = mesh_.positions[t[k]];
            z[k] = glm::dot(depth, glm::vec4(p, 1.0f)), seen = spot(p, s[k]) && seen;
        }
        if (!seen) { // (it reaches past the eye: let every point ask)
            for (size_t k = 0; k < tile.size(); ++k) over[k] |= kOwn;
            return;
        }
        const float nearest = std::min({z.x, z.y, z.z}), farthest = std::max({z.x, z.y, z.z});
        if (farthest < lid - lift_) return;
        const auto cross = [](const glm::vec2& a, const glm::vec2& b) { return a.x * b.y - a.y * b.x; };
        const float area = cross(s[1] - s[0], s[2] - s[0]), side = area < 0.0f ? -1.0f : 1.0f;
        const glm::vec2 a = glm::min(glm::min(s[0], s[1]), s[2]), b = glm::max(glm::max(s[0], s[1]), s[2]);
        pixels(a, b, [&](size_t c) {
            if (!(nearest < deepest[c] - least)) return;
            for (uint32_t n = from[c]; n < from[c + 1]; ++n) {
                const Told& p = tile[at[n]];
                const bool own = shells_->id[p.point] == shell;
                const float before = p.z - (own ? least : 1.001f * lift_), wide = own ? kWide : 0.0f;
                if (over[at[n]] & (own ? kOwn : kOther) || !(nearest < before)) continue;
                const glm::vec2 q(p.x, p.y);
                if (q.x < a.x - wide || q.y < a.y - wide || q.x > b.x + wide || q.y > b.y + wide) continue;
                glm::vec3 part;
                bool in = true;
                for (int k = 0; k < 3 && in; ++k) {
                    const glm::vec2 &u = s[(k + 1) % 3], along = s[(k + 2) % 3] - u;
                    part[k] = side * cross(along, q - u);
                    in = part[k] >= -wide * glm::length(along);
                }
                if (!in) continue;
                part = glm::max(part, 0.0f);
                const float all = part.x + part.y + part.z; // (seen from its edge: as near as it gets)
                if (!(all > 0.0f) && !own) continue;
                const float deep = !(all > 0.0f) ? nearest : ortho_ ? glm::dot(part, z) / all : all / glm::dot(part, 1.0f / z);
                if (!(std::clamp(deep, nearest, farthest) < before)) continue;
                over[at[n]] |= own ? kOwn : kOther;
                if (!own) --bare;
            }
        });
    };
    if (bvh_.nodeCount() == 0) return;
    std::vector<uint32_t> open{0};
    while (!open.empty()) {
        const uint32_t node = open.back();
        open.pop_back();
        if (!reached(bvh_.nodeBox(node))) continue;
        if (bvh_.isInner(node)) open.push_back(bvh_.leftChild(node)), open.push_back(bvh_.leftChild(node) + 1);
        else for (const uint32_t id : bvh_.leafTriangles(node)) triangle(id);
    }
}

std::vector<uint32_t> CoveredShells::rest(const std::function<bool()>& stopped) const {
    std::vector<uint32_t> out;
    if (!kept_) return out;
    size_t n = 0;
    for (const Kept::Place& p : kept_->places) n += p.told.size();
    // Tile by tile.
    const size_t across = size_t(v_.width) / kTile + 1, tiles = across * (size_t(v_.height) / kTile + 1);
    const auto tileOf = [&](const Told& t) { return size_t(int(t.y) / kTile) * across + size_t(int(t.x) / kTile); };
    std::vector<uint32_t> from(tiles + 1, 0);
    for (const Kept::Place& p : kept_->places)
        for (const Told& t : p.told) ++from[tileOf(t) + 1];
    std::vector<uint32_t> used;
    for (size_t t = 0; t < tiles; ++t) {
        if (from[t + 1]) used.push_back(uint32_t(t));
        from[t + 1] += from[t];
    }
    std::vector<Told> told(n);
    {
        std::vector<uint32_t> next(from.begin(), from.end() - 1);
        for (const Kept::Place& p : kept_->places)
            for (const Told& t : p.told) told[next[tileOf(t)]++] = t;
    }
    kept_.reset();
    std::vector<uint8_t> free(n, 0);
    std::atomic<bool> stop{false};
    poolFor(used.size(), [&](size_t b, size_t e) {
        for (size_t u = b; u < e; ++u) {
            if (stop.load(std::memory_order_relaxed) || (stopped && stopped())) {
                stop = true;
                return;
            }
            const size_t at = from[used[u]], count_ = from[used[u] + 1] - at;
            const std::span<uint8_t> mine(free.data() + at, count_);
            overTile({told.data() + at, count_}, mine);
            for (size_t k = 0; k < count_; ++k) {
                if (mine[k] == kOther) { // (covered, and nothing of its own in between)
                    mine[k] = 0;
                    count(Found);
                    continue;
                }
                count(Skin);
                mine[k] = !coveredByRay(told[at + k].point);
                if (mine[k]) count(Freed);
            }
        }
    }, 1);
    if (stop) return out;
    out.reserve(n);
    for (size_t k = 0; k < n; ++k)
        if (!free[k]) out.push_back(told[k].point);
    return out;
}

ScreenSculpt::View viewOfImage(ScreenSculpt::View v, const SymCopy& copy) {
    glm::mat4 turn(copy.m);
    turn[3] = glm::vec4(copy.point(glm::vec3(0.0f)), 1.0f);
    v.view = v.view * glm::inverse(turn); // (its eye is the copy of the eye)
    return v;
}

CoveredSides coveredSides(const Mesh& mesh, const BVH& bvh, const ScreenSculpt::View& v, std::shared_ptr<const std::vector<float>> depth, std::shared_ptr<const Shells> shells, float brush,
                          const SymCopy* copy) {
    if (!copy) return {std::make_shared<const CoveredShells>(mesh, bvh, v, std::move(depth), std::move(shells), brush), nullptr};
    return {std::make_shared<const CoveredShells>(mesh, bvh, v, nullptr, shells, brush), std::make_shared<const CoveredShells>(mesh, bvh, viewOfImage(v, *copy), nullptr, shells, brush)};
}

ScreenSculpt::Covering ScreenSculpt::coverAnew(std::span<const uint32_t> shells, float lift, const Weight& held, const View* image) {
    Covering all;
    if (!ground_ || !(lift > 0.0f)) return all;
    Ground& g = *ground_;
    const size_t n = g.pos.size();
    g.asked.reset(); // (the old view's answers)
    constexpr size_t kShare = 1 << 14;
    constexpr float kRoom = 0.25f, kFull = 6.0f, kFar = std::numeric_limits<float>::max(); // of the view on each side of it; points a cell holds on average
    constexpr int kRings = 6; // cells round a point's own
    constexpr uint32_t kNowhere = ~0u, kFree = ~0u, kUnknown = ~0u - 1;
    const auto shellOf = [&](size_t i) { return g.who[i] < shells.size() ? shells[g.who[i]] : ~0u; };
    const bool drawn = z0_.size() == size_t(v_.width) * size_t(v_.height);
    // What covers each point: one of the points, or nothing. `shown`: this picture's own eye; `asks`: 0 not this one, 1 by any point, 2 only by such as `by` says (empty: all, by any).
    const auto look = [&](const View& v, bool shown, const std::function<int(size_t)>& asks, const std::function<bool(size_t)>& by) {
        // What the search reads of the points, side by side cell by cell: it goes through millions, and looked up by number each is somewhere else in memory.
        struct Item {
            float x, y, z;
            uint32_t shell;
            uint32_t o : 31, named : 1; // named: one of those `by` says
        };
        std::vector<uint32_t> from, answer(n, kFree);
        // (Not cleared first: every place is written before it is read, by all threads.)
        const auto cell = std::make_unique_for_overwrite<uint32_t[]>(n);
        const auto spot = std::make_unique_for_overwrite<glm::vec3[]>(n); // on the picture, and how deep
        const auto items = std::make_unique_for_overwrite<Item[]>(n);
        const float w = float(v.width), h = float(v.height);
        const bool ortho = v.proj[3][3] == 1.0f;
        const glm::mat4 back = glm::inverse(v.view), way = v.proj * v.view;
        const glm::vec3 eye(back[3]), axis = glm::normalize(glm::vec3(back[2]));
        std::atomic<size_t> inside{0};
        poolFor(n, [&](size_t b, size_t e) {
            size_t here = 0;
            for (size_t i = b; i < e; ++i) {
                const glm::vec4 c = way * glm::vec4(g.pos[i], 1.0f);
                spot[i] = c.w > 0.0f ? glm::vec3((c.x / c.w * 0.5f + 0.5f) * w, (c.y / c.w * 0.5f + 0.5f) * h, -(v.view * glm::vec4(g.pos[i], 1.0f)).z) : glm::vec3(-1e9f);
                here += spot[i].x >= -kRoom * w && spot[i].x < (1.0f + kRoom) * w && spot[i].y >= -kRoom * h && spot[i].y < (1.0f + kRoom) * h;
            }
            inside += here;
        }, kShare);
        const float wide = (1.0f + 2.0f * kRoom) * w, high = (1.0f + 2.0f * kRoom) * h, size = std::clamp(std::sqrt(kFull * wide * high / float(std::max<size_t>(inside, 1))), 2.0f, std::max(w, h));
        const int nx = int(wide / size) + 1, ny = int(high / size) + 1;
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                const float x = (spot[i].x + kRoom * w) / size, y = (spot[i].y + kRoom * h) / size;
                cell[i] = x >= 0.0f && y >= 0.0f && x < float(nx) && y < float(ny) ? uint32_t(int(y) * nx + int(x)) : kNowhere;
            }
        }, kShare);
        // (Counted and filled by all threads at once; within a cell the points then stand in no order, which the next step makes good.)
        const size_t cellCount = size_t(nx) * size_t(ny);
        std::vector<std::atomic<uint32_t>> next(cellCount);
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i)
                if (cell[i] != kNowhere) next[cell[i]].fetch_add(1, std::memory_order_relaxed);
        }, kShare);
        from.assign(cellCount + 1, 0);
        for (size_t c = 0; c < cellCount; ++c) from[c + 1] = from[c] + next[c].load(std::memory_order_relaxed), next[c].store(from[c], std::memory_order_relaxed);
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i)
                if (cell[i] != kNowhere) items[next[cell[i]].fetch_add(1, std::memory_order_relaxed)] = {spot[i].x, spot[i].y, spot[i].z, shellOf(i), uint32_t(i) & 0x7fffffffu, by && by(i) ? 1u : 0u};
        }, kShare);
        // Of a cell one point of each shell, quarter and layer: the layers of the model lie behind each other, and a cell in the thick of it may hold hundreds of points.
        const float least = std::max(lift, ortho ? 2.0f * size / (0.5f * w * v.proj[0][0]) : 0.0f), step = ortho ? 0.0f : 2.0f * size / (0.5f * w * v.proj[0][0]); // how thick a layer is (seen by an eye: by its distance)
        std::vector<uint32_t> until(from.size() - 1);
        poolFor(until.size(), [&](size_t b, size_t e) {
            struct Kept {
                uint64_t key; // shell, layer, one of those `by` names, quarter
                uint32_t o, at;
                bool operator<(const Kept& a) const { return key != a.key ? key < a.key : o < a.o; }
            };
            std::vector<Kept> kept;
            std::vector<Item> stay;
            for (size_t c = b; c < e; ++c) {
                until[c] = from[c + 1];
                Item* const mine = items.get() + from[c];
                size_t count = from[c + 1] - from[c];
                if (count > 8) {
                    kept.clear(), stay.clear();
                    const float mx = (float(c % size_t(nx)) + 0.5f) * size - kRoom * w, my = (float(c / size_t(nx)) + 0.5f) * size - kRoom * h;
                    float near2 = kFar;
                    for (size_t k = 0; k < count; ++k) near2 = std::min(near2, mine[k].z);
                    const float thick = std::max(least, step * near2);
                    for (size_t k = 0; k < count; ++k) {
                        const Item& a = mine[k];
                        if (a.shell == ~0u) continue;
                        const uint32_t layer = uint32_t(std::min((a.z - near2) / thick, 1e6f));
                        kept.push_back({uint64_t(a.shell) << 32 | (layer << 3 | (a.named ? 4u : 0u) | (a.x < mx ? 1u : 0u) | (a.y < my ? 2u : 0u)), a.o, uint32_t(k)});
                    }
                    std::sort(kept.begin(), kept.end());
                    for (size_t k = 0; k < kept.size(); ++k)
                        if (k == 0 || kept[k].key != kept[k - 1].key) stay.push_back(mine[kept[k].at]);
                    std::copy(stay.begin(), stay.end(), mine);
                    count = stay.size(), until[c] = from[c] + uint32_t(count);
                }
                // The nearest to the eye first: the search stops at the point's own depth.
                std::sort(mine, mine + count, [](const Item& a, const Item& b) { return a.z != b.z ? a.z < b.z : a.o < b.o; });
            }
        }, 1 << 10);
        // By squares of kRings cells: how near to the eye one shell there comes, and how near all others do. Most points have only their own round about.
        struct Block {
            uint32_t shell = ~0u;
            float one = std::numeric_limits<float>::max(), rest = std::numeric_limits<float>::max();
        };
        const int bx = nx / kRings + 1, bh = ny / kRings + 1;
        std::vector<Block> blocks(size_t(bx) * size_t(bh)), few(by ? blocks.size() : 0); // (few: of those `by` names)
        poolFor(size_t(bh), [&](size_t b, size_t e) {
            const auto put = [](Block& to, uint32_t shell, float z) {
                if (to.shell == ~0u) to.shell = shell;
                float& nearest = to.shell == shell ? to.one : to.rest;
                nearest = std::min(nearest, z);
            };
            for (int q = int(b) * kRings, end = std::min(int(e) * kRings, ny); q < end; ++q)
                for (int r = 0; r < nx; ++r) {
                    const size_t c = size_t(q) * size_t(nx) + size_t(r), at = size_t(q / kRings) * size_t(bx) + size_t(r / kRings);
                    for (uint32_t k = from[c]; k < until[c]; ++k) {
                        const Item& a = items[k];
                        if (a.shell == ~0u) continue;
                        put(blocks[at], a.shell, a.z);
                        if (a.named) put(few[at], a.shell, a.z);
                    }
                }
        }, 1);
        // Each square with its eight neighbours, so a point asks one place: no other shell nearer there than the point is, and nothing covers it.
        const auto merged = [&](const std::vector<Block>& of) {
            std::vector<Block> to(of.size());
            if (of.empty()) return to;
            for (int q = 0; q < bh; ++q)
                for (int r = 0; r < bx; ++r) {
                    Block& all9 = to[size_t(q) * size_t(bx) + size_t(r)];
                    for (int y = std::max(q - 1, 0); y <= std::min(q + 1, bh - 1); ++y)
                        for (int x = std::max(r - 1, 0); x <= std::min(r + 1, bx - 1); ++x) {
                            const Block& a = of[size_t(y) * size_t(bx) + size_t(x)];
                            if (a.shell == ~0u) continue;
                            if (all9.shell == ~0u) all9.shell = a.shell;
                            float& nearest = all9.shell == a.shell ? all9.one : all9.rest;
                            nearest = std::min(nearest, a.one), all9.rest = std::min(all9.rest, a.rest); // (its rest may hold the first shell too: then a point looks in vain, no more)
                        }
                }
            return to;
        };
        blocks = merged(blocks), few = merged(few);
        std::atomic<size_t> looked{0};
        poolFor(n, [&](size_t b, size_t e) {
            size_t here = 0;
            struct Near {
                float off, z;
                uint32_t o; // kNowhere: of the point's own shell
                int quarter;
                glm::vec2 to; // on the picture, from the point
            };
            std::vector<Near> near;
            for (size_t i = b; i < e; ++i) {
                const int how = asks ? asks(i) : 1;
                if (how == 0) continue;
                const uint32_t own = shellOf(i);
                if (cell[i] != kNowhere) { // (first of all: it lets most points go)
                    const Block& at = (how == 2 ? few : blocks)[size_t(cell[i] / uint32_t(nx) / uint32_t(kRings)) * size_t(bx) + size_t(cell[i] % uint32_t(nx) / uint32_t(kRings))];
                    const float nearest = spot[i].z - lift;
                    if (!(at.rest < nearest || (at.shell != own && at.one < nearest))) continue;
                }
                const float facing = glm::dot(g.nrm[i], ortho ? axis : glm::normalize(eye - g.pos[i]));
                if (own == ~0u || !(facing > kFacing)) continue;
                if (cell[i] == kNowhere) {
                    answer[i] = kUnknown;
                    continue;
                }
                // The way from the point to the eye: the first surface on it decides, as for the ray, not the foremost one, which is what the drawing shows. A lid, the eyeball
                // under it and the skin behind that: the drawing shows the lid, of the skin's own shell, but the ball covers the skin. So the drawing says only THAT something
                // lies in front, and the points round about, a layer lying all round the way, what comes first.
                const float x = spot[i].x, y = spot[i].y, before = spot[i].z - lift;
                const int cx = int(cell[i] % uint32_t(nx)), cy = int(cell[i] / uint32_t(nx));
                float drawnAt = kFar;
                const bool shows = shown && x >= 0.0f && y >= 0.0f && x < w && y < h;
                if (shows) {
                    const float z = z0_[size_t(int(y)) * size_t(v_.width) + size_t(int(x))];
                    if (!(z > kBackground)) continue;
                    drawnAt = ortho_ ? d0_ - z / f_ : d0_ * std::exp(-z / f_);
                    if (!(drawnAt < before)) continue;
                }
                near.clear();
                float round[2][4] = {{kFar, kFar, kFar, kFar}, {kFar, kFar, kFar, kFar}}; // how far off the next one is in each quarter: of its own shell, of others
                const auto reach = [&](int whose) { return *std::max_element(round[whose], round[whose] + 4); }; // (points on two sides alone go over what lies beside a rim, too)
                float closed[2] = {kFar, kFar}; // reach() of each
                for (int ring = 0, last = shows ? kRings : 1; ring <= last; ++ring) {
                    for (int q = std::max(cy - ring, 0); q <= std::min(cy + ring, ny - 1); ++q)
                        for (int r = cx - ring; r <= cx + ring; r += std::abs(q - cy) == ring ? 1 : 2 * ring) {
                            if (r < 0 || r >= nx) continue;
                            const size_t c = size_t(q) * size_t(nx) + size_t(r);
                            for (uint32_t k = from[c]; k < until[c]; ++k) {
                                const Item& it = items[k];
                                ++here;
                                if (!(it.z < before)) break; // (so are all after it)
                                const uint32_t o = it.o, shell = it.shell;
                                if (o == i || shell == ~0u) continue;
                                // (Farther off than its layer is closed all round already: nothing it could change, now or later.)
                                const glm::vec2 to(it.x - x, it.y - y);
                                const float off = glm::dot(to, to);
                                const int whose = shell != own;
                                if (off > closed[whose]) continue;
                                if (!whose) { // (not the slope it lies on, nor a hollow's sides: what lies on the way itself rises from the point's plane by `facing` of its distance)
                                    const glm::vec3 there = g.pos[o] - g.pos[i];
                                    const float up = glm::dot(there, g.nrm[i]);
                                    if (!(up > 0.0f && up > 0.5f * facing * glm::length(there))) continue;
                                } else if (how == 2 && !it.named) continue;
                                const int quarter = (to.x < 0.0f ? 1 : 0) + (to.y < 0.0f ? 2 : 0);
                                if (off < round[whose][quarter]) round[whose][quarter] = off, closed[whose] = reach(whose);
                                near.push_back({off, it.z, whose ? o : kNowhere, quarter, to});
                            }
                        }
                    // (What covers it is found: a layer of its own comes before that only if it closes hardly farther out. Most points have none, and would look at every ring for it.)
                    if (closed[1] <= float(ring) * size * float(ring) * size) last = std::min(last, 2 * ring + 1);
                    // (Nothing in a farther ring is nearer than this.)
                    if (const float sure = float(ring) * size; std::max(closed[0], closed[1]) <= sure * sure) break;
                }
                const float most = shows ? kFar : 2.25f * size * size; // (no drawing: no farther than points stand apart)
                // How deep a layer goes over it: the next one to the point that has points in every quarter. (Not the deepest point round about: of a wall slanting away
                // beside it that is always one next to the point, and the ball before the point would never come first.)
                float each[2][4] = {{-kFar, -kFar, -kFar, -kFar}, {-kFar, -kFar, -kFar, -kFar}}, next2 = kFar, coverOff = kFar;
                uint32_t cover = kFree, nextOne = kNowhere;
                for (const Near& a : near) {
                    const int whose = a.o != kNowhere;
                    if (a.off < next2) next2 = a.off, nextOne = a.o;
                    const float r = closed[whose];
                    if (!(r < kFar && r <= most) || a.off > r) continue;
                    each[whose][a.quarter] = std::max(each[whose][a.quarter], a.z);
                    if (whose && a.off < coverOff) coverOff = a.off, cover = a.o;
                }
                const float deep[2] = {*std::min_element(each[0], each[0] + 4), *std::min_element(each[1], each[1] + 4)};
                if (cover != kFree) { // (at a seam nobody can tell: free, as whatever isn't known)
                    if (deep[1] > deep[0] + 0.25f * lift) answer[i] = cover;
                    else if (deep[1] > deep[0] - 0.25f * lift) answer[i] = kUnknown;
                } else if (!shows && !(deep[0] > -kFar)) {
                    // One quarter empty, at a rim: still under it if it lies inside the outline of the points round about, no gap of half a turn between two of them.
                    const auto none = [&](int k) { return !(round[1][k] <= most); };
                    const int empty = none(0) ? 0 : none(1) ? 1 : none(2) ? 2 : 3;
                    if (none(empty) && int(none(0)) + none(1) + none(2) + none(3) == 1) {
                        // How far past the empty quarter's two sides the next points are: as slopes, so a gap of half a turn is where one is the other's inverse.
                        const glm::vec2 into((empty & 1) ? -1.0f : 1.0f, (empty & 2) ? -1.0f : 1.0f);
                        glm::vec2 past(kFar);
                        for (const Near& a : near) {
                            if (a.o == kNowhere || a.off > most) continue;
                            const glm::vec2 at = a.to * into; // (the empty quarter is both > 0)
                            if (at.x > 0.0f) past.x = std::min(past.x, -at.y / at.x);
                            else if (at.y > 0.0f) past.y = std::min(past.y, -at.x / at.y);
                        }
                        if (past.x * past.y < 1.0f) answer[i] = nextOne;
                    }
                } else if (shows && !(deep[0] > -kFar)) { // (beside a rim: the next one, if it is nearer to what is drawn than the point is)
                    if (nextOne != kNowhere && std::abs(spot[nextOne].z - drawnAt) < spot[i].z - drawnAt) answer[i] = nextOne;
                }
            }
            looked += here;
        }, 64); // (small shares: the dear points, behind two layers or more, lie side by side, and one share of thousands would hold them all)
        all.looked += looked;
        return answer;
    };
    const auto take = [&](const std::vector<uint32_t>& answer, std::vector<float>& weights) {
        std::atomic<size_t> unknown{0}, covered{0}, again{0};
        poolFor(n, [&](size_t b, size_t e) {
            size_t out = 0, over = 0, free = 0;
            for (size_t i = b; i < e; ++i) {
                float now = held ? held(g.who[i]) : 1.0f;
                if (!(now < 0.0f) && answer[i] == kUnknown) ++out;
                else if (!(now < 0.0f) && answer[i] != kFree) now = PictureWeights::kCovered, ++over;
                free += weights[i] == PictureWeights::kCovered && now != weights[i], weights[i] = now;
            }
            unknown += out, covered += over, again += free;
        }, kShare);
        all.covered += covered, all.back += again, all.unknown += unknown;
    };
    if (g.weights.empty()) g.weights.assign(n, 1.0f);
    std::vector<uint32_t> own = look(v_, drawn, {}, {});
    if (image && g.twice) {
        if (g.others.empty()) g.others = g.weights;
        // The image's eye sees of a point's twin what this one sees of the point, whatever covers it has a twin as well: the answer goes over, the same to the bit. Only
        // what has none, and what such a one covers, is looked for from there, among the points alone.
        const bool paired = g.twin.size() == n;
        // (Where its twin really is its mirror image now: somebody may have worked on one side alone since the two were found.)
        const auto lone = [&](size_t i) { return !paired || glm::distance(g.copy.point(g.pos[i]), g.pos[g.twin[i]]) > lift; };
        std::vector<uint8_t> single(n);
        std::atomic<bool> any{false};
        poolFor(n, [&](size_t b, size_t e) {
            bool some = false;
            for (size_t i = b; i < e; ++i) single[i] = lone(i), some = some || single[i];
            if (some) any = true;
        }, kShare);
        std::vector<uint32_t> there(n, kFree);
        std::vector<uint8_t> asked = single;
        const auto twin = [&](size_t i) { return paired ? g.twin[i] : uint32_t(i); };
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i)
                if (!single[i]) {
                    const uint32_t a = own[twin(i)];
                    if (a == kUnknown || a == kFree) there[i] = a;
                    else if (!single[a]) there[i] = twin(a);
                    else asked[i] = 1; // (what covers its twin has no image)
                }
        }, kShare);
        if (any) {
            const std::vector<uint32_t> alone = look(*image, false, [&](size_t i) { return asked[i] ? 1 : paired && there[i] == kFree ? 2 : 0; }, [&](size_t o) { return single[o] != 0; });
            poolFor(n, [&](size_t b, size_t e) {
                for (size_t i = b; i < e; ++i)
                    if (asked[i] || (paired && there[i] == kFree)) there[i] = alone[i];
            }, kShare);
        }
        take(there, g.others);
    }
    take(own, g.weights);
    return all;
}

std::vector<std::pair<uint32_t, bool>> ScreenSculpt::whatIsCovered(bool image) const {
    const auto covered = [&](size_t i) {
        const std::vector<float>& weights = image && !ground_->others.empty() ? ground_->others : ground_->weights;
        return !weights.empty() && weights[i] == PictureWeights::kCovered;
    };
    std::vector<std::pair<uint32_t, bool>> all;
    for (size_t i = 0; ground_ && i < ground_->who.size(); ++i) all.emplace_back(ground_->who[i], covered(i));
    return all;
}

size_t dropCoveredShells(const Mesh& mesh, const ScreenSculpt& pic, const CoveredShells& covered, PictureWeights& weights, const SymCopy* image, const std::function<bool()>& stopped) {
    covered.layBegins();
    std::vector<ScreenSculpt::OnMesh> dabs = pic.onMesh(nullptr, nullptr);
    if (image)
        for (ScreenSculpt::OnMesh& d : dabs) d.kernel.center = image->point(d.kernel.center);
    if (dabs.empty()) return 0;
    const bool stand = pic.stand();
    const auto reachOf = [stand](const ScreenSculpt::OnMesh& d) { return stand ? d.reach() + kBeside * d.kernel.r : d.reach() * kBeyond; };
    const DabCells cells(dabs, reachOf); // (a long stroke has hundreds of dabs, a model millions of points)
    const size_t before = covered.found();
    const Shown shownAt(mesh);
    weights.take(mesh, [&](uint32_t i) {
        const glm::vec3 x = shownAt(i);
        size_t cell = 0;
        const bool near = cells.start(x, cell) && cells.any(cell, [&](uint32_t k) {
            const glm::vec3 o = x - dabs[k].kernel.center;
            const float reach = reachOf(dabs[k]);
            return glm::dot(o, o) < reach * reach;
        });
        return near && !(stopped && stopped()) && covered.atLay(i) ? PictureWeights::kCovered : 1.0f;
    }, true);
    weights.cover(covered.rest(stopped));
    return covered.found() - before;
}

} // namespace sf
