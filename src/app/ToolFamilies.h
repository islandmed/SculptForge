// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The 2027 preview's Tool Shelf (Ui2027.cpp): the brushes grouped into seven families, and the Falloff curve the Stroke Dock
// draws. Plain data and arithmetic (no ImGui), so the grouping and the curve are unit tested. Every brush is one that
// already exists (core/Sculpt.h BrushType): a family is only a way to put them on a shelf, so nothing is renamed.
#pragma once

#include "core/Sculpt.h"

#include <algorithm>
#include <cmath>

namespace sf::ui2027 {

enum class Family : int { Build, Carve, Smooth, Move, Inflate, Trim, Detail, Count };
constexpr int kFamilyCount = int(Family::Count);

inline const char* familyKey(Family f) {
    constexpr const char* k[] = {"build", "carve", "smooth", "move", "inflate", "trim", "detail"};
    return k[std::clamp(int(f), 0, kFamilyCount - 1)];
}
// The shelf's label (a short word, 9 Latin letters at most); translated by the caller.
inline const char* familyName(Family f) {
    constexpr const char* n[] = {"Build", "Carve", "Smooth", "Move", "Inflate", "Trim", "Detail"};
    return n[std::clamp(int(f), 0, kFamilyCount - 1)];
}

// The brushes of a family, the first one being the family's own (what a click on the shelf tile picks the first time).
struct FamilyBrushes {
    const BrushType* list = nullptr;
    int count = 0;
    const BrushType* begin() const { return list; }
    const BrushType* end() const { return list + count; }
};
inline FamilyBrushes familyBrushes(Family f) {
    static constexpr BrushType build[] = {BrushType::Clay, BrushType::ClayBlock, BrushType::Standard, BrushType::Layer};
    static constexpr BrushType carve[] = {BrushType::Crease, BrushType::SharpCrease, BrushType::Pinch};
    static constexpr BrushType smooth[] = {BrushType::Smooth, BrushType::SmoothPeaks};
    static constexpr BrushType move[] = {BrushType::Move,        BrushType::Bend,        BrushType::Carry,
                                         BrushType::Nudge,       BrushType::KelvinGrab,
                                         BrushType::KelvinTwist, BrushType::KelvinScale, BrushType::KelvinSnake,
                                         BrushType::Tendril,     BrushType::Cloth,       BrushType::Morph};
    static constexpr BrushType inflate[] = {BrushType::Inflate};
    static constexpr BrushType trim[] = {BrushType::Trim, BrushType::Flatten};
    static constexpr BrushType detail[] = {BrushType::DetailClone, BrushType::Vdm};
    switch (f) {
    case Family::Build: return {build, int(std::size(build))};
    case Family::Carve: return {carve, int(std::size(carve))};
    case Family::Smooth: return {smooth, int(std::size(smooth))};
    case Family::Move: return {move, int(std::size(move))};
    case Family::Inflate: return {inflate, int(std::size(inflate))};
    case Family::Trim: return {trim, int(std::size(trim))};
    default: return {detail, int(std::size(detail))};
    }
}
// A family with more than one brush opens a flyout (the tile shows a corner tick).
inline bool familyHasVariants(Family f) { return familyBrushes(f).count > 1; }

// The family a brush sits in. Total: every BrushType belongs to exactly one family (a unit test walks them all).
inline Family familyOf(BrushType t) {
    for (int f = 0; f < kFamilyCount; ++f)
        for (BrushType b : familyBrushes(Family(f)))
            if (b == t) return Family(f);
    return Family::Build;
}

// The Falloff curve the Stroke Dock draws: how much of its strength the brush gives at `d` (0 the centre, 1 the edge) for the
// Falloff setting `focal` (-1..1). It is the brush's own function, so the curve is what the stroke does.
inline float falloffAt(float d, float focal) { return brushFalloff(std::clamp(d, 0.0f, 1.0f), 1.0f, focal); }
// Where the curve is at half strength, as a fraction of the radius (the brush cursor's inner ring).
inline float halfStrengthAt(float focal) { return focalRingFraction(std::clamp(focal, -1.0f, 1.0f)); }
// The Falloff that puts the half-strength point at `d` (the curve's handle dragged there); clamped to what Falloff reaches.
inline float focalForHalfStrength(float d) {
    const float lo = halfStrengthAt(1.0f), hi = halfStrengthAt(-1.0f); // a harder tip pushes the point out
    d = std::clamp(d, lo, hi);
    const float k = std::log(0.5f) / std::log(1.0f - d); // 1 - 0.5^(1/k) = d
    return std::clamp(0.5f * std::log2(k), -1.0f, 1.0f);
}

} // namespace sf::ui2027
