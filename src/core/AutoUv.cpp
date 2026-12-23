// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/AutoUv.h"

#include "core/Mesh.h"
#include "core/OpControl.h"
#include "core/Texture.h"

#include <xatlas.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace sf {

namespace {

// One run's progress, cancel and time limit. xatlas asks it from its loops and worker threads, very often.
class Watch {
public:
    using Clock = std::chrono::steady_clock;

    Watch(const AutoUvProgress& progress, double timeLimit, std::atomic<AutoUvStage>* stageOut, bool mcp)
        : progress_(progress), control_(mcp ? currentOpControl() : nullptr),
          limit_(timeLimit >= 0.0 ? timeLimit : autoUvTimeLimit), start_(Clock::now()), out_(stageOut) {}

    // True to go on. `done` of `total` is how far `stage` is (total 0: not known).
    bool check(AutoUvStage stage, uint32_t done = 0, uint32_t total = 0) {
        if (stopped_.load(std::memory_order_relaxed)) return false;
        const double now = std::chrono::duration<double>(Clock::now() - start_).count();
        const bool late = limit_ > 0.0 && now > limit_;
        // (a new stage is told at once; else ten times a second is plenty. Loose pieces are unwrapped side by side and
        // keeping quads whole packs again, so an earlier stage can ask after a later one: the stage shown never goes back)
        if (!late && int(stage) <= stage_.load(std::memory_order_relaxed) && now < next_.load(std::memory_order_relaxed)) return true;
        const std::lock_guard lock(mutex_);
        if (stopped_) return false;
        stage_ = std::max(stage_.load(), int(stage));
        const AutoUvStage shown = AutoUvStage(stage_.load());
        next_ = now + 0.1;
        // Rough share of the time each stage takes.
        static constexpr float kFrom[] = {0.0f, 0.02f, 0.45f, 0.6f, 0.65f, 0.85f, 0.95f, 1.0f};
        const float part = total > 0 ? std::clamp(float(done) / float(total), 0.0f, 1.0f) : 0.0f;
        fraction_ = std::max(fraction_, kFrom[int(stage)] + part * (kFrom[int(stage) + 1] - kFrom[int(stage)]));
        if (out_) out_->store(shown);
        bool go = !progress_ || progress_(fraction_);
        if (control_) {
            const OpControlScope scope(control_); // (this may be a worker thread)
            opProgress(0.95f * fraction_, std::string("Auto UV: ") + autoUvStageName(shown));
            if (opCancelled()) go = false;
        }
        if (go && late) timedOut_ = true, go = false;
        if (!go) stopped_ = true;
        return go;
    }
    bool stopped() const { return stopped_; }
    bool timedOut() const { return timedOut_; }
    // Why it stopped.
    bool fail(AutoUvResult& out, std::string& error) const {
        out.timedOut = timedOut_;
        error = timedOut_ ? kAutoUvTooDetailed : "Auto UV was cancelled";
        return false;
    }

private:
    const AutoUvProgress& progress_;
    OpControl* const control_;
    const double limit_;
    const Clock::time_point start_;
    std::atomic<AutoUvStage>* const out_;
    std::mutex mutex_;
    std::atomic<bool> stopped_{false}, timedOut_{false};
    std::atomic<int> stage_{-1};
    std::atomic<double> next_{0.0};
    float fraction_ = 0.0f;
};

bool onTick(xatlas::TickStage::Enum stage, uint32_t done, uint32_t total, void* user) {
    AutoUvStage s = AutoUvStage::Cutting;
    switch (stage) {
    case xatlas::TickStage::Cutting: s = AutoUvStage::Cutting; break;
    case xatlas::TickStage::Growing: s = AutoUvStage::Growing; break;
    case xatlas::TickStage::Merging: s = AutoUvStage::Merging; break;
    case xatlas::TickStage::Flattening:
        s = AutoUvStage::Flattening;
        // (xatlas counts the cutting and the flattening in one total: flattening is its second half)
        done = done > total / 2 ? done - total / 2 : 0;
        total /= 2;
        break;
    case xatlas::TickStage::Packing: s = AutoUvStage::Packing; break;
    case xatlas::TickStage::Count: break;
    }
    return static_cast<Watch*>(user)->check(s, done, total);
}

// Between stages xatlas only asks this (the ticks tell the stage and how far).
bool onProgress(xatlas::ProgressCategory category, int percent, void* user) {
    auto* watch = static_cast<Watch*>(user);
    if (category == xatlas::ProgressCategory::AddMesh) return watch->check(AutoUvStage::Reading, uint32_t(percent), 100);
    return !watch->stopped();
}

void attach(xatlas::Atlas* atlas, Watch& watch) {
    xatlas::SetProgressCallback(atlas, onProgress, &watch);
    xatlas::SetTickFunc(atlas, onTick, &watch);
}

// xatlas judges its input by absolute tolerances (colocal vertices, zero-area faces, chart planarity), so the same
// shape unwrapped well at one size and gave up, or came out in hundreds of needless slivers, at another: a clean sphere
// of radius 0.01 returned "no charts" at 89k triangles, and dense meshes in small scene units (members' 843k and 4.5M
// triangle meshes) did too. The positions go in scaled (by a power of two: exact, so the UVs are the ones the full-size
// mesh would give) to a bounding-box diagonal of about kDiagonal; UVs don't depend on the scale.
constexpr double kDiagonal = 1000.0;

// The positions xatlas is given: `positions` itself when its size is fine, else `scaled`, a copy.
const std::vector<glm::vec3>& xatlasPositions(const std::vector<glm::vec3>& positions, std::vector<glm::vec3>& scaled) {
    glm::vec3 lo(std::numeric_limits<float>::max()), hi(std::numeric_limits<float>::lowest());
    for (const glm::vec3& p : positions) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) continue;
        lo = glm::min(lo, p);
        hi = glm::max(hi, p);
    }
    const double diagonal = hi.x >= lo.x ? double(glm::length(glm::dvec3(hi) - glm::dvec3(lo))) : 0.0;
    if (!(diagonal > 0.0) || !std::isfinite(diagonal)) return positions;
    int exponent = 0;
    std::frexp(kDiagonal / diagonal, &exponent);
    const float factor = std::ldexp(1.0f, exponent - 1); // the power of two at or below kDiagonal / diagonal
    if (factor == 1.0f || !std::isfinite(factor) || factor == 0.0f) return positions;
    scaled.resize(positions.size());
    for (size_t i = 0; i < positions.size(); ++i) scaled[i] = positions[i] * factor;
    return scaled;
}

// ---------------------------------------------------------------------------------------------------------------
// Quads stay quads
//
// xatlas cuts the triangles it is given, so an island border can run along the diagonal of a quad (two triangles
// Mesh::quadPartners pairs): the halves then get different corner UVs, and the exporters (OBJ, FBX, the Bridge) write
// the pair as two triangles. After the unwrap each such pair is put into one island: one half is unfolded across the
// diagonal into the other half's island (a triangle laid next to its neighbour, no other UV moves), unless that would
// flip it or overlap the island; then the islands are packed again.
// ---------------------------------------------------------------------------------------------------------------
constexpr uint32_t kNoMate = ~0u;

struct UvGrid {
    float cell = 1.0f;
    std::unordered_map<uint64_t, std::vector<uint32_t>> cells;
    static uint64_t key(int x, int y) { return (uint64_t(uint32_t(x)) << 32) | uint32_t(y); }
    template <class F>
    void forCells(const glm::vec2 p[3], F&& f) const {
        const glm::vec2 lo = glm::min(p[0], glm::min(p[1], p[2])), hi = glm::max(p[0], glm::max(p[1], p[2]));
        const int x0 = int(std::floor(lo.x / cell)), x1 = int(std::floor(hi.x / cell));
        const int y0 = int(std::floor(lo.y / cell)), y1 = int(std::floor(hi.y / cell));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) f(key(x, y));
    }
};

float signedArea(const glm::vec2 p[3]) {
    return 0.5f * ((p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[2].x - p[0].x) * (p[1].y - p[0].y));
}

// The interiors of two triangles overlap by more than `tol` (separating axis test over the six edge normals).
bool trianglesOverlap(const glm::vec2 a[3], const glm::vec2 b[3], float tol) {
    for (int pass = 0; pass < 2; ++pass) {
        const glm::vec2* t = pass == 0 ? a : b;
        for (int i = 0; i < 3; ++i) {
            const glm::vec2 e = t[(i + 1) % 3] - t[i];
            const glm::vec2 n = glm::normalize(glm::vec2(-e.y, e.x));
            if (!std::isfinite(n.x) || !std::isfinite(n.y)) return true;
            float lo0 = 1e30f, hi0 = -1e30f, lo1 = 1e30f, hi1 = -1e30f;
            for (int k = 0; k < 3; ++k) {
                const float d0 = glm::dot(a[k], n), d1 = glm::dot(b[k], n);
                lo0 = std::min(lo0, d0), hi0 = std::max(hi0, d0);
                lo1 = std::min(lo1, d1), hi1 = std::max(hi1, d1);
            }
            if (std::min(hi0, hi1) - std::max(lo0, lo1) <= tol) return false;
        }
    }
    return true;
}

struct QuadSeamFix {
    const std::vector<glm::vec3>& pos;
    const std::vector<glm::uvec3>& tris;
    const std::vector<uint32_t>& mate;
    const xatlas::Mesh& m;
    std::vector<glm::vec2> verts;    // UV vertices (the unwrap's, then new ones), in atlas pixels
    std::vector<uint32_t> index;     // per corner
    std::vector<uint32_t> chartOf;   // per triangle (~0u: none)
    UvGrid grid;
    std::vector<uint8_t> gridded;    // per chart: its triangles are in `grid`
    std::unordered_map<uint64_t, uint32_t> vertexOf; // (chart, mesh vertex) -> UV vertex, for the charts looked at
    std::vector<uint8_t> mapped;     // per chart: vertexOf has it

    QuadSeamFix(const std::vector<glm::vec3>& p, const std::vector<glm::uvec3>& t, const std::vector<uint32_t>& q,
                const xatlas::Mesh& mesh)
        : pos(p), tris(t), mate(q), m(mesh) {}

    glm::vec2 uv(uint32_t t, int j) const { return verts[index[size_t(t) * 3 + j]]; }
    void corners(uint32_t t, glm::vec2 out[3]) const {
        for (int j = 0; j < 3; ++j) out[j] = uv(t, j);
    }
    static uint64_t vkey(uint32_t chart, uint32_t v) { return (uint64_t(chart) << 32) | v; }

    bool matches(uint32_t t, uint32_t u) const {
        for (int j = 0; j < 3; ++j) {
            for (int k = 0; k < 3; ++k) {
                if (tris[t][j] != tris[u][k]) continue;
                const uint32_t a = index[size_t(t) * 3 + j], b = index[size_t(u) * 3 + k];
                if (a != b && glm::distance(verts[a], verts[b]) > 1e-4f) return false;
            }
        }
        return true;
    }

    void init() {
        verts.resize(m.vertexCount);
        for (uint32_t i = 0; i < m.vertexCount; ++i) verts[i] = glm::vec2(m.vertexArray[i].uv[0], m.vertexArray[i].uv[1]);
        index.assign(m.indexArray, m.indexArray + m.indexCount);
        chartOf.assign(tris.size(), ~0u);
        for (uint32_t c = 0; c < m.chartCount; ++c)
            for (uint32_t k = 0; k < m.chartArray[c].faceCount; ++k)
                if (m.chartArray[c].faceArray[k] < chartOf.size()) chartOf[m.chartArray[c].faceArray[k]] = c;
        gridded.assign(m.chartCount, 0);
        mapped.assign(m.chartCount, 0);
        double edges = 0.0;
        size_t n = 0;
        for (uint32_t t = 0; t < tris.size(); ++t) {
            if (chartOf[t] == ~0u) continue;
            for (int j = 0; j < 3; ++j) edges += double(glm::distance(uv(t, j), uv(t, (j + 1) % 3))), ++n;
        }
        grid.cell = n ? std::max(1e-3f, float(2.0 * edges / double(n))) : 1.0f;
    }

    void insert(uint32_t t) {
        glm::vec2 p[3];
        corners(t, p);
        grid.forCells(p, [&](uint64_t k) { grid.cells[k].push_back(t); });
    }

    void prepare(uint32_t c) {
        if (!gridded[c]) {
            gridded[c] = 1;
            for (uint32_t k = 0; k < m.chartArray[c].faceCount; ++k) insert(m.chartArray[c].faceArray[k]);
        }
        if (!mapped[c]) {
            mapped[c] = 1;
            for (uint32_t k = 0; k < m.chartArray[c].faceCount; ++k) {
                const uint32_t f = m.chartArray[c].faceArray[k];
                for (int j = 0; j < 3; ++j) vertexOf.emplace(vkey(c, tris[f][j]), index[size_t(f) * 3 + j]);
            }
        }
    }

    // Lays triangle `mover` next to `partner` (they share an edge) in the partner's island. False when it can't be
    // done cleanly; nothing changes then.
    bool attach(uint32_t mover, uint32_t partner) {
        const uint32_t chart = chartOf[partner];
        if (chart == ~0u || chartOf[mover] == chart || chartOf[mover] == ~0u) return false;
        prepare(chart);
        uint32_t corner[3];  // UV vertex of each of the mover's corners, ~0u: new
        int fresh = -1;
        int onEdge[2], found = 0;
        for (int j = 0; j < 3; ++j) {
            const uint32_t v = tris[mover][j];
            corner[j] = ~0u;
            for (int k = 0; k < 3; ++k)
                if (tris[partner][k] == v) corner[j] = index[size_t(partner) * 3 + k];
            if (corner[j] != ~0u) {
                if (found < 2) onEdge[found] = j;
                ++found;
            } else if (auto it = vertexOf.find(vkey(chart, v)); it != vertexOf.end()) {
                corner[j] = it->second;
            } else {
                fresh = j;
            }
        }
        if (found != 2) return false;
        glm::vec2 p[3], q[3];
        corners(partner, q);
        float side = 0.0f;
        glm::vec2 newUv(0.0f);
        for (int j = 0; j < 3; ++j) p[j] = corner[j] != ~0u ? verts[corner[j]] : glm::vec2(0.0f);
        if (fresh >= 0) {
            // Unfold the corner across the shared edge: its 3D distances to the edge's ends, scaled to the UV edge.
            const glm::vec3 a = pos[tris[mover][onEdge[0]]], c = pos[tris[mover][onEdge[1]]], z = pos[tris[mover][fresh]];
            const double b = double(glm::distance(a, c)), la = double(glm::distance(z, a)), lc = double(glm::distance(z, c));
            const glm::vec2 p0 = p[onEdge[0]], p1 = p[onEdge[1]];
            const glm::vec2 e = p1 - p0;
            const float uvLen = glm::length(e);
            if (!(b > 0.0) || !(uvLen > 0.0f)) return false;
            const double x = (la * la + b * b - lc * lc) / (2.0 * b);
            const double y = std::sqrt(std::max(0.0, la * la - x * x));
            const glm::vec2 dir = e / uvLen, nrm(-dir.y, dir.x);
            // The partner's third corner: the other side.
            glm::vec2 w(0.0f);
            for (int k = 0; k < 3; ++k) {
                bool onShared = false;
                for (int e2 = 0; e2 < 2; ++e2) onShared |= tris[partner][k] == tris[mover][onEdge[e2]];
                if (!onShared) w = q[k];
            }
            side = glm::dot(w - p0, nrm);
            if (side == 0.0f) return false;
            const float s = uvLen / float(b);
            newUv = p0 + dir * (float(x) * s) + nrm * (float(y) * s * (side > 0.0f ? -1.0f : 1.0f));
            p[fresh] = newUv;
        }
        if (!(std::abs(signedArea(p)) > 1e-6f)) return false;
        if ((signedArea(p) > 0.0f) != (signedArea(q) > 0.0f)) return false;
        // No overlap with the island's other triangles.
        const float tol = 1e-3f * grid.cell;
        bool clear = true;
        grid.forCells(p, [&](uint64_t k) {
            if (!clear) return;
            const auto it = grid.cells.find(k);
            if (it == grid.cells.end()) return;
            for (uint32_t other : it->second) {
                if (other == mover || chartOf[other] != chart) continue;
                glm::vec2 r[3];
                corners(other, r);
                if (trianglesOverlap(p, r, tol)) {
                    clear = false;
                    return;
                }
            }
        });
        if (!clear) return false;
        // Commit.
        if (fresh >= 0) {
            corner[fresh] = uint32_t(verts.size());
            verts.push_back(newUv);
            vertexOf.emplace(vkey(chart, tris[mover][fresh]), corner[fresh]);
        }
        for (int j = 0; j < 3; ++j) index[size_t(mover) * 3 + j] = corner[j];
        chartOf[mover] = chart;
        insert(mover);
        return true;
    }

    // Returns how many pairs are still split; `moved` counts the pairs fixed.
    size_t run(size_t& moved, Watch& watch) {
        size_t left = 0;
        moved = 0;
        for (uint32_t t = 0; t < tris.size(); ++t) {
            if (t % 256 == 0 && !watch.check(AutoUvStage::Quads, t, uint32_t(tris.size()))) break;
            const uint32_t u = mate[t];
            if (u == kNoMate || u <= t || u >= tris.size() || mate[u] != t) continue;
            if (matches(t, u)) continue;
            if (attach(u, t) || attach(t, u)) ++moved;
            else ++left;
        }
        return left;
    }
};

// Keeps the quad pairs of `quadMates` whole in the unwrap `m` (made with `pack`, on a width x height atlas): `out` is
// replaced by the repacked UVs when that fixed pairs, and otherwise left as it is (with splitQuads counted).
void keepQuadsWhole(const std::vector<glm::vec3>& positions, const std::vector<glm::uvec3>& triangles,
                    const std::vector<uint32_t>& quadMates, const xatlas::Mesh& m, uint32_t width, uint32_t height,
                    const xatlas::PackOptions& pack, Watch& watch, AutoUvResult& out) {
    QuadSeamFix fix(positions, triangles, quadMates, m);
    fix.init();
    size_t before = 0;
    for (uint32_t t = 0; t < triangles.size(); ++t) {
        const uint32_t u = quadMates[t];
        if (u != kNoMate && u > t && u < triangles.size() && quadMates[u] == t && !fix.matches(t, u)) ++before;
    }
    out.splitQuads = int(before);
    if (before == 0) return;
    size_t moved = 0;
    const size_t left = fix.run(moved, watch);
    if (moved == 0 || watch.stopped()) return;

    // Pack the islands again: the UVs as they are now, as a UV mesh (islands = triangles that share UV vertices).
    std::unique_ptr<xatlas::Atlas, void (*)(xatlas::Atlas*)> atlas(xatlas::Create(), xatlas::Destroy);
    attach(atlas.get(), watch);
    xatlas::UvMeshDecl decl;
    decl.vertexUvData = fix.verts.data();
    decl.vertexStride = sizeof(glm::vec2);
    decl.vertexCount = uint32_t(fix.verts.size());
    decl.indexData = fix.index.data();
    decl.indexCount = uint32_t(fix.index.size());
    decl.indexFormat = xatlas::IndexFormat::UInt32;
    if (xatlas::AddUvMesh(atlas.get(), decl) != xatlas::AddMeshError::Success) return;
    xatlas::ComputeCharts(atlas.get());
    xatlas::PackCharts(atlas.get(), pack);
    if (watch.stopped() || atlas->meshCount != 1 || atlas->width == 0 || atlas->height == 0) return;
    const xatlas::Mesh& r = atlas->meshes[0];
    if (r.indexCount != triangles.size() * 3) return;
    const float sx = 1.0f / float(atlas->width), sy = 1.0f / float(atlas->height);
    std::vector<glm::vec2> uvs(r.indexCount);
    for (uint32_t i = 0; i < r.indexCount; ++i) {
        const xatlas::Vertex& v = r.vertexArray[r.indexArray[i]];
        if (v.chartIndex < 0 || !std::isfinite(v.uv[0]) || !std::isfinite(v.uv[1])) return; // (a triangle fell out)
        uvs[i] = glm::clamp(glm::vec2(v.uv[0] * sx, v.uv[1] * sy), glm::vec2(0.0f), glm::vec2(1.0f));
    }
    (void)width, (void)height;
    out.uvs = std::move(uvs);
    out.charts = int(r.chartCount);
    out.splitQuads = int(left);
}

} // namespace

bool computeAutoUv(const std::vector<glm::vec3>& meshPositions, const std::vector<glm::uvec3>& triangles, int resolution,
                   AutoUvResult& out, std::string& error, const AutoUvProgress& progress,
                   const std::vector<uint32_t>& quadMates, double timeLimit,
                   std::atomic<AutoUvStage>* stage, bool mcp) {
    out = AutoUvResult();
    if (meshPositions.empty() || triangles.empty()) {
        error = "There is no mesh to unwrap";
        return false;
    }
    std::vector<glm::vec3> scaledPositions;
    const std::vector<glm::vec3>& positions = xatlasPositions(meshPositions, scaledPositions);
    Watch watch(progress, timeLimit, stage, mcp); // (before the atlas, which points at it: destroyed after it)
    std::unique_ptr<xatlas::Atlas, void (*)(xatlas::Atlas*)> atlas(xatlas::Create(), xatlas::Destroy);
    const bool quads = quadMates.size() == triangles.size() &&
                       std::any_of(quadMates.begin(), quadMates.end(), [](uint32_t u) { return u != kNoMate; });
    if (!watch.check(AutoUvStage::Reading)) return watch.fail(out, error);
    attach(atlas.get(), watch);
    xatlas::MeshDecl decl;
    decl.vertexPositionData = positions.data();
    decl.vertexPositionStride = sizeof(glm::vec3);
    decl.vertexCount = uint32_t(positions.size());
    decl.indexData = triangles.data();
    decl.indexCount = uint32_t(triangles.size() * 3);
    decl.indexFormat = xatlas::IndexFormat::UInt32;
    const xatlas::AddMeshError added = xatlas::AddMesh(atlas.get(), decl, 1);
    if (added != xatlas::AddMeshError::Success) {
        error = std::string("Auto UV failed: ") + xatlas::StringForEnum(added);
        return false;
    }
    xatlas::AddMeshJoin(atlas.get());
    if (!watch.check(AutoUvStage::Cutting)) return watch.fail(out, error);
    xatlas::ChartOptions charts;
    // Charts of at most about kChartFaces triangles (by area): flattening a chart costs more than linearly in its
    // size, so a dense, smooth sculpt cut into a few huge charts took minutes (a 1.3M-triangle sphere: about
    // 8 minutes; 16 s with the cap). Detailed sculpts get smaller charts than that anyway.
    constexpr double kChartFaces = 4000.0;
    if (double(triangles.size()) > kChartFaces) {
        double area = 0.0;
        for (const glm::uvec3& t : triangles)
            area += 0.5 * double(glm::length(glm::cross(positions[t.y] - positions[t.x], positions[t.z] - positions[t.x])));
        charts.maxChartArea = float(area * kChartFaces / double(triangles.size()));
    }
    xatlas::PackOptions pack;
    pack.resolution = uint32_t(std::clamp(resolution, 256, 16384));
    pack.padding = uint32_t(kTextureGutter); // the painter pads islands by this much
    pack.bilinear = true;
    pack.blockAlign = true; // faster packing on big meshes
    xatlas::Generate(atlas.get(), charts, pack);
    if (watch.stopped()) return watch.fail(out, error);
    if (atlas->meshCount != 1 || atlas->width == 0 || atlas->height == 0) {
        error = "Auto UV produced no charts (" + std::to_string(triangles.size()) + " triangles)";
        return false;
    }
    const xatlas::Mesh& m = atlas->meshes[0];
    if (m.indexCount != triangles.size() * 3) {
        error = "Auto UV changed the triangle count";
        return false;
    }
    const float sx = 1.0f / float(atlas->width), sy = 1.0f / float(atlas->height);
    out.uvs.resize(m.indexCount);
    for (uint32_t i = 0; i < m.indexCount; ++i) {
        const xatlas::Vertex& v = m.vertexArray[m.indexArray[i]];
        out.uvs[i] = glm::clamp(glm::vec2(v.uv[0] * sx, v.uv[1] * sy), glm::vec2(0.0f), glm::vec2(1.0f));
    }
    out.charts = int(m.chartCount);
    if (quads) keepQuadsWhole(positions, triangles, quadMates, m, atlas->width, atlas->height, pack, watch, out);
    if (watch.stopped()) { // (nothing of a stopped run is used)
        out = AutoUvResult();
        return watch.fail(out, error);
    }
    return true;
}

bool computeAutoCharts(const std::vector<glm::vec3>& meshPositions, const std::vector<glm::uvec3>& triangles,
                       std::vector<uint32_t>& chartOfTriangle, int& charts, std::string& error) {
    chartOfTriangle.assign(triangles.size(), 0);
    charts = 0;
    if (meshPositions.empty() || triangles.empty()) {
        error = "There is no mesh to cut into charts";
        return false;
    }
    std::vector<glm::vec3> scaledPositions;
    const std::vector<glm::vec3>& positions = xatlasPositions(meshPositions, scaledPositions);
    std::unique_ptr<xatlas::Atlas, void (*)(xatlas::Atlas*)> atlas(xatlas::Create(), xatlas::Destroy);
    xatlas::MeshDecl decl;
    decl.vertexPositionData = positions.data();
    decl.vertexPositionStride = sizeof(glm::vec3);
    decl.vertexCount = uint32_t(positions.size());
    decl.indexData = triangles.data();
    decl.indexCount = uint32_t(triangles.size() * 3);
    decl.indexFormat = xatlas::IndexFormat::UInt32;
    if (xatlas::AddMesh(atlas.get(), decl, 1) != xatlas::AddMeshError::Success) {
        error = "Couldn't cut the piece into charts";
        return false;
    }
    xatlas::AddMeshJoin(atlas.get());
    xatlas::ChartOptions options;
    xatlas::PackOptions pack;
    pack.resolution = 256; // (only the charts matter)
    pack.padding = 0;
    pack.blockAlign = true;
    xatlas::Generate(atlas.get(), options, pack);
    if (atlas->meshCount != 1) {
        error = "Couldn't cut the piece into charts";
        return false;
    }
    const xatlas::Mesh& m = atlas->meshes[0];
    for (uint32_t c = 0; c < m.chartCount; ++c)
        for (uint32_t k = 0; k < m.chartArray[c].faceCount; ++k) {
            const uint32_t f = m.chartArray[c].faceArray[k];
            if (f < chartOfTriangle.size()) chartOfTriangle[f] = c;
        }
    charts = int(m.chartCount);
    return true;
}

const char* autoUvStageName(AutoUvStage stage) {
    switch (stage) {
    case AutoUvStage::Reading: return "Reading the mesh";
    case AutoUvStage::Cutting: return "Cutting into islands";
    case AutoUvStage::Growing: return "Growing islands";
    case AutoUvStage::Merging: return "Merging islands";
    case AutoUvStage::Flattening: return "Flattening islands";
    case AutoUvStage::Packing: return "Packing islands";
    case AutoUvStage::Quads: return "Keeping quads whole";
    }
    return "";
}

std::vector<uint32_t> autoUvQuadMates(const Mesh& mesh) {
    std::vector<uint32_t> mates;
    if (!mesh.hasQuads()) return mates;
    mates.resize(mesh.triangleCount());
    for (uint32_t t = 0; t < mates.size(); ++t) mates[t] = mesh.quadPartnerAt(t);
    return mates;
}

bool computeAutoUv(const Mesh& mesh, AutoUvResult& out, std::string& error, const AutoUvProgress& progress) {
    const int res = mesh.texture ? std::max(mesh.texture->width, mesh.texture->height) : kDefaultTextureSize;
    return computeAutoUv(mesh.positions, mesh.triangles, res, out, error, progress, autoUvQuadMates(mesh));
}

} // namespace sf
