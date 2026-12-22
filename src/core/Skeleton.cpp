// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Skeleton.h"

#include "core/BVH.h"
#include "core/Commands.h"
#include "core/Document.h"
#include "core/Json.h"
#include "core/Mesh.h"
#include "core/MeshTransform.h"
#include "core/Parallel.h"
#include "core/PathStroke.h"
#include "core/Symmetry.h"
#include "core/Undo.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace sf {

namespace {

bool identityTurn(const glm::quat& q) { return std::abs(std::abs(q.w) - 1.0f) < 1e-7f; }

// The rotation of a transform (its linear part with the scale taken out).
glm::quat rotationOf(const glm::mat4& m) {
    glm::mat3 r(m);
    for (int c = 0; c < 3; ++c) {
        const float l = glm::length(r[c]);
        r[c] = l > 1e-20f ? r[c] / l : glm::vec3(c == 0, c == 1, c == 2);
    }
    if (glm::determinant(r) < 0.0f) r[0] = -r[0]; // (a mirrored joint: its turn without the reflection)
    return glm::normalize(glm::quat_cast(r));
}

// Each vertex's blended skinning matrix (3x4: the columns of a mat4 without its last row).
inline glm::mat4 blend(const std::vector<glm::mat4>& k, const glm::u16vec4& j, const glm::vec4& w) {
    glm::mat4 m = k[j[0]] * w[0];
    for (int i = 1; i < 4; ++i)
        if (w[i] != 0.0f) m += k[j[i]] * w[i];
    return m;
}

} // namespace

// ---------------------------------------------------------------- skeleton

void Skeleton::finalize() {
    const size_t n = joints.size();
    inverseBind.resize(n);
    localBind.resize(n);
    mirror.assign(n, -1);
    for (size_t j = 0; j < n; ++j) {
        inverseBind[j] = glm::inverse(joints[j].bind);
        const int p = joints[j].parent;
        localBind[j] = p >= 0 ? inverseBind[size_t(p)] * joints[j].bind : joints[j].bind;
    }
    for (size_t j = 0; j < n; ++j) {
        const std::string other = mirroredJointName(joints[j].name);
        if (other.empty()) continue;
        // The same place in the tree on the other side: the path with the name swapped, else the name alone.
        const std::string& path = joints[j].path;
        const std::string head = path.size() >= joints[j].name.size() ? path.substr(0, path.size() - joints[j].name.size()) : std::string();
        int m = -1;
        for (size_t k = 0; k < n && m < 0; ++k)
            if (k != j && joints[k].name == other && joints[k].path == head + other) m = int(k);
        for (size_t k = 0; k < n && m < 0; ++k)
            if (k != j && joints[k].name == other) m = int(k);
        mirror[j] = m;
    }
}

int Skeleton::find(const std::string& key) const {
    for (size_t j = 0; j < joints.size(); ++j)
        if (joints[j].path == key) return int(j);
    for (size_t j = 0; j < joints.size(); ++j)
        if (joints[j].name == key) return int(j);
    return -1;
}

std::vector<uint8_t> Skeleton::branch(std::span<const int> roots) const {
    std::vector<uint8_t> in(joints.size(), 0);
    for (int r : roots)
        if (r >= 0 && size_t(r) < joints.size()) in[size_t(r)] = 1;
    for (size_t j = 0; j < joints.size(); ++j) // (parents come first)
        if (const int p = joints[j].parent; p >= 0 && in[size_t(p)]) in[j] = 1;
    return in;
}

bool SkinRig::atBind() const {
    return std::all_of(pose.begin(), pose.end(), identityTurn);
}

std::vector<glm::quat> restPose(const Skeleton& s) {
    std::vector<glm::quat> pose(s.joints.size(), glm::quat(1, 0, 0, 0));
    for (size_t j = 0; j < s.joints.size() && j < s.localBind.size(); ++j) {
        const glm::quat q = glm::normalize(glm::inverse(rotationOf(s.localBind[j])) * rotationOf(s.joints[j].rest));
        if (1.0f - std::abs(q.w) > 1e-6f) pose[j] = q; // (else the same turn, to float precision)
    }
    return pose;
}

void poseImported(Mesh& mesh, const std::vector<glm::quat>& pose) {
    if (!skinFits(mesh) || pose.size() != mesh.skin->pose.size() || std::all_of(pose.begin(), pose.end(), identityTurn)) return;
    const SkinRig& old = *mesh.skin;
    const SkinWeights& sw = *old.weights;
    auto rest = std::make_shared<SkinRest>();
    rest->base = mesh.layers.empty() ? mesh.positions : mesh.base;
    for (const auto& l : mesh.layers) rest->deltas.push_back(l.delta);
    const std::vector<glm::mat4> k = skinMatrices(*old.skeleton, pose);
    std::vector<glm::vec3>& base = mesh.layerTarget(-1);
    parallelFor(mesh.vertexCount(), [&](size_t b, size_t e) {
        for (size_t v = b; v < e; ++v) {
            const glm::mat4 m = blend(k, sw.joints[v], sw.weights[v]);
            base[v] = glm::vec3(m * glm::vec4(rest->base[v], 1.0f));
            for (size_t l = 0; l < rest->deltas.size(); ++l) mesh.layers[l].delta[v] = glm::mat3(m) * rest->deltas[l][v];
        }
    });
    if (!mesh.layers.empty()) mesh.evaluateAll();
    mesh.recomputeAllNormals();
    auto rig = std::make_shared<SkinRig>(old);
    rig->pose = pose;
    rig->rest = std::move(rest);
    rig->posedHash = meshShapeHash(mesh);
    mesh.skin = std::move(rig);
}

bool skinFits(const Mesh& mesh) {
    const SkinRig* s = mesh.skin.get();
    return s && s->skeleton && s->weights && !s->skeleton->joints.empty() && s->vertexCount() == mesh.vertexCount() &&
           s->pose.size() == s->skeleton->joints.size() && s->skeleton->localBind.size() == s->skeleton->joints.size();
}

std::vector<glm::mat4> jointTransforms(const Skeleton& s, std::span<const glm::quat> pose) {
    std::vector<glm::mat4> w(s.joints.size());
    for (size_t j = 0; j < s.joints.size(); ++j) {
        const int p = s.joints[j].parent;
        const glm::mat4 turn = j < pose.size() && !identityTurn(pose[j]) ? glm::mat4_cast(pose[j]) : glm::mat4(1.0f);
        w[j] = (p >= 0 ? w[size_t(p)] : glm::mat4(1.0f)) * s.localBind[j] * turn;
    }
    return w;
}

std::vector<glm::mat4> skinMatrices(const Skeleton& s, std::span<const glm::quat> pose) {
    std::vector<glm::mat4> k = jointTransforms(s, pose);
    const std::vector<glm::mat4> world = s.twists.empty() ? std::vector<glm::mat4>() : k;
    for (size_t j = 0; j < k.size(); ++j) k[j] = k[j] * s.inverseBind[j];
    k.reserve(s.influenceCount());
    for (const SkelTwist& t : s.twists) {
        // The driver's turn, seen in the followed joint's frame; its twist is the part about the axis (swing-twist).
        glm::quat q = t.driver < pose.size() ? glm::normalize(pose[t.driver]) : glm::quat(1, 0, 0, 0);
        const glm::quat frame = glm::inverse(rotationOf(s.joints[t.joint].bind)) * rotationOf(s.joints[t.driver].bind);
        q = frame * q * glm::inverse(frame);
        if (q.w < 0.0f) q = -q;
        const float angle = 2.0f * std::atan2(glm::dot(glm::vec3(q.x, q.y, q.z), t.axis), q.w);
        k.push_back(world[t.joint] * glm::mat4_cast(glm::angleAxis(t.scale * angle, t.axis)) * s.inverseBind[t.joint]);
    }
    return k;
}

glm::quat jointFrame(const Skeleton& s, std::span<const glm::mat4> world, int j) {
    if (j < 0 || size_t(j) >= s.joints.size()) return glm::quat(1, 0, 0, 0);
    const int p = s.joints[size_t(j)].parent;
    return rotationOf((p >= 0 && size_t(p) < world.size() ? world[size_t(p)] : glm::mat4(1.0f)) * s.localBind[size_t(j)]);
}

std::string mirroredJointName(const std::string& name) {
    // Whole words first: Left / Right in any case ("LeftArm", "Arm_Left", "left_hand").
    static const std::array<std::pair<const char*, const char*>, 3> words = {
        {{"Left", "Right"}, {"left", "right"}, {"LEFT", "RIGHT"}}};
    for (const auto& [l, r] : words) {
        if (size_t at = name.find(l); at != std::string::npos) return name.substr(0, at) + r + name.substr(at + std::strlen(l));
        if (size_t at = name.find(r); at != std::string::npos) return name.substr(0, at) + l + name.substr(at + std::strlen(r));
    }
    // A one-letter side set off by _ . - : or a space, at the start, the end or between ("L_arm", "arm_l", "arm.L",
    // "arm_joint_L_1"): the first such letter.
    auto sep = [](char c) { return c == '_' || c == '.' || c == '-' || c == ':' || c == ' '; };
    auto swapSide = [](char c) { return c == 'L' ? 'R' : c == 'R' ? 'L' : c == 'l' ? 'r' : c == 'r' ? 'l' : '\0'; };
    if (name.size() >= 3)
        for (size_t i = 0; i < name.size(); ++i) {
            const bool before = i == 0 || sep(name[i - 1]), after = i + 1 == name.size() || sep(name[i + 1]);
            if (before && after && swapSide(name[i])) {
                std::string out = name;
                out[i] = swapSide(name[i]);
                return out;
            }
        }
    return {};
}

glm::quat mirrorRotationX(const glm::quat& q) { return glm::quat(q.w, q.x, -q.y, -q.z); }

void packInfluences(std::span<const int> joints, std::span<const float> weights, size_t perVertex, size_t vertices,
                    int fallback, SkinWeights& out) {
    out.joints.assign(vertices, glm::u16vec4(uint16_t(std::max(fallback, 0))));
    out.weights.assign(vertices, glm::vec4(1.0f, 0.0f, 0.0f, 0.0f));
    if (perVertex == 0) return;
    std::vector<std::pair<float, int>> best;
    for (size_t v = 0; v < vertices; ++v) {
        best.clear();
        for (size_t k = 0; k < perVertex; ++k) {
            const size_t i = v * perVertex + k;
            if (i >= joints.size() || i >= weights.size()) break;
            const float w = weights[i];
            if (!std::isfinite(w) || w <= 0.0f || joints[i] < 0 || joints[i] > 0xFFFF) continue;
            // The same joint named twice adds up.
            auto same = std::find_if(best.begin(), best.end(), [&](const auto& b) { return b.second == joints[i]; });
            if (same != best.end()) same->first += w;
            else best.emplace_back(w, joints[i]);
        }
        const size_t keep = std::min(best.size(), kSkinInfluences);
        std::partial_sort(best.begin(), best.begin() + std::ptrdiff_t(keep), best.end(),
                          [](const auto& a, const auto& b) { return a.first > b.first || (a.first == b.first && a.second < b.second); });
        float sum = 0.0f;
        for (size_t k = 0; k < keep; ++k) sum += best[k].first;
        if (!(sum > 0.0f) || !std::isfinite(sum)) continue; // rigid to the fallback joint
        glm::u16vec4 j(uint16_t(best[0].second));
        glm::vec4 w(0.0f);
        for (size_t k = 0; k < keep; ++k) {
            j[int(k)] = uint16_t(best[k].second);
            w[int(k)] = best[k].first / sum;
        }
        out.joints[v] = j;
        out.weights[v] = w;
    }
}

SkinMix& SkinMix::operator+=(const SkinMix& o) {
    for (int i = 0; i < o.count; ++i) {
        int at = -1;
        for (int k = 0; k < count; ++k)
            if (joint[k] == o.joint[i]) at = k;
        if (at >= 0) {
            weight[at] += o.weight[i];
        } else if (count < kMixInfluences) {
            joint[count] = o.joint[i];
            weight[count++] = o.weight[i];
        } else {
            int lightest = 0;
            for (int k = 1; k < count; ++k)
                if (weight[k] < weight[lightest]) lightest = k;
            if (o.weight[i] > weight[lightest]) {
                joint[lightest] = o.joint[i];
                weight[lightest] = o.weight[i];
            }
        }
    }
    return *this;
}

SkinMix& SkinMix::operator*=(float s) {
    for (int k = 0; k < count; ++k) weight[k] *= s;
    return *this;
}

SkinMix skinMixOf(const SkinWeights& w, uint32_t v) {
    SkinMix m;
    for (int k = 0; k < 4; ++k)
        if (w.weights[v][k] > 0.0f) {
            m.joint[m.count] = w.joints[v][k];
            m.weight[m.count++] = w.weights[v][k];
        }
    return m;
}

void mixesToWeights(std::span<const SkinMix> mixes, int fallback, SkinWeights& out) {
    std::vector<int> joints(mixes.size() * kMixInfluences, 0);
    std::vector<float> weights(mixes.size() * kMixInfluences, 0.0f);
    for (size_t v = 0; v < mixes.size(); ++v)
        for (int k = 0; k < mixes[v].count; ++k) {
            joints[v * kMixInfluences + size_t(k)] = mixes[v].joint[k];
            weights[v * kMixInfluences + size_t(k)] = mixes[v].weight[k];
        }
    packInfluences(joints, weights, kMixInfluences, mixes.size(), fallback, out);
}

std::shared_ptr<const SkinRig> reskinned(const Mesh& mesh, const SkinRig& rig, std::shared_ptr<const SkinWeights> weights) {
    if (!rig.skeleton || !weights || weights->joints.size() != mesh.vertexCount() || weights->weights.size() != mesh.vertexCount()) return nullptr;
    auto out = std::make_shared<SkinRig>(rig);
    out->weights = std::move(weights);
    out->rest = nullptr;
    out->posedHash = 0;
    if (out->atBind() || out->pose.size() != out->skeleton->joints.size()) return out; // (the mesh is its own rest shape)
    const Skeleton& s = *out->skeleton;
    const SkinWeights& sw = *out->weights;
    const std::vector<glm::vec3>& base = mesh.layers.empty() ? mesh.positions : mesh.base;
    auto rest = std::make_shared<SkinRest>();
    rest->base = base;
    for (const auto& l : mesh.layers) rest->deltas.push_back(l.delta);
    const std::vector<glm::mat4> k = skinMatrices(s, out->pose);
    parallelFor(mesh.vertexCount(), [&](size_t b, size_t e) {
        for (size_t v = b; v < e; ++v) {
            const glm::mat4 m = blend(k, sw.joints[v], sw.weights[v]);
            if (std::abs(glm::determinant(glm::mat3(m))) < 1e-12f) continue;
            const glm::mat4 inv = glm::inverse(m);
            rest->base[v] = glm::vec3(inv * glm::vec4(base[v], 1.0f));
            for (auto& d : rest->deltas) d[v] = glm::mat3(inv) * d[v];
        }
    });
    out->rest = std::move(rest);
    out->posedHash = meshShapeHash(mesh);
    return out;
}

uint64_t meshShapeHash(const Mesh& mesh) {
    uint64_t h = 1469598103934665603ull ^ (uint64_t(mesh.layers.size()) << 32) ^ mesh.vertexCount();
    auto mix = [&h](const std::vector<glm::vec3>& v) {
        const size_t words = v.size() * 3;
        const float* f = v.empty() ? nullptr : &v[0].x;
        uint64_t a = h;
        for (size_t i = 0; i < words; ++i) {
            uint32_t u;
            std::memcpy(&u, f + i, 4);
            a = (a ^ u) * 1099511628211ull;
        }
        h = a ^ (a >> 29);
    };
    mix(mesh.layers.empty() ? mesh.positions : mesh.base);
    for (const auto& l : mesh.layers) mix(l.delta);
    return h ? h : 1;
}

// ---------------------------------------------------------------- posing

bool PoseSession::begin(const Mesh& mesh, std::span<const int> changing) {
    *this = PoseSession();
    if (!skinFits(mesh)) return false;
    start_ = mesh.skin;
    const SkinRig& rig = *start_;
    const Skeleton& s = *rig.skeleton;
    const SkinWeights& sw = *rig.weights;
    const size_t n = mesh.vertexCount();
    const std::vector<glm::vec3>& base = mesh.layers.empty() ? mesh.positions : mesh.base;
    const uint64_t hash = meshShapeHash(mesh);
    if (rig.rest && rig.posedHash == hash && rig.rest->base.size() == n && rig.rest->deltas.size() == mesh.layers.size()) {
        rest_ = rig.rest;
    } else {
        // Never posed, or sculpted since: the mesh as it is, taken back to the bind pose.
        auto rest = std::make_shared<SkinRest>();
        rest->base = base;
        rest->deltas.reserve(mesh.layers.size());
        for (const auto& l : mesh.layers) rest->deltas.push_back(l.delta);
        if (!rig.atBind()) {
            const std::vector<glm::mat4> k = skinMatrices(s, rig.pose);
            parallelFor(n, [&](size_t b, size_t e) {
                for (size_t v = b; v < e; ++v) {
                    const glm::mat4 m = blend(k, sw.joints[v], sw.weights[v]);
                    const glm::mat3 lin(m);
                    if (std::abs(glm::determinant(lin)) < 1e-12f) continue; // (opposed turns cancel: leave it)
                    const glm::mat4 inv = glm::inverse(m);
                    rest->base[v] = glm::vec3(inv * glm::vec4(base[v], 1.0f));
                    const glm::mat3 il(inv);
                    for (auto& d : rest->deltas) d[v] = il * d[v];
                }
            });
        }
        rest_ = std::move(rest);
    }
    roots_.assign(changing.begin(), changing.end());
    // The vertices the changing joints (and every joint below them) can move.
    if (changing.empty()) {
        verts_.resize(n);
        for (size_t v = 0; v < n; ++v) verts_[v] = uint32_t(v);
    } else {
        const std::vector<uint8_t> in = s.branch(changing);
        for (size_t v = 0; v < n; ++v) {
            const glm::u16vec4& j = sw.joints[v];
            const glm::vec4& w = sw.weights[v];
            const auto moves = [&](size_t i) { // a joint in the changing branches, or a helper that follows one
                if (i < in.size()) return in[i] != 0;
                if (i >= s.influenceCount()) return false;
                const SkelTwist& t = s.twists[i - in.size()];
                return in[t.joint] != 0 || in[t.driver] != 0;
            };
            for (int k = 0; k < 4; ++k)
                if (w[k] > 0.0f && moves(j[k])) {
                    verts_.push_back(uint32_t(v));
                    break;
                }
        }
    }
    base_.resize(verts_.size());
    deltas_.assign(mesh.layers.size(), std::vector<glm::vec3>(verts_.size()));
    for (size_t i = 0; i < verts_.size(); ++i) {
        base_[i] = base[verts_[i]];
        for (size_t l = 0; l < mesh.layers.size(); ++l) deltas_[l][i] = mesh.layers[l].delta[verts_[i]];
    }
    pose_ = rig.pose;
    active_ = true;
    return true;
}

void PoseSession::apply(Mesh& mesh, std::span<const glm::quat> pose) {
    if (!active_ || pose.size() != pose_.size()) return;
    if (roots_.empty()) {
        pose_.assign(pose.begin(), pose.end());
    } else { // this Part's own turns, the changing joints' from `pose`
        pose_ = start_->pose;
        for (int r : roots_)
            if (r >= 0 && size_t(r) < pose_.size()) pose_[size_t(r)] = pose[size_t(r)];
    }
    const SkinRig& rig = *start_;
    const SkinWeights& sw = *rig.weights;
    const std::vector<glm::mat4> k = skinMatrices(*rig.skeleton, pose_);
    std::vector<glm::vec3>& base = mesh.layerTarget(-1);
    const SkinRest& rest = *rest_;
    // At the bind pose every vertex is its rest shape exactly (the matrices are only nearly the identity).
    const bool bind = std::all_of(pose_.begin(), pose_.end(), identityTurn);
    parallelFor(verts_.size(), [&](size_t b, size_t e) {
        if (bind) {
            for (size_t i = b; i < e; ++i) {
                const uint32_t v = verts_[i];
                base[v] = rest.base[v];
                for (size_t l = 0; l < rest.deltas.size() && l < mesh.layers.size(); ++l) mesh.layers[l].delta[v] = rest.deltas[l][v];
            }
            return;
        }
        for (size_t i = b; i < e; ++i) {
            const uint32_t v = verts_[i];
            const glm::mat4 m = blend(k, sw.joints[v], sw.weights[v]);
            base[v] = glm::vec3(m * glm::vec4(rest.base[v], 1.0f));
            if (!rest.deltas.empty()) {
                const glm::mat3 lin(m);
                for (size_t l = 0; l < rest.deltas.size() && l < mesh.layers.size(); ++l)
                    mesh.layers[l].delta[v] = lin * rest.deltas[l][v];
            }
        }
    }, 4096);
    if (!mesh.layers.empty()) mesh.evaluate(verts_);
    mesh.updateNormals(verts_);
    moved_ = true;
}

UndoRecord PoseSession::finish(Mesh& mesh, BVH& bvh, std::string label) {
    UndoRecord r;
    if (!active_) return r;
    active_ = false;
    const bool same = pose_.size() == start_->pose.size() &&
                      std::equal(pose_.begin(), pose_.end(), start_->pose.begin(),
                                 [](const glm::quat& a, const glm::quat& b) { return a == b; });
    if (!moved_ || same) {
        if (moved_) { // back exactly as it was
            std::vector<glm::vec3>& base = mesh.layerTarget(-1);
            for (size_t i = 0; i < verts_.size(); ++i) {
                base[verts_[i]] = base_[i];
                for (size_t l = 0; l < deltas_.size() && l < mesh.layers.size(); ++l) mesh.layers[l].delta[verts_[i]] = deltas_[l][i];
            }
            if (!mesh.layers.empty()) mesh.evaluate(verts_);
            mesh.updateNormals(verts_);
        }
        *this = PoseSession();
        return r;
    }
    if (verts_.size() * 4 > mesh.vertexCount()) bvh.refitAll(mesh);
    else bvh.refit(mesh, verts_);
    auto rig = std::make_shared<SkinRig>(*start_);
    rig->pose = pose_;
    rig->rest = rest_;
    rig->posedHash = meshShapeHash(mesh);
    r.label = std::move(label);
    r.layer = -1;
    r.positions.indices = verts_;
    r.positions.values = std::move(base_);
    for (auto& d : deltas_) {
        UndoChannel<glm::vec3> ch;
        ch.indices = verts_;
        ch.values = std::move(d);
        r.layerOffsets.push_back(std::move(ch));
    }
    r.skin = std::make_unique<SkinUndo>();
    r.skin->rig = start_;
    mesh.skin = std::move(rig);
    *this = PoseSession();
    return r;
}

void PoseSession::cancel(Mesh& mesh, BVH& bvh) {
    if (!active_) return;
    pose_ = start_->pose; // finish() puts the originals back and makes no step (the tree never moved)
    (void)finish(mesh, bvh, {});
}

std::vector<int> skeletonParts(const Document& doc) {
    std::vector<int> out;
    const Mesh& active = doc.mesh;
    if (!skinFits(active)) return out;
    const Skeleton& s = *active.skin->skeleton;
    out.push_back(doc.activePart);
    std::vector<const PartData*> seen{doc.activePartInfo().data.get()};
    for (int i = 0; i < doc.partCount(); ++i) {
        const PartData* d = doc.parts[size_t(i)].data.get();
        if (std::find(seen.begin(), seen.end(), d) != seen.end()) continue;
        const Mesh& m = doc.partMesh(i);
        if (!skinFits(m)) continue;
        const Skeleton& o = *m.skin->skeleton;
        if (&o != &s && (o.figure != s.figure || o.name != s.name || o.joints.size() != s.joints.size())) continue;
        seen.push_back(d);
        out.push_back(i);
    }
    return out;
}

bool setSkeletonPose(Document& doc, const std::vector<glm::quat>& pose, const std::string& label, std::string& message) {
    const std::vector<int> parts = skeletonParts(doc);
    if (parts.empty()) {
        message = doc.mesh.skin ? "The skeleton's weights don't fit this mesh any more (its vertices changed)"
                                : "This Part has no skeleton (import a rigged USD file)";
        return false;
    }
    if (pose.size() != doc.mesh.skin->skeleton->joints.size()) {
        message = "The pose has the wrong number of joints";
        return false;
    }
    UndoBatchScope batch; // every Part of the figure in one undo step
    size_t moved = 0;
    for (int i : parts) {
        Mesh& m = doc.partMesh(i);
        std::vector<int> changed;
        for (size_t j = 0; j < pose.size(); ++j)
            if (pose[j] != m.skin->pose[j]) changed.push_back(int(j));
        if (changed.empty()) continue;
        PoseSession session;
        if (!session.begin(m, changed)) continue;
        session.apply(m, pose);
        moved += session.movingVertices();
        UndoRecord r = session.finish(m, doc.partBvh(i), label);
        if (!r.empty()) doc.partUndo(i).push(std::move(r));
    }
    message = label + ": " + vertexCountText(moved) + (parts.size() > 1 ? " in " + std::to_string(parts.size()) + " Parts" : "");
    return true;
}

// ---------------------------------------------------------------- presets

Json poseToJson(const Skeleton& s, std::span<const glm::quat> pose) {
    Json j = Json::object();
    j.set("format", "sculptforge-pose");
    j.set("version", 1);
    j.set("skeleton", s.name);
    Json joints = Json::object();
    for (size_t k = 0; k < s.joints.size() && k < pose.size(); ++k) {
        if (identityTurn(pose[k])) continue;
        Json q = Json::array();
        for (float c : {pose[k].w, pose[k].x, pose[k].y, pose[k].z}) q.push(double(c));
        joints.set(s.joints[k].path, std::move(q));
    }
    j.set("joints", std::move(joints));
    return j;
}

bool poseFromJson(const Skeleton& s, const Json& j, std::vector<glm::quat>& pose, std::string& error, size_t* matched) {
    pose.assign(s.joints.size(), glm::quat(1, 0, 0, 0));
    const Json& joints = j["joints"];
    if (!j.isObject() || !joints.isObject()) {
        error = "Not a pose preset (no \"joints\")";
        return false;
    }
    size_t found = 0;
    for (const auto& [key, value] : joints.members()) {
        if (!value.isArray() || value.size() != 4) continue;
        double c[4];
        bool finite = true;
        for (size_t k = 0; k < 4; ++k) {
            c[k] = value[k].asNumber(std::nan(""));
            finite &= std::isfinite(c[k]) && std::abs(c[k]) <= 2.0;
        }
        const glm::quat q{float(c[0]), float(c[1]), float(c[2]), float(c[3])};
        if (!finite || glm::length(q) < 1e-6f) continue;
        const int at = s.find(key);
        if (at < 0) continue;
        pose[size_t(at)] = glm::normalize(q);
        ++found;
    }
    if (matched) *matched = found;
    if (found == 0 && !joints.members().empty()) {
        error = "None of the preset's joints are in this skeleton";
        return false;
    }
    return true;
}

// ---------------------------------------------------------------- commands

namespace {

CommandResult needSkeleton(const Document& doc) {
    if (!doc.mesh.skin) return {false, "This Part has no skeleton (import a rigged USD file)"};
    if (!skinFits(doc.mesh))
        return {false, "The skeleton's weights fit " + std::to_string(doc.mesh.skin->vertexCount()) +
                           " vertices; this mesh has " + std::to_string(doc.mesh.vertexCount()) +
                           " (a remesh or another subdivision level): step back to that mesh to pose"};
    return {true, {}};
}

CommandResult posed(Document& doc, const std::vector<glm::quat>& pose, const std::string& label) {
    std::string msg;
    const bool ok = setSkeletonPose(doc, pose, label, msg);
    return {ok, msg};
}

} // namespace

void registerSkeletonCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"skeleton_info",
             "Skeleton: the active Part's joints (name, parent, turned or not), the Parts bound to the same skeleton and "
             "how many vertices it weights.",
             {},
             [](Document& doc, const Args&) -> CommandResult {
                 if (CommandResult c = needSkeleton(doc); !c.ok) return c;
                 const SkinRig& rig = *doc.mesh.skin;
                 const Skeleton& s = *rig.skeleton;
                 std::string msg = "Skeleton " + s.name + ": " + std::to_string(s.joints.size()) + " joints, " +
                                   std::to_string(skeletonParts(doc).size()) + " Part(s), " + vertexCountText(rig.vertexCount()) +
                                   (rig.atBind() ? ", bind pose" : ", posed") + ". Joints:";
                 for (size_t j = 0; j < s.joints.size(); ++j) {
                     msg += (j ? ", " : " ") + s.joints[j].name;
                     if (!identityTurn(rig.pose[j])) msg += " (turned)";
                     if (j >= 199) {
                         msg += ", ...";
                         break;
                     }
                 }
                 return {true, msg};
             }});
    reg.add({"skeleton_pose",
             "Skeleton: turn one joint (and everything below it follows its weights). `rotate` is degrees about X, Y, Z "
             "(the scene's axes, about the joint), added to its current turn; with `set` the joint's own turn is set "
             "instead (its axes, from the bind pose). `symmetry` turns the other side's joint (Left/Right, _l/_r) as its "
             "mirror image. Every Part bound to the skeleton follows; one undo step.",
             {{"joint", T::String, "Joint name or path", true},
              {"rotate", T::String, "Degrees \"x,y,z\"", true},
              {"set", T::Bool, "Set the joint's own turn instead of adding (default false)"},
              {"symmetry", T::Bool, "Mirror onto the other side's joint (default false)"}},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (CommandResult c = needSkeleton(doc); !c.ok) return c;
                 const SkinRig& rig = *doc.mesh.skin;
                 const Skeleton& s = *rig.skeleton;
                 const int j = s.find(argString(a, "joint"));
                 if (j < 0) return {false, "No joint " + argString(a, "joint") + " in skeleton " + s.name};
                 glm::vec3 deg(0.0f);
                 if (!parseVec3(argString(a, "rotate"), deg) || !std::isfinite(deg.x + deg.y + deg.z))
                     return {false, "rotate wants three numbers, \"x,y,z\" in degrees"};
                 std::vector<glm::quat> pose = rig.pose;
                 const bool set = argBool(a, "set", false);
                 const std::vector<glm::mat4> world = jointTransforms(s, pose);
                 auto turn = [&](int joint, const glm::quat& q) {
                     if (set) {
                         pose[size_t(joint)] = q;
                         return;
                     }
                     const glm::quat frame = jointFrame(s, world, joint);
                     pose[size_t(joint)] = glm::normalize(glm::inverse(frame) * q * frame * pose[size_t(joint)]);
                 };
                 const glm::quat q = eulerRotation(deg);
                 turn(j, q);
                 std::string label = "Pose " + s.joints[size_t(j)].name;
                 if (argBool(a, "symmetry", false)) {
                     const int m = s.mirror[size_t(j)];
                     if (m >= 0) {
                         // The mirror image in the Part's space: a joint's own turn goes through its frame there and back.
                         const glm::quat fj = jointFrame(s, world, j), fm = jointFrame(s, world, m);
                         turn(m, set ? glm::normalize(glm::inverse(fm) * mirrorRotationX(fj * q * glm::inverse(fj)) * fm)
                                     : mirrorRotationX(q));
                         label += " (and " + s.joints[size_t(m)].name + ")";
                     }
                 }
                 return posed(doc, pose, label);
             }});
    reg.add({"skeleton_reset",
             "Skeleton: back to the bind pose (the pose the mesh was modelled in), or just one joint's turn. One undo step.",
             {{"joint", T::String, "Only this joint (default: every joint)"}},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (CommandResult c = needSkeleton(doc); !c.ok) return c;
                 const Skeleton& s = *doc.mesh.skin->skeleton;
                 std::vector<glm::quat> pose = doc.mesh.skin->pose;
                 const std::string name = argString(a, "joint");
                 if (name.empty()) {
                     pose.assign(s.joints.size(), glm::quat(1, 0, 0, 0));
                     return posed(doc, pose, "Reset pose");
                 }
                 const int j = s.find(name);
                 if (j < 0) return {false, "No joint " + name + " in skeleton " + s.name};
                 pose[size_t(j)] = glm::quat(1, 0, 0, 0);
                 return posed(doc, pose, "Reset " + s.joints[size_t(j)].name);
             }});
    reg.add({"skeleton_rest",
             "Skeleton: turn every joint to the file's rest pose (its restTransforms; often the same as the bind pose). "
             "One undo step.",
             {},
             [](Document& doc, const Args&) -> CommandResult {
                 if (CommandResult c = needSkeleton(doc); !c.ok) return c;
                 return posed(doc, restPose(*doc.mesh.skin->skeleton), "Rest pose");
             }});
    reg.add({"skeleton_apply",
             "Skeleton: copy the posed Part as a new Part without a skeleton, placed after it. The posed Part keeps its live pose. One undo step.",
             {{"name", T::String, "Name of the new Part (default \"<Part> posed\")"}},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (CommandResult c = needSkeleton(doc); !c.ok) return c;
                 Mesh copy = doc.mesh;
                 copy.skin.reset();
                 copy.multires.reset();
                 const std::string source = doc.activePartInfo().name;
                 const std::string wanted = argString(a, "name", source + " posed");
                 const glm::mat4 place = doc.activePartInfo().transform;
                 const int at = doc.addPart(std::move(copy), doc.uniquePartName(wanted), false, doc.activePart + 1);
                 doc.parts[size_t(at)].transform = place;
                 UndoRecord r;
                 r.label = "Apply pose";
                 r.part = std::make_shared<PartStep>();
                 r.part->id = doc.parts[size_t(at)].id;
                 r.part->at = at;
                 doc.undo.push(std::move(r));
                 doc.modified = true;
                 return {true, "Applied the pose as a new Part, " + doc.parts[size_t(at)].name + "; " + source +
                                   " keeps its skeleton and pose"};
             }});
    reg.add({"skeleton_remove",
             "Skeleton: take the skeleton off the active Part; its mesh stays as posed now. One undo step.",
             {},
             [](Document& doc, const Args&) -> CommandResult {
                 if (!doc.mesh.skin) return {false, "This Part has no skeleton"};
                 UndoRecord r;
                 r.label = "Remove skeleton";
                 r.skin = std::make_unique<SkinUndo>();
                 r.skin->rig = std::move(doc.mesh.skin);
                 doc.mesh.skin.reset();
                 doc.undo.push(std::move(r));
                 return {true, "Removed the skeleton; the mesh keeps its pose"};
             }});
    reg.add({"skeleton_pose_save",
             "Skeleton: write the current pose to a small JSON preset (joint turns by joint path) to load on this or a "
             "matching skeleton.",
             {{"path", T::String, "Output .json file", true}},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (CommandResult c = needSkeleton(doc); !c.ok) return c;
                 const std::string path = argString(a, "path");
                 std::ofstream f(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
                 const std::string text = poseToJson(*doc.mesh.skin->skeleton, doc.mesh.skin->pose).dump(true);
                 if (!f || !(f << text << "\n")) return {false, "Cannot write " + path};
                 return {true, "Saved the pose to " + path};
             }});
    reg.add({"skeleton_pose_load",
             "Skeleton: pose the skeleton from a JSON preset (skeleton_pose_save); joints it doesn't name go to the bind "
             "pose. One undo step.",
             {{"path", T::String, "Pose preset .json", true}},
             [](Document& doc, const Args& a) -> CommandResult {
                 if (CommandResult c = needSkeleton(doc); !c.ok) return c;
                 const std::string path = argString(a, "path");
                 std::ifstream f(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
                 if (!f) return {false, "Cannot open " + path};
                 std::string text;
                 constexpr size_t kMaxPresetBytes = size_t(16) << 20;
                 char buf[65536];
                 while (f.read(buf, sizeof buf) || f.gcount() > 0) {
                     text.append(buf, size_t(f.gcount()));
                     if (text.size() > kMaxPresetBytes) return {false, path + " is too big for a pose preset"};
                 }
                 Json j;
                 std::string err;
                 if (!Json::parseStrict(text, j, err)) return {false, "Not a pose preset: " + err};
                 std::vector<glm::quat> pose;
                 size_t matched = 0;
                 if (!poseFromJson(*doc.mesh.skin->skeleton, j, pose, err, &matched)) return {false, err};
                 CommandResult r = posed(doc, pose, "Load pose");
                 if (r.ok) r.message += " (" + std::to_string(matched) + " joints from the preset)";
                 return r;
             }});
}


// ---- Symmetry that follows the bind pose ----

struct BindGrid {
    std::shared_ptr<const SkinRest> rest; // (keeps the points alive; the grid is only valid for it)
    glm::vec3 lo{0.0f};
    float cell = 1.0f;
    glm::ivec3 dim{1};
    std::vector<uint32_t> start, items; // CSR: the vertices of cell c are items[start[c] .. start[c+1])

    glm::ivec3 cellOf(const glm::vec3& p) const {
        const glm::vec3 q = (p - lo) / cell;
        return glm::clamp(glm::ivec3(glm::floor(glm::clamp(q, glm::vec3(-1e6f), glm::vec3(1e6f)))), glm::ivec3(0), dim - 1);
    }
    size_t index(const glm::ivec3& c) const { return (size_t(c.z) * size_t(dim.y) + size_t(c.y)) * size_t(dim.x) + size_t(c.x); }

    void build(std::shared_ptr<const SkinRest> r) {
        rest = std::move(r);
        const std::vector<glm::vec3>& pts = rest->base;
        glm::vec3 mn(1e30f), mx(-1e30f);
        size_t n = 0;
        for (const glm::vec3& p : pts) {
            if (!std::isfinite(p.x + p.y + p.z)) continue;
            mn = glm::min(mn, p);
            mx = glm::max(mx, p);
            ++n;
        }
        if (n == 0) {
            dim = glm::ivec3(1);
            start.assign(2, 0);
            items.clear();
            return;
        }
        lo = mn;
        const glm::vec3 ext = mx - mn;
        const float longest = std::max({ext.x, ext.y, ext.z, 1e-6f});
        const float volume = std::max(ext.x, longest * 1e-3f) * std::max(ext.y, longest * 1e-3f) * std::max(ext.z, longest * 1e-3f);
        cell = std::max(std::cbrt(volume / std::max(1.0f, float(n) * 0.5f)), longest / 256.0f);
        for (;;) {
            dim = glm::max(glm::ivec3(glm::ceil(ext / cell)), glm::ivec3(1));
            if (double(dim.x) * dim.y * dim.z <= double(n) * 4.0 + 64.0) break;
            cell *= 1.26f;
        }
        const size_t cells = size_t(dim.x) * size_t(dim.y) * size_t(dim.z);
        start.assign(cells + 1, 0);
        for (const glm::vec3& p : pts)
            if (std::isfinite(p.x + p.y + p.z)) ++start[index(cellOf(p)) + 1];
        for (size_t c = 0; c < cells; ++c) start[c + 1] += start[c];
        items.resize(start[cells]);
        std::vector<uint32_t> fill(start.begin(), start.end() - 1);
        for (size_t v = 0; v < pts.size(); ++v)
            if (std::isfinite(pts[v].x + pts[v].y + pts[v].z)) items[fill[index(cellOf(pts[v]))]++] = uint32_t(v);
    }

    // The vertex nearest `p` within `maxDist` (UINT32_MAX when none).
    uint32_t nearest(const glm::vec3& p, float maxDist) const {
        const std::vector<glm::vec3>& pts = rest->base;
        const glm::ivec3 c0 = cellOf(p);
        float bestD2 = maxDist * maxDist;
        uint32_t best = UINT32_MAX;
        const int maxRing = std::max({dim.x, dim.y, dim.z});
        for (int k = 0; k <= maxRing; ++k) {
            // Everything in an unvisited ring is farther than (k - 1) cells from p.
            const float gap = float(k - 1) * cell;
            if (k > 1 && gap * gap > bestD2) break;
            for (int z = std::max(c0.z - k, 0); z <= std::min(c0.z + k, dim.z - 1); ++z)
                for (int y = std::max(c0.y - k, 0); y <= std::min(c0.y + k, dim.y - 1); ++y)
                    for (int x = std::max(c0.x - k, 0); x <= std::min(c0.x + k, dim.x - 1); ++x) {
                        if (std::max({std::abs(x - c0.x), std::abs(y - c0.y), std::abs(z - c0.z)}) != k) continue;
                        const size_t c = index({x, y, z});
                        for (uint32_t i = start[c]; i < start[c + 1]; ++i) {
                            const glm::vec3 d = pts[items[i]] - p;
                            const float d2 = glm::dot(d, d);
                            if (d2 < bestD2 || (d2 == bestD2 && items[i] < best)) {
                                bestD2 = d2;
                                best = items[i];
                            }
                        }
                    }
        }
        return best;
    }
};

BindMirror::~BindMirror() = default;

std::shared_ptr<const BindMirror> makeBindMirror(const Mesh& mesh, const std::shared_ptr<const BindMirror>& previous) {
    if (!skinFits(mesh) || mesh.skin->atBind() || !mesh.skin->rest || mesh.skin->rest->base.size() != mesh.vertexCount())
        return nullptr;
    if (previous && previous->rig == mesh.skin) return previous;
    auto out = std::make_shared<BindMirror>();
    out->rig = mesh.skin;
    out->skin = skinMatrices(*mesh.skin->skeleton, mesh.skin->pose);
    if (previous && previous->grid && previous->grid->rest == mesh.skin->rest) {
        out->grid = previous->grid;
        out->bindPivot = previous->bindPivot;
    } else {
        auto grid = std::make_shared<BindGrid>();
        grid->build(mesh.skin->rest);
        out->grid = std::move(grid);
        // Local symmetry's pivot in the bind pose: the middle of its box in the Part's own axes (as symmetryPivot).
        const bool turned = mesh.frame.axes != glm::mat3(1.0f);
        const glm::mat3 toFrame = glm::transpose(mesh.frame.axes);
        AABB box;
        for (const glm::vec3& p : mesh.skin->rest->base)
            if (std::isfinite(p.x + p.y + p.z)) box.expand(turned ? toFrame * p : p);
        out->bindPivot = box.valid() ? (turned ? mesh.frame.axes * box.center() : box.center()) : glm::vec3(0.0f);
    }
    return out;
}

namespace {

glm::mat4 blendedAt(const BindMirror& m, uint32_t v) {
    const SkinWeights& sw = *m.rig->weights;
    return blend(m.skin, sw.joints[v], sw.weights[v]);
}

// The rotation (or rotoreflection) nearest to `x` (Newton's iteration for the polar factor; the sign of the determinant stays).
glm::mat3 polarFactor(glm::mat3 r) {
    for (int i = 0; i < 12; ++i) {
        const glm::mat3 next = 0.5f * (r + glm::transpose(glm::inverse(r)));
        float d = 0.0f;
        for (int c = 0; c < 3; ++c) d += glm::dot(next[c] - r[c], next[c] - r[c]);
        r = next;
        if (d < 1e-12f) break;
    }
    return r;
}

bool usable(const glm::mat4& a) {
    const float det = glm::determinant(glm::mat3(a));
    return std::isfinite(det) && std::abs(det) > 1e-6f && std::isfinite(a[3].x + a[3].y + a[3].z);
}

bool finite3(const glm::vec3& v) { return std::isfinite(v.x + v.y + v.z); }

} // namespace

bool bindMirrorCopies(const BindMirror& mirror, const Mesh& mesh, const BVH& bvh, const glm::vec3& center, float reach,
                      std::span<const SymCopy> plain, bool local, std::vector<SymCopy>& out) {
    out.assign(plain.begin(), plain.end());
    if (plain.size() < 2 || !mirror.grid || mirror.rig != mesh.skin || mesh.vertexCount() != mirror.rig->vertexCount() ||
        mesh.triangles.empty() || !(reach > 0.0f) || !finite3(center))
        return false;
    const uint32_t v = bvh.nearestVertex(mesh, center, reach);
    if (v == UINT32_MAX) return true; // (the dab is in the air: nothing to follow)
    const glm::mat4 a = blendedAt(mirror, v);
    if (!usable(a)) return true;
    const glm::mat4 inv = glm::inverse(a);
    const glm::vec3 b = glm::vec3(inv * glm::vec4(center, 1.0f));
    if (!finite3(b)) return true;
    const glm::mat3 invLin(inv);
    for (size_t i = 1; i < plain.size(); ++i) {
        const SymCopy& s = plain[i];
        // The copy about the bind pose's pivot (Local symmetry's is the bind pose's box centre, not the posed one's).
        const glm::vec3 pivot = local ? mirror.bindPivot : s.pivot;
        const glm::vec3 b2 = pivot + s.m * (b - pivot);
        const uint32_t w = mirror.grid->nearest(b2, reach);
        if (w == UINT32_MAX) continue; // (nothing within reach: the plain copy, not the wrong limb)
        const glm::mat4 a2 = blendedAt(mirror, w);
        if (!usable(a2)) continue;
        const glm::vec3 c2 = glm::vec3(a2 * glm::vec4(b2, 1.0f));
        const glm::mat3 turn = polarFactor(glm::mat3(a2) * s.m * invLin);
        const float det = glm::determinant(turn);
        if (!finite3(c2) || !std::isfinite(det) || std::abs(det - glm::determinant(s.m)) > 0.5f) continue;
        SymCopy c;
        c.m = turn;
        c.pivot = s.pivot;
        c.offset = c2 - (s.pivot + turn * (center - s.pivot));
        out[i] = c;
    }
    return true;
}

} // namespace sf
