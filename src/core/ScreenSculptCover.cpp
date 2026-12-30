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
#include <limits>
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
