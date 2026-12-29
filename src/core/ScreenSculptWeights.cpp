// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ScreenSculptWeights.h"

#include <atomic>

namespace sf {

void PictureWeights::begin(const Mesh& mesh) {
    std::atomic<bool> any{false};
    if (mesh.hasHidden() || mesh.hasMask()) {
        list_.resize(mesh.vertexCount());
        poolFor(list_.size(), [&](size_t from, size_t to) {
            bool held = false;
            for (size_t i = from; i < to; ++i) {
                list_[i] = of(mesh, uint32_t(i));
                held = held || list_[i] != 1.0f;
            }
            if (held) any.store(true, std::memory_order_relaxed);
        }, 1 << 14);
    }
    if (!any.load()) std::vector<float>().swap(list_); // (a heavy mesh's are a hundred megabytes)
    told_.set(list_.capacity() * sizeof(float));
}

} // namespace sf
