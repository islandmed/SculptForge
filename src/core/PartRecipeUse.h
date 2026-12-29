// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What a Part placed from the library of exact parts remembers (core/PartRecipes.h).
#pragma once

#include <cstddef>
#include <map>
#include <string>

namespace sf {

// A recipe with its measures: what a Part keeps.
struct PartRecipeUse {
    std::string id;
    std::map<std::string, float> values; // what differs from the defaults
    bool outline = false;
    bool operator==(const PartRecipeUse&) const = default;
};
constexpr size_t kMaxPartRecipeUses = 24; // kept per Part, newest last

} // namespace sf
