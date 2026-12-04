// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "io/MayaBridge.h"

#include <cstring>

namespace sf {

namespace {

// 64-bit words through a multiply-rotate mix: a few GB/s, enough for a 2M-triangle Part in a few ms.
template <class T>
void hashArray(uint64_t& h, const std::vector<T>& v) {
    const size_t bytes = v.size() * sizeof(T);
    const unsigned char* p = reinterpret_cast<const unsigned char*>(v.data());
    h = (h ^ bytes) * 0x9E3779B97F4A7C15ull;
    size_t i = 0;
    for (; i + 8 <= bytes; i += 8) {
        uint64_t w;
        std::memcpy(&w, p + i, 8);
        h = ((h ^ w) * 0xFF51AFD7ED558CCDull);
        h ^= h >> 29;
    }
    uint64_t tail = 0;
    if (i < bytes) std::memcpy(&tail, p + i, bytes - i);
    h = (h ^ tail) * 0xC4CEB9FE1A85EC53ull;
}

} // namespace

uint64_t mayaMeshHash(const Mesh& mesh) {
    uint64_t h = 0x5346u; // "SF"
    hashArray(h, mesh.positions);
    hashArray(h, mesh.triangles);
    hashArray(h, mesh.quadPartners);
    hashArray(h, mesh.uvs);
    hashArray(h, mesh.colors);
    return h ^ (h >> 31);
}

Mesh mayaSendCopy(const Mesh& mesh) {
    Mesh m;
    m.positions = mesh.positions;
    m.triangles = mesh.triangles;
    m.uvs = mesh.uvs;
    m.colors = mesh.colors;
    // Quads as the exporter sees them (quadPartnerAt: a pair split between face groups is two triangles), since
    // the copy has no face groups.
    if (mesh.hasQuads()) {
        m.quadPartners.resize(mesh.triangleCount());
        for (uint32_t t = 0; t < mesh.triangleCount(); ++t) m.quadPartners[t] = mesh.quadPartnerAt(t);
    }
    return m;
}

} // namespace sf
