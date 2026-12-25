// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/LoadedValues.h"

#include "core/PaintLayer.h"
#include "core/Splats.h"
#include "core/ThreadPool.h"

#include <atomic>
#include <cmath>

namespace sf {

namespace {

bool right(float& v, float by) {
    if (std::isfinite(v)) return false;
    v = by;
    return true;
}

// Reads in blocks on the pool; only the bad ones are written. How many there were.
template <class T> size_t repair(std::vector<T>& values, float by) {
    std::atomic<size_t> count{0};
    poolFor(
        values.size(),
        [&](size_t b, size_t e) {
            size_t found = 0;
            for (size_t i = b; i < e; ++i) {
                if constexpr (std::is_same_v<T, float>) {
                    found += right(values[i], by);
                } else {
                    for (int c = 0; c < int(T::length()); ++c)
                        found += right(values[i][c], by);
                }
            }
            if (found) count.fetch_add(found, std::memory_order_relaxed);
        },
        65536);
    return count.load();
}

} // namespace

size_t repairValues(std::vector<float>& values, float by) { return repair(values, by); }
size_t repairValues(std::vector<glm::vec2>& values, float by) { return repair(values, by); }
size_t repairValues(std::vector<glm::vec3>& values, float by) { return repair(values, by); }

size_t repairPaint(Mesh& m) {
    size_t n = repair(m.paintBase, 1.0f);
    for (PaintLayer& l : m.paintLayers) {
        n += repair(l.color, 1.0f);
        n += repair(l.alpha, 0.0f);
        n += right(l.opacity, 1.0f);
    }
    return n;
}

size_t repairMesh(Mesh& m) {
    const size_t shape = repair(m.positions, 0.0f) + repair(m.normals, 0.0f);
    size_t n = shape;
    n += repair(m.base, 0.0f);
    n += repair(m.uvs, 0.0f);
    for (float& c : m.creases) // (infinitely sharp is a real value)
        if (!std::isfinite(c)) c = c > 0.0f ? 1.0f : 0.0f, ++n;
    n += repair(m.mask, 0.0f);
    n += repair(m.colors, 1.0f);
    n += repairPaint(m);
    for (SculptLayer& l : m.layers) {
        n += repair(l.delta, 0.0f);
        n += right(l.weight, 1.0f);
    }
    for (ForgeSphere& s : m.forgespheres) {
        for (int c = 0; c < 3; ++c)
            n += right(s.center[c], 0.0f);
        n += right(s.radius, 1.0f);
    }
    if (shape && m.normals.size() == m.positions.size() && !m.triangles.empty()) m.recomputeAllNormals();
    return n;
}

size_t repairSplats(SplatCloud& s) {
    size_t n = repair(s.positions, 0.0f);
    n += repair(s.scales, 0.0f);
    n += repair(s.opacities, 0.0f);
    n += repair(s.sh, 0.0f);
    for (glm::quat& q : s.rotations)
        if (!std::isfinite(q.x + q.y + q.z + q.w)) q = glm::quat(1.0f, 0.0f, 0.0f, 0.0f), ++n;
    return n;
}

} // namespace sf
