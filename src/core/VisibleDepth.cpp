// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/VisibleDepth.h"

#include "core/AtomicRef.h"
#include "core/Mesh.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <mutex>

namespace sf {

glm::vec3 VisibleDepth::place(const glm::vec3& p) const {
    const glm::vec3 q = p - eye_;
    const float z = glm::dot(q, view_);
    const glm::vec2 xy(glm::dot(q, right_), glm::dot(q, up_));
    return perspective_ ? glm::vec3(xy / z, z) : glm::vec3(xy, z);
}

bool VisibleDepth::build(const Mesh& mesh, std::span<const uint32_t> verts, const glm::vec3& view, const glm::vec3* eye) {
    if (verts.empty()) return false;
    view_ = view;
    perspective_ = eye != nullptr;
    eye_ = eye ? *eye : mesh.positions[verts[0]];
    right_ = glm::normalize(glm::cross(view, std::abs(view.x) < 0.8f ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f)));
    up_ = glm::cross(right_, view);
    // The region on the view plane.
    std::mutex join;
    glm::vec2 lo(std::numeric_limits<float>::max()), hi(-std::numeric_limits<float>::max());
    float reach = 0.0f; // (the largest number in any of it)
    std::atomic<bool> unsure{false};
    poolFor(verts.size(), [&](size_t b, size_t e) {
        glm::vec2 l(std::numeric_limits<float>::max()), h(-std::numeric_limits<float>::max());
        float r = 0.0f;
        for (size_t i = b; i < e; ++i) {
            const glm::vec3 &x = mesh.positions[verts[i]], at = place(x), size = glm::abs(x);
            r = std::max(r, std::max({size.x, size.y, size.z}) + std::abs(at.z));
            if (perspective_ && !(at.z > 0.0f)) unsure.store(true, std::memory_order_relaxed); // (a point behind the camera)
            l = glm::min(l, glm::vec2(at)), h = glm::max(h, glm::vec2(at));
        }
        const std::lock_guard<std::mutex> lock(join);
        lo = glm::min(lo, l), hi = glm::max(hi, h), reach = std::max(reach, r);
    }, 16384);
    const glm::vec2 size = hi - lo;
    if (unsure.load() || !(size.x > 0.0f) || !(size.y > 0.0f) || !std::isfinite(size.x) || !std::isfinite(size.y)) return false;
    // (a cell to spare on every side, so that rounding never puts a point or a triangle outside)
    lo_ = lo - size / float(kSize - 2);
    scale_ = float(kSize - 2) / (size * (1.0f + 2.0f / float(kSize - 2)));
    farOut_ = std::max(std::max(std::abs(lo.x), std::abs(hi.x)), std::max(std::abs(lo.y), std::abs(hi.y))) * 1.01f;
    finest_ = std::max(scale_.x, scale_.y);
    off_ = 0x1p-20f * (reach + std::max({std::abs(eye_.x), std::abs(eye_.y), std::abs(eye_.z)}));
    near_.assign(size_t(kSize) * size_t(kSize), std::numeric_limits<float>::max());
    const bool anyHidden = mesh.hasHidden();
    poolFor(mesh.triangles.size(), [&](size_t b, size_t e) {
        if (unsure.load(std::memory_order_relaxed)) return;
        for (size_t t = b; t < e; ++t) {
            const glm::uvec3& tri = mesh.triangles[t];
            if (tri.x == tri.y || (anyHidden && mesh.triangleHidden(uint32_t(t)))) continue;
            if (!cells(mesh, uint32_t(t), [&](size_t at, float z) {
                    const AtomicRef<float> cell(near_[at]);
                    float had = cell.load(std::memory_order_relaxed);
                    while (z < had && !cell.compare_exchange_weak(had, z, std::memory_order_relaxed)) {}
                }))
                return unsure.store(true, std::memory_order_relaxed);
        }
    }, 65536);
    return !unsure.load();
}

template <typename Cell> bool VisibleDepth::cells(const Mesh& mesh, uint32_t t, const Cell& cell) const {
    const glm::uvec3& tri = mesh.triangles[t];
    glm::vec3 at[3];
    for (int c = 0; c < 3; ++c) at[c] = place(mesh.positions[tri[c]]);
    float z = std::min({at[0].z, at[1].z, at[2].z});
    const float most = std::max({at[0].z, at[1].z, at[2].z});
    const float closest = std::min(std::abs(z), std::abs(most)); // (to the camera's plane)
    if (perspective_ && !(z > 0.0f)) {
        if (most < 0.0f) z = 0.0f; // (behind the camera, where the ray to it goes on: in front of everything on the same line)
        else { // through the camera's plane: can any of it lie on a line from the region to the eye?
            const float deep = std::max(std::abs(z), most) * farOut_ + off_;
            glm::vec2 l(std::numeric_limits<float>::max()), h(-std::numeric_limits<float>::max());
            for (int c = 0; c < 3; ++c) {
                const glm::vec3 q = mesh.positions[tri[c]] - eye_;
                const glm::vec2 xy(glm::dot(q, right_), glm::dot(q, up_));
                l = glm::min(l, xy), h = glm::max(h, xy);
            }
            return l.x > deep || h.x < -deep || l.y > deep || h.y < -deep;
        }
    }
    glm::vec2 p[3];
    for (int c = 0; c < 3; ++c) p[c] = (glm::vec2(at[c]) - lo_) * scale_;
    // (what the floats of place() and of the ray can be off by, in cells; near the eye a hair sideways is much of the view: the face counts in every cell a ray could meet it in)
    const float deep = 0x1p-20f * std::max(std::abs(z), std::abs(most));
    const float hair = 0.01f + finest_ * (0x1p-20f * farOut_ + (perspective_ ? (off_ + deep) / closest : off_ + deep));
    const glm::vec2 l = glm::min(p[0], glm::min(p[1], p[2])) - hair, h = glm::max(p[0], glm::max(p[1], p[2])) + hair;
    if (!(l.x < float(kSize) && l.y < float(kSize) && h.x >= 0.0f && h.y >= 0.0f)) return true;
    const int x0 = l.x > 0.0f ? int(l.x) : 0, y0 = l.y > 0.0f ? int(l.y) : 0;
    const int x1 = h.x >= float(kSize) ? kSize - 1 : int(h.x), y1 = h.y >= float(kSize) ? kSize - 1 : int(h.y);
    const bool big = x1 - x0 > 3 || y1 - y0 > 3;
    // (a big one: the cells it touches; each edge moved out by the cell's half extent)
    glm::vec3 edge[3];
    if (big) {
        const float turn = (p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[1].y - p[0].y) * (p[2].x - p[0].x);
        for (int c = 0; c < 3; ++c) {
            const glm::vec2 d = (p[(c + 1) % 3] - p[c]) * (turn < 0.0f ? -1.0f : 1.0f);
            edge[c] = glm::vec3(-d.y, d.x, 0.0f);
            edge[c].z = -(edge[c].x * p[c].x + edge[c].y * p[c].y) + (0.51f + hair) * (std::abs(d.x) + std::abs(d.y));
        }
    }
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            if (big) {
                const glm::vec3 m(float(x) + 0.5f, float(y) + 0.5f, 1.0f);
                if (glm::dot(edge[0], m) < 0.0f || glm::dot(edge[1], m) < 0.0f || glm::dot(edge[2], m) < 0.0f) continue;
            }
            cell(size_t(y) * size_t(kSize) + size_t(x), z);
        }
    return true;
}

float VisibleDepth::reach(const glm::vec3& x, float lift) const {
    constexpr float kFar = std::numeric_limits<float>::max();
    const glm::vec3 at = place(x);
    const glm::vec2 p = (glm::vec2(at) - lo_) * scale_;
    if ((perspective_ && at.z <= lift) || !(p.x >= 0.0f && p.y >= 0.0f && p.x < float(kSize) && p.y < float(kSize))) return kFar;
    const float nearest = near_[size_t(int(p.y)) * size_t(kSize) + size_t(int(p.x))];
    if (perspective_ && !(nearest > 0.0f)) return kFar; // (behind the camera, where the ray goes on: how far isn't kept)
    const float along = (at.z - nearest) * (perspective_ ? std::sqrt(1.0f + at.x * at.x + at.y * at.y) : 1.0f);
    // (a hair more, for what the floats of both depths can be off by)
    return std::max(0.0f, along * 1.001f - lift * 0.99f + 8.0f * off_);
}

bool VisibleDepth::surelyClear(const glm::vec3& x, float lift) const {
    const glm::vec3 at = place(x);
    if (perspective_ && at.z <= lift) return false; // (its ray starts behind the eye)
    const glm::vec2 p = (glm::vec2(at) - lo_) * scale_;
    if (!(p.x >= 0.0f && p.y >= 0.0f && p.x < float(kSize) && p.y < float(kSize))) return false;
    const float nearest = near_[size_t(int(p.y)) * size_t(kSize) + size_t(int(p.x))];
    // (`lift` is measured along the way to the eye: a unit of it is this much depth)
    const float share = perspective_ ? 1.0f / std::sqrt(1.0f + at.x * at.x + at.y * at.y) : 1.0f;
    return nearest >= at.z - 0.98f * lift * share;
}

} // namespace sf
