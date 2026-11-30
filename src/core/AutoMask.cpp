// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/AutoMask.h"
#include "core/Masking.h"
#include "core/Mesh.h"
#include "core/Sculpt.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace sf {

namespace {

const char* const kIds[] = {"backface", "cavity", "face_group", "topological", "view_angle"};
static_assert(std::size(kIds) == size_t(AutoMask::Count));

float smooth01(float lo, float hi, float x) {
    const float t = std::clamp((x - lo) / (hi - lo), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

} // namespace

const char* autoMaskId(AutoMask::Kind k) { return kIds[int(k)]; }

void AutoMaskStroke::begin() {
    if (++epoch == 0) {
        std::fill(stamp.begin(), stamp.end(), 0u);
        epoch = 1;
    }
}

bool AutoMask::any() const {
    for (const AutoMaskChannel& c : channel)
        if (c.on && c.strength > 0.0f) return true;
    return false;
}

void AutoMask::clamp() {
    for (AutoMaskChannel& c : channel) {
        c.strength = std::isfinite(c.strength) ? std::clamp(c.strength, 0.0f, 1.0f) : 1.0f;
        c.curve = std::isfinite(c.curve) ? std::clamp(c.curve, 0.25f, 4.0f) : 1.0f;
    }
    viewAngle = std::isfinite(viewAngle) ? std::clamp(viewAngle, 10.0f, 90.0f) : 60.0f;
}

Json AutoMask::toJson() const {
    Json j = Json::object();
    for (int k = 0; k < Count; ++k) {
        const AutoMaskChannel& c = channel[k];
        if (!c.on) continue;
        Json o = Json::object();
        o.set("strength", double(c.strength));
        o.set("curve", double(c.curve));
        if (k == Cavity && cavityInvert) o.set("invert", true);
        if (k == ViewAngle) o.set("limit", double(viewAngle));
        j.set(kIds[k], std::move(o));
    }
    return j;
}

void AutoMask::applyJson(const Json& j) {
    *this = AutoMask();
    if (!j.isObject()) return;
    for (int k = 0; k < Count; ++k) {
        const Json& o = j[kIds[k]];
        if (!o.isObject()) continue;
        AutoMaskChannel& c = channel[k];
        c.on = true;
        c.strength = float(o["strength"].asNumber(c.strength));
        c.curve = float(o["curve"].asNumber(c.curve));
        if (k == Cavity) cavityInvert = o["invert"].asBool(false);
        if (k == ViewAngle) viewAngle = float(o["limit"].asNumber(viewAngle));
    }
    clamp();
}

void applyAutoMask(const Mesh& mesh, const AutoMask& am, const glm::vec3& center, const glm::vec3& viewDir,
                   std::span<const uint32_t> verts, std::span<float> out, ConnectedScratch& scratch, int64_t& strokeGroup,
                   AutoMaskStroke& stroke) {
    if (verts.empty() || !am.any()) return;
    const auto on = [&](AutoMask::Kind k) { return am.channel[k].on && am.channel[k].strength > 0.0f; };
    const bool normals = mesh.normals.size() == mesh.vertexCount();
    const glm::vec3 toView = glm::length(viewDir) > 1e-12f ? -glm::normalize(viewDir) : glm::vec3(0.0f, 0.0f, 1.0f);

    // Topological: the flood from the vertex nearest the centre through the edges between the dab's vertices.
    uint32_t reached = 0;
    if (on(AutoMask::Topological)) {
        std::vector<uint32_t> joined(verts.begin(), verts.end());
        keepConnected(mesh, center, joined, scratch);
        reached = scratch.epoch; // (keepConnected's last stamp marks what it reached)
    }
    // Face group: the stroke's; at its first dab the group of the shown triangle nearest the centre, around the vertex
    // nearest it.
    const bool byGroup = on(AutoMask::FaceGroup) && mesh.hasFaceGroups();
    if (byGroup && strokeGroup < 0) {
        uint32_t group = 0;
        uint32_t nearest = verts[0];
        float best = std::numeric_limits<float>::max();
        for (uint32_t v : verts) {
            const glm::vec3 d = mesh.positions[v] - center;
            if (const float d2 = glm::dot(d, d); d2 < best) best = d2, nearest = v;
        }
        best = std::numeric_limits<float>::max();
        for (uint32_t t : mesh.vertexTriangles(nearest)) {
            if (mesh.triangleHidden(t)) continue;
            const glm::uvec3& tri = mesh.triangles[t];
            const glm::vec3 c = (mesh.positions[tri.x] + mesh.positions[tri.y] + mesh.positions[tri.z]) / 3.0f;
            const glm::vec3 d = c - center;
            if (const float d2 = glm::dot(d, d); d2 < best) best = d2, group = mesh.facegroupAt(t);
        }
        strokeGroup = group;
    }
    const uint32_t group = byGroup ? uint32_t(strokeGroup) : 0u;
    // The stroke's first reading of each vertex (AutoMaskStroke).
    const bool byNormal = normals && (on(AutoMask::Backface) || on(AutoMask::ViewAngle) || on(AutoMask::Cavity));
    if (byNormal) {
        const size_t n = mesh.vertexCount();
        if (stroke.stamp.size() < n) {
            stroke.stamp.resize(n, 0u);
            stroke.normal.resize(n);
            stroke.cavity.resize(n);
        }
    }
    const bool byCavity = byNormal && on(AutoMask::Cavity);
    if (byCavity) {
        stroke.cav.resize(verts.size());
        stroke.cavNext.resize(verts.size());
    }
    const float viewLo = std::cos(glm::radians(am.viewAngle)), viewHi = std::cos(glm::radians(am.viewAngle * 0.5f));
    const auto shaped = [&](AutoMask::Kind k, float raw) {
        const AutoMaskChannel& c = am.channel[k];
        if (c.curve != 1.0f && raw > 0.0f && raw < 1.0f) raw = std::pow(raw, c.curve);
        return 1.0f - c.strength * (1.0f - raw);
    };
    poolFor(verts.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const uint32_t v = verts[i];
            float w = 1.0f;
            if (byNormal && stroke.stamp[v] != stroke.epoch) {
                stroke.stamp[v] = stroke.epoch;
                stroke.normal[v] = mesh.normals[v];
                stroke.cavity[v] = std::numeric_limits<float>::quiet_NaN();
            }
            if (byNormal && (on(AutoMask::Backface) || on(AutoMask::ViewAngle))) {
                const float c = glm::dot(stroke.normal[v], toView);
                if (on(AutoMask::Backface)) w *= shaped(AutoMask::Backface, smooth01(0.0f, 0.1f, c));
                if (on(AutoMask::ViewAngle)) w *= shaped(AutoMask::ViewAngle, smooth01(viewLo, viewHi, c));
            }
            if (byNormal && on(AutoMask::Cavity)) {
                float& read = stroke.cavity[v];
                if (std::isnan(read)) { // (half the vertex's own, half its ring's mean: one vertex's noise stays out)
                    float ring = 0.0f;
                    int count = 0;
                    for (uint32_t u : mesh.neighbors(v)) ring += vertexConcavity(mesh, u), ++count;
                    read = 0.5f * vertexConcavity(mesh, v) + (count ? 0.5f * ring / float(count) : 0.5f * vertexConcavity(mesh, v));
                }
                const float c = read * (am.cavityInvert ? -6.0f : 6.0f); // (the recipe Cavity mask's scale)
                stroke.cav[i] = std::clamp(c, 0.0f, 1.0f); // (blurred and applied below)
            }
            if (reached) w *= shaped(AutoMask::Topological, scratch.stamp[v] == reached ? 1.0f : 0.0f);
            if (byGroup) {
                int all = 0, in = 0;
                for (uint32_t t : mesh.vertexTriangles(v)) {
                    if (mesh.triangleHidden(t)) continue;
                    ++all;
                    in += mesh.facegroupAt(t) == group;
                }
                w *= shaped(AutoMask::FaceGroup, all ? float(in) / float(all) : 0.0f);
            }
            out[i] *= w;
        }
    }, 16384);
    if (!byCavity) return;
    // Cavity: kBlurPasses passes of half the vertex's own and half its ring's mean, over the dab's vertices.
    constexpr int kBlurPasses = 12;
    const size_t n = mesh.vertexCount();
    if (stroke.slotStamp.size() < n) stroke.slotStamp.resize(n, 0u), stroke.slot.resize(n);
    if (++stroke.slotEpoch == 0) {
        std::fill(stroke.slotStamp.begin(), stroke.slotStamp.end(), 0u);
        stroke.slotEpoch = 1;
    }
    for (size_t i = 0; i < verts.size(); ++i) stroke.slotStamp[verts[i]] = stroke.slotEpoch, stroke.slot[verts[i]] = uint32_t(i);
    for (int pass = 0; pass < kBlurPasses; ++pass) {
        poolFor(verts.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                float sum = 0.0f;
                int count = 0;
                for (uint32_t u : mesh.neighbors(verts[i]))
                    if (stroke.slotStamp[u] == stroke.slotEpoch) sum += stroke.cav[stroke.slot[u]], ++count;
                stroke.cavNext[i] = count ? 0.5f * stroke.cav[i] + 0.5f * sum / float(count) : stroke.cav[i];
            }
        }, 16384);
        stroke.cav.swap(stroke.cavNext);
    }
    poolFor(verts.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) out[i] *= shaped(AutoMask::Cavity, stroke.cav[i]);
    }, 16384);
}

} // namespace sf
