// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The points of a mesh that are each other's mirror image, for all that shall leave alike what is alike: which two go together (one search and one rule for everybody),
// and how one of them moves when the other does. Two that are not alike are never made so.
#pragma once

#include "core/Mesh.h"
#include "core/Symmetry.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <vector>

namespace sf {

// Each point of a mesh and the one at its mirror image, by their numbers: the same through all that both sides are given alike. Made once, away from the pen (a good
// fraction of a second for millions of points): for a new model or symmetry, for changed triangles, and after an undo or redo.
struct MirrorTwins {
    std::vector<uint32_t> of; // itself: none
    SymCopy copy;
    uint64_t stamp = 0; // of the triangles it was made for (Mesh::triangleStamp): with others, or while changes to them wait, it doesn't hold
    bool exact = true;  // exactly(copy)
    float tolerance = 0.0f; // the caller's own (mirrorTwins()): such a list is for mirrorPairs() alone
    // The image's image is the point itself, to the bit: a plane through 0 along an axis. Elsewhere the image is rounded: there one of a pair lies at the
    // other's image (ScreenSculpt::lay() writes it so), or, on a model that came so, within kBits last bits of it.
    static bool exactly(const SymCopy& c);
    static constexpr float kBits = 16.0f;
    // That much, for two points about there: last bits of the largest number that goes into the image.
    static float within(const glm::vec3& a, const glm::vec3& b, const glm::vec3& pivot);
    bool fits(const Mesh& mesh, const SymCopy& c) const { return tolerance == 0.0f && stamp != 0 && stamp == mesh.triangleStamp && !mesh.trianglesDirty() && of.size() == mesh.vertexCount() && copy.m == c.m && copy.pivot == c.pivot && copy.offset == c.offset; }
    // v's twin, if they are one now: at each other's image to the bit; where that is rounded, one at the other's, or close by (beside()). And it is still part of
    // a triangle (the list may be from before a cut). Else v.
    uint32_t at(const Mesh& mesh, uint32_t v) const {
        const uint32_t t = of[v];
        if (t == v) return v;
        const glm::vec3 &a = mesh.positions[v], &b = mesh.positions[t];
        const bool there = b == copy.point(a), back = a == copy.point(b);
        if (exact ? !(there && back) : !there && !back && !beside(mesh, v, t)) return v;
        const auto ring = mesh.neighbors(t);
        return ring.begin() == ring.end() ? v : t;
    }
    bool beside(const Mesh& mesh, uint32_t v, uint32_t t) const; // within kBits, and under a hundredth of the shortest edge at the two
};
// With a tolerance (a length) also those up to that far beside each other's image, on a plane through 0 too: each the other's only one there.
std::shared_ptr<const MirrorTwins> mirrorTwins(const Mesh& mesh, const SymCopy& copy, float tolerance = 0.0f);
// Without one, from a copy of the mesh taken aside (another thread may then make it): `used`, not 0 for a point of a triangle; `stamp` as MirrorTwins::stamp.
std::shared_ptr<const MirrorTwins> mirrorTwins(std::span<const glm::vec3> positions, std::span<const uint8_t> used, const SymCopy& copy, uint64_t stamp);

struct MirrorPair {
    enum class Kind : uint8_t { None, Strict, Wide };
    uint32_t twin = ~0u; // None: the point itself
    Kind kind = Kind::None;
};
// The pairs of `points`, one for each, in their order; in parallel. `start`: where a point lay as the stroke began. It is asked for the points, their twins and both's
// neighbours, from several threads at once: so for any point of the mesh (one that hasn't moved: its place now).
// Strict: within MirrorTwins::kBits last bits of the image and under a hundredth of the shortest edge at the two. Wide: within the list's tolerance and under a quarter
// of that edge. Both of a pair get the same kind. Whether the two are held alike (mask, hidden, locked) is the caller's question.
void mirrorPairs(const Mesh& mesh, const MirrorTwins& twins, const std::function<glm::vec3(uint32_t)>& start, std::span<const uint32_t> points, std::vector<MirrorPair>& out);
// The same without a list of the whole mesh: twins are looked for among `points` alone (each once in a call), by their start places; what it costs goes by their number.
// Both of a pair must be in the same call: else None. Nothing is kept between calls: a point that was None may come again with later ones.
void mirrorPairsAmong(const Mesh& mesh, const SymCopy& copy, float tolerance, const std::function<glm::vec3(uint32_t)>& start, std::span<const uint32_t> points,
                      std::vector<MirrorPair>& out);

// The move that, added to `from`, comes out at `to`. (Not to the last bit where a coordinate passes 0: `to` is finer there than a move can be.)
inline glm::vec3 moveOnto(const glm::vec3& from, const glm::vec3& to) {
    glm::vec3 by = to - from;
    for (int i = 0; i < 3; ++i) {
        if (from[i] + by[i] == to[i]) continue;
        for (const float way : {-std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity()})
            if (const float other = std::nextafter(by[i], way); from[i] + other == to[i]) {
                by[i] = other;
                break;
            }
    }
    return by;
}
// Strict: how a point at `from` moves to the image of where its twin is now.
inline glm::vec3 twinsImage(const SymCopy& copy, const glm::vec3& from, const glm::vec3& twinNow) { return moveOnto(from, copy.point(twinNow)); }
// Wide: the image of the twin's whole move since the stroke began. For the point's own START place.
inline glm::vec3 twinsMove(const SymCopy& copy, const glm::vec3& twinsWholeMove) { return copy.dir(twinsWholeMove); }

} // namespace sf
