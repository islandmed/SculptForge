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

// Reads in blocks on the pool; only the bad ones are written. True when something was.
template <class T> bool repair(std::vector<T>& values, float by) {
    std::atomic<bool> any{false};
    poolFor(
        values.size(),
        [&](size_t b, size_t e) {
            bool found = false;
            for (size_t i = b; i < e; ++i) {
                if constexpr (std::is_same_v<T, float>) {
                    found |= right(values[i], by);
                } else {
                    for (int c = 0; c < int(T::length()); ++c)
                        found |= right(values[i][c], by);
                }
            }
            if (found) any.store(true, std::memory_order_relaxed);
        },
        65536);
    return any.load();
}

} // namespace

void repairValues(std::vector<float>& values, float by) { repair(values, by); }
void repairValues(std::vector<glm::vec2>& values, float by) { repair(values, by); }
void repairValues(std::vector<glm::vec3>& values, float by) { repair(values, by); }

void repairPaint(Mesh& m) {
    repair(m.paintBase, 1.0f);
    for (PaintLayer& l : m.paintLayers) {
        repair(l.color, 1.0f);
        repair(l.alpha, 0.0f);
        right(l.opacity, 1.0f);
    }
}

void repairMesh(Mesh& m) {
    bool shape = repair(m.positions, 0.0f);
    shape |= repair(m.normals, 0.0f);
    repair(m.base, 0.0f);
    repair(m.uvs, 0.0f);
    for (float& c : m.creases) // (infinitely sharp is a real value)
        if (!std::isfinite(c)) c = c > 0.0f ? 1.0f : 0.0f;
    repair(m.mask, 0.0f);
    repair(m.colors, 1.0f);
    repairPaint(m);
    for (SculptLayer& l : m.layers) {
        repair(l.delta, 0.0f);
        right(l.weight, 1.0f);
    }
    for (ForgeSphere& s : m.forgespheres) {
        for (int c = 0; c < 3; ++c)
            right(s.center[c], 0.0f);
        right(s.radius, 1.0f);
    }
    if (shape && m.normals.size() == m.positions.size() && !m.triangles.empty()) m.recomputeAllNormals();
}

void repairSplats(SplatCloud& s) {
    repair(s.positions, 0.0f);
    repair(s.scales, 0.0f);
    repair(s.opacities, 0.0f);
    repair(s.sh, 0.0f);
    for (glm::quat& q : s.rotations)
        if (!std::isfinite(q.x + q.y + q.z + q.w)) q = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
}

} // namespace sf
