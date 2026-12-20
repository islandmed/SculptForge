// How fast a list scrolls by itself while a row is dragged near its top or bottom edge (the Parts list).
#pragma once

#include <algorithm>

namespace sf {

// Pixels per second (before UI scaling). `inside` is how far the pointer is from the list's edge, inward (negative: past
// the edge), `edge` the width of the zone that scrolls. 0 outside the zone; a gentle start at its inner border that grows
// with the square of the depth, and the full speed from the edge on (also when the pointer is far past it).
inline float listAutoScrollSpeed(float inside, float edge) {
    if (edge <= 0.0f || inside >= edge) return 0.0f;
    const float depth = std::clamp((edge - inside) / edge, 0.0f, 1.0f); // 0 at the zone's inner border, 1 at the edge
    return 160.0f + 1100.0f * depth * depth;
}

} // namespace sf
