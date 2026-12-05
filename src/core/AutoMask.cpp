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

// The Cavity reading of the vertices of `verts` this stroke has not read yet: vertexConcavity blurred kCavityPasses times
// (half a vertex's own, half its ring's mean), about 2 edges of reach. One vertex's own reading flips within an edge or two
// across a crease and follows the triangles' layout there (a stroke took it as a row of teeth along each crease edge). The
// blur runs over those vertices and kCavityPasses edge rings round them, so each reading is the whole mesh's blur there,
// the same whichever dab reaches it first (a blur over a dab's own vertices changed from dab to dab: stripes).
constexpr int kCavityPasses = 16;

// The band's vertex -> place table: open addressing, (vertex << 32 | place), empty = ~0.
uint32_t bandFind(const std::vector<uint64_t>& table, uint32_t v) {
    const size_t mask = table.size() - 1;
    for (size_t h = (v * 2654435761u) & mask;; h = (h + 1) & mask) {
        if (table[h] == ~uint64_t(0)) return ~0u;
        if (uint32_t(table[h] >> 32) == v) return uint32_t(table[h]);
    }
}
void bandPut(std::vector<uint64_t>& table, uint32_t v, uint32_t place) {
    const size_t mask = table.size() - 1;
    for (size_t h = (v * 2654435761u) & mask;; h = (h + 1) & mask)
        if (table[h] == ~uint64_t(0)) return void(table[h] = uint64_t(v) << 32 | place);
}

void readCavity(const Mesh& mesh, std::span<const uint32_t> verts, AutoMaskStroke& st) {
    const size_t n = mesh.vertexCount();
    if (st.cavity.size() < n) st.cavity.resize(n, std::numeric_limits<float>::quiet_NaN());
    std::vector<uint32_t>& band = st.band;
    band.clear();
    for (uint32_t v : verts)
        if (std::isnan(st.cavity[v])) band.push_back(v); // (verts holds each vertex once)
    const size_t fresh = band.size();
    if (!fresh) return;
    size_t cap = 64;
    while (cap < 4 * fresh) cap *= 2;
    std::vector<uint64_t>& table = st.bandTable;
    table.assign(cap, ~uint64_t(0));
    for (size_t i = 0; i < fresh; ++i) bandPut(table, band[i], uint32_t(i));
    const auto add = [&](uint32_t u) {
        if (bandFind(table, u) != ~0u) return;
        if (2 * (band.size() + 1) > table.size()) { // (half full: twice the size)
            table.assign(table.size() * 2, ~uint64_t(0));
            for (size_t i = 0; i < band.size(); ++i) bandPut(table, band[i], uint32_t(i));
        }
        bandPut(table, u, uint32_t(band.size()));
        band.push_back(u);
    };
    size_t ringStart = 0; // (the margin: kCavityPasses rings round them)
    for (int ring = 0; ring < kCavityPasses; ++ring) {
        const size_t ringEnd = band.size();
        for (size_t i = ringStart; i < ringEnd; ++i)
            for (uint32_t u : mesh.neighbors(band[i])) add(u);
        ringStart = ringEnd;
    }
    // Each band vertex's neighbours in the band, by place (looked up once, not once a pass).
    std::vector<uint32_t>& start = st.adjStart;
    std::vector<uint32_t>& adj = st.adj;
    start.assign(band.size() + 1, 0u);
    adj.clear();
    for (size_t i = 0; i < band.size(); ++i) {
        for (uint32_t u : mesh.neighbors(band[i]))
            if (const uint32_t at = bandFind(table, u); at != ~0u) adj.push_back(at);
        start[i + 1] = uint32_t(adj.size());
    }
    st.value.resize(band.size());
    st.next.resize(band.size());
    poolFor(band.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) st.value[i] = vertexConcavity(mesh, band[i]);
    }, 16384);
    for (int pass = 0; pass < kCavityPasses; ++pass) {
        poolFor(band.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                float sum = 0.0f;
                for (uint32_t k = start[i]; k < start[i + 1]; ++k) sum += st.value[adj[k]];
                const uint32_t count = start[i + 1] - start[i];
                st.next[i] = count ? 0.5f * st.value[i] + 0.5f * sum / float(count) : st.value[i];
            }
        }, 16384);
        st.value.swap(st.next);
    }
    for (size_t i = 0; i < fresh; ++i) st.cavity[band[i]] = st.value[i], st.touchedCavity.push_back(band[i]);
}

// A normal in 4 bytes (octahedral, two 16-bit signed fractions); kUnread = not taken this stroke.
constexpr uint32_t kUnread = ~0u;
uint32_t packNormal(glm::vec3 n) {
    n /= std::abs(n.x) + std::abs(n.y) + std::abs(n.z) + 1e-20f;
    glm::vec2 o(n.x, n.y);
    if (n.z < 0.0f)
        o = glm::vec2((1.0f - std::abs(n.y)) * (n.x >= 0.0f ? 1.0f : -1.0f), (1.0f - std::abs(n.x)) * (n.y >= 0.0f ? 1.0f : -1.0f));
    const auto q = [](float f) { return uint32_t(uint16_t(int16_t(std::lround(std::clamp(f, -1.0f, 1.0f) * 32767.0f)))); };
    const uint32_t p = q(o.x) | q(o.y) << 16;
    return p == kUnread ? p - 1 : p; // (-1/32767, -1/32767 moves by one step)
}
glm::vec3 unpackNormal(uint32_t p) {
    glm::vec2 o(float(int16_t(p & 0xffffu)) / 32767.0f, float(int16_t(p >> 16)) / 32767.0f);
    glm::vec3 n(o, 1.0f - std::abs(o.x) - std::abs(o.y));
    if (n.z < 0.0f)
        n.x = (1.0f - std::abs(o.y)) * (o.x >= 0.0f ? 1.0f : -1.0f), n.y = (1.0f - std::abs(o.x)) * (o.y >= 0.0f ? 1.0f : -1.0f);
    return glm::normalize(n);
}

} // namespace

const char* autoMaskId(AutoMask::Kind k) { return kIds[int(k)]; }

void AutoMaskStroke::begin() {
    for (uint32_t v : touchedNormal)
        if (v < normal.size()) normal[v] = kUnread;
    for (uint32_t v : touchedCavity)
        if (v < cavity.size()) cavity[v] = std::numeric_limits<float>::quiet_NaN();
    touchedNormal.clear();
    touchedCavity.clear();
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

FacingWeight::FacingWeight(const AutoMask& am)
    : back(am.channel[AutoMask::Backface]), angle(am.channel[AutoMask::ViewAngle]),
      viewLo(std::cos(glm::radians(am.viewAngle))), viewHi(std::cos(glm::radians(am.viewAngle * 0.5f))) {
    backOn = back.on && back.strength > 0.0f;
    angleOn = angle.on && angle.strength > 0.0f;
}

float FacingWeight::operator()(float c) const {
    const auto shaped = [](const AutoMaskChannel& ch, float raw) {
        if (ch.curve != 1.0f && raw > 0.0f && raw < 1.0f) raw = std::pow(raw, ch.curve);
        return 1.0f - ch.strength * (1.0f - raw);
    };
    float w = 1.0f;
    if (backOn) w *= shaped(back, smooth01(0.0f, 0.1f, c));
    if (angleOn) w *= shaped(angle, smooth01(viewLo, viewHi, c));
    return w;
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
    // The stroke's first reading of each vertex (AutoMaskStroke): the normal where Back faces or View angle is on.
    const bool byNormal = normals && (on(AutoMask::Backface) || on(AutoMask::ViewAngle));
    if (byNormal) {
        if (stroke.normal.size() < mesh.vertexCount()) stroke.normal.resize(mesh.vertexCount(), kUnread);
        stroke.fresh.resize(verts.size());
        poolFor(verts.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                uint32_t& packed = stroke.normal[verts[i]];
                stroke.fresh[i] = packed == kUnread;
                if (stroke.fresh[i]) packed = packNormal(mesh.normals[verts[i]]);
            }
        }, 16384);
        for (size_t i = 0; i < verts.size(); ++i)
            if (stroke.fresh[i]) stroke.touchedNormal.push_back(verts[i]);
    }
    if (normals && on(AutoMask::Cavity)) readCavity(mesh, verts, stroke);
    const FacingWeight facing(am);
    const auto shaped = [&](AutoMask::Kind k, float raw) {
        const AutoMaskChannel& c = am.channel[k];
        if (c.curve != 1.0f && raw > 0.0f && raw < 1.0f) raw = std::pow(raw, c.curve);
        return 1.0f - c.strength * (1.0f - raw);
    };
    poolFor(verts.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const uint32_t v = verts[i];
            float w = 1.0f;
            if (byNormal) {
                const float c = glm::dot(unpackNormal(stroke.normal[v]), toView);
                w *= facing(c);
            }
            if (normals && on(AutoMask::Cavity)) {
                const float read = stroke.cavity[v];
                const float c = read * (am.cavityInvert ? -6.0f : 6.0f); // (the recipe Cavity mask's scale)
                w *= shaped(AutoMask::Cavity, std::clamp(c, 0.0f, 1.0f));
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
}

} // namespace sf
