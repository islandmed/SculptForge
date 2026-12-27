// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where a line of sight meets the mesh as a stroke's dabs so far leave it, while the mesh itself stays as it was: the pen's place for a stroke worked out on
// the picture (ScreenSculpt), the number the brush on the mesh would get, with no pixel in it. The points go through the dabs as lay() takes them.
#pragma once

#include "core/BVH.h"
#include "core/ScreenSculpt.h"

#include <memory>
#include <span>

namespace sf {

class MeshRay {
public:
    MeshRay();
    ~MeshRay();
    // `start`: the mesh as it is before the stroke, `tree` its own; both borrowed and left alone until end(). `weight`: of a point by its number, as ground()
    // gets it; empty: 1. One thread uses one MeshRay.
    // `atReach` (ScreenSculpt::Press): below 0, the point isn't there for the stroke. Either is asked once a point, when a dab first matters to it; the
    // neighbours only for `weight`.
    void begin(const Mesh& start, const BVH& tree, const ScreenSculpt::Weight& weight = {}, const ScreenSculpt::Weight& atReach = {});
    // Each whole dab once, in the order laid; an image's dab is an add of its own right after. A dab that is only shown is not added.
    void add(const ScreenSculpt::OnMesh& dab);
    // The first of the mesh from `from` along `way` (length 1, the mesh's space) as the added dabs leave it, as BVH::raycast has it (hidden triangles skipped;
    // `frontOnly`: those that look away too). False: none. No dab added yet: BVH::raycast itself.
    // On a Micro level: the heights themselves, on the base as the dabs leave it, before the first dab too (surfaceRaycast finds nothing where the line misses the bare base).
    bool cast(const glm::vec3& from, const glm::vec3& way, RayHit& hit, bool frontOnly = false);
    // Point v as the added dabs leave it, moved as ground() moves its own (to the bit, its normal too): for a plane's sample asked as the brush comes near.
    struct At {
        glm::vec3 x{0.0f}, normal{0.0f, 0.0f, 1.0f};
        float note = 0.0f;
        float weight = 1.0f;    // below 0: not there
        glm::vec3 lean{0.0f};   // how fast the weights grow there
    };
    const At& at(uint32_t v); // good until end()
    // What holds these back, asked on all threads, those not asked yet (each number once in the list): at() then finds it. The weights are read from several
    // threads at once, each for a point of its own. Nothing depends on how many threads there are.
    void ask(std::span<const uint32_t> points);
    // A point that is now within `radius` of `centre` started no farther than radius + moved() from it.
    float moved(const glm::vec3& centre, float radius) const;
    // (tests) How often a corner, moved by the added dabs, lies outside its node's box or one above it, each box as the dabs alone widened it. Call it
    // before any cast(), which takes boxes from the corners.
    size_t outside();
    const std::vector<ScreenSculpt::OnMesh>& dabs() const; // (tests) those added, after begin()
    glm::uvec3 work() const;                              // (tests) tree nodes it has a box for; on a Micro level leaves opened, points taken through a dab
    static inline bool tryKeep = true;                    // (measuring only) Clay's memory on a Micro level: today's brush has none there
    static inline int tryRings = 2;                       // (measuring only) rings round an opened leaf whose normals are made anew before each dab
    bool ready() const; // between begin() and end()
    void end();

private:
    struct State;
    std::unique_ptr<State> s_;
};

} // namespace sf
