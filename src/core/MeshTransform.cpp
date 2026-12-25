// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/MeshTransform.h"
#include "core/Parallel.h"

#include "core/Document.h"
#include "core/FigurePose.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <queue>
#include <thread>

namespace sf {

namespace {

// Runs fn(begin, end) over [0, n) on several threads when there is enough work.
template <class Fn>
void parallelRange(size_t n, Fn fn) {
    const size_t threads = n < 100000 ? 1 : size_t(parallelThreads());
    if (threads <= 1) {
        fn(size_t(0), n);
        return;
    }
    std::vector<std::thread> pool;
    const size_t chunk = (n + threads - 1) / threads;
    for (size_t b = 0; b < n; b += chunk) pool.emplace_back([=] { fn(b, std::min(n, b + chunk)); });
    for (auto& t : pool) t.join();
}

// Angle (radians, 0..2pi) and unit axis of a rotation, without folding angles over 180 degrees onto the short
// way round (a 270 degree ring drag at half weight turns 135 degrees, not -45).
void angleAxis(const glm::quat& q, float& angle, glm::vec3& axis) {
    const float s = std::sqrt(std::max(0.0f, 1.0f - q.w * q.w));
    angle = 2.0f * std::acos(std::clamp(q.w, -1.0f, 1.0f));
    axis = s > 1e-7f ? glm::vec3(q.x, q.y, q.z) / s : glm::vec3(1, 0, 0);
}

} // namespace

bool MeshTransform::identity() const {
    return translate == glm::vec3(0.0f) && scale == glm::vec3(1.0f) &&
           (std::abs(rotate.w) >= 1.0f || (rotate.x == 0.0f && rotate.y == 0.0f && rotate.z == 0.0f));
}

void MeshTransform::at(float w, glm::mat3& linear, glm::vec3& offset) const {
    float angle;
    glm::vec3 axis;
    angleAxis(rotate, angle, axis);
    linear = angle * w != 0.0f ? glm::mat3_cast(glm::angleAxis(angle * w, axis)) : glm::mat3(1.0f);
    const glm::vec3 s = glm::mix(glm::vec3(1.0f), scale, w);
    if (s != glm::vec3(1.0f)) {
        glm::mat3 d(1.0f);
        d[0][0] = s.x;
        d[1][1] = s.y;
        d[2][2] = s.z;
        linear = linear * frame * d * glm::transpose(frame);
    }
    offset = pivot + w * translate - linear * pivot;
}

glm::vec3 MeshTransform::apply(const glm::vec3& p) const {
    glm::mat3 l;
    glm::vec3 o;
    at(1.0f, l, o);
    return l * p + o;
}

glm::mat4 MeshTransform::matrix() const {
    glm::mat3 l;
    glm::vec3 o;
    at(1.0f, l, o);
    glm::mat4 m(l);
    m[3] = glm::vec4(o, 1.0f);
    return m;
}

MeshTransform MeshTransform::inSpaceOf(const glm::mat4& place) const {
    const float s = glm::length(glm::vec3(place[0]));
    if (!(s > 0.0f)) return *this;
    const glm::mat3 r = glm::mat3(place) / s, rt = glm::transpose(r);
    MeshTransform out = *this;
    out.pivot = glm::vec3(glm::inverse(place) * glm::vec4(pivot, 1.0f));
    out.frame = rt * frame;
    out.translate = rt * translate / s;
    out.rotate = glm::normalize(glm::quat_cast(rt) * rotate * glm::quat_cast(r));
    return out;
}

MeshTransform MeshTransform::evenScale() const {
    MeshTransform out = *this;
    out.scale = glm::vec3((scale.x + scale.y + scale.z) / 3.0f);
    return out;
}

glm::vec2 extentAlong(const Mesh& mesh, const std::vector<float>& weights, const glm::mat4& place, const glm::vec3& dir) {
    // dot(dir, A p + b) = dot(A^T dir, p) + dot(dir, b): one dot per vertex.
    const glm::vec3 d = glm::transpose(glm::mat3(place)) * dir;
    const float off = glm::dot(dir, glm::vec3(place[3]));
    const bool weighted = weights.size() == mesh.vertexCount();
    float lo = std::numeric_limits<float>::max(), hi = -lo;
    for (size_t v = 0; v < mesh.vertexCount(); ++v) {
        if (weighted && !(weights[v] > 0.0f)) continue;
        const float k = glm::dot(d, mesh.positions[v]);
        lo = std::min(lo, k);
        hi = std::max(hi, k);
    }
    return lo <= hi ? glm::vec2(lo + off, hi + off) : glm::vec2(0.0f);
}

glm::quat eulerRotation(const glm::vec3& degrees, const glm::mat3& axes) {
    const glm::quat qx = glm::angleAxis(glm::radians(degrees.x), axes[0]);
    const glm::quat qy = glm::angleAxis(glm::radians(degrees.y), axes[1]);
    const glm::quat qz = glm::angleAxis(glm::radians(degrees.z), axes[2]);
    return glm::normalize(qz * qy * qx);
}

glm::vec3 eulerDegrees(const glm::quat& q) {
    // R = Rz(c) Ry(b) Rx(a); glm matrices are m[column][row].
    const glm::mat3 m = glm::mat3_cast(q);
    const float b = std::asin(std::clamp(-m[0][2], -1.0f, 1.0f));
    float a, c;
    if (std::abs(m[0][2]) < 0.99999f) {
        a = std::atan2(m[1][2], m[2][2]);
        c = std::atan2(m[0][1], m[0][0]);
    } else { // gimbal lock: put it all in X
        a = std::atan2(-m[2][1], m[1][1]);
        c = 0.0f;
    }
    return glm::degrees(glm::vec3(a, b, c));
}

std::vector<float> transformWeights(const Mesh& mesh, bool useMask, float falloff) {
    const size_t nv = mesh.vertexCount();
    const bool masked = useMask && mesh.hasMask();
    if (!masked && !mesh.hasHidden()) return {};
    std::vector<float> w(nv, 1.0f);
    if (masked)
        for (size_t v = 0; v < nv; ++v) w[v] = std::clamp(1.0f - mesh.mask[v], 0.0f, 1.0f);
    const float reach = masked && falloff > 0.0f ? falloff * glm::length(mesh.bounds().extent()) : 0.0f;
    if (reach > 0.0f) {
        // Distance along the edges from the masked part (multi-source Dijkstra from its border, stopping at
        // 2 * `reach`), then a smoothstep ramp. The ramp of each free (unmasked, connected) area is at most half
        // that area's depth (its farthest vertex from the mask), so the core of a small area (an eye, a strip of
        // jaw) still moves all the way; an area deeper than 2 * reach (a vertex left unvisited) keeps `reach`.
        constexpr float kFar = std::numeric_limits<float>::max();
        const float limit = 2.0f * reach;
        std::vector<float> dist(nv, kFar);
        using Item = std::pair<float, uint32_t>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> heap;
        for (uint32_t v = 0; v < nv; ++v) {
            if (mesh.mask[v] < 0.5f) continue;
            dist[v] = 0.0f;
            for (uint32_t n : mesh.neighbors(v))
                if (mesh.mask[n] < 0.5f) {
                    heap.push({0.0f, v});
                    break;
                }
        }
        while (!heap.empty()) {
            const auto [d, v] = heap.top();
            heap.pop();
            if (d > dist[v]) continue;
            for (uint32_t n : mesh.neighbors(v)) {
                const float nd = d + glm::length(mesh.positions[n] - mesh.positions[v]);
                if (nd < dist[n] && nd < limit) {
                    dist[n] = nd;
                    heap.push({nd, n});
                }
            }
        }
        // The free areas within reach of the mask (flood fill over visited unmasked neighbours) and each one's ramp:
        // an area with an unvisited vertex is deep (beyond 2 * reach), so the fill never walks its far side.
        constexpr uint32_t kNone = std::numeric_limits<uint32_t>::max();
        std::vector<uint32_t> area(nv, kNone);
        std::vector<float> band;
        std::vector<uint32_t> stack;
        for (uint32_t s = 0; s < nv; ++s) {
            if (mesh.mask[s] >= 0.5f || dist[s] == kFar || area[s] != kNone) continue;
            const uint32_t id = uint32_t(band.size());
            float depth = 0.0f;
            area[s] = id;
            stack.assign(1, s);
            while (!stack.empty()) {
                const uint32_t v = stack.back();
                stack.pop_back();
                depth = std::max(depth, dist[v]);
                for (uint32_t n : mesh.neighbors(v)) {
                    if (mesh.mask[n] >= 0.5f || area[n] != kNone) continue;
                    if (dist[n] == kFar) {
                        depth = kFar;
                        continue;
                    }
                    area[n] = id;
                    stack.push_back(n);
                }
            }
            band.push_back(std::min(reach, 0.5f * depth));
        }
        for (size_t v = 0; v < nv; ++v) {
            if (dist[v] == kFar) continue;
            if (area[v] == kNone) { // the masked part stays still
                w[v] = 0.0f;
                continue;
            }
            const float b = band[area[v]];
            const float t = b > 0.0f ? std::clamp(dist[v] / b, 0.0f, 1.0f) : 1.0f;
            w[v] *= t * t * (3.0f - 2.0f * t);
        }
    }
    if (mesh.hasHidden())
        for (size_t v = 0; v < nv; ++v)
            if (mesh.vertexHidden(uint32_t(v))) w[v] = 0.0f;
    if (std::all_of(w.begin(), w.end(), [](float x) { return x >= 1.0f; })) return {};
    return w;
}

AABB transformBounds(const Mesh& mesh, const std::vector<float>& weights) {
    AABB box;
    if (weights.size() != mesh.vertexCount()) return mesh.bounds();
    float most = 0.0f;
    for (float w : weights) most = std::max(most, w);
    if (most <= 0.0f) return mesh.bounds();
    const float cut = std::min(0.5f, most * 0.5f);
    for (size_t v = 0; v < weights.size(); ++v)
        if (weights[v] >= cut) box.expand(mesh.positions[v]);
    return box.valid() ? box : mesh.bounds();
}

AABB pivotBounds(const Mesh& mesh, PivotKind kind, const std::vector<float>& weights) {
    AABB box;
    switch (kind) {
    case PivotKind::Unmasked:
        return transformBounds(mesh, weights);
    case PivotKind::Mass: { // area-weighted triangle centroids (shown triangles): where the surface balances
        glm::dvec3 sum(0.0);
        double area = 0.0;
        for (size_t t = 0; t < mesh.triangles.size(); ++t) {
            if (mesh.triangleHidden(uint32_t(t))) continue;
            const glm::uvec3 tri = mesh.triangles[t];
            const glm::vec3 &a = mesh.positions[tri.x], &b = mesh.positions[tri.y], &c = mesh.positions[tri.z];
            const double ar = 0.5 * double(glm::length(glm::cross(b - a, c - a)));
            sum += ar * glm::dvec3(a + b + c) / 3.0;
            area += ar;
        }
        if (area > 0.0) box.expand(glm::vec3(sum / area));
        else if (mesh.vertexCount()) box = mesh.bounds();
        return box;
    }
    case PivotKind::Masked:
        for (size_t v = 0; v < mesh.vertexCount(); ++v)
            if (mesh.maskAt(uint32_t(v)) >= 0.5f) box.expand(mesh.positions[v]);
        return box;
    case PivotKind::MaskBorder: {
        if (!mesh.hasMask()) return box;
        std::vector<uint8_t> edge(mesh.vertexCount(), 0);
        for (size_t t = 0; t < mesh.triangles.size(); ++t) { // a masked corner of a triangle with a free corner sits on the border
            if (mesh.triangleHidden(uint32_t(t))) continue;
            const glm::uvec3 tri = mesh.triangles[t];
            const bool m0 = mesh.mask[tri.x] >= 0.5f, m1 = mesh.mask[tri.y] >= 0.5f, m2 = mesh.mask[tri.z] >= 0.5f;
            if ((m0 || m1 || m2) && !(m0 && m1 && m2)) {
                if (m0) edge[tri.x] = 1;
                if (m1) edge[tri.y] = 1;
                if (m2) edge[tri.z] = 1;
            }
        }
        for (size_t v = 0; v < edge.size(); ++v)
            if (edge[v]) box.expand(mesh.positions[v]);
        return box;
    }
    }
    return box;
}

glm::vec3 transformCenter(const Mesh& mesh, const std::vector<float>& weights) {
    const AABB box = transformBounds(mesh, weights);
    return box.valid() ? box.center() : glm::vec3(0.0f);
}

std::vector<float> TransformOp::weights(size_t vertexCount) const {
    std::vector<float> w(vertexCount, 0.0f);
    for (size_t i = 0; i < verts.size(); ++i)
        if (verts[i] < vertexCount) w[verts[i]] = float(levels[i]) / float(TransformSession::kLevels);
    return w;
}

bool TransformSession::layerWeightZero(const Mesh& mesh, int layer) {
    return layer >= 0 && layer < int(mesh.layers.size()) && std::abs(mesh.layers[size_t(layer)].weight) < 1e-6f;
}

bool TransformSession::begin(const Mesh& mesh, std::vector<float> weights, Symmetry mirror, const glm::vec3& pivot,
                             int layer) {
    *this = TransformSession();
    if (layerWeightZero(mesh, layer)) return false;
    const size_t nv = mesh.vertexCount();
    const bool weighted = weights.size() == nv;
    std::vector<uint16_t> full(weighted ? nv : 0, 0); // every vertex's level (0 = still)
    if (!weighted) { // every vertex at full weight: no search, the lists in one pass (a 5M triangle press)
        verts_.resize(nv);
        level_.assign(nv, uint16_t(kLevels));
        parallelRange(nv, [&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v) verts_[v] = uint32_t(v);
        });
    } else {
        for (uint32_t v = 0; v < nv; ++v) {
            const int l = int(std::lround(std::clamp(weights[v], 0.0f, 1.0f) * kLevels));
            if (l <= 0) continue;
            verts_.push_back(v);
            level_.push_back(uint16_t(l));
            full[v] = uint16_t(l);
        }
    }
    if (verts_.empty()) return false;
    mirror_ = mirror;

    // Symmetry only makes sense for a part of the mesh, on a side of the plane. The planes go through the origin, or
    // with Local through the Part's centre, turned with the Part's axes (`centre_`, `frame_`).
    // Per vertex and plane: on the reference side the transform T, on the other side M T M (M the mirror), ON the
    // plane (within kPlaneEps of the Part's size) T's motion along the plane only, so the middle never tears or
    // overlaps. The reference side is the pivot's; with the pivot on the plane it is decided by the drag: the side
    // it starts toward (towards(): the grabbed point of a ring), else the first move with a part across the plane
    // (a move along the plane needs no mirror: M T M = T), else a turn or scale takes the + side (apply).
    centre_ = glm::vec3(0.0f);
    frame_ = glm::mat3(1.0f);
    if (mirror.local) {
        centre_ = mirror.pivot;
        frame_ = mirror.frame;
    }
    turnedMirror_ = frame_ != glm::mat3(1.0f) || centre_ != glm::vec3(0.0f);
    const bool on[3] = {weighted && mirror.x, weighted && mirror.y, weighted && mirror.z};
    side_.assign(verts_.size(), 0);
    codes_.assign(1, 0);
    std::vector<uint8_t> sideOf(on[0] || on[1] || on[2] ? nv : 0, 0);
    if (!sideOf.empty()) {
        std::vector<AABB> parts(parallelThreads() + 1);
        std::atomic<size_t> next{0};
        parallelRange(nv, [&](size_t b, size_t e) { // the Part's size, in parallel (a 28M press)
            AABB& box = parts[std::min(next++, parts.size() - 1)];
            for (size_t v = b; v < e; ++v) box.expand(mesh.positions[v]);
        });
        AABB box;
        for (const AABB& p : parts)
            if (p.valid()) box.expand(p.min), box.expand(p.max);
        const float eps = kPlaneEps * std::max(glm::length(box.extent()), 1e-6f);
        const glm::mat3 toFrame = glm::transpose(frame_);
        const glm::vec3 pivotSide = toFrame * (pivot - centre_); // (the transform's pivot, in the planes' axes)
        for (int a = 0; a < 3; ++a) {
            mirrorAxis_[a] = on[a];
            refSign_[a] = on[a] && std::abs(pivotSide[a]) > eps ? (pivotSide[a] > 0.0f ? 1.0f : -1.0f) : 0.0f;
        }
        std::atomic<uint32_t> present{0}; // which of the 27 codes occur
        parallelRange(verts_.size(), [&](size_t b, size_t e) {
            uint32_t seen = 0;
            for (size_t i = b; i < e; ++i) {
                const glm::vec3 p = toFrame * (mesh.positions[verts_[i]] - centre_);
                int code = 0;
                for (int a = 2; a >= 0; --a) // base 3, per plane: 0 + side, 1 - side, 2 on the plane
                    code = code * 3 + (!on[a] ? 0 : std::abs(p[a]) <= eps ? 2 : p[a] < 0.0f ? 1 : 0);
                side_[i] = uint8_t(code);
                seen |= 1u << code;
            }
            present |= seen;
        });
        uint8_t slot[27] = {};
        for (int c = 1; c < 27; ++c)
            if (present & (1u << c)) {
                slot[c] = uint8_t(codes_.size());
                codes_.push_back(uint8_t(c));
            }
        parallelRange(verts_.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) sideOf[verts_[i]] = side_[i] = slot[side_[i]];
        });
    }

    // Normals of a rigidly moved vertex just turn; where neighbours move differently they are recomputed.
    if (weighted) {
        for (size_t i = 0; i < verts_.size(); ++i) {
            const uint32_t v = verts_[i];
            bool edge = level_[i] < kLevels;
            for (uint32_t n : mesh.neighbors(v)) {
                if (edge) break;
                edge = full[n] != level_[i] || (!sideOf.empty() && sideOf[n] != side_[i]);
            }
            if (!edge && !codes_.empty()) // on a plane: its normal is recomputed (the motion there is projected)
                for (int a = 0, c = codes_[side_[i]]; a < 3 && !edge; ++a, c /= 3) edge = c % 3 == 2;
            if (edge) boundary_.push_back(v);
        }
    }

    usedLevels_.assign(kLevels + 1, 0);
    for (uint16_t l : level_) usedLevels_[l] = 1;
    layered_ = !mesh.layers.empty();
    layer_ = layer >= 0 && layer < int(mesh.layers.size()) ? layer : -1;
    if (layer_ >= 0) invWeight_ = 1.0f / mesh.layers[size_t(layer_)].weight;
    whole_ = verts_.size() == nv && codes_.size() == 1 && codes_[0] == 0 && std::all_of(level_.begin(), level_.end(), [](uint16_t l) { return l == kLevels; });
    turnsFrame_ = whole_ && layer_ < 0;
    frame0_ = mesh.frame;
    // Recording into a layer starts from the shape as shown; otherwise from the base.
    const auto& src = layer_ >= 0 ? mesh.positions : mesh.basePositions();
    base_.resize(verts_.size());
    normals_.resize(verts_.size());
    parallelRange(verts_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            base_[i] = src[verts_[i]];
            normals_[i] = mesh.normals[verts_[i]];
        }
    });
    deltas_.resize(layer_ >= 0 ? 1 : mesh.layers.size());
    for (size_t l = 0; l < deltas_.size(); ++l) {
        const std::vector<glm::vec3>& d = mesh.layers[layer_ >= 0 ? size_t(layer_) : l].delta;
        deltas_[l].resize(verts_.size());
        parallelRange(verts_.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) deltas_[l][i] = d[verts_[i]];
        });
    }
    active_ = true;
    return true;
}

// `frame` after the whole Part took transform `t`: its origin goes where any point of the Part goes (a turn or scale about the
// pivot included), the axes turn by t's rotation (kept orthonormal over many turns), the scale grows by the cube root of the
// volume change (exactly 1 for no scaling).
static PartFrame movedFrame(const PartFrame& frame, const MeshTransform& t) {
    PartFrame out = frame;
    if (t.rotate != glm::quat(1, 0, 0, 0)) {
        const glm::mat3 m = glm::mat3_cast(glm::normalize(t.rotate)) * frame.axes;
        const glm::vec3 x = glm::normalize(m[0]);
        const glm::vec3 z = glm::normalize(glm::cross(x, m[1]));
        out.axes = glm::mat3(x, glm::cross(z, x), z);
    }
    out.origin = t.apply(frame.origin);
    out.linear = glm::mat3(t.matrix()) * frame.linear;
    const float volume = std::abs(t.scale.x * t.scale.y * t.scale.z);
    if (volume != 1.0f && std::isfinite(volume) && volume > 0.0f) out.scale = frame.scale * std::cbrt(volume);
    return out;
}

void TransformSession::towards(const glm::vec3& dir) {
    if (!active_) return;
    const glm::vec3 f = glm::transpose(frame_) * dir;
    for (int a = 0; a < 3; ++a)
        if (mirrorAxis_[a] && refSign_[a] == 0.0f && std::abs(f[a]) > 1e-3f * glm::length(dir))
            refSign_[a] = f[a] > 0.0f ? 1.0f : -1.0f;
}

void TransformSession::stopAtPlanes() {
    if (!active_ || !(mirrorAxis_[0] || mirrorAxis_[1] || mirrorAxis_[2])) return;
    stop_ = true;
    whole_ = turnsFrame_ = false; // (not one rigid motion any more)
    boundary_ = verts_;           // (a stopped vertex changes the shape: every moved normal is recomputed)
}

// `p`, moved from `from`, held on its own side of every plane (stopAtPlanes).
glm::vec3 TransformSession::held(const glm::vec3& from, const glm::vec3& p, size_t i) const {
    if (!stop_) return p;
    const glm::mat3 toPlanes = glm::transpose(frame_);
    const glm::vec3 start = toPlanes * (from - centre_);
    glm::vec3 q = toPlanes * (p - centre_);
    bool stopped = false;
    for (int a = 0, c = codes_[side_[i]]; a < 3; ++a, c /= 3) {
        if (!mirrorAxis_[a] || c % 3 == 2) continue; // (on the plane: it only moves along it)
        if (c % 3 == 0 ? q[a] < 0.0f && start[a] > 0.0f : q[a] > 0.0f && start[a] < 0.0f) q[a] = 0.0f, stopped = true;
    }
    return stopped ? centre_ + frame_ * q : p;
}

// `to` at moving vertex `i`. After stopAtPlanes it follows the symmetry as apply() does: the other side takes the mirror
// image of the edit (a flatten's plane), and a point on a plane moves along it only.
glm::vec3 TransformSession::sided(size_t i, const std::function<glm::vec3(const glm::vec3&, const glm::vec3&)>& to) const {
    const glm::vec3& p = base_[i];
    if (!stop_) return to(p, normals_[i]);
    glm::vec3 d(1.0f), along(1.0f); // the mirror's signs; 0 across a plane the point lies on
    for (int a = 0, c = codes_[side_[i]]; a < 3; ++a, c /= 3) {
        if (!mirrorAxis_[a]) continue;
        if (c % 3 == 2) along[a] = 0.0f;
        else if ((c % 3 == 1) != (refSign_[a] < 0.0f)) d[a] = -1.0f;
    }
    const glm::mat3 toPlanes = glm::transpose(frame_);
    const glm::mat3 M = frame_ * glm::mat3(glm::vec3(d.x, 0, 0), glm::vec3(0, d.y, 0), glm::vec3(0, 0, d.z)) * toPlanes;
    const glm::vec3 m = centre_ + M * (p - centre_);
    return p + frame_ * (along * (toPlanes * (M * (to(m, M * normals_[i]) - m))));
}

void TransformSession::apply(Mesh& mesh, const MeshTransform& t) {
    if (!active_) return;
    // A plane through the pivot takes its reference side from the first transform that is not its own mirror image
    // there (begin): a move across it goes toward that side, a turn or scale takes the + side.
    const bool plainMove = t.scale == glm::vec3(1.0f) && t.rotate.x == 0.0f && t.rotate.y == 0.0f && t.rotate.z == 0.0f;
    const glm::vec3 across = glm::transpose(frame_) * t.translate;
    for (int a = 0; a < 3; ++a) {
        if (!mirrorAxis_[a] || refSign_[a] != 0.0f) continue;
        if (!plainMove) refSign_[a] = 1.0f;
        else if (std::abs(across[a]) > 1e-6f * glm::length(t.translate)) refSign_[a] = across[a] > 0.0f ? 1.0f : -1.0f;
    }
    const size_t stride = size_t(kLevels) + 1;
    table_.resize(codes_.size() * stride);
    for (size_t m = 0; m < codes_.size(); ++m) {
        glm::vec3 d(1.0f);   // the mirror's signs
        glm::mat3 Q(0.0f);   // the projection onto the normals of the planes the vertices lie on
        for (int a = 0, c = codes_[m]; a < 3; ++a, c /= 3) {
            if (c % 3 == 2) Q += glm::outerProduct(frame_[a], frame_[a]);
            else if ((c % 3 == 1) != (refSign_[a] < 0.0f)) d[a] = -1.0f;
        }
        const bool mirrored = d != glm::vec3(1.0f), onPlane = Q != glm::mat3(0.0f);
        const glm::mat3 D(glm::vec3(d.x, 0, 0), glm::vec3(0, d.y, 0), glm::vec3(0, 0, d.z));
        const glm::mat3 P = glm::mat3(1.0f) - Q;
        for (int l = 0; l <= kLevels; ++l) {
            if (!usedLevels_[size_t(l)]) continue;
            const float w = l == kLevels ? 1.0f : float(l) / float(kLevels);
            Level& e = table_[m * stride + size_t(l)];
            t.at(w, e.linear, e.offset);
            e.translateOnly = e.linear == glm::mat3(1.0f);
            if (e.translateOnly) e.offset = w * t.translate; // exact: p + w * t
            if (mirrored && turnedMirror_) { // M = F D F^T about the centre c: M T M = (M L M) p + o'
                const glm::mat3 M = frame_ * D * glm::transpose(frame_);
                if (e.translateOnly) { // (a plain move stays one: its linear part is exactly I)
                    e.offset = M * e.offset;
                } else {
                    const glm::mat3 linear = M * e.linear * M;
                    e.offset = centre_ + M * (e.linear * centre_ + e.offset - centre_) - linear * centre_;
                    e.linear = linear;
                }
            } else if (mirrored) {
                e.linear = D * e.linear * D;
                e.offset = d * e.offset;
            }
            e.normal = e.translateOnly ? glm::mat3(1.0f) : glm::transpose(glm::inverse(e.linear));
            if (onPlane) { // p + P (T p - p) = (P L + Q) p + P o: the motion along the plane (normals recomputed)
                if (!e.translateOnly) e.linear = P * e.linear + Q;
                e.offset = P * e.offset;
            }
        }
    }
    std::vector<glm::vec3>& target = layered_ ? mesh.base : mesh.positions;
    std::vector<glm::vec3>* layerDelta = layer_ >= 0 ? &mesh.layers[size_t(layer_)].delta : nullptr;
    parallelRange(verts_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const Level& L = table_[side_[i] * stride + level_[i]];
            const uint32_t v = verts_[i];
            if (layerDelta) { // the move goes into the layer's offsets, scaled up by its weight
                const glm::vec3 p = held(base_[i], L.translateOnly ? base_[i] + L.offset : L.linear * base_[i] + L.offset, i);
                (*layerDelta)[v] = deltas_[0][i] + (p - base_[i]) * invWeight_;
                if (L.translateOnly) {
                    mesh.normals[v] = normals_[i];
                } else {
                    const glm::vec3 n = L.normal * normals_[i];
                    const float len = glm::length(n);
                    mesh.normals[v] = len > 1e-20f ? n / len : normals_[i];
                }
                continue;
            }
            if (L.translateOnly) {
                target[v] = held(base_[i], base_[i] + L.offset, i);
                for (size_t k = 0; k < deltas_.size(); ++k) mesh.layers[k].delta[v] = deltas_[k][i];
                mesh.normals[v] = normals_[i];
                continue;
            }
            target[v] = held(base_[i], L.linear * base_[i] + L.offset, i);
            for (size_t k = 0; k < deltas_.size(); ++k) mesh.layers[k].delta[v] = L.linear * deltas_[k][i];
            const glm::vec3 n = L.normal * normals_[i];
            const float len = glm::length(n);
            mesh.normals[v] = len > 1e-20f ? n / len : normals_[i];
        }
    });
    last_ = t;
    if (turnsFrame_) mesh.frame = t.identity() ? frame0_ : movedFrame(frame0_, t);
    if (layered_) mesh.evaluate(verts_);
    // Rigidly moved normals just turn (above); recompute them only where neighbours move differently.
    if (!boundary_.empty()) mesh.updateNormals(boundary_);
    mesh.markDirtyRange(verts_.front(), verts_.back() + 1);
    moved_ = !t.identity();
}

void TransformSession::applyDisplace(Mesh& mesh, const std::function<glm::vec3(const glm::vec3&, const glm::vec3&)>& to) {
    if (!active_) return;
    displace_ = true;
    if (turnsFrame_) mesh.frame = frame0_; // (no rigid move: the Part's frame stays)
    if (displaced_.size() != verts_.size()) displaced_.assign(verts_.size(), 0);
    std::vector<glm::vec3>& target = layered_ ? mesh.base : mesh.positions;
    std::vector<glm::vec3>* layerDelta = layer_ >= 0 ? &mesh.layers[size_t(layer_)].delta : nullptr;
    std::vector<uint8_t> touched(verts_.size(), 0); // off the original now, or until now
    parallelRange(verts_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const float w = level_[i] == kLevels ? 1.0f : float(level_[i]) / float(kLevels);
            const glm::vec3 p = held(base_[i], base_[i] + w * (sided(i, to) - base_[i]), i);
            const bool off = p != base_[i];
            if (!off && !displaced_[i]) continue;
            touched[i] = 1;
            displaced_[i] = off ? 1 : 0;
            const uint32_t v = verts_[i];
            if (layerDelta) (*layerDelta)[v] = deltas_[0][i] + (p - base_[i]) * invWeight_;
            else target[v] = p; // (the other layers' offsets stay as they were)
        }
    });
    std::vector<uint32_t> changed;
    bool any = false;
    for (size_t i = 0; i < verts_.size(); ++i) {
        if (touched[i]) changed.push_back(verts_[i]);
        any = any || displaced_[i];
    }
    moved_ = any;
    if (changed.empty()) return;
    if (layered_) mesh.evaluate(changed);
    mesh.updateNormals(changed);
    mesh.markDirtyRange(changed.front(), changed.back() + 1);
}

void TransformSession::writeBack(Mesh& mesh) {
    if (turnsFrame_) mesh.frame = frame0_;
    if (layer_ >= 0) {
        std::vector<glm::vec3>& d = mesh.layers[size_t(layer_)].delta;
        for (size_t i = 0; i < verts_.size(); ++i) d[verts_[i]] = deltas_[0][i];
        mesh.evaluate(verts_);
        mesh.updateNormals(verts_);
        return;
    }
    std::vector<glm::vec3>& target = layered_ ? mesh.base : mesh.positions;
    for (size_t i = 0; i < verts_.size(); ++i) {
        target[verts_[i]] = base_[i];
        for (size_t k = 0; k < deltas_.size(); ++k) mesh.layers[k].delta[verts_[i]] = deltas_[k][i];
    }
    if (layered_) mesh.evaluate(verts_);
    mesh.updateNormals(verts_);
}

void TransformSession::restore(Mesh& mesh) {
    if (!active_) return;
    writeBack(mesh);
    moved_ = false;
}

UndoRecord TransformSession::finish(Mesh& mesh, BVH& bvh, std::string label) {
    UndoRecord r;
    if (!active_) return r;
    active_ = false;
    if (!moved_) {
        writeBack(mesh); // an identity transform: leave the mesh exactly as it was
        return r;
    }
    // Recomputed once from the final positions: keeps the mesh's face-normal cache right for later strokes.
    mesh.updateNormals(verts_);
    if (verts_.size() * 4 > mesh.vertexCount()) bvh.refitAll(mesh);
    else bvh.refit(mesh, verts_);
    r.label = std::move(label);
    r.positions.indices = verts_;
    if (turnsFrame_ && mesh.frame != frame0_) r.frame = std::make_unique<PartFrame>(frame0_);
    if (keepOp_ && !displace_) {
        auto op = std::make_shared<TransformOp>();
        op->transform = last_;
        op->mirror = mirror_;
        op->towards = frame_ * glm::vec3(refSign_[0], refSign_[1], refSign_[2]);
        op->verts = verts_;
        op->levels = level_;
        r.transformOp = std::move(op);
    }
    if (layer_ >= 0) { // like a stroke into the layer: its old offsets
        r.layer = layer_;
        r.positions.values = std::move(deltas_[0]);
        *this = TransformSession();
        return r;
    }
    r.layer = -1;
    r.positions.values = std::move(base_);
    for (auto& d : deltas_) {
        UndoChannel<glm::vec3> ch;
        ch.indices = verts_;
        ch.values = std::move(d);
        r.layerOffsets.push_back(std::move(ch));
    }
    *this = TransformSession();
    return r;
}

void TransformSession::cancel(Mesh& mesh, BVH& bvh) {
    if (!active_) return;
    writeBack(mesh);
    if (verts_.size() * 4 > mesh.vertexCount()) bvh.refitAll(mesh);
    else bvh.refit(mesh, verts_);
    *this = TransformSession();
}

std::string vertexCountText(size_t n) {
    std::string digits = std::to_string(n);
    for (int i = int(digits.size()) - 3; i > 0; i -= 3) digits.insert(size_t(i), 1, ',');
    return digits + (n == 1 ? " vertex" : " vertices");
}

bool partMovesWhole(const Document& doc, int index, bool useMask) {
    const bool instance = doc.linkCount(index) > 1 || doc.parts[size_t(index)].moved();
    return instance && !(useMask && doc.partMesh(index).hasMask());
}

size_t transformPart(Document& doc, int index, const MeshTransform& t, bool useMask, float falloff, Symmetry mirror,
                        const std::string& label, const std::vector<float>* weights, bool stopAtPlanes) {
    if (index < 0 || index >= doc.partCount()) return 0;
    Mesh& mesh = doc.partMesh(index);
    const Part& part = doc.parts[size_t(index)];
    if (weights && weights->empty()) return 0;
    // A linked copy (or one moved as a whole before) moves as a whole: its transform, one undo step in its
    // group's history. With a mask, what moves is the shared mesh, in the Part's own space.
    if (!weights && partMovesWhole(doc, index, useMask)) {
        if (!part.visible || mesh.vertexCount() == 0) return 0;
        doc.setPartTransform(index, t.evenScale().matrix() * part.transform, label);
        return mesh.vertexCount();
    }
    const MeshTransform local = part.moved() ? t.inSpaceOf(part.transform) : t;
    if (mirror.local) { // the planes through this Part's centre, turned with its axes
        mirror.pivot = symmetryPivot(mesh);
        mirror.frame = mesh.frame.axes;
    }
    BVH& bvh = doc.partBvh(index);
    UndoStack& undo = doc.partUndo(index);
    TransformSession s;
    const int layer = part.data == doc.activePartInfo().data ? doc.activeLayer : -1; // (the checked-out mesh)
    if (!s.begin(mesh, weights ? *weights : transformWeights(mesh, useMask, falloff), mirror, local.pivot, layer)) return 0;
    if (index == doc.activePart && figurePoseEditing(doc)) s.keepOp(); // a Pose Mesh move (core/FigurePose.h)
    if (stopAtPlanes) s.stopAtPlanes();
    const size_t n = s.movingVertices();
    // A primitive from Append moved as a whole (no mask, no soft joint, no mirror) keeps its settings: the move goes
    // into its placement (core/PrimitiveKit.h).
    const bool wholePrimitive = part.data->primitive.any() && !mirror.x && !mirror.y && !mirror.z &&
                                transformWeights(mesh, useMask, falloff).empty();
    s.apply(mesh, local);
    UndoRecord r = s.finish(mesh, bvh, label);
    if (r.empty()) return 0;
    undo.push(std::move(r));
    if (wholePrimitive) {
        PrimitiveSpec placed = part.data->primitive.spec();
        placed.placement = local.matrix() * placed.placement;
        setPrimitiveSpec(*part.data, std::move(placed), undo.revision());
    }
    return n;
}

} // namespace sf
