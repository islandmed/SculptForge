// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptCover.h"

#include "core/Sculpt.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>

namespace sf {

namespace {
constexpr float kFacing = 0.1f; // (cosine; these two as Sculpt.cpp's kCoveredFacing and kVisibleLift)
constexpr float kLift = 0.03f;  // radii: the hair a ray starts above its point
constexpr float kBeyond = 1.25f; // of a dab's reach: its place on the mesh may differ this much from the picture's (ScreenSculptLay's kOff)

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
                             std::shared_ptr<const Shells> shells, float brush)
    : mesh_(mesh), bvh_(bvh), v_(v), depth_(std::move(depth)), shells_(std::move(shells)), lift_(kLift * brush), ortho_(v.proj[3][3] == 1.0f) {
    const glm::mat4 back = glm::inverse(v.view);
    eye_ = glm::vec3(back[3]), axis_ = glm::normalize(glm::vec3(back[2])); // (axis: toward an orthographic eye)
    ok_ = shells_ && shells_->id.size() == mesh.positions.size() && mesh.normals.size() == mesh.positions.size() && v.width > 0 && v.height > 0 &&
          (!depth_ || depth_->size() >= size_t(v.width) * size_t(v.height));
}

CoveredShells::CoveredShells(const CoveredShells& of, std::shared_ptr<const std::vector<float>> depth)
    : mesh_(of.mesh_), bvh_(of.bvh_), v_(of.v_), depth_(std::move(depth)), shells_(of.shells_), eye_(of.eye_), axis_(of.axis_), lift_(of.lift_), ortho_(of.ortho_),
      ok_(of.ok_ && shells_->id.size() == of.mesh_.positions.size() && of.mesh_.normals.size() == of.mesh_.positions.size()) {}

CoveredShells::CoveredShells(const CoveredShells& of, const ScreenSculpt::View& v, float brush) : CoveredShells(of.mesh_, of.bvh_, v, nullptr, of.shells_, brush) {}

std::string CoveredShells::counts() const {
    char text[200];
    std::snprintf(text, sizeof(text), "%u shells, %zu points asked: %zu away, %zu not behind the picture, %zu rays, %zu covered", shells_ ? shells_->count : 0u, asked_.load(), away_.load(),
                  open_.load(), rays_.load(), found_.load());
    return text;
}

bool CoveredShells::operator()(uint32_t i) const {
    if (!ok_ || i >= shells_->id.size()) return false;
    const std::vector<uint32_t>& shell = shells_->id;
    asked_.fetch_add(1, std::memory_order_relaxed);
    const glm::vec3 x = mesh_.positions[i];
    const glm::vec3 toward = ortho_ ? axis_ : glm::normalize(eye_ - x);
    if (!(glm::dot(mesh_.normals[i], toward) > kFacing)) {
        away_.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    // The picture first: what isn't behind it isn't covered. Outside the view it says nothing.
    const glm::vec4 in = v_.view * glm::vec4(x, 1.0f), clip = v_.proj * in;
    if (depth_ && clip.w > 0.0f) {
        const float px = (clip.x / clip.w * 0.5f + 0.5f) * float(v_.width), py = (clip.y / clip.w * 0.5f + 0.5f) * float(v_.height);
        if (px >= 0.0f && py >= 0.0f && px < float(v_.width) && py < float(v_.height)) {
            const float s = (*depth_)[size_t(py) * size_t(v_.width) + size_t(px)];
            if (s >= 1.0f || !(-in.z > along(v_.proj, s) + lift_)) {
                open_.fetch_add(1, std::memory_order_relaxed);
                return false;
            }
        }
    }
    rays_.fetch_add(1, std::memory_order_relaxed);
    RayHit hit;
    if (!bvh_.raycast(mesh_, x + toward * lift_, toward, hit)) return false;
    const uint32_t other = shell[mesh_.triangles[hit.triangle].x];
    if (other == ~0u || shell[i] == ~0u || other == shell[i]) return false; // (its own surface: a fold stays)
    found_.fetch_add(1, std::memory_order_relaxed);
    return true;
}

ScreenSculpt::View viewOfImage(ScreenSculpt::View v, const SymCopy& copy) {
    glm::mat4 turn(copy.m);
    turn[3] = glm::vec4(copy.point(glm::vec3(0.0f)), 1.0f);
    v.view = v.view * glm::inverse(turn); // (its eye is the copy of the eye)
    return v;
}

size_t dropCoveredShells(const Mesh& mesh, const ScreenSculpt& pic, const CoveredShells& covered, PictureWeights& weights, const SymCopy* image) {
    std::vector<ScreenSculpt::OnMesh> dabs = pic.onMesh(nullptr, nullptr);
    if (image)
        for (ScreenSculpt::OnMesh& d : dabs) d.kernel.center = image->point(d.kernel.center);
    if (dabs.empty()) return 0;
    glm::vec3 from(1e30f), to(-1e30f);
    for (const ScreenSculpt::OnMesh& d : dabs) {
        const float reach = d.reach() * kBeyond;
        from = glm::min(from, d.kernel.center - reach), to = glm::max(to, d.kernel.center + reach);
    }
    std::atomic<size_t> found{0};
    weights.take(mesh, [&](uint32_t i) {
        const glm::vec3 x = mesh.positions[i];
        if (!(x.x >= from.x && x.y >= from.y && x.z >= from.z && x.x <= to.x && x.y <= to.y && x.z <= to.z)) return 1.0f;
        const bool near = std::any_of(dabs.begin(), dabs.end(), [&](const ScreenSculpt::OnMesh& d) {
            const glm::vec3 o = x - d.kernel.center;
            const float reach = d.reach() * kBeyond;
            return glm::dot(o, o) < reach * reach;
        });
        if (!near || !covered(i)) return 1.0f;
        found.fetch_add(1, std::memory_order_relaxed);
        return PictureWeights::kNotThere;
    }, true);
    return found.load();
}

} // namespace sf
