// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Rings round a limb for Quad Remesh to follow (core/RingGuides.h).
#include "core/RingGuides.h"

#include "core/BVH.h"
#include "core/Mesh.h"
#include "core/QRemeshGuides.h"
#include "core/Sculpt.h"
#include "core/SurfaceQuery.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace sf {

namespace {

using glm::vec3;

constexpr float kPi = 3.14159265f;
constexpr uint32_t kNone = ~0u;

bool finite(const vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// The triangle nearest `p`, looking further and further out up to `reach` (hidden ones are passed over).
uint32_t nearestTriangle(const Mesh& mesh, const BVH& bvh, const vec3& p, float reach, vec3& at) {
    std::vector<uint32_t> near;
    for (float r = reach / 64.0f; r <= reach * 1.001f; r *= 2.0f) {
        bvh.queryTriangles(mesh, p, r, near);
        float best = r * r;
        uint32_t found = kNone;
        for (uint32_t t : near) {
            if (!mesh.hidden.empty() && mesh.hidden[t]) continue;
            const glm::uvec3 tri = mesh.triangles[t];
            vec3 bary;
            const vec3 q = closestPointOnTriangle(p, mesh.positions[tri.x], mesh.positions[tri.y], mesh.positions[tri.z], bary);
            const float d = glm::dot(q - p, q - p);
            if (d <= best) best = d, found = t, at = q;
        }
        if (found != kNone) return found;
    }
    return kNone;
}

// Walks the cut of the plane (p, n) through the surface from triangle `seed` back to it. A vertex exactly on the plane
// counts as above it, so a cut always enters a triangle by one edge and leaves by another. Gives up past `maxLength`.
bool walkCut(const Mesh& mesh, uint32_t seed, const vec3& p, const vec3& n, float maxLength, SurfaceRing& out) {
    auto side = [&](uint32_t v) { return glm::dot(mesh.positions[v] - p, n); };
    auto crosses = [&](uint32_t t) {
        const glm::uvec3 tri = mesh.triangles[t];
        const bool a = side(tri.x) >= 0.0f, b = side(tri.y) >= 0.0f, c = side(tri.z) >= 0.0f;
        return a != b || b != c;
    };
    if (!crosses(seed)) { // (the point picked lies on an edge or a corner: a neighbour is cut)
        uint32_t other = kNone;
        const glm::uvec3 tri = mesh.triangles[seed];
        for (int k = 0; k < 3 && other == kNone; ++k)
            for (uint32_t t : mesh.vertexTriangles(tri[k]))
                if (crosses(t)) {
                    other = t;
                    break;
                }
        if (other == kNone) return false;
        seed = other;
    }
    out.points.clear();
    out.length = 0.0f;
    out.normal = n;
    uint32_t t = seed, fromA = kNone, fromB = kNone; // the edge the walk came in by
    const size_t limit = mesh.triangles.size() + 1;
    for (size_t step = 0; step < limit; ++step) {
        const glm::uvec3 tri = mesh.triangles[t];
        uint32_t a = kNone, b = kNone;
        for (int k = 0; k < 3; ++k) {
            const uint32_t u = tri[k], v = tri[(k + 1) % 3];
            if ((side(u) >= 0.0f) == (side(v) >= 0.0f)) continue;
            if ((u == fromA && v == fromB) || (u == fromB && v == fromA)) continue;
            a = u, b = v;
            break;
        }
        if (a == kNone) return false;
        // From the lower index to the higher, so both triangles of the edge give the very same point.
        const uint32_t lo = std::min(a, b), hi = std::max(a, b);
        const float dl = side(lo), dh = side(hi);
        const vec3 q = glm::mix(mesh.positions[lo], mesh.positions[hi], std::clamp(dl / (dl - dh), 0.0f, 1.0f));
        if (!out.points.empty()) out.length += glm::length(q - out.points.back());
        out.points.push_back(q);
        if (out.length > maxLength) return false;
        uint32_t next = kNone;
        for (uint32_t o : mesh.vertexTriangles(a)) {
            if (o == t || (!mesh.hidden.empty() && mesh.hidden[o])) continue;
            const glm::uvec3 ot = mesh.triangles[o];
            if (ot.x == b || ot.y == b || ot.z == b) {
                next = o;
                break;
            }
        }
        if (next == kNone) return false; // the edge of a hole
        if (next == seed) {
            if (out.points.size() < 3) return false;
            out.length += glm::length(out.points.back() - out.points.front());
            if (out.length > maxLength || !(out.length > 0.0f)) return false;
            vec3 sum(0.0f);
            float w = 0.0f;
            for (size_t i = 0; i < out.points.size(); ++i) { // (by length: small triangles don't pull the centre over)
                const vec3 u = out.points[i], v = out.points[(i + 1) % out.points.size()];
                const float l = glm::length(v - u);
                sum += 0.5f * (u + v) * l;
                w += l;
            }
            out.centre = sum / w;
            return true;
        }
        fromA = a, fromB = b;
        t = next;
    }
    return false;
}

vec3 anyAcross(const vec3& n) {
    return glm::normalize(glm::cross(n, std::abs(n.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
}

float modelSize(const Mesh& mesh) { return glm::length(mesh.bounds().extent()); }

} // namespace

bool ringThrough(const Mesh& mesh, const BVH& bvh, const vec3& at, const vec3& normal, SurfaceRing& out) {
    const float len = glm::length(normal);
    if (mesh.triangleCount() == 0 || !finite(at) || !(len > 1e-12f) || !std::isfinite(len)) return false;
    vec3 on;
    const uint32_t seed = nearestTriangle(mesh, bvh, at, 0.05f * modelSize(mesh), on);
    return seed != kNone && walkCut(mesh, seed, on, normal / len, std::numeric_limits<float>::max(), out);
}

bool ringAround(const Mesh& mesh, const BVH& bvh, const vec3& at, SurfaceRing& out) {
    if (mesh.triangleCount() == 0 || !finite(at)) return false;
    const float size = modelSize(mesh);
    vec3 on;
    const uint32_t seed = nearestTriangle(mesh, bvh, at, 0.05f * size, on);
    if (seed == kNone) return false;
    const glm::uvec3 tri = mesh.triangles[seed];
    vec3 up = glm::cross(mesh.positions[tri.y] - mesh.positions[tri.x], mesh.positions[tri.z] - mesh.positions[tri.x]);
    // The smooth normal: on a coarse or bumpy surface one triangle says little about the limb.
    if (mesh.normals.size() == mesh.positions.size()) {
        const vec3 smooth = mesh.normals[tri.x] + mesh.normals[tri.y] + mesh.normals[tri.z];
        if (glm::length(smooth) > 1e-6f) up = smooth;
    }
    if (!(glm::length(up) > 0.0f)) return false;
    up = glm::normalize(up);
    const vec3 u = anyAcross(up), v = glm::cross(up, u);

    // The plane that holds the normal and has the shortest way round.
    SurfaceRing best, trial;
    float shortest = std::numeric_limits<float>::max(), bestTurn = 0.0f;
    auto tryTurn = [&](float turn) {
        if (!walkCut(mesh, seed, on, std::cos(turn) * u + std::sin(turn) * v, shortest, trial)) return;
        shortest = trial.length;
        bestTurn = turn;
        std::swap(best, trial);
    };
    constexpr int kTurns = 12;
    for (int i = 0; i < kTurns; ++i) tryTurn(kPi * float(i) / float(kTurns));
    if (best.points.empty()) return false;
    for (float step = 0.5f * kPi / float(kTurns); step > 0.01f; step *= 0.5f) {
        const float from = bestTurn;
        tryTurn(from - step);
        tryTurn(from + step);
    }

    // Square to the limb: its direction is the line through the centres of the cuts a little to either side. (On a
    // cone, or a forearm, the surface normal isn't square to the limb, so neither is the first plane.)
    for (int pass = 0; pass < 3; ++pass) {
        const float aside = 0.25f * best.length / (2.0f * kPi);
        vec3 centre[2];
        bool ok = true;
        for (int s = 0; s < 2 && ok; ++s) {
            const vec3 to = on + best.normal * (s ? aside : -aside);
            vec3 q;
            const uint32_t t = nearestTriangle(mesh, bvh, to, 2.0f * aside, q);
            ok = t != kNone && walkCut(mesh, t, to, best.normal, 1.6f * best.length, trial);
            // (The nearest point may lie beside that plane, and its triangle not be cut by it: cut through it instead.)
            if (!ok && t != kNone) ok = walkCut(mesh, t, q, best.normal, 1.6f * best.length, trial);
            if (ok) centre[s] = trial.centre;
        }
        if (!ok || !(glm::length(centre[1] - centre[0]) > 1e-9f)) break;
        vec3 along = glm::normalize(centre[1] - centre[0]);
        if (glm::dot(along, best.normal) < std::cos(kPi / 4.0f)) break; // no limb here (a bump on a body)
        const float turned = glm::dot(along, best.normal);
        if (!walkCut(mesh, seed, on, along, 1.25f * best.length, trial)) break;
        std::swap(best, trial);
        if (turned > 0.99995f) break; // (half a degree)
    }
    out = std::move(best);
    return true;
}

bool ringTipped(const Mesh& mesh, const BVH& bvh, const SurfaceRing& ring, const vec3& view, float along, SurfaceRing& out) {
    if (ring.points.empty() || !finite(view) || !std::isfinite(along)) return false;
    const vec3 limb = ring.normal;
    vec3 near = -view + limb * glm::dot(view, limb); // from the centre to the viewer, square to the limb
    if (!(glm::length(near) > 1e-3f * glm::length(view))) return false;
    near = glm::normalize(near);
    // The pivot is where the line across the view leaves the limb: it stays on the surface however far the ring tips, so
    // the cut is always looked for on this limb, wherever the pointer has gone.
    float radius = 0.0f, nearest = std::numeric_limits<float>::max();
    vec3 pivot = ring.points.front();
    for (const vec3& p : ring.points) {
        const float d = glm::dot(p - ring.centre, near);
        radius = std::max(radius, d);
        if (std::abs(d) < nearest) nearest = std::abs(d), pivot = p;
    }
    if (!(radius > 0.0f)) return false;
    const float most = radius * std::tan(75.0f * kPi / 180.0f);
    return ringThrough(mesh, bvh, pivot, limb * radius - near * std::clamp(along, -most, most), out);
}

std::vector<SurfaceRing> ringsAlong(const Mesh& mesh, const BVH& bvh, const std::vector<vec3>& path, int count) {
    std::vector<SurfaceRing> rings;
    if (path.empty()) return rings;
    count = std::clamp(count, 1, kMaxRings);
    std::vector<float> walked{0.0f};
    for (size_t i = 1; i < path.size(); ++i) walked.push_back(walked.back() + glm::length(path[i] - path[i - 1]));
    const float total = walked.back();
    if (!(total > 0.0f)) count = 1;
    std::vector<vec3> at;
    size_t seg = 1;
    for (int k = 0; k < count; ++k) {
        const float want = count == 1 ? 0.5f * total : total * float(k) / float(count - 1);
        while (seg + 1 < path.size() && walked[seg] < want) ++seg;
        if (path.size() == 1) {
            at.push_back(path[0]);
            continue;
        }
        const float len = walked[seg] - walked[seg - 1];
        const vec3 p = len > 0.0f ? glm::mix(path[seg - 1], path[seg], std::clamp((want - walked[seg - 1]) / len, 0.0f, 1.0f)) : path[seg];
        SurfaceRing r;
        if (!ringAround(mesh, bvh, p, r)) continue;
        if (!rings.empty() && glm::dot(r.normal, rings.back().normal) < 0.0f) r.normal = -r.normal;
        rings.push_back(std::move(r));
        at.push_back(p);
    }
    if (rings.size() < 3) return rings;
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<vec3> even;
        for (size_t i = 0; i < rings.size(); ++i) {
            const vec3 a = rings[i ? i - 1 : 0].normal, b = rings[std::min(i + 1, rings.size() - 1)].normal;
            even.push_back(a + 2.0f * rings[i].normal + b);
        }
        for (size_t i = 0; i < rings.size(); ++i) {
            SurfaceRing r;
            if (ringThrough(mesh, bvh, at[i], even[i], r) && r.length < 1.25f * rings[i].length) rings[i] = std::move(r);
        }
    }
    return rings;
}

int addRingGuides(std::vector<QRemeshGuide>& guides, const Mesh& mesh, const BVH& bvh, const std::vector<SurfaceRing>& rings,
                  const Symmetry& symmetry) {
    uint32_t stroke = 1;
    for (const QRemeshGuide& g : guides) stroke = std::max(stroke, g.stroke + 1);
    const float step = 0.005f * modelSize(mesh);
    int added = 0;
    for (const SurfaceRing& r : rings) {
        if (r.points.size() < 3) continue;
        std::vector<vec3> path = r.points;
        path.push_back(path.front());
        // At least 48 points round, so a finger of a whole figure is still a round, closed loop.
        const int n = addQRemeshGuide(guides, mesh, bvh, path, symmetry, std::min(step, r.length / 48.0f));
        for (int i = 0; i < n; ++i) guides[guides.size() - 1 - size_t(i)].stroke = stroke;
        added += n;
    }
    return added;
}

} // namespace sf
