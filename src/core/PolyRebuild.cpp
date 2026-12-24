// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Polygon mode's mesh shrinking helpers; see core/PolyRebuild.h.
#include "core/PolyRebuild.h"

#include "core/PaintLayer.h"

namespace sf {

namespace {

// Keeps the entries of a per-triangle array (`per` values each) whose triangle is kept.
template <class A>
void packBy(A& a, const std::vector<uint8_t>& keep, size_t per) {
    if (a.empty()) return;
    size_t w = 0;
    for (size_t t = 0; t < keep.size(); ++t) {
        if (!keep[t]) continue;
        for (size_t k = 0; k < per; ++k) a[w * per + k] = a[t * per + k];
        ++w;
    }
    a.resize(w * per);
}

} // namespace

void polyFilterTriangles(Mesh& m, const std::vector<uint8_t>& keepIn) {
    const size_t nt = m.triangleCount();
    std::vector<uint8_t> keep = keepIn;
    keep.resize(nt, 0);
    std::vector<uint32_t> newIndex(nt, Mesh::kNoQuad);
    uint32_t n = 0;
    for (size_t t = 0; t < nt; ++t)
        if (keep[t]) newIndex[t] = n++;
    // The quad pairs first (they read the old numbering), the arrays after.
    std::vector<uint32_t> partners;
    if (m.quadPartners.size() == nt) {
        partners.assign(n, Mesh::kNoQuad);
        for (size_t t = 0; t < nt; ++t) {
            const uint32_t u = m.quadPartners[t];
            if (!keep[t] || u >= nt || !keep[u]) continue;
            partners[newIndex[t]] = newIndex[u];
        }
    }
    packBy(m.triangles, keep, 1);
    packBy(m.facegroups, keep, 1);
    packBy(m.hidden, keep, 1);
    packBy(m.uvs, keep, 3);
    packBy(m.uvFlags, keep, 3);
    packBy(m.creases, keep, 3);
    m.quadPartners = std::move(partners);
    if (m.hasQuads()) {
        bool any = false;
        for (uint32_t u : m.quadPartners) any |= u != Mesh::kNoQuad;
        if (!any) m.clearQuads();
    }
}

void polyDropVertices(Mesh& m, const std::vector<uint8_t>& dropIn) {
    const size_t nv = m.vertexCount();
    std::vector<uint8_t> drop = dropIn;
    drop.resize(nv, 0);
    std::vector<uint32_t> newId(nv, ~0u), kept;
    kept.reserve(nv);
    for (uint32_t v = 0; v < nv; ++v)
        if (!drop[v]) {
            newId[v] = uint32_t(kept.size());
            kept.push_back(v);
        }
    for (glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) t[k] = newId[t[k]]; // (a used, dropped vertex would be ~0u: the registry refuses it)
    auto pack = [&](auto& a) {
        if (a.size() != nv) return;
        for (size_t i = 0; i < kept.size(); ++i) a[i] = a[kept[i]];
        a.resize(kept.size());
    };
    // Paint layers copy from a source with the old numbering: a stand-in holding just them.
    if (!m.paintLayers.empty() && m.paintBase.size() == nv) {
        Mesh old;
        old.positions.resize(nv);
        old.paintBase = m.paintBase;
        old.paintLayers = m.paintLayers;
        old.activePaintLayer = m.activePaintLayer;
        copyPaintLayers(old, m, kept);
    }
    pack(m.positions);
    pack(m.normals);
    pack(m.mask);
    pack(m.colors);
    pack(m.base);
    for (SculptLayer& l : m.layers) pack(l.delta);
}

} // namespace sf
