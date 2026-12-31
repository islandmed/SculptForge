// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where a line of sight meets the mesh as a stroke's dabs so far leave it, while the mesh itself stays as it was: the pen's place for a stroke worked out on
// the picture (ScreenSculpt), the number the brush on the mesh would get, with no pixel in it. The points go through the dabs as lay() takes them.
#pragma once

#include "core/BVH.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptRayBoxes.h"

#include <functional>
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
    void begin(const Mesh& start, const BVH& tree, const ScreenSculpt::Weight& weight = {}, const ScreenSculpt::Weight& atReach = {},
               const ScreenSculpt::Weight& imageWeight = {}, const ScreenSculpt::Weight& imageAtReach = {}); // (the last two as Press has them: the mirror image's, by its own eye)
    // Each whole dab once, in the order laid; an image's dab is an add of its own right after. A dab that is only shown is not added.
    void add(const ScreenSculpt::OnMesh& dab);
    // The stroke has a mirror image (ScreenSculpt::mirror): every dab added moves a point by what it does there and by what it does, in `copy`, at the point's
    // image, both from the same place, as lay() does. Before the first dab is added, or any time with the same one.
    void mirror(const SymCopy& copy);
    // What has been laid beside the mesh of the dabs added so far (LayAhead, with a RayBoxesMaker beside it): the points and boxes start from there
    // and go through the dabs after it alone
    // (the boxes made beside it may be older than its points: they go through the dabs after their own). Any time between two questions; nothing changes but the time. nullptr: from the mesh as before.
    void laid(std::shared_ptr<const LayAhead::Seen> seen);
    // The first of the mesh from `from` along `way` (length 1, the mesh's space) as the added dabs leave it, as BVH::raycast has it (hidden triangles skipped;
    // `frontOnly`: those that look away too). False: none. No dab added yet: BVH::raycast itself.
    // On a Micro level: the heights themselves, on the base as the dabs leave it, before the first dab too (surfaceRaycast finds nothing where the line misses the bare base).
    bool cast(const glm::vec3& from, const glm::vec3& way, RayHit& hit, bool frontOnly = false);
    // Point v as the added dabs leave it, moved as lay() moves it (to the bit), its normal from its triangles as they are then: for a plane's sample asked as
    // the brush comes near.
    struct At {
        glm::vec3 x{0.0f}, normal{0.0f, 0.0f, 1.0f};
        float note = 0.0f;
        float weight = 1.0f;    // below 0: not there
        glm::vec3 lean{0.0f};   // how fast the weights grow there
        float otherWeight = 1.0f; // the same two for what the dabs' images do to it
        glm::vec3 otherLean{0.0f};
    };
    const At& at(uint32_t v); // good until end()
    const glm::vec3& place(uint32_t v); // its x alone: for a point that may prove too far away, whose normal nobody needs
    // These are asked next (each number once in the list): what holds them back and where they are, and the normals of those that are then within `radius` of
    // `centre`, on all threads; place() and at() then find it. The weights are read from several threads at once, each for a point of its own. Nothing depends
    // on how many threads there are, nor on asking at all.
    void ask(std::span<const uint32_t> points, const glm::vec3& centre, float radius);
    void normals(std::span<const uint32_t> points, glm::vec3* out); // of these (each number once), as at() has them: for points somebody else moves along
    // A point that is now within `radius` of `centre` started no farther than radius + moved() from it. (Tight where the dabs move little; within()'s boxes
    // are where they move much. A point must pass both.)
    float moved(const glm::vec3& centre, float radius, size_t since = 0) const; // (by the dabs from number `since` on)
    size_t dabsLaid() const;
    // Every point that may now lie within `radius` of `centre`: the corners under each node whose box, as the added dabs leave it, meets that ball. Some
    // farther off come along. Only those `keep` takes, asked once of each and listed once, in no order. A node of `few` points is not opened (0: down to the leaves)
    // where the ball holds kManyInBall points or more. `known`: a node whose points all started nearer than that is left out, and its box isn't brought through
    // the dabs for it; whoever asks for that box next does so itself (box()).
    void within(const glm::vec3& centre, float radius, const std::function<bool(uint32_t)>& keep, std::vector<uint32_t>& points, size_t few = kUnopened, float known = 0.0f);
    static constexpr size_t kUnopened = 256; // measured at 28 million points, 128 to 512: the shortest walk with twelve threads and with four
    static constexpr float kManyInBall = 1000.0f; // (four of the largest closed nodes)
    struct Walked { // tests: the work of within() and cast() since begin(), whatever the computer
        size_t nodes = 0, widened = 0; // nodes within() met; boxes brought through one dab
        size_t entered = 0, corners = 0, moved = 0; // cast(): leaves looked at, their corners brought up, each through how many dabs in all
    };
    Walked walked() const;
    // (tests) How often a corner, moved by the added dabs, lies outside its node's box or one above it, each box as the dabs alone widened it. Call it
    // before any cast(), which takes boxes from the corners.
    size_t outside();
    const std::vector<ScreenSculpt::OnMesh>& dabs() const; // (tests) those added, after begin()
    glm::uvec3 work() const;                              // (tests) tree nodes it has a box for; on a Micro level leaves opened, points taken through a dab
    // On a Micro level a line meets the heights, and normals() has the base's as the dabs leave them; place(), at() and within() are for a plain mesh.
    size_t bytes() const; // what it holds, about: some hundred bytes for each point met, four for each of the mesh's
    bool ready() const; // between begin() and end()
    void end();

private:
    struct State;
    std::unique_ptr<State> s_;
};

} // namespace sf
