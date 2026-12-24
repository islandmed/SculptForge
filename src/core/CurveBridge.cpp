// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/CurveBridge.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/SurfaceQuery.h"
#include "core/ThreadPool.h"
#include "core/Tube.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <set>

namespace sf {

using glm::vec3;

namespace {

constexpr size_t kLineSamples = 512; // the curve is walked at about this many samples (more where it bends) before it is resampled by length

struct Hasher {
    uint64_t h = 1469598103934665603ull;
    void bytes(const void* p, size_t n) { // (64-bit words: the strip is hashed every frame)
        const unsigned char* c = static_cast<const unsigned char*>(p);
        size_t i = 0;
        for (; i + 8 <= n; i += 8) {
            uint64_t w;
            std::memcpy(&w, c + i, 8);
            h = (h ^ w) * 1099511628211ull;
            h ^= h >> 29;
        }
        for (; i < n; ++i) h = (h ^ c[i]) * 1099511628211ull;
    }
    template <class T> void add(const T& v) { bytes(&v, sizeof v); }
};

uint64_t meshHash(const Mesh& m) {
    Hasher h;
    const size_t n = m.positions.size(), t = m.triangles.size();
    h.add(n);
    h.add(t);
    if (n) h.bytes(m.positions.data(), n * sizeof(vec3));
    return h.h;
}

int partIndexById(const Document& doc, uint32_t id) {
    for (int i = 0; i < doc.partCount(); ++i)
        if (doc.parts[size_t(i)].id == id) return i;
    return -1;
}

bool isCurve(const Document& doc, int i) { return i >= 0 && i < doc.partCount() && !doc.partMesh(i).tube.empty(); }

glm::mat4 placementOf(const Document& doc, int i) { return doc.parts[size_t(i)].transform; }

// A Part a bridge's rows can lie on: visible, with faces, and neither a curve, a bridge strip nor Forge Spheres.
bool isSurfacePart(const Document& doc, int i) {
    const Mesh& m = doc.partMesh(i);
    return doc.parts[size_t(i)].visible && m.triangleCount() > 0 && m.tube.empty() && !m.bridge.active() && m.forgespheres.empty();
}

std::vector<int> surfaceParts(const Document& doc) {
    std::vector<int> out;
    for (int i = 0; i < doc.partCount(); ++i)
        if (isSurfacePart(doc, i)) out.push_back(i);
    return out;
}

// One surface Part's triangles in a TriangleBVH (visible faces only) for nearest-point queries: built once, kept while the Part is
// unchanged (same undo revision, size and sampled positions), so a strip rebuilt after a curve edit pays only for its queries.
struct SurfaceTree {
    uint64_t revision = 0, sample = 0;
    size_t verts = 0, tris = 0;
    TriangleBVH tree;
    bool used = false;
};

uint64_t sampleHash(const Mesh& m) {
    Hasher h;
    const size_t n = m.positions.size(), step = std::max<size_t>(1, n / 2048);
    for (size_t i = 0; i < n; i += step) h.add(m.positions[i]);
    return h.h;
}

std::map<const PartData*, SurfaceTree>& surfaceTrees() {
    static std::map<const PartData*, SurfaceTree> trees;
    return trees;
}

// The nearest point of the Parts' surfaces to scene point `p` (any distance); `p` itself when there is none.
class SurfaceSnapper {
public:
    SurfaceSnapper(Document& doc, const std::vector<int>& parts) {
        auto& trees = surfaceTrees();
        for (auto& [k, t] : trees) t.used = false;
        for (const int i : parts) {
            const Mesh& m = doc.partMesh(i);
            const PartData* key = doc.parts[size_t(i)].data.get();
            SurfaceTree& t = trees[key];
            const uint64_t rev = doc.partUndo(i).revision(), sample = sampleHash(m);
            if (t.tree.empty() || t.revision != rev || t.sample != sample || t.verts != m.positions.size() || t.tris != m.triangles.size()) {
                std::vector<glm::uvec3> faces;
                faces.reserve(m.triangles.size());
                for (size_t f = 0; f < m.triangles.size(); ++f)
                    if (m.hidden.empty() || !m.hidden[f]) faces.push_back(m.triangles[f]);
                t.tree.build(m.positions, std::move(faces));
                t.revision = rev, t.sample = sample, t.verts = m.positions.size(), t.tris = m.triangles.size();
            }
            t.used = true;
            const Part& o = doc.parts[size_t(i)];
            Item item{&t.tree, o.transform, o.moved() ? glm::inverse(o.transform) : glm::mat4(1.0f), o.moved()};
            items_.push_back(item);
        }
        for (auto it = trees.begin(); it != trees.end();) it = it->second.used ? std::next(it) : trees.erase(it); // (Parts gone or no longer surfaces)
    }
    vec3 operator()(const vec3& p) const {
        float best = std::numeric_limits<float>::infinity();
        vec3 found = p;
        for (const Item& it : items_) {
            const vec3 q = it.moved ? vec3(it.inverse * glm::vec4(p, 1.0f)) : p;
            SurfaceHit hit;
            if (!it.tree->closestPoint(q, std::numeric_limits<float>::max(), hit)) continue;
            const vec3 world = it.moved ? vec3(it.transform * glm::vec4(hit.position, 1.0f)) : hit.position;
            const float d = glm::distance(world, p);
            if (d < best) best = d, found = world;
        }
        return found;
    }

private:
    struct Item {
        const TriangleBVH* tree;
        glm::mat4 transform, inverse;
        bool moved;
    };
    std::vector<Item> items_;
};

uint64_t fingerprintOf(const Document& doc, int ia, int ib, const BridgeSpec& s) {
    Hasher h;
    h.add(s.a), h.add(s.b), h.add(s.rows), h.add(s.segments), h.add(s.thickness), h.add(s.reverse), h.add(s.flip), h.add(s.surface);
    if (s.surface) // (the surface Parts moving or being sculpted: their history and place)
        for (int i = 0; i < doc.partCount(); ++i) {
            if (!isSurfacePart(doc, i)) continue;
            h.add(doc.parts[size_t(i)].id), h.add(doc.partUndo(i).revision()), h.add(placementOf(doc, i));
        }
    for (const int i : {ia, ib}) {
        const TubeShape& t = doc.partMesh(i).tube;
        h.add(t.straight);
        h.add(t.points.size());
        for (const TubePoint& p : t.points) h.add(p.position);
        for (const TubePoint& p : t.points)
            if (p.handles) h.add(p.hin), h.add(p.hout);
        h.add(placementOf(doc, i));
    }
    return h.h;
}

float lineLength(const std::vector<vec3>& l) {
    float len = 0.0f;
    for (size_t i = 1; i < l.size(); ++i) len += glm::distance(l[i - 1], l[i]);
    return len;
}

float averageWidth(const std::vector<vec3>& a, const std::vector<vec3>& b) {
    double sum = 0.0;
    for (size_t i = 0; i < a.size(); ++i) sum += double(glm::distance(a[i], b[i]));
    return a.empty() ? 0.0f : float(sum / double(a.size()));
}

} // namespace

std::vector<vec3> bridgeCurveLine(const TubeShape& curve, const glm::mat4& placement, size_t count) {
    if (curve.points.size() < 2 || count < 1) return {};
    TubeShape wire = curve;
    wire.curve = false;
    wire.mirrorX = false;
    float chord = 0.0f;
    for (size_t i = 1; i < wire.points.size(); ++i) chord += glm::distance(wire.points[i - 1].position, wire.points[i].position);
    if (!(chord > 1e-9f) || !std::isfinite(chord)) return {};
    const std::vector<TubeSample> dense = tubeCenterline(wire, std::max(chord / float(kLineSamples), 1e-7f));
    if (dense.size() < 2) return {};
    std::vector<float> along(dense.size(), 0.0f);
    for (size_t i = 1; i < dense.size(); ++i) along[i] = along[i - 1] + glm::distance(dense[i - 1].position, dense[i].position);
    const float length = along.back();
    if (!(length > 1e-9f)) return {};
    const bool moved = placement != glm::mat4(1.0f);
    std::vector<vec3> out(count + 1);
    size_t cursor = 1;
    for (size_t k = 0; k <= count; ++k) {
        const float s = k == count ? length : length * float(k) / float(count);
        while (cursor + 1 < dense.size() && along[cursor] < s) ++cursor;
        const float span = std::max(along[cursor] - along[cursor - 1], 1e-12f);
        const float f = std::clamp((s - along[cursor - 1]) / span, 0.0f, 1.0f);
        vec3 p = glm::mix(dense[cursor - 1].position, dense[cursor].position, f);
        if (moved) p = vec3(placement * glm::vec4(p, 1.0f));
        out[k] = p;
    }
    return out;
}

bool bridgeCurvesOpposed(const std::vector<vec3>& a, const std::vector<vec3>& b) {
    if (a.size() < 2 || b.size() < 2) return false;
    const float same = glm::distance(a.front(), b.front()) + glm::distance(a.back(), b.back());
    const float opposed = glm::distance(a.front(), b.back()) + glm::distance(a.back(), b.front());
    return opposed < same;
}

Mesh bridgeStrip(const std::vector<vec3>& a0, const std::vector<vec3>& b0, const BridgeSpec& spec, std::string* error, const BridgeSnap* snap) {
    const auto fail = [&](const std::string& why) {
        if (error) *error = why;
        return Mesh();
    };
    if (a0.size() != b0.size() || a0.size() < 2) return fail("Bridge: the two lines need the same number of points (at least two)");
    const int R = spec.rows;
    const size_t C = a0.size() - 1;
    if (R < 1 || R > kBridgeMaxRows) return fail("Bridge: rows must be from 1 to " + std::to_string(kBridgeMaxRows));
    if (C > size_t(kBridgeMaxSegments)) return fail("Bridge: at most " + std::to_string(kBridgeMaxSegments) + " segments");
    if (size_t(R) * C > kBridgeMaxQuads) return fail("Bridge: that is " + std::to_string(size_t(R) * C) + " quads (at most " + std::to_string(kBridgeMaxQuads) + "); fewer rows or segments");
    if (!(spec.thickness >= 0.0f && spec.thickness <= kBridgeMaxThickness)) return fail("Bridge: thickness must be from 0 to " + std::to_string(int(kBridgeMaxThickness)));
    for (size_t i = 0; i <= C; ++i)
        if (!std::isfinite(a0[i].x + a0[i].y + a0[i].z + b0[i].x + b0[i].y + b0[i].z)) return fail("Bridge: a curve has a point that is not a number");
    const std::vector<vec3>& a = spec.flip ? b0 : a0; // (flip: the strip is built from b to a, which turns its front over)
    const std::vector<vec3>& b = spec.flip ? a0 : b0;

    const size_t cols = C + 1;
    const size_t top = size_t(R + 1) * cols;
    auto vi = [&](int i, size_t j) { return uint32_t(size_t(i) * cols + j); };
    std::vector<vec3> grid(top);
    for (int i = 0; i <= R; ++i) {
        const float f = float(i) / float(R);
        for (size_t j = 0; j < cols; ++j) grid[vi(i, j)] = glm::mix(a[j], b[j], f);
    }
    if (snap && *snap && R > 1) // (the nearest-surface queries are independent: on the pool)
        poolFor(size_t(R - 1) * cols, [&](size_t begin, size_t end) {
            for (size_t k = begin; k < end; ++k) grid[cols + k] = (*snap)(grid[cols + k]);
        }, 256, 2);

    Mesh m;
    std::vector<uint32_t> groups;
    const bool solid = spec.thickness > 0.0f;
    m.positions = grid;
    auto tri = [&](uint32_t x, uint32_t y, uint32_t z, uint32_t g) {
        m.triangles.emplace_back(x, y, z);
        groups.push_back(g);
    };
    auto quad = [&](uint32_t x, uint32_t y, uint32_t z, uint32_t w, uint32_t g) { // x y z w counter-clockwise seen from the front
        tri(x, y, z, g);
        tri(x, z, w, g);
        m.pairQuad(uint32_t(m.triangles.size() - 2), uint32_t(m.triangles.size() - 1));
    };
    for (int i = 0; i < R; ++i)
        for (size_t j = 0; j < C; ++j) quad(vi(i, j), vi(i, j + 1), vi(i + 1, j + 1), vi(i + 1, j), 1);

    if (solid) {
        // The surface normal at each vertex: the quads' normals (along x across) added up.
        std::vector<vec3> normal(top, vec3(0.0f));
        for (int i = 0; i < R; ++i)
            for (size_t j = 0; j < C; ++j) {
                const vec3 &p00 = grid[vi(i, j)], &p01 = grid[vi(i, j + 1)], &p10 = grid[vi(i + 1, j)], &p11 = grid[vi(i + 1, j + 1)];
                const vec3 n = glm::cross((p01 - p00) + (p11 - p10), (p10 - p00) + (p11 - p01));
                for (const uint32_t v : {vi(i, j), vi(i, j + 1), vi(i + 1, j), vi(i + 1, j + 1)}) normal[v] += n;
            }
        vec3 fallback(0.0f);
        for (const vec3& n : normal)
            if (glm::dot(n, n) > 1e-30f) {
                fallback = glm::normalize(n);
                break;
            }
        if (glm::dot(fallback, fallback) == 0.0f) fallback = vec3(0.0f, 1.0f, 0.0f);
        for (vec3& n : normal) n = glm::dot(n, n) > 1e-30f ? glm::normalize(n) : fallback;
        const float t = spec.thickness * averageWidth(a, b);
        m.positions.resize(2 * top);
        for (size_t v = 0; v < top; ++v) {
            m.positions[v] = grid[v] + normal[v] * (0.5f * t);
            m.positions[top + v] = grid[v] - normal[v] * (0.5f * t);
        }
        const uint32_t off = uint32_t(top);
        for (int i = 0; i < R; ++i)
            for (size_t j = 0; j < C; ++j) quad(off + vi(i, j), off + vi(i + 1, j), off + vi(i + 1, j + 1), off + vi(i, j + 1), 2);
        // The walls round the edge, the loop counter-clockwise seen from the front: a-edge, the end of b, b-edge back, the start.
        std::vector<uint32_t> loop;
        for (size_t j = 0; j < C; ++j) loop.push_back(vi(0, j));
        for (int i = 0; i < R; ++i) loop.push_back(vi(i, C));
        for (size_t j = C; j > 0; --j) loop.push_back(vi(R, j));
        for (int i = R; i > 0; --i) loop.push_back(vi(i, 0));
        for (size_t k = 0; k < loop.size(); ++k) {
            const uint32_t at = loop[k], bt = loop[(k + 1) % loop.size()];
            const uint32_t ab = at + off, bb = bt + off;
            tri(at, bb, bt, 3);
            tri(at, ab, bb, 3);
            m.pairQuad(uint32_t(m.triangles.size() - 2), uint32_t(m.triangles.size() - 1));
        }
    }
    m.facegroups = std::move(groups);
    if (!m.quadPartners.empty()) m.quadPartners.resize(m.triangles.size(), Mesh::kNoQuad);
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

Mesh bridgeBuild(Document& doc, int ia, int ib, const BridgeSpec& spec, std::string* error, int* segmentsOut, bool preview) {
    const auto fail = [&](const std::string& why) {
        if (error) *error = why;
        return Mesh();
    };
    if (!isCurve(doc, ia) || !isCurve(doc, ib)) return fail("Bridge: both Parts need to be Curve or Tube Parts");
    if (ia == ib) return fail("Bridge: pick two different curves");
    if (spec.rows < 1 || spec.rows > kBridgeMaxRows) return fail("Bridge: rows must be from 1 to " + std::to_string(kBridgeMaxRows));
    if (spec.segments < 0 || spec.segments > kBridgeMaxSegments) return fail("Bridge: segments must be from 0 (automatic) to " + std::to_string(kBridgeMaxSegments));
    const TubeShape &ca = doc.partMesh(ia).tube, &cb = doc.partMesh(ib).tube;
    const glm::mat4 pa = placementOf(doc, ia), pb = placementOf(doc, ib);
    int segments = spec.segments;
    if (segments == 0) { // about square quads: the strip's length over its width, times the rows
        std::vector<vec3> la = bridgeCurveLine(ca, pa, 64), lb = bridgeCurveLine(cb, pb, 64);
        if (la.empty() || lb.empty()) return fail("Bridge: a curve needs two points that differ");
        if (spec.reverse) std::reverse(lb.begin(), lb.end());
        const float len = std::max(lineLength(la), lineLength(lb)), width = averageWidth(la, lb);
        const double want = width > 1e-6f * len ? double(len) * double(spec.rows) / double(width) : 64.0;
        segments = int(std::clamp(std::round(want), 1.0, double(kBridgeMaxSegments)));
        segments = std::min(segments, int(std::max<size_t>(1, kBridgeMaxQuads / size_t(spec.rows))));
    }
    std::vector<vec3> la = bridgeCurveLine(ca, pa, size_t(segments)), lb = bridgeCurveLine(cb, pb, size_t(segments));
    if (la.empty() || lb.empty()) return fail("Bridge: a curve needs two points that differ");
    if (spec.reverse) std::reverse(lb.begin(), lb.end());
    if (segmentsOut) *segmentsOut = segments;
    if (!spec.surface || preview) return bridgeStrip(la, lb, spec, error);
    const std::vector<int> surfaces = surfaceParts(doc);
    const SurfaceSnapper snapper(doc, surfaces);
    const BridgeSnap snap = [&](const vec3& p) { return snapper(p); };
    return bridgeStrip(la, lb, spec, error, &snap);
}

namespace {

// The strip for `spec` with its fingerprint and mesh hash filled in, `m` the mesh bridgeBuild made.
void seal(Mesh& m, BridgeSpec spec, uint64_t fingerprint) {
    spec.fingerprint = fingerprint;
    spec.meshHash = meshHash(m);
    m.bridge = spec;
}

BridgeSpec cleaned(BridgeSpec s) {
    s.rows = std::clamp(s.rows, 1, kBridgeMaxRows);
    s.segments = std::clamp(s.segments, 0, kBridgeMaxSegments);
    s.thickness = std::isfinite(s.thickness) ? std::clamp(s.thickness, 0.0f, kBridgeMaxThickness) : 0.0f;
    return s;
}

} // namespace

CommandResult curveBridge(Document& doc, int ia, int ib, BridgeSpec spec, bool select, int* made) {
    if (ia < 0 || ib < 0 || ia >= doc.partCount() || ib >= doc.partCount()) return {false, "Bridge: no such curve Part"};
    if (!isCurve(doc, ia) || !isCurve(doc, ib)) return {false, "Bridge: both Parts need to be Curve or Tube Parts (Tube tool; Curve from edges)"};
    if (ia == ib || doc.parts[size_t(ia)].data == doc.parts[size_t(ib)].data) return {false, "Bridge: pick two different curves"};
    spec = cleaned(spec);
    spec.a = doc.parts[size_t(ia)].id;
    spec.b = doc.parts[size_t(ib)].id;
    spec.reverse = bridgeCurvesOpposed(bridgeCurveLine(doc.partMesh(ia).tube, placementOf(doc, ia), 16),
                                       bridgeCurveLine(doc.partMesh(ib).tube, placementOf(doc, ib), 16));
    std::string err;
    int segments = 0;
    Mesh m = bridgeBuild(doc, ia, ib, spec, &err, &segments);
    if (m.triangleCount() == 0) return {false, err.empty() ? "Bridge: nothing to build" : err};
    seal(m, spec, fingerprintOf(doc, ia, ib, spec));
    const size_t faces = m.triangleCount();
    const std::string name = doc.uniquePartName("Bridge");
    const uint32_t returnTo = doc.activePartInfo().id;
    const int at = doc.addPart(std::move(m), name, false, doc.activePart + 1);
    UndoRecord r; // undo takes the new Part out again
    r.label = "Bridge curves";
    r.part = std::make_shared<PartStep>();
    r.part->id = doc.parts[size_t(at)].id;
    r.part->at = at;
    if (select) {
        r.part->returnTo = returnTo;
        doc.selectPart(at);
    }
    doc.undo.push(std::move(r));
    doc.modified = true;
    if (made) *made = at;
    return {true, "Bridged \"" + doc.parts[size_t(ia < at ? ia : ia + 1)].name + "\" and \"" + doc.parts[size_t(ib < at ? ib : ib + 1)].name + "\" as \"" + name +
                      "\": " + std::to_string(spec.rows) + " rows x " + std::to_string(segments) + " segments, " + std::to_string(faces) + " triangles; it follows the curves"};
}

CommandResult curveBridgeSet(Document& doc, int i, const BridgeSpec& look) {
    if (i < 0 || i >= doc.partCount() || !doc.partMesh(i).bridge.active()) return {false, "Bridge: that Part is not a bridge"};
    BridgeSpec spec = doc.partMesh(i).bridge;
    spec.rows = look.rows, spec.segments = look.segments, spec.thickness = look.thickness, spec.flip = look.flip, spec.reverse = look.reverse, spec.surface = look.surface;
    spec = cleaned(spec);
    const int ia = partIndexById(doc, spec.a), ib = partIndexById(doc, spec.b);
    std::string err;
    Mesh m = bridgeBuild(doc, ia, ib, spec, &err);
    if (m.triangleCount() == 0) return {false, err.empty() ? "Bridge: nothing to build" : err};
    seal(m, spec, fingerprintOf(doc, ia, ib, spec));
    const size_t faces = m.triangleCount();
    const int was = doc.activePart;
    if (!doc.checkedOut(i)) doc.selectPart(i);
    doc.replaceMeshUndoable(std::move(m), "Bridge settings");
    if (was != i && was >= 0 && was < doc.partCount() && !doc.checkedOut(was)) doc.selectPart(was);
    return {true, "Bridge: " + std::to_string(spec.rows) + " rows" + (spec.thickness > 0.0f ? ", thickness " + std::to_string(spec.thickness).substr(0, 5) : ", a sheet") + ", " + std::to_string(faces) + " triangles"};
}

int bridgeRefresh(Document& doc, bool dragging) {
    int built = 0;
    std::set<const PartData*> seen; // (linked Parts share one mesh)
    for (int i = 0; i < doc.partCount(); ++i) {
        Mesh& m = doc.partMesh(i);
        if (!m.bridge.active() || !seen.insert(doc.parts[size_t(i)].data.get()).second) continue;
        const BridgeSpec s = m.bridge;
        const std::string& name = doc.parts[size_t(i)].name;
        const int ia = partIndexById(doc, s.a), ib = partIndexById(doc, s.b);
        if (!isCurve(doc, ia) || !isCurve(doc, ib) || ia == i || ib == i) {
            m.bridge = {};
            doc.addNotice("Bridge \"" + name + "\": a curve is gone, so the strip is a plain Part now");
            continue;
        }
        if (meshHash(m) != s.meshHash) { // sculpted or moved vertex by vertex: it is the user's now
            m.bridge = {};
            doc.addNotice("Bridge \"" + name + "\" was edited, so it no longer follows its curves");
            continue;
        }
        const uint64_t fp = fingerprintOf(doc, ia, ib, s);
        const bool preview = dragging && s.surface; // (built straight across; fingerprint^1 marks that, so the first refresh after the drag builds it in full)
        if (fp == s.fingerprint || (preview && (fp ^ 1) == s.fingerprint)) continue;
        Mesh fresh = bridgeBuild(doc, ia, ib, s, nullptr, nullptr, preview);
        if (fresh.triangleCount() == 0) continue; // (a curve of one point for now: the strip waits)
        seal(fresh, s, preview ? fp ^ 1 : fp);
        const bool active = doc.checkedOut(i);
        Mesh& dst = doc.partMesh(i);
        if (!fresh.selectionSets) fresh.selectionSets = dst.selectionSets;
        fresh.frame = dst.frame;
        dst = std::move(fresh);
        dst.topologyDirty = true;
        if (active) doc.bvhDirty = true;
        else doc.parts[size_t(i)].data->bvhDirty = true;
        doc.modified = true;
        ++built;
    }
    return built;
}

CommandResult curveBridgeBake(Document& doc, int i) {
    if (i < 0 || i >= doc.partCount() || !doc.partMesh(i).bridge.active()) return {false, "Bridge: that Part is not a bridge"};
    const int was = doc.activePart;
    if (!doc.checkedOut(i)) doc.selectPart(i);
    Mesh m = doc.mesh;
    m.bridge = {};
    doc.replaceMeshUndoable(std::move(m), "Bridge bake");
    if (was != i && was >= 0 && was < doc.partCount() && !doc.checkedOut(was)) doc.selectPart(was);
    return {true, "Baked the bridge: it is a plain Part now, ready to sculpt"};
}

Json bridgeToJson(const BridgeSpec& s, const Document& doc) {
    Json j = Json::object();
    j.set("a", double(partIndexById(doc, s.a) + 1));
    j.set("b", double(partIndexById(doc, s.b) + 1));
    j.set("rows", double(s.rows));
    if (s.segments) j.set("segments", double(s.segments));
    if (s.thickness > 0.0f) j.set("thickness", double(s.thickness));
    if (s.reverse) j.set("reverse", true);
    if (s.flip) j.set("flip", true);
    if (s.surface) j.set("surface", true);
    return j;
}

BridgeSpec bridgeFromJson(const Json& j) {
    BridgeSpec s;
    if (!j.isObject()) return s;
    const double a = j["a"].asNumber(0.0), b = j["b"].asNumber(0.0);
    if (!(a >= 1.0 && a <= 100000.0 && b >= 1.0 && b <= 100000.0)) return s;
    s.a = uint32_t(a), s.b = uint32_t(b); // (list positions + 1 until bridgeResolveIds)
    const double rows = j["rows"].asNumber(6.0), segments = j["segments"].asNumber(0.0); // (a damaged file may hold NaN or inf)
    s.rows = std::isfinite(rows) ? int(std::clamp(rows, 1.0, double(kBridgeMaxRows))) : 6;
    s.segments = std::isfinite(segments) ? int(std::clamp(segments, 0.0, double(kBridgeMaxSegments))) : 0;
    const double t = j["thickness"].asNumber(0.0);
    s.thickness = t > 0.0 && std::isfinite(t) ? float(std::min(t, double(kBridgeMaxThickness))) : 0.0f;
    s.reverse = j["reverse"].asBool(false);
    s.flip = j["flip"].asBool(false);
    s.surface = j["surface"].asBool(false);
    return s;
}

void bridgeResolveIds(Document& doc) {
    for (int i = 0; i < doc.partCount(); ++i) {
        Mesh& m = doc.partMesh(i);
        if (!m.bridge.active()) continue;
        const uint32_t a = m.bridge.a, b = m.bridge.b;
        if (a > uint32_t(doc.partCount()) || b > uint32_t(doc.partCount())) {
            m.bridge = {};
            continue;
        }
        m.bridge.a = doc.parts[a - 1].id;
        m.bridge.b = doc.parts[b - 1].id;
        m.bridge.meshHash = meshHash(m);
        const int ia = partIndexById(doc, m.bridge.a), ib = partIndexById(doc, m.bridge.b);
        m.bridge.fingerprint = isCurve(doc, ia) && isCurve(doc, ib) ? fingerprintOf(doc, ia, ib, m.bridge) : 0; // (0: built again at the next refresh)
    }
}

namespace {

// A Part named, or numbered (from part_list), or empty for the active one.
int partArg(const Document& doc, const Args& a, const char* key, int fallback) {
    const std::string which = argString(a, key);
    if (which.empty()) return a.contains(key) ? int(argNumber(a, key, -1.0)) : fallback;
    int found = doc.findPart(which);
    if (found < 0) {
        char* end = nullptr;
        const long v = std::strtol(which.c_str(), &end, 10);
        if (end != which.c_str() && *end == 0) found = int(v);
    }
    return found;
}

} // namespace

void registerCurveBridgeCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    const std::vector<ParamSpec> look{
        {"rows", T::Number, "Quads across the strip, from the first curve to the second (1 to 64, default 6).", false},
        {"segments", T::Number, "Quads along it (0 = automatic, about square quads; up to 1000).", false},
        {"thickness", T::Number, "0 (default): an open sheet. Above 0 (to 1): a closed solid this thick, as a fraction of the strip's average width.", false},
        {"flip", T::Bool, "Turn the strip's front over (default false).", false},
        {"follow_surface", T::Bool, "Put the rows between the curves on the nearest surface of the other Parts, for curves drawn on a model (default false: straight across).", false}};
    auto withLook = [&](std::vector<ParamSpec> head) {
        head.insert(head.end(), look.begin(), look.end());
        return head;
    };
    auto readLook = [](const Args& a, BridgeSpec s) {
        const auto whole = [](double v, int lo, int hi, int fallback) { // (clamped as a double first: lround wraps on a 32-bit long)
            return std::isfinite(v) ? int(std::clamp(std::round(v), double(lo), double(hi))) : fallback;
        };
        s.rows = whole(argNumber(a, "rows", s.rows), 1, kBridgeMaxRows, s.rows);
        s.segments = whole(argNumber(a, "segments", s.segments), 0, kBridgeMaxSegments, s.segments);
        s.thickness = float(argNumber(a, "thickness", s.thickness));
        s.flip = argBool(a, "flip", s.flip);
        s.surface = argBool(a, "follow_surface", s.surface);
        return s;
    };
    reg.add({"curve_bridge",
             "Bridge two curves: a strip of quads between two Curve or Tube Parts (the Tube tool, Curve from edges), a new "
             "\"Bridge\" Part. The same fraction of each curve is joined, so the strip follows both; with a thickness it is a "
             "closed solid. It stays live: moving, adding or resizing points of either curve (tube_set_point, tube_add_point, ...) "
             "builds it again, until it is sculpted or curve_bridge_bake. The curves stay as they are. One undo step.",
             withLook({{"curve_a", T::String, "The first curve (Part name or index from part_list; default: the active Part).", false},
                       {"curve_b", T::String, "The second curve (Part name or index).", true},
                       {"select", T::Bool, "Make the strip the active Part (default false: the curve stays active so you can keep editing it).", false}}),
             [readLook](Document& doc, const Args& a) -> CommandResult {
                 const int ia = partArg(doc, a, "curve_a", doc.activePart), ib = partArg(doc, a, "curve_b", -1);
                 if (ia < 0 || ib < 0) return {false, "Bridge: curve_a and curve_b must be Parts (name or index from part_list)"};
                 return curveBridge(doc, ia, ib, readLook(a, BridgeSpec()), argBool(a, "select", false));
             }});
    reg.add({"curve_bridge_set",
             "Change a bridge Part's strip: rows, segments, thickness or which face is the front. One undo step.",
             withLook({{"part", T::String, "The bridge Part (name or index; default: the active Part).", false},
                       {"reverse", T::Bool, "Walk the second curve from its other end (default: as chosen when it was made).", false}}),
             [readLook](Document& doc, const Args& a) -> CommandResult {
                 const int i = partArg(doc, a, "part", doc.activePart);
                 if (i < 0 || i >= doc.partCount() || !doc.partMesh(i).bridge.active()) return {false, "Bridge: that Part is not a bridge (curve_bridge makes one)"};
                 BridgeSpec s = readLook(a, doc.partMesh(i).bridge);
                 s.reverse = argBool(a, "reverse", s.reverse);
                 return curveBridgeSet(doc, i, s);
             }});
    reg.add({"curve_bridge_bake",
             "Keep a bridge strip as it is: a plain, sculptable Part that no longer follows its curves. One undo step.",
             {{"part", T::String, "The bridge Part (name or index; default: the active Part).", false}},
             [](Document& doc, const Args& a) -> CommandResult { return curveBridgeBake(doc, partArg(doc, a, "part", doc.activePart)); }});
}

} // namespace sf
