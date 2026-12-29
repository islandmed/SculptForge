// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The boxes MeshRay starts from while a stroke goes on: round where the points of the mesh's tree stand after the stroke's first n dabs, taken from what LayAhead
// has laid. Without them each box is the one before the stroke, widened by every dab since, and a long stroke's boxes let the ray in nearly everywhere.
#pragma once

#include "core/BVH.h"
#include "core/ScreenSculptAhead.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <vector>

namespace sf {

// Never changed once made: for any number of readers.
class RayBoxes {
public:
    // A bunch: the biggest branch of the tree with no more triangles than this. Boxes are kept for bunches and what is above them, not for what is in them.
    static constexpr size_t kBunch = 64;
    struct Box {
        glm::vec3 lo{std::numeric_limits<float>::max()}, hi{-std::numeric_limits<float>::max()};
        glm::vec3 fromLo{std::numeric_limits<float>::max()}, fromHi{-std::numeric_limits<float>::max()}; // round the places its points have kept (Point::from); empty: none
        bool bunch = false, allKept = false; // every point of it keeps a place (Point::from)
    };
    size_t dabs() const { return dabs_; }
    // nullptr: no point under this node has moved, so the tree's own box holds (or the node is inside a bunch).
    const Box* of(uint32_t node) const;
    size_t bytes() const;
    // What is kept of them once make() has given `made` for the page after `before`: broken off (null), the page before's boxes go on in the new one.
    static size_t kept(const RayBoxes* made, const LayAhead::Seen* before) { return made ? made->bytes() : before && before->beside ? static_cast<const RayBoxes*>(before->beside.get())->bytes() : 0; }

private:
    friend class RayBoxesMaker;
    static constexpr uint32_t kPart = 1024; // nodes
    struct Part {
        std::vector<uint16_t> which; // ascending
        std::vector<Box> box;
    };
    size_t dabs_ = 0;
    std::vector<std::shared_ptr<const Part>> parts_; // null: none in it
};

// Makes them, one after the other through a stroke. One thread uses it; it shares its work out with poolFor().
class RayBoxesMaker {
public:
    // Both borrowed until the stroke ends; the tree is the mesh's own, as they are before the stroke.
    RayBoxesMaker(const Mesh& mesh, const BVH& tree) : mesh_(mesh), tree_(tree) {}
    // LayAhead::Beside: for `now`, given the one before with what this made of it (nullptr: none yet). MeshRay::laid() finds it in Seen::beside. `unread`: then nullptr, soon.
    std::shared_ptr<const RayBoxes> make(const LayAhead::Seen* before, const LayAhead::Seen& now, const std::function<bool()>& unread = {});

private:
    uint32_t bunchOf(uint32_t leaf) const;
    size_t under(uint32_t node, size_t atMost) const; // triangles; more than atMost: anything over it
    const Mesh& mesh_;
    const BVH& tree_;
    std::vector<std::vector<uint32_t>> bunches_; // of each page's points
};

// Every triangle under a node of the tree, `one`(id).
template <class One>
void trianglesUnder(const BVH& tree, uint32_t node, One&& one) {
    if (!tree.isInner(node)) {
        for (const uint32_t id : tree.leafTriangles(node)) one(id);
        return;
    }
    trianglesUnder(tree, tree.leftChild(node), one), trianglesUnder(tree, tree.leftChild(node) + 1, one);
}

} // namespace sf
