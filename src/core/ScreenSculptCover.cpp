// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptCover.h"

#include "core/ScreenSculptCells.h"

#include "core/Micro.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace sf {

namespace {
constexpr float kFacing = 0.1f; // (cosine; these two as Sculpt.cpp's kCoveredFacing and kVisibleLift)
constexpr float kLift = 0.03f;  // radii: the hair a ray starts above its point
constexpr float kOpen = 0.5f;   // of that hair: the picture says "not behind" only where it is this clear (its depth is along the axis and at a pixel's middle, the ray is not)
constexpr float kBeyond = 1.25f; // of a dab's reach: its place on the mesh may differ this much from the picture's (ScreenSculptLay's kOff)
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

void CoveredShells::count(Count c) const {
    static std::atomic<uint32_t> threads{0};
    thread_local const uint32_t mine = threads.fetch_add(1, std::memory_order_relaxed) % 64u;
    tallies_[mine].of[c].fetch_add(1, std::memory_order_relaxed);
}

size_t CoveredShells::counted(Count c) const {
    size_t all = 0;
    for (const Tally& t : tallies_) all += t.of[c].load(std::memory_order_relaxed);
    return all;
}

std::string CoveredShells::counts() const {
    char text[200];
    std::snprintf(text, sizeof(text), "%u shells, %zu points asked: %zu away, %zu not behind the picture, %zu by their own ray, %zu covered, %zu pixels asked", shells_ ? shells_->count : 0u, counted(Asked), counted(Away),
                  counted(Open), counted(Rays), counted(Found), counted(Pixels));
    return text;
}

void CoveredShells::layBegins() const {
    static_assert(sizeof(std::atomic<uint64_t>) == sizeof(uint64_t));
    if (!ok_ || !pixelsWanted_) return;
    // (calloc's pages: made as they are met. One a pixel for what lies in front, then one a pixel for what lies under that)
    store_.reset(static_cast<std::atomic<uint64_t>*>(std::calloc(2 * size_t(v_.width) * size_t(v_.height), sizeof(uint64_t))), std::free);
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
// a miss, another shell or a step round about: not told. Nor is a point that isn't the first thing under what covers it: skin risen under a lid can fold over itself,
// and the point's own ray meets that fold first, which leaves it free. (Told by the lid alone, such points stayed where they were while the skin round them rose.)
bool CoveredShells::coveredAtPixel(float px, float py, float z, uint32_t own) const {
    if (!store_ || own == ~0u || !(px >= 1.0f && py >= 1.0f && px < float(v_.width - 1) && py < float(v_.height - 1))) return false;
    const int x = int(px), y = int(py);
    const Front at = front(x, y);
    if (at.shell == ~0u || at.shell == own || !(z > at.z + lift_)) return false;
    for (const auto [dx, dy] : {std::pair{1, 0}, {0, 1}, {1, 1}, {1, -1}}) { // (both ways: a slanted face goes on evenly, a step doesn't)
        const Front a = front(x + dx, y + dy), b = front(x - dx, y - dy);
        if (a.shell != at.shell || b.shell != at.shell || std::abs(a.z + b.z - 2.0f * at.z) > lift_ || !(z > std::max(a.z, b.z) + lift_)) return false;
    }
    // How deep the first surface under the front's shell lies at a pixel; -1: none found. Kept like the front, in the store's second half.
    const auto under = [&](int px, int py) {
        std::atomic<uint64_t>& kept = store_.get()[(size_t(v_.height) + size_t(py)) * size_t(v_.width) + size_t(px)];
        if (const uint64_t word = kept.load(std::memory_order_relaxed)) return std::bit_cast<float>(uint32_t(word)); // (the upper half says that it was asked)
        const Front top = front(px, py);
        const float nx = (float(px) + 0.5f) / float(v_.width) * 2.0f - 1.0f, ny = (float(py) + 0.5f) / float(v_.height) * 2.0f - 1.0f;
        const glm::vec4 a = back_ * glm::vec4(nx, ny, -1.0f, 1.0f), b = back_ * glm::vec4(nx, ny, 1.0f, 1.0f);
        const glm::vec3 near = glm::vec3(a) / a.w, way = glm::normalize(glm::vec3(b) / b.w - near);
        const float z0 = -(v_.view * glm::vec4(near, 1.0f)).z, slope = -(v_.view * glm::vec4(way, 0.0f)).z, past = 0.05f * lift_;
        float found = -1.0f, t = (top.z - z0) / slope + past;
        for (int k = 0; k < 6; ++k) { // (a lid has two walls)
            RayHit hit;
            if (!bvh_.raycast(mesh_, near + way * t, way, hit)) break;
            t += hit.t;
            if (shells_->id[mesh_.triangles[hit.triangle].x] != top.shell) {
                found = z0 + slope * t;
                break;
            }
            t += past;
        }
        kept.store(uint64_t(1) << 32 | std::bit_cast<uint32_t>(found), std::memory_order_relaxed);
        return found;
    };
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (!(z <= under(x + dx, y + dy) + lift_)) return false;
    return true;
}

bool CoveredShells::operator()(uint32_t i) const {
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
    if (clip.w > 0.0f && coveredAtPixel((clip.x / clip.w * 0.5f + 0.5f) * float(v_.width), (clip.y / clip.w * 0.5f + 0.5f) * float(v_.height), -in.z, (*shells_).id[i])) {
        count(Found);
        return true;
    }
    count(Rays);
    if (!rayCovers(i, x, toward, ortho_ ? -in.z : glm::distance(eye_, x))) return false;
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
        return near && !(stopped && stopped()) && covered(i) ? PictureWeights::kCovered : 1.0f;
    }, true);
    return covered.found() - before;
}

} // namespace sf
