// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/GrabField.h"

#include "core/Mesh.h"
#include "core/Sculpt.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace sf {

namespace {
constexpr float kWeightMax = 1048575.0f;                 // 20 bits
constexpr float kSizeFrom = -10.0f, kSizeOctaves = 20.0f; // slope * radius from 2^-10 (flat enough to leave out) to 2^10
constexpr float kSizeMax = 16382.0f;                     // 14 bits, 0: none
} // namespace

void GrabField::clear() {
    still = false;
    if (verts.size() * 4 > code.size()) std::fill(code.begin(), code.end(), 0u);
    else
        for (uint32_t v : verts) code[v] = 0;
    words.clear();
    copies.clear();
    verts.clear();
    centers.clear();
    formula = false;
}

void packGrabEntry(const GrabEntry& e, uint32_t out[2]) {
    const uint32_t w = uint32_t(std::clamp(e.weight, 0.0f, 1.0f) * kWeightMax + 0.5f);
    uint32_t size = 0, dir = 0;
    if (const float len = glm::length(e.slope); std::isfinite(len) && len > std::exp2(kSizeFrom)) {
        size = 1u + uint32_t(std::clamp((std::log2(len) - kSizeFrom) / kSizeOctaves, 0.0f, 1.0f) * kSizeMax + 0.5f);
        const glm::vec3 d = e.slope / (std::abs(e.slope.x) + std::abs(e.slope.y) + std::abs(e.slope.z));
        glm::vec2 o(d.x, d.y);
        if (d.z < 0.0f) o = glm::vec2((1.0f - std::abs(d.y)) * (d.x >= 0.0f ? 1.0f : -1.0f), (1.0f - std::abs(d.x)) * (d.y >= 0.0f ? 1.0f : -1.0f));
        dir = uint32_t(int(std::lround(o.x * 1023.0f)) + 1024) | uint32_t(int(std::lround(o.y * 1023.0f)) + 1024) << 11;
    }
    out[0] = w | (e.copy & 255u) << 20 | (size & 15u) << 28;
    out[1] = dir | (size >> 4) << 22;
}

GrabEntry unpackGrabEntry(uint32_t a, uint32_t b) {
    GrabEntry e;
    e.weight = float(a & 0xFFFFFu) / kWeightMax;
    e.copy = (a >> 20) & 255u;
    if (const uint32_t size = a >> 28 | (b >> 22) << 4; size != 0) {
        glm::vec2 o(float(int(b & 2047u) - 1024) / 1023.0f, float(int((b >> 11) & 2047u) - 1024) / 1023.0f);
        glm::vec3 n(o.x, o.y, 1.0f - std::abs(o.x) - std::abs(o.y));
        const float t = std::max(-n.z, 0.0f);
        n.x += n.x >= 0.0f ? -t : t;
        n.y += n.y >= 0.0f ? -t : t;
        e.slope = glm::normalize(n) * std::exp2(kSizeFrom + float(size - 1u) * (kSizeOctaves / kSizeMax));
    }
    return e;
}

void grabFormula(const GrabField& f, const glm::vec3& x, const std::function<void(uint32_t, float, const glm::vec3&)>& fn) {
    // Copy i has f_i^5 / sum(f^4) of the pull (f the falloff). Over the largest falloff m, so that no fourth power underflows:
    // q = f / m, w = f q^4 / sum(q^4), and its gradient (5 q^4 f' - f q^4 * 4 sum(q^3 f') / (m sum(q^4))) / sum(q^4).
    const auto falloff = [&](size_t i, float& value, glm::vec3& slope) {
        const glm::vec3 o = x - f.centers[i];
        const float d = glm::length(o), u = std::clamp(1.0f - d / f.radius, 0.0f, 1.0f);
        value = 0.0f, slope = glm::vec3(0.0f);
        if (!(u > 0.0f)) return;
        const float t = f.power == 1.0f ? u : std::pow(u, f.power);
        value = t * t * (3.0f - 2.0f * t);
        if (d > 0.0f) slope = o * (-6.0f * t * (1.0f - t) * (f.power * t / u) / d);
    };
    float most = 0.0f, sum = 0.0f, value;
    glm::vec3 slope, rise(0.0f);
    for (size_t i = 0; i < f.centers.size(); ++i) falloff(i, value, slope), most = std::max(most, value);
    if (!(most > 0.0f)) return;
    for (size_t i = 0; i < f.centers.size(); ++i) {
        falloff(i, value, slope);
        const float q = value / most;
        sum += q * q * q * q;
        rise += slope * (q * q * q);
    }
    for (size_t i = 0; i < f.centers.size(); ++i) {
        falloff(i, value, slope);
        if (!(value > 0.0f)) continue;
        const float q = value / most, share = q * q * q * q / sum;
        fn(uint32_t(i), f.scale * value * share, (slope * 5.0f - rise * (4.0f * value / (most * sum))) * (f.scale * share));
    }
}

glm::vec3 grabFieldPosition(const GrabField& f, uint32_t v, const glm::vec3& x, const glm::vec3& delta) {
    glm::vec3 at = x;
    if (f.formula) {
        grabFormula(f, x, [&](uint32_t c, float w, const glm::vec3&) { at += (f.copies[c] * delta) * w; });
        return at;
    }
    const uint32_t code = v < f.code.size() ? f.code[v] : 0u, first = code >> GrabField::kCountBits;
    for (uint32_t i = 0; i < (code & GrabField::kMaxEntries); ++i) {
        const GrabEntry e = unpackGrabEntry(f.words[(first + i) * 2], f.words[(first + i) * 2 + 1]);
        at += (f.copies[e.copy] * delta) * e.weight;
    }
    return at;
}

glm::vec3 grabFieldNormal(const GrabField& f, uint32_t v, const glm::vec3& x, const glm::vec3& n, const glm::vec3& delta) {
    // The drag takes the surface around the vertex through F = I + sum(d * slope^T); a normal goes through F's cofactors.
    glm::mat3 F(1.0f);
    const uint32_t code = v < f.code.size() ? f.code[v] : 0u, first = code >> GrabField::kCountBits;
    for (uint32_t i = 0; i < (code & GrabField::kMaxEntries); ++i) {
        const GrabEntry e = unpackGrabEntry(f.words[(first + i) * 2], f.words[(first + i) * 2 + 1]);
        F += glm::outerProduct((f.copies[e.copy] * delta) / f.radius, e.slope);
    }
    if (f.formula) grabFormula(f, x, [&](uint32_t c, float, const glm::vec3& g) { F += glm::outerProduct((f.copies[c] * delta) / f.radius, g - n * glm::dot(g, n)); });
    const glm::vec3 out = glm::cross(F[1], F[2]) * n.x + glm::cross(F[2], F[0]) * n.y + glm::cross(F[0], F[1]) * n.z;
    const float len = glm::length(out);
    return len > 1e-12f ? out / len : n;
}

bool Sculptor::grabFormulaAhead(const Mesh& mesh, const DabParams& p, const Symmetry& sym, GrabField& out) const {
    const bool plain = !p.surfaceDistance && !p.viewFalloff && !p.visibleOnly && !p.frontFacesOnly && !p.autoMask && !p.connectedOnly;
    if (!active_ || !plain || sym.bind || p.focal < 0.0f || !(p.radius > 0.0f) || mesh.micro || !mesh.mask.empty() || mesh.hasHidden() || dynTopo_.active() || dyntopo.enabled ||
        mesh.normals.size() != mesh.vertexCount() || !mesh.layerTakesOffsets(layer_))
        return false;
    const std::vector<SymCopy> all = copies(sym);
    if (all.empty() || all.size() > GrabField::kMaxCopies) return false;
    out.clear();
    out.formula = true;
    out.radius = p.radius;
    out.scale = std::clamp(p.strength * 2.0f, 0.0f, 1.0f);
    out.power = std::exp2(2.0f * std::clamp(p.focal, -1.0f, 1.0f));
    for (const SymCopy& m : all) out.centers.push_back(m.point(p.center)), out.copies.push_back(m.m);
    return true;
}

bool Sculptor::grabField(const Mesh& mesh, GrabField& out) {
    out.clear();
    const size_t nv = mesh.vertexCount();
    if (grabVerts_.empty() || grabMirrors_.empty() || grabMirrors_.size() > GrabField::kMaxCopies || mesh.normals.size() != nv ||
        !mesh.layerTakesOffsets(layer_) || (micro_.active() && microMesh_ == &mesh) || dynTopo_.active())
        return false;
    out.radius = grabRadius_;
    const bool whole = grabFocal_ >= 0.0f && mesh.mask.empty() && !mesh.hasHidden() && grabCenters_.size() == grabMirrors_.size();
    if (grabPlain_ && whole && grabVerts_.size() / grabMirrors_.size() >= out.formulaFrom) {
        out.formula = true;
        out.centers = grabCenters_;
        out.scale = grabScale_;
        out.power = std::exp2(2.0f * std::clamp(grabFocal_, -1.0f, 1.0f));
        for (const auto& m : grabMirrors_) out.copies.push_back(m.second);
        return true;
    }
    if (out.code.size() != nv) out.code.assign(nv, 0u);
    // What each copy pulls, the vertices next to it included: they stay, but the surface at them turns.
    if (grabWeightAt_.size() != nv) grabWeightAt_.assign(nv, 0.0f);
    if (grabNearBits_.capacity() < nv) grabNearBits_.resize(nv);
    struct Run {
        std::vector<uint32_t> verts;
        std::vector<uint32_t> words;
    };
    std::vector<Run> runs(grabMirrors_.size());
    // A big grab shaped by its falloff alone: the slope is the falloff's own derivative across the surface, a point's own data instead of
    // all its faces' (the faces were two thirds of a big grab's press). Falloff under 0 is steep at the rim without end, a mask or hidden
    // faces shape the weights too, and on a small grab a face is big against the falloff: those take the faces.
    constexpr size_t kSmoothFrom = 16384;
    const bool smooth = grabSmooth_ && whole && grabVerts_.size() / grabMirrors_.size() >= kSmoothFrom;
    const float power = std::exp2(2.0f * std::clamp(grabFocal_, -1.0f, 1.0f));
    // The slope over the faces around, each by its area, as the normal is summed (Mesh::updateNormals); times the radius.
    const auto facesSlope = [&](uint32_t v, const auto& weightOf) {
        glm::vec3 sum(0.0f);
        float area = 0.0f;
        for (uint32_t ti : mesh.vertexTriangles(v)) {
            const glm::uvec3& t = mesh.triangles[ti];
            const glm::vec3 &p0 = mesh.positions[t.x], &p1 = mesh.positions[t.y], &p2 = mesh.positions[t.z];
            const glm::vec3 fn = glm::cross(p1 - p0, p2 - p0);
            const float len = glm::length(fn);
            if (!(len > 1e-20f)) continue;
            sum += glm::cross(fn / len, (p2 - p1) * weightOf(t.x) + (p0 - p2) * weightOf(t.y) + (p1 - p0) * weightOf(t.z));
            area += len;
        }
        return area > 0.0f ? sum * (grabRadius_ / area) : glm::vec3(0.0f);
    };
    size_t begin = 0;
    for (size_t c = 0; c < grabMirrors_.size(); ++c) {
        const size_t end = grabMirrors_[c].first, n = end - begin;
        // (no slope: false, another copy has a share of this point)
        const auto falloffSlope = [&](uint32_t v, float weight, glm::vec3& slope) {
            const glm::vec3 o = mesh.positions[v] - grabCenters_[c];
            const float dist = glm::length(o);
            if (std::abs(brushFalloff(dist, grabRadius_, grabFocal_) * grabScale_ - weight) > 1e-6f) return false;
            const float u = std::clamp(1.0f - dist / grabRadius_, 0.0f, 1.0f);
            slope = glm::vec3(0.0f);
            if (!(u > 0.0f) || !(dist > 0.0f)) return true;
            const float t = power == 1.0f ? u : std::pow(u, power);
            const glm::vec3 g = o * (-6.0f * t * (1.0f - t) * (power * t / u) * grabScale_ / dist); // (times the radius)
            slope = g - mesh.normals[v] * glm::dot(g, mesh.normals[v]);
            return true;
        };
        // Falloff alone, over the whole copy: the points themselves and the ones just past the rim, which stay but turn (their slope over the
        // faces around, whose weights are the formula's too).
        if (smooth) {
            constexpr float kRim = 0.06f; // (an edge of a grab this big is far shorter, in radii)
            const auto weightAt = [&](uint32_t v) { return brushFalloff(glm::distance(mesh.positions[v], grabCenters_[c]), grabRadius_, grabFocal_) * grabScale_; };
            grabNearBits_.insertParallel(n, 4096, [&](size_t b, size_t e, IndexBits& set) {
                for (size_t i = begin + b; i < begin + e; ++i) {
                    const uint32_t v = grabVerts_[i];
                    if (glm::distance(mesh.positions[v], grabCenters_[c]) < (1.0f - kRim) * grabRadius_) continue;
                    for (uint32_t u : mesh.neighbors(v))
                        if (!(weightAt(u) > 0.0f)) set.insertLocal(u);
                }
            });
            std::vector<uint32_t> ring;
            grabNearBits_.take(ring);
            std::atomic<bool> shared{false};
            Run& run = runs[c];
            run.verts.resize(n + ring.size());
            run.words.resize(run.verts.size() * 2);
            const uint32_t* const points = grabVerts_.data() + begin;
            poolFor(n, [&](size_t b, size_t e) { // (in order: each point after the ring's lower ones)
                if (shared.load(std::memory_order_relaxed)) return;
                size_t before = size_t(std::lower_bound(ring.begin(), ring.end(), points[b]) - ring.begin());
                for (size_t i = b; i < e; ++i) {
                    while (before < ring.size() && ring[before] < points[i]) ++before;
                    GrabEntry entry;
                    entry.weight = grabWeights_[begin + i];
                    entry.copy = uint32_t(c);
                    if (!falloffSlope(points[i], entry.weight, entry.slope)) return shared.store(true, std::memory_order_relaxed);
                    run.verts[i + before] = points[i];
                    packGrabEntry(entry, &run.words[(i + before) * 2]);
                }
            });
            if (!shared.load()) {
                poolFor(ring.size(), [&](size_t b, size_t e) {
                    for (size_t i = b; i < e; ++i) {
                        const size_t at = i + size_t(std::lower_bound(points, points + n, ring[i]) - points);
                        GrabEntry entry;
                        entry.copy = uint32_t(c);
                        entry.slope = facesSlope(ring[i], weightAt);
                        run.verts[at] = ring[i];
                        packGrabEntry(entry, &run.words[at * 2]);
                    }
                }, 256);
                out.copies.push_back(grabMirrors_[c].second);
                begin = end;
                continue;
            }
            run.verts.clear(); // (another copy has a share: point by point, below)
        }
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t i = begin + b; i < begin + e; ++i) grabWeightAt_[grabVerts_[i]] = grabWeights_[i] * vertexInfluence(mesh, grabVerts_[i]);
        });
        grabNearBits_.insertParallel(n, 4096, [&](size_t b, size_t e, IndexBits& set) {
            for (size_t i = begin + b; i < begin + e; ++i) {
                const uint32_t v = grabVerts_[i];
                if (!(grabWeightAt_[v] > 0.0f)) continue;
                set.insertLocal(v);
                for (uint32_t u : mesh.neighbors(v)) set.insertLocal(u);
            }
        });
        Run& run = runs[c];
        grabNearBits_.take(run.verts);
        run.words.resize(run.verts.size() * 2);
        poolFor(run.verts.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                const uint32_t v = run.verts[i];
                if (GrabEntry entry; smooth && grabWeightAt_[v] > 0.0f && falloffSlope(v, grabWeightAt_[v], entry.slope)) {
                    entry.weight = grabWeightAt_[v], entry.copy = uint32_t(c);
                    packGrabEntry(entry, &run.words[i * 2]);
                    continue;
                }
                GrabEntry entry;
                entry.weight = grabWeightAt_[v];
                entry.copy = uint32_t(c);
                entry.slope = facesSlope(v, [&](uint32_t u) { return grabWeightAt_[u]; });
                packGrabEntry(entry, &run.words[i * 2]);
            }
        });
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t i = begin + b; i < begin + e; ++i) grabWeightAt_[grabVerts_[i]] = 0.0f;
        });
        out.copies.push_back(grabMirrors_[c].second);
        begin = end;
    }
    size_t total = 0;
    for (const Run& r : runs) total += r.verts.size();
    if (total == 0) return out.still = true, false;
    if (total >= (size_t(1) << (32 - GrabField::kCountBits))) return false;
    if (runs.size() == 1) { // (no other copy: the list is the codes)
        out.verts = std::move(runs[0].verts);
        out.words = std::move(runs[0].words);
        poolFor(out.verts.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) out.code[out.verts[i]] = uint32_t(i) << GrabField::kCountBits | 1u;
        });
        return !out.verts.empty();
    }
    // Copies that overlap: each vertex's entries side by side, in the copies' order.
    for (const Run& r : runs)
        grabNearBits_.insertParallel(r.verts.size(), 4096, [&](size_t b, size_t e, IndexBits& set) {
            for (size_t i = b; i < e; ++i) set.insertLocal(r.verts[i]);
        });
    grabNearBits_.take(out.verts);
    out.words.resize(total * 2);
    // By blocks of the vertices: how many entries each has, then where each block's begin, then the entries.
    constexpr size_t kBlock = 4096;
    const size_t nu = out.verts.size(), blocks = (nu + kBlock - 1) / kBlock;
    std::vector<uint32_t> entries(nu, 0);
    std::vector<size_t> first(blocks + 1, 0);
    const auto each = [&](size_t b, size_t e, const auto& fn) { // fn(copy, its entry, the vertex's place in out.verts), copy after copy
        for (size_t c = 0; c < runs.size(); ++c) {
            const std::vector<uint32_t>& list = runs[c].verts;
            size_t slot = b;
            for (size_t i = size_t(std::lower_bound(list.begin(), list.end(), out.verts[b]) - list.begin()); i < list.size() && list[i] <= out.verts[e - 1]; ++i) {
                while (out.verts[slot] < list[i]) ++slot;
                fn(c, i, slot);
            }
        }
    };
    std::atomic<bool> tooMany{false};
    poolFor(nu, [&](size_t b, size_t e) {
        size_t n = 0;
        each(b, e, [&](size_t, size_t, size_t slot) { ++entries[slot], ++n; });
        for (size_t i = b; i < e; ++i)
            if (entries[i] > GrabField::kMaxEntries) tooMany.store(true, std::memory_order_relaxed);
        first[b / kBlock + 1] = n;
    }, kBlock);
    if (tooMany.load()) {
        out.clear();
        return false;
    }
    for (size_t k = 0; k < blocks; ++k) first[k + 1] += first[k];
    poolFor(nu, [&](size_t b, size_t e) {
        size_t next = first[b / kBlock];
        std::array<size_t, kBlock> at;
        for (size_t i = b; i < e; ++i) {
            out.code[out.verts[i]] = uint32_t(next) << GrabField::kCountBits | entries[i];
            at[i - b] = next;
            next += entries[i];
        }
        each(b, e, [&](size_t c, size_t i, size_t slot) {
            const size_t to = at[slot - b]++;
            out.words[to * 2] = runs[c].words[i * 2];
            out.words[to * 2 + 1] = runs[c].words[i * 2 + 1];
        });
    }, kBlock);
    return !out.verts.empty();
}

} // namespace sf
