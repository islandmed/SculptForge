// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Transfer Shape (see ShapeTransfer.h).
#include "core/ShapeTransfer.h"

#include "core/Deform.h"
#include "core/Document.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace sf {

namespace {

using dvec3 = glm::dvec3;

constexpr size_t kBlock = 4096;
// A partly masked vertex is also pulled toward its own position, the more the stronger its mask (soft constraint: a mask
// of 0.9 holds nearly as firmly as 1, 0.5 leaves the blend a little room).
constexpr double kAnchor = 4.0;

double smooth(double t) { return t * t * (3.0 - 2.0 * t); }

} // namespace

std::string shapeTransferMismatch(const Mesh& target, const Mesh& source) {
    if (target.vertexCount() != source.vertexCount())
        return "the Parts have different vertex counts (" + std::to_string(target.vertexCount()) + " and " +
               std::to_string(source.vertexCount()) + "): a source has to be a copy, a morph or a before/after of the same mesh";
    if (target.triangleCount() != source.triangleCount())
        return "the Parts have different triangle counts (" + std::to_string(target.triangleCount()) + " and " +
               std::to_string(source.triangleCount()) + "): a source has to be a copy, a morph or a before/after of the same mesh";
    if (!target.triangles.empty() &&
        std::memcmp(target.triangles.data(), source.triangles.data(), target.triangles.size() * sizeof(glm::uvec3)) != 0)
        return "the Parts have the same counts but join their vertices differently (remeshed or reordered): a source has to "
               "be a copy, a morph or a before/after of the same mesh";
    return {};
}

bool buildShapeTransferInput(const Mesh& target, const Mesh& source, ShapeTransferInput& in, std::string& error) {
    const size_t n = target.vertexCount();
    in = {};
    in.target = target.positions;
    in.source = source.positions;
    in.protect.assign(n, 0.0f);
    const bool hasMask = target.hasMask(), hasHidden = target.hasHidden();
    // A vertex whose every triangle is hidden stays (the same rule every tool follows), and one no triangle holds.
    std::vector<uint8_t> shown(hasHidden ? n : 0, 0);
    if (hasHidden)
        for (size_t t = 0; t < target.triangleCount(); ++t)
            if (!target.hidden[t])
                for (int k = 0; k < 3; ++k) shown[target.triangles[t][k]] = 1;
    poolFor(n, [&](size_t b, size_t e) {
        for (size_t v = b; v < e; ++v) {
            float p = hasMask ? std::clamp(target.mask[v], 0.0f, 1.0f) : 0.0f;
            if (hasHidden && !shown[v]) p = 1.0f;
            if (target.neighbors(uint32_t(v)).empty()) p = 1.0f;
            in.protect[v] = p;
        }
    }, kBlock);
    for (size_t v = 0; v < n; ++v)
        if (in.protect[v] < kShapeTransferFixed) in.freeVerts.push_back(uint32_t(v));
    if (in.freeVerts.empty()) {
        error = "everything is masked or hidden: unmask the area that should take the source's shape";
        return false;
    }
    in.rowStart.assign(in.freeVerts.size() + 1, 0u);
    for (size_t k = 0; k < in.freeVerts.size(); ++k)
        in.rowStart[k + 1] = in.rowStart[k] + uint32_t(target.neighbors(in.freeVerts[k]).size());
    in.cols.resize(in.rowStart.back());
    poolFor(in.freeVerts.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            uint32_t at = in.rowStart[k];
            for (uint32_t u : target.neighbors(in.freeVerts[k])) in.cols[at++] = u;
        }
    }, kBlock);
    return true;
}

namespace {

bool solveCore(const ShapeTransferInput& in, const ShapeTransferOptions& options, std::vector<glm::vec3>& out,
               ShapeTransferStats& stats, std::string& error) {
    const auto start = std::chrono::steady_clock::now();
    stats = {};
    const size_t nv = in.target.size(), m = in.freeVerts.size();
    stats.vertices = nv;
    stats.solved = m;
    out = in.target;
    if (m == 0) return true;
    auto cancelled = [&] { return options.cancel && options.cancel->load(); };
    auto setProgress = [&](float f) {
        if (options.progress) options.progress->store(std::clamp(f, 0.0f, 1.0f));
    };
    setProgress(0.0f);

    std::vector<int32_t> slot(nv, -1); // vertex -> its unknown
    for (size_t k = 0; k < m; ++k) slot[in.freeVerts[k]] = int32_t(k);
    std::vector<double> w(m), anchor(m);
    for (size_t k = 0; k < m; ++k) {
        const double p = double(in.protect[in.freeVerts[k]]);
        w[k] = smooth(1.0 - p); // how much of the source's shape this vertex takes
        anchor[k] = kAnchor * p * p;
    }

    // Auto-scale: the target's edges over the source's, measured around the unmasked area: the edges along the masked surface
    // beside it (an edge counts as much as it is protected), where the two shapes are meant to agree. (Edges inside the area
    // would count the very change the source brings, a stretched nose as a smaller scale.) With no masked surface at all: the
    // edges of the whole area.
    std::vector<dvec3> borderPart((m + kBlock - 1) / kBlock, dvec3(0.0)), wholePart(borderPart.size(), dvec3(0.0));
    poolFor(m, [&](size_t b, size_t e) {
        dvec3 border(0.0), whole(0.0); // x: target edge length, y: source edge length, z: weight (whole: the count)
        for (size_t k = b; k < e; ++k) {
            const uint32_t v = in.freeVerts[k];
            for (uint32_t r = in.rowStart[k]; r < in.rowStart[k + 1]; ++r) {
                const uint32_t u = in.cols[r];
                if (slot[u] >= 0 && u < v) continue; // (an edge between two free vertices once)
                const double lt = double(glm::distance(in.target[v], in.target[u])), ls = double(glm::distance(in.source[v], in.source[u]));
                const double we = 0.5 * double(in.protect[v] + in.protect[u]);
                border += dvec3(we * lt, we * ls, we);
                whole += dvec3(lt, ls, 1.0);
            }
        }
        borderPart[b / kBlock] = border;
        wholePart[b / kBlock] = whole;
    }, kBlock);
    dvec3 border(0.0), whole(0.0);
    for (size_t b = 0; b < borderPart.size(); ++b) {
        border += borderPart[b];
        whole += wholePart[b];
    }
    const dvec3 edge = border.z > 1e-9 ? border : whole;
    const double meanEdge = whole.z > 0.0 ? whole.x / whole.z : 0.0;
    double scale = 1.0;
    if (options.autoScale && edge.y > 1e-30 && edge.x > 1e-30) scale = std::clamp(edge.x / edge.y, 1e-3, 1e3);
    stats.scale = scale;

    // Row k:  (deg + a) x_k - sum over free neighbours x_u = rhs_k  (the fixed neighbours' positions go to the right).
    std::vector<uint32_t> freeRow(m + 1, 0u); // compact: the free neighbours only
    std::vector<double> diag(m);
    std::vector<dvec3> rhs(m);
    poolFor(m, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            const uint32_t v = in.freeVerts[k];
            const uint32_t deg = in.rowStart[k + 1] - in.rowStart[k];
            dvec3 lapT = double(deg) * dvec3(in.target[v]), lapS = double(deg) * dvec3(in.source[v]), fixedSum(0.0);
            uint32_t freeCount = 0;
            for (uint32_t r = in.rowStart[k]; r < in.rowStart[k + 1]; ++r) {
                const uint32_t u = in.cols[r];
                lapT -= dvec3(in.target[u]);
                lapS -= dvec3(in.source[u]);
                if (slot[u] >= 0) ++freeCount;
                else fixedSum += dvec3(in.target[u]);
            }
            freeRow[k + 1] = freeCount;
            diag[k] = double(deg) + anchor[k];
            rhs[k] = w[k] * scale * lapS + (1.0 - w[k]) * lapT + anchor[k] * dvec3(in.target[v]) + fixedSum;
        }
    }, kBlock);
    for (size_t k = 0; k < m; ++k) freeRow[k + 1] += freeRow[k];
    std::vector<uint32_t> link(freeRow[m]);
    poolFor(m, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            uint32_t at = freeRow[k];
            for (uint32_t r = in.rowStart[k]; r < in.rowStart[k + 1]; ++r)
                if (const int32_t s = slot[in.cols[r]]; s >= 0) link[at++] = uint32_t(s);
        }
    }, kBlock);
    if (cancelled()) {
        error = "cancelled";
        return false;
    }

    // The start: the source's shape (scaled) laid on the target, each connected piece of the unmasked area placed where the
    // masked surface says: moved so it meets its fixed neighbours (the mean offset at the vertices beside them), or, a piece with
    // none (nothing masked there), onto the target's own centre. The blend weight takes the target back where the mask is.
    std::vector<uint32_t> root(m);
    for (size_t k = 0; k < m; ++k) root[k] = uint32_t(k);
    auto find = [&](uint32_t a) {
        while (root[a] != a) a = root[a] = root[root[a]];
        return a;
    };
    for (size_t k = 0; k < m; ++k)
        for (uint32_t q = freeRow[k]; q < freeRow[k + 1]; ++q) {
            const uint32_t a = find(uint32_t(k)), b2 = find(link[q]);
            if (a != b2) root[std::max(a, b2)] = std::min(a, b2);
        }
    struct Place {
        dvec3 edge{0.0}, cT{0.0}, cS{0.0}; // sums at the vertices beside fixed ones; sums over the piece
        double n = 0.0, count = 0.0;
    };
    std::vector<Place> place(m);
    for (size_t k = 0; k < m; ++k) {
        Place& pl = place[find(uint32_t(k))];
        const uint32_t v = in.freeVerts[k];
        pl.cT += dvec3(in.target[v]);
        pl.cS += scale * dvec3(in.source[v]);
        pl.count += 1.0;
        bool beside = anchor[k] > 0.0;
        for (uint32_t r2 = in.rowStart[k]; r2 < in.rowStart[k + 1] && !beside; ++r2) beside = slot[in.cols[r2]] < 0;
        if (beside) {
            pl.edge += dvec3(in.target[v]) - scale * dvec3(in.source[v]);
            pl.n += 1.0;
        }
    }
    std::vector<dvec3> x(m), r(m), z(m), p(m), Ap(m);
    for (size_t k = 0; k < m; ++k) root[k] = find(uint32_t(k));
    poolFor(m, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            const Place& pl = place[root[k]];
            const dvec3 offset = pl.n > 0.0 ? pl.edge / pl.n : (pl.cT - pl.cS) / pl.count;
            const uint32_t v = in.freeVerts[k];
            const dvec3 t(in.target[v]);
            x[k] = t + w[k] * (scale * dvec3(in.source[v]) + offset - t);
        }
    }, kBlock);

    const size_t blocks = (m + kBlock - 1) / kBlock;
    std::vector<dvec3> acc(blocks * 2);
    auto apply = [&](const std::vector<dvec3>& v, std::vector<dvec3>& outv) {
        poolFor(m, [&](size_t b, size_t e) {
            for (size_t k = b; k < e; ++k) {
                dvec3 s = diag[k] * v[k];
                for (uint32_t q = freeRow[k]; q < freeRow[k + 1]; ++q) s -= v[link[q]];
                outv[k] = s;
            }
        }, kBlock);
    };
    // Per axis sums of a.b and (a.a) over the blocks in order (deterministic whatever the thread count).
    auto dot3 = [&](const std::vector<dvec3>& a, const std::vector<dvec3>& bv) {
        poolFor(m, [&](size_t b, size_t e) {
            dvec3 s(0.0);
            for (size_t k = b; k < e; ++k) s += a[k] * bv[k];
            acc[b / kBlock] = s;
        }, kBlock);
        dvec3 total(0.0);
        for (size_t b = 0; b < blocks; ++b) total += acc[b];
        return total;
    };

    apply(x, Ap);
    for (size_t k = 0; k < m; ++k) r[k] = rhs[k] - Ap[k];
    const dvec3 rr0 = dot3(r, r);
    // The stop: the residual has fallen by `tolerance` from where it began (the error left is about that much of the start's), or
    // is far below what a float position can hold (a source that already has the shape: nothing to solve).
    const double absSq = 1e-18 * meanEdge * meanEdge * double(m);
    auto done = [&](const dvec3& rr) {
        for (int a = 0; a < 3; ++a)
            if (rr[a] > std::max(options.tolerance * options.tolerance * rr0[a], absSq)) return false;
        return true;
    };
    for (size_t k = 0; k < m; ++k) {
        z[k] = r[k] / diag[k];
        p[k] = z[k];
    }
    dvec3 rz = dot3(r, z), rr = rr0;
    const double logStart = std::log(std::max(rr0.x + rr0.y + rr0.z, 1e-300));
    int it = 0;
    for (; it < options.maxIterations && !done(rr); ++it) {
        if (cancelled()) {
            error = "cancelled";
            return false;
        }
        apply(p, Ap);
        const dvec3 pAp = dot3(p, Ap);
        dvec3 alpha(0.0);
        for (int a = 0; a < 3; ++a) alpha[a] = pAp[a] > 0.0 ? rz[a] / pAp[a] : 0.0;
        poolFor(m, [&](size_t b, size_t e) {
            for (size_t k = b; k < e; ++k) {
                x[k] += alpha * p[k];
                r[k] -= alpha * Ap[k];
                z[k] = r[k] / diag[k];
            }
        }, kBlock);
        const dvec3 rzNew = dot3(r, z);
        rr = dot3(r, r);
        dvec3 beta(0.0);
        for (int a = 0; a < 3; ++a) beta[a] = rz[a] > 0.0 ? rzNew[a] / rz[a] : 0.0;
        rz = rzNew;
        poolFor(m, [&](size_t b, size_t e) {
            for (size_t k = b; k < e; ++k) p[k] = z[k] + beta * p[k];
        }, kBlock);
        if ((it & 15) == 0) {
            const double now = std::log(std::max(rr.x + rr.y + rr.z, 1e-300));
            const double goal = std::log(std::max(options.tolerance * options.tolerance * (rr0.x + rr0.y + rr0.z), 1e-300));
            setProgress(logStart > goal ? float((logStart - now) / (logStart - goal)) : 1.0f);
        }
    }
    stats.iterations = it;
    stats.converged = done(rr);
    for (size_t k = 0; k < m; ++k) {
        const glm::vec3 q(float(x[k].x), float(x[k].y), float(x[k].z));
        if (!std::isfinite(q.x + q.y + q.z)) {
            error = "the solve did not converge (non-finite result)";
            return false;
        }
        out[in.freeVerts[k]] = q;
    }
    size_t moved = 0;
    for (size_t k = 0; k < m; ++k) moved += out[in.freeVerts[k]] != in.target[in.freeVerts[k]];
    stats.moved = moved;
    stats.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    setProgress(1.0f);
    return true;
}

} // namespace

namespace {

// The part of the unmasked area where the source already is the target (a copy that only changed somewhere else, a nose
// made bigger): laid on the target by the offset most vertices agree on, these vertices differ by less than a sliver of an
// edge. They are held where they are, like the mask: the solve then only reaches as far as the change does. (Left free, the
// change's leftover would spread over the whole area as a hollow far away: a surface Laplacian has no short reach.)
// Returns how many were settled; `reduced` is the input without them (only when there are some).
size_t settleUnchanged(const ShapeTransferInput& in, ShapeTransferInput& reduced) {
    const size_t m = in.freeVerts.size();
    std::vector<float> d[3];
    for (auto& a : d) a.resize(m);
    std::vector<double> edgePart((m + kBlock - 1) / kBlock, 0.0), countPart(edgePart.size(), 0.0);
    poolFor(m, [&](size_t b, size_t e) {
        double sum = 0.0, n = 0.0;
        for (size_t k = b; k < e; ++k) {
            const uint32_t v = in.freeVerts[k];
            const glm::vec3 diff = in.target[v] - in.source[v];
            for (int a = 0; a < 3; ++a) d[a][k] = diff[a];
            for (uint32_t r = in.rowStart[k]; r < in.rowStart[k + 1]; ++r) {
                sum += double(glm::distance(in.target[v], in.target[in.cols[r]]));
                n += 1.0;
            }
        }
        edgePart[b / kBlock] = sum;
        countPart[b / kBlock] = n;
    }, kBlock);
    double edgeSum = 0.0, edgeCount = 0.0;
    for (size_t b = 0; b < edgePart.size(); ++b) {
        edgeSum += edgePart[b];
        edgeCount += countPart[b];
    }
    if (edgeCount <= 0.0) return 0;
    const double eps = 2e-3 * edgeSum / edgeCount;
    glm::vec3 offset(0.0f); // the median difference per axis: what the unchanged majority agrees on
    for (int a = 0; a < 3; ++a) {
        std::vector<float> sorted = d[a];
        auto mid = sorted.begin() + std::ptrdiff_t(m / 2);
        std::nth_element(sorted.begin(), mid, sorted.end());
        offset[a] = *mid;
    }
    std::vector<uint8_t> settled(m, 0);
    poolFor(m, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            const glm::vec3 rest(d[0][k] - offset.x, d[1][k] - offset.y, d[2][k] - offset.z);
            settled[k] = double(glm::dot(rest, rest)) < eps * eps ? 1 : 0;
        }
    }, kBlock);
    size_t count = 0;
    for (size_t k = 0; k < m; ++k) count += settled[k];
    // Only a majority says the two are the same size and place: one vertex that happens to sit at the median offset (the
    // centre of a flat copy made bigger) is not an unchanged area.
    if (count * 2 <= m) return 0;
    reduced = in;
    reduced.freeVerts.clear();
    reduced.rowStart.assign(1, 0u);
    reduced.cols.clear();
    for (size_t k = 0; k < m; ++k) {
        if (settled[k]) {
            reduced.protect[in.freeVerts[k]] = 1.0f;
            continue;
        }
        reduced.freeVerts.push_back(in.freeVerts[k]);
        reduced.cols.insert(reduced.cols.end(), in.cols.begin() + in.rowStart[k], in.cols.begin() + in.rowStart[k + 1]);
        reduced.rowStart.push_back(uint32_t(reduced.cols.size()));
    }
    return count;
}

} // namespace

bool solveShapeTransfer(const ShapeTransferInput& in, const ShapeTransferOptions& options, std::vector<glm::vec3>& out,
                        ShapeTransferStats& stats, std::string& error) {
    const auto start = std::chrono::steady_clock::now();
    ShapeTransferInput reduced;
    const size_t settled = in.freeVerts.empty() ? 0 : settleUnchanged(in, reduced);
    if (settled == 0) return solveCore(in, options, out, stats, error);
    // Most of the area is the source's shape already, so the source and the target are the same size: no Auto-scale.
    ShapeTransferOptions o = options;
    o.autoScale = false;
    const bool ok = solveCore(reduced, o, out, stats, error);
    stats.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    return ok;
}

int shapeTransferSource(const Document& doc, const Args& a, std::string& error) {
    int i = -1;
    const std::string name = argString(a, "source");
    if (!name.empty()) {
        i = doc.findPart(name);
        if (i < 0) {
            error = "No Part named '" + name + "'";
            return -1;
        }
    } else if (a.contains("source_index")) {
        const double n = argNumber(a, "source_index", -1.0);
        i = n > -1.0 && n < 1e9 ? int(n) : -1; // (a huge number or NaN has no int)
        if (i < 0 || i >= doc.partCount()) {
            error = "There is no Part " + std::to_string(i) + " (Parts: 0 to " + std::to_string(doc.partCount() - 1) + ")";
            return -1;
        }
    } else {
        error = "Pick the Part to take the shape from (source=<Part name>)";
        return -1;
    }
    if (i == doc.activePart) {
        error = "The source is the Part itself: pick another Part to take the shape from";
        return -1;
    }
    return i;
}

CommandResult commitShapeTransfer(Document& doc, const std::vector<glm::vec3>& began, const std::vector<glm::vec3>& positions,
                                  const ShapeTransferStats& stats,
                                  const std::string& sourceName) {
    const std::string label = "Transfer Shape";
    if (stats.moved == 0) return {true, label + ": the unmasked area already has the shape of " + sourceName + ", nothing changed"};
    std::string error;
    // The result is positions for the Part as the solve began with it. A layer weight or a playing layer moves vertices
    // without an undo step, and committing over that would put every one back, the masked surface too.
    if (doc.mesh.positions != began) return {false, label + " skipped: the Part changed while it was solving"};
    if (!canDeformActivePart(doc, label, error)) return {false, error};
    const size_t moved = commitDeformedPositions(doc, positions, label, true, error);
    if (moved == 0) return {false, error};
    char took[96];
    std::snprintf(took, sizeof took, "%.0f ms, %d steps", stats.ms, stats.iterations);
    std::string msg = label + ": " + std::to_string(moved) + " vertices took the shape of " + sourceName + " (" + took;
    if (stats.scale != 1.0) {
        char f[24];
        std::snprintf(f, sizeof f, ", scaled %.3g", stats.scale);
        msg += f;
    }
    msg += ")";
    if (!stats.converged) msg += "; it stopped before it settled: run it again to carry on";
    return {true, msg};
}

void registerShapeTransferCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"part_transfer_shape",
             "Transfer Shape: the unmasked area of the active Part takes the shape of another Part (the source) and blends "
             "smoothly into the masked surface, which stays exactly as it is (a soft mask is a soft blend). The source has to "
             "be the same mesh: a duplicate, a morph or a before/after, with the same vertices and triangles; otherwise it says "
             "why. Hidden faces stay. One undo step.",
             {{"source", T::String, "The Part to take the shape from (its name).", false},
              {"source_index", T::Number, "Part index instead of the name (0 = top of the list).", false},
              {"auto_scale", T::Bool, "Scale the source's detail to the target's size, measured around the unmasked area (default true).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 std::string error;
                 if (!canDeformActivePart(doc, "Transfer Shape", error)) return {false, error};
                 const int si = shapeTransferSource(doc, a, error);
                 if (si < 0) return {false, "Transfer Shape: " + error};
                 const Mesh& source = doc.partMesh(si);
                 if (const std::string why = shapeTransferMismatch(doc.mesh, source); !why.empty())
                     return {false, "Transfer Shape: " + why};
                 ShapeTransferInput in;
                 if (!buildShapeTransferInput(doc.mesh, source, in, error)) return {false, "Transfer Shape: " + error};
                 ShapeTransferOptions o;
                 o.autoScale = argBool(a, "auto_scale", true);
                 std::vector<glm::vec3> positions;
                 ShapeTransferStats stats;
                 if (!solveShapeTransfer(in, o, positions, stats, error)) return {false, "Transfer Shape: " + error};
                 return commitShapeTransfer(doc, in.target, positions, stats, doc.parts[size_t(si)].name);
             }});
}

} // namespace sf
