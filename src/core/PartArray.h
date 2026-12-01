// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Arrays: a Part shown as N copies placed by a rule (a ring, a row, a grid, a spiral), live until Apply. The copies
// are not meshes: the view draws the source's one GPU mesh again at each place (like linked Parts, #94), so sculpting
// the source changes every copy and 64 copies cost about what one Part does. Item 0 is always the source where it is
// (strokes and picks on it stay exact); Apply turns the others into linked Parts, or merges them all into one mesh.
#pragma once

#include "core/Json.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

struct Document;
class CommandRegistry;

enum class ArrayRule : uint8_t { None, Radial, Linear, Grid, Spiral };
const char* arrayRuleName(ArrayRule r); // "none", "radial", "linear", "grid", "spiral"
bool parseArrayRule(const std::string& name, ArrayRule& out);

// Most items an array can have (the source included).
constexpr int kMaxArrayItems = 1024;
// Most triangles all the arrays' copies in a project add up to (the Parts in order, each Part's copies after the ones
// before it): the view draws, exports write and the bounds hold only the copies inside it, and Apply refuses an array
// that passes it (a crafted or over-sculpted project can't ask for billions of triangles).
constexpr uint64_t kMaxArrayTriangles = 100'000'000;
// Most items of a Part that is glass (core/PartGlass.h) the view draws as glass: each glass copy is its own back-depth, tint
// and refraction pass (0.2 ms each on the floor laptop: 1024 light copies took 220 ms a frame, 64 of a 1.3M-triangle Part
// p99 110 ms), so it is at most kMaxArrayGlassItems, and fewer while their triangles pass kGlassArrayTriangles. The copies
// past it are drawn solid, in the normal pass; exports, Apply and Merge keep every item.
constexpr int kMaxArrayGlassItems = 64;
constexpr uint64_t kGlassArrayTriangles = 16'000'000;
// Most triangles Apply > Merge makes: one real mesh, unlike the copies the view draws from one (a lower limit).
constexpr uint64_t kMaxArrayMergeTriangles = 40'000'000;

// Part::array. Every place is in scene space and goes before the Part's own transform (world = place * transform).
struct ArraySpec {
    ArrayRule rule = ArrayRule::None;
    int count = 6;              // items, the source included (Radial, Linear, Spiral)
    int axis = 1;               // 0 X, 1 Y, 2 Z: what Radial and Spiral turn about
    glm::vec3 center{0.0f};     // a point on that axis (scene units); the scene origin by default
    float span = 360.0f;        // Radial: degrees the items spread over (360 = a closed ring, else ends at both edges)
    float radius = 0.0f;        // Radial, Spiral: moves the ring's centre this far from the source, widening the ring
    glm::vec3 offset{1.0f, 0.0f, 0.0f}; // Linear: from one item to the next
    glm::ivec3 grid{3, 1, 3};   // Grid: items along X, Y, Z
    glm::vec3 spacing{1.0f};    // Grid: from one item to the next along each axis
    float turns = 2.0f;         // Spiral: whole turns from the first item to the last
    float rise = 1.0f;          // Spiral: how far the last item is from the first along the axis

    int items() const;          // how many items (the source included); 1 when there is no rule
    bool active() const { return rule != ArrayRule::None && items() > 1; }
    bool operator==(const ArraySpec&) const = default;
};

// A fresh array of `rule` sized to Part `i` (scene units): a row and a grid a little wider than the Part apart, a spiral
// rising its height per turn; a ring about the axis through the scene origin, or round the Part's own size when the
// Part sits on that axis (a ring of radius 0 would stack every copy in one place).
ArraySpec arrayDefaults(const Document& doc, int i, ArrayRule rule);

// Into range (counts, the grid's size, angles; non-finite numbers back to their defaults).
void clampArraySpec(ArraySpec& spec);

// Where each item goes: items() places, [0] the identity (the source itself). The direction the radius moves the
// ring's centre away from the source: -Y for an X axis, -X for Y, -Y for Z.
std::vector<glm::mat4> arrayPlacements(const ArraySpec& spec);
// The scene transform of each shown copy of Part `i` (items 1 to partArrayShownItems - 1): place * the Part's
// transform. Empty without an array.
std::vector<glm::mat4> partArrayCopies(const Document& doc, int i);

// How many of Part `i`'s items are shown (the source included): items(), or fewer when the copies would pass
// kMaxArrayTriangles. 1 without an array.
int partArrayShownItems(const Document& doc, int i);

// How many of Part `i`'s shown items (the source first) the view draws as glass: partArrayShownItems for a Part that is not
// glass; else at most kMaxArrayGlassItems and kGlassArrayTriangles worth (at least the source). The rest are drawn solid.
int partArrayGlassItems(const Document& doc, int i);

// For exports: when the limit cut any visible Part's copies, adds "N of M array items exported (triangle limit)" to the
// document's notice (the command's message says it: the console, macros and the AI link see it, not only the panel).
void noteArrayExport(const Document& doc);

// Project and command form: {"rule", "count", "axis", "center", "span", "radius", "offset", "grid", "spacing",
// "turns", "rise"}. A missing or unknown rule reads as None (an older or newer file opens with the source only).
Json arraySpecJson(const ArraySpec& spec);
ArraySpec arraySpecFromJson(const Json& j);

// Apply: the copies become Parts. `merge` false: linked Parts (one mesh, each placed; Make Unique breaks a link),
// named "<name> 2", "<name> 3"... after the source. true: one mesh, the source's (refused when the source is linked
// to other Parts, or past kMaxArrayMergeTriangles). Both are refused when the copies pass kMaxArrayTriangles. One undo step, which brings the array back.
// `message` says what happened or why not.
bool applyPartArray(Document& doc, int i, bool merge, std::string& message);

// part_array, part_array_apply, part_array_remove.
void registerPartArrayCommands(CommandRegistry& registry);

} // namespace sf
