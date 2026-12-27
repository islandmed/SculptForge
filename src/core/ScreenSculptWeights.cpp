// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptWeights.h"

#include <atomic>

namespace sf {

void PictureWeights::begin(const Mesh& mesh) {
    const bool hidden = mesh.hasHidden();
    std::atomic<bool> any{false};
    if (hidden || mesh.hasMask()) {
        list_.resize(mesh.vertexCount());
        poolFor(list_.size(), [&](size_t from, size_t to) {
            bool held = false;
            for (size_t i = from; i < to; ++i) {
                const uint32_t v = uint32_t(i);
                list_[i] = hidden && mesh.vertexHidden(v) ? kNotThere : 1.0f - mesh.maskAt(v);
                held = held || list_[i] != 1.0f;
            }
            if (held) any.store(true, std::memory_order_relaxed);
        }, 1 << 14);
    }
    if (!any.load()) std::vector<float>().swap(list_); // (a heavy mesh's are a hundred megabytes)
}

} // namespace sf
