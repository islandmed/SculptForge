// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Polygon mode's Merge and Collapse ops; see core/PolyMerge.h.
#include "core/PolyMerge.h"

#include "core/PolyRebuild.h"

#include <algorithm>
#include <numeric>
#include <unordered_map>
#include <unordered_set>

namespace sf {

namespace {

std::string count(size_t n, const char* what) { return std::to_string(n) + " " + what + (n == 1 ? "" : "s"); }

uint64_t key(uint32_t a, uint32_t b) { return uint64_t(a) << 32 | b; }

struct Find {
    std::vector<uint32_t> parent;
    explicit Find(size_t n) : parent(n) { std::iota(parent.begin(), parent.end(), 0u); }
    uint32_t find(uint32_t x) {
        while (parent[x] != x) x = parent[x] = parent[parent[x]];
        return x;
    }
    void unite(uint32_t a, uint32_t b) {
        a = find(a), b = find(b);
        if (a != b) parent[std::max(a, b)] = std::min(a, b); // the lowest point stays
    }
};

// Welds each group of points (>= 2 each) into its lowest point, moved to the group's centre.
bool weld(const PolyOpInput& in, const std::vector<std::vector<uint32_t>>& groups, bool collapse, PolyOpOutput& out, std::string& error) {
    const Mesh& m = in.mesh;
    const size_t nv = m.vertexCount();
    std::vector<uint32_t> rep(nv);
    std::iota(rep.begin(), rep.end(), 0u);
    std::vector<uint8_t> drop(nv, 0), isRep(nv, 0);
    out.mesh = m;
    Mesh& r = out.mesh;
    size_t points = 0;
    for (const std::vector<uint32_t>& g : groups) {
        const uint32_t keep = g.front(); // (ascending)
        glm::dvec3 centre(0.0);
        double mask = 0.0;
        glm::dvec3 colour(0.0);
        for (uint32_t v : g) {
            centre += glm::dvec3(m.positions[v]);
            mask += double(m.maskAt(v));
            colour += glm::dvec3(m.colorAt(v));
            rep[v] = keep;
            drop[v] = v != keep;
        }
        const double n = double(g.size());
        r.positions[keep] = glm::vec3(centre / n);
        if (m.hasMask()) r.mask[keep] = float(mask / n);
        if (m.hasColors()) r.colors[keep] = glm::vec3(colour / n);
        if (!m.paintLayers.empty()) { // each layer's own colour and alpha, averaged the same way
            glm::dvec3 base(0.0);
            for (uint32_t v : g) base += glm::dvec3(m.paintBase[v]);
            r.paintBase[keep] = glm::vec3(base / n);
            for (size_t l = 0; l < m.paintLayers.size(); ++l) {
                glm::dvec3 c(0.0);
                double a = 0.0;
                for (uint32_t v : g) c += glm::dvec3(m.paintLayers[l].color[v]), a += double(m.paintLayers[l].alpha[v]);
                r.paintLayers[l].color[keep] = glm::vec3(c / n);
                r.paintLayers[l].alpha[keep] = float(a / n);
            }
        }
        isRep[keep] = 1;
        points += g.size();
    }
    // Faces: corners follow their point; a face with two corners alike is gone.
    std::vector<uint8_t> keepTri(m.triangleCount(), 1);
    size_t gone = 0;
    std::vector<uint32_t> touchedTriangles;
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        glm::uvec3 c = m.triangles[t];
        bool changed = false;
        for (int k = 0; k < 3; ++k) {
            changed |= rep[c[k]] != c[k];
            c[k] = rep[c[k]];
        }
        if (!changed) continue;
        r.triangles[t] = c;
        if (c.x == c.y || c.y == c.z || c.x == c.z) keepTri[t] = 0, ++gone;
        else touchedTriangles.push_back(t);
    }
    // The check: no edge walked twice the same way (a doubled or flipped edge), and no point inside the surface pinched
    // in two (a bow tie) where the weld joined faces that were not next to each other.
    {
        std::unordered_set<uint64_t> walked;
        std::unordered_map<uint32_t, std::vector<uint32_t>> around; // merged point -> its faces
        for (uint32_t t : touchedTriangles) {
            const glm::uvec3 c = r.triangles[t];
            for (int k = 0; k < 3; ++k)
                if (!walked.insert(key(c[k], c[(k + 1) % 3])).second) {
                    error = "That would double an edge (the points are on faces that overlap or fold over each other): select "
                            "points that share an edge, or a smaller group";
                    return false;
                }
            for (int k = 0; k < 3; ++k)
                if (isRep[c[k]]) around[c[k]].push_back(t);
        }
        for (uint32_t t = 0; t < m.triangleCount(); ++t) { // the faces beside a merged point that did not change
            if (!keepTri[t] || std::find(touchedTriangles.begin(), touchedTriangles.end(), t) != touchedTriangles.end()) continue;
            const glm::uvec3 c = r.triangles[t];
            if (!(isRep[c.x] || isRep[c.y] || isRep[c.z])) continue;
            for (int k = 0; k < 3; ++k) {
                if (!walked.insert(key(c[k], c[(k + 1) % 3])).second) {
                    error = "That would double an edge (the points are on faces that overlap or fold over each other): select "
                            "points that share an edge, or a smaller group";
                    return false;
                }
                if (isRep[c[k]]) around[c[k]].push_back(t);
            }
        }
        for (const auto& [v, tris] : around) {
            // Faces around v in one fan: joined through the edges at v. Two fans inside the surface = a pinch.
            Find f(tris.size());
            std::unordered_map<uint32_t, size_t> byNeighbour;
            std::unordered_map<uint32_t, int> uses;
            for (size_t i = 0; i < tris.size(); ++i) {
                const glm::uvec3 c = r.triangles[tris[i]];
                for (int k = 0; k < 3; ++k) {
                    if (c[k] == v) continue;
                    ++uses[c[k]];
                    auto [it, fresh] = byNeighbour.emplace(c[k], i);
                    if (!fresh) f.unite(uint32_t(i), uint32_t(it->second));
                }
            }
            size_t fans = 0;
            for (size_t i = 0; i < tris.size(); ++i) fans += f.find(uint32_t(i)) == i;
            bool border = false;
            for (const auto& [x, n] : uses) border |= n == 1;
            if (fans > 1 && !border) {
                error = "Those points are not next to each other on the surface: merging them would pinch the model in two "
                        "(merge points that share an edge, or points on a border)";
                return false;
            }
        }
    }
    polyFilterTriangles(r, keepTri);
    polyDropVertices(r, drop);
    // The merged points in the new numbering, selected afterwards.
    std::vector<uint32_t> newId(nv, 0);
    uint32_t next = 0;
    for (uint32_t v = 0; v < nv; ++v) newId[v] = drop[v] ? ~0u : next++;
    out.element = PolyElement::Points;
    for (const std::vector<uint32_t>& g : groups) out.vertices.push_back(newId[g.front()]);
    out.message = collapse ? "Collapsed " + count(groups.size(), "group") + " (" + count(points, "point") + ") to " +
                                 (groups.size() == 1 ? "its centre" : "their centres")
                           : "Merged " + count(points, "point") + " into " +
                                 (groups.size() == 1 ? std::string("one") : std::to_string(groups.size()));
    if (gone) out.message += ", " + count(gone, "face") + " removed";
    return true;
}

} // namespace

bool polyMerge(const PolyOpInput& in, PolyOpOutput& out, std::string& error) {
    if (in.vertices.size() < 2) {
        error = "Merge needs at least two points: select the points (or an edge, or faces) to join into one";
        return false;
    }
    if (!in.pointImages) return weld(in, {in.vertices}, false, out, error);
    // Symmetry: the selection welds on its side and its mirror image on the other; sets that share a point (a selection
    // across or on the middle) are one.
    Find f(in.mesh.vertexCount());
    std::vector<uint8_t> in_(in.mesh.vertexCount(), 0);
    for (const std::vector<uint32_t>& set : *in.pointImages)
        for (uint32_t v : set) f.unite(set.front(), v), in_[v] = 1;
    std::unordered_map<uint32_t, std::vector<uint32_t>> byRoot;
    for (uint32_t v = 0; v < in_.size(); ++v)
        if (in_[v]) byRoot[f.find(v)].push_back(v);
    std::vector<std::vector<uint32_t>> groups;
    for (auto& [root, g] : byRoot)
        if (g.size() >= 2) groups.push_back(std::move(g));
    if (groups.empty()) {
        error = "Merge needs at least two points on a side: with symmetry on each side joins on its own";
        return false;
    }
    std::sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) { return a.front() < b.front(); });
    return weld(in, groups, false, out, error);
}

bool polyCollapse(const PolyOpInput& in, PolyOpOutput& out, std::string& error) {
    const Mesh& m = in.mesh;
    if (in.vertices.empty()) {
        error = "Collapse needs a selection: points, edges or faces";
        return false;
    }
    Find f(m.vertexCount());
    std::vector<uint8_t> selected(m.vertexCount(), 0);
    for (uint32_t v : in.vertices) selected[v] = 1;
    // What joins points into a group: the selected edges (Edges), the faces' own edges (Faces), any edge between two
    // selected points (Points).
    if (in.element == PolyElement::Edges) {
        for (const glm::uvec2& e : in.edgePairs) f.unite(e.x, e.y);
    } else if (in.element == PolyElement::Faces) {
        for (uint32_t t : in.triangles) {
            const glm::uvec3 c = m.triangles[t];
            f.unite(c.x, c.y), f.unite(c.y, c.z);
        }
    } else {
        for (uint32_t e = 0; e < in.topo.edgeCount(); ++e)
            if (selected[in.topo.ends[e].x] && selected[in.topo.ends[e].y]) f.unite(in.topo.ends[e].x, in.topo.ends[e].y);
    }
    std::unordered_map<uint32_t, std::vector<uint32_t>> byRoot;
    for (uint32_t v : in.vertices) byRoot[f.find(v)].push_back(v);
    std::vector<std::vector<uint32_t>> groups;
    for (auto& [root, g] : byRoot)
        if (g.size() >= 2) groups.push_back(std::move(g));
    if (groups.empty()) {
        error = "Collapse needs points joined by a selected edge or face: nothing here is (use Merge to join separate points)";
        return false;
    }
    std::sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) { return a.front() < b.front(); });
    return weld(in, groups, true, out, error);
}

void registerPolyMergeOps(PolyOpRegistry& reg) {
    {
        PolyOp op;
        op.id = "merge";
        op.label = "Merge";
        op.description = "Weld all the selected points (or the points of the selected edges or faces) into one point at their "
                         "centre: close a gap, join two corners, or pull a whole face or edge to a single corner. Faces left "
                         "with fewer than three corners go. One undo step; the merged point stays selected.";
        op.credit = "@rand_gogh (row 58)";
        op.needs = PolyElement::Points;
        op.anyElement = true;
        op.mirrors = true;
        op.run = polyMerge;
        reg.add(std::move(op));
    }
    {
        PolyOp op;
        op.id = "collapse";
        op.label = "Collapse";
        op.description = "Shrink each connected group of selected points to one point at its own centre: every selected edge, or "
                         "every run of selected faces, becomes a point; groups apart from each other stay apart (Merge joins "
                         "them into one). Faces left with fewer than three corners go. One undo step.";
        op.credit = "@rand_gogh (row 58)";
        op.needs = PolyElement::Points;
        op.anyElement = true;
        op.mirrors = true;
        op.run = polyCollapse;
        reg.add(std::move(op));
    }
}

} // namespace sf
