// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Covered faces of another shell (skin under a strap), for a stroke laid from the picture: what the brush on the mesh drops dab by dab
// (Sculpt.cpp dropCoveredFront), found once per stroke. The view stands still during such a stroke.
#pragma once

#include "core/BVH.h"
#include "core/ScreenSculpt.h"
#include "core/ScreenSculptWeights.h"
#include "core/ShownPoint.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <span>
#include <vector>

namespace sf {

struct Shells; // core/Sculpt.h

// The test for ONE point: it faces the eye and another shell of the model lies between it and the eye. The same object answers for
// ScreenSculpt::ground() at the press and for the list at lay(), so a dab's plane and its moves leave out the same points.
// `depth` and `v` are those of pic.begin(): a point that is not behind what they show there and a pixel round about casts no ray. `shells`: the mesh's, shared and never copied (Sculptor::pressShells).
// `brush`: its radius in the mesh's units. The mesh and `bvh` must stand still while it is asked (any thread). One eye: a mirrored copy of the stroke asks with its own.
// ONE RAY A PIXEL, at the lay only (layBegins, atLay, rest): what lies in front at a pixel (its shell and depth) is asked once and kept. Another shell there, nearer
// than the point, and the same shell all around the pixel with no step in depth: likely covered. rest() makes sure in the tree, at the point's very spot on the picture:
// another shell lies there (a torn one has gaps narrower than a pixel), and no skin of the point's OWN shell in between, whatever its size and whichever way it faces:
// its ray would meet that first, and a fold stays free. Anything else: the point's own ray. At the press and under the pen points hardly share a pixel, so each asks its own ray. `pixels` false: never the pixels (to measure against).
// On a Micro level point and ray are where the heights stand, and no pixel is asked.
class CoveredShells {
public:
    CoveredShells(const Mesh& mesh, const BVH& bvh, const ScreenSculpt::View& v, std::shared_ptr<const std::vector<float>> depth,
                  std::shared_ptr<const Shells> shells, float brush, bool pixels = true);
    // The same test on the mesh as it has become, with `depth` null: no picture to ask first, every facing point casts its ray.
    CoveredShells(const CoveredShells& of, std::shared_ptr<const std::vector<float>> depth);
    // The same shells from another view, before the mesh may be asked: `brush` as above, and no picture.
    CoveredShells(const CoveredShells& of, const ScreenSculpt::View& v, float brush);
    bool operator()(uint32_t point) const;
    // A lay's asking, on an object that lay alone asks (never one a press or the next stroke shares): layBegins(), then atLay() of each point from any thread, then
    // rest() once. Nothing is kept from a lay before: what a pixel's ray met is only good until the mesh moves. atLay() says false of a point a pixel covers, too, and
    // keeps it: rest() lists those of them that are covered. Together they answer as the test above does.
    void layBegins() const;
    bool atLay(uint32_t point) const;
    std::vector<uint32_t> rest(const std::function<bool()>& stopped = {}) const; // (stopped: an empty list)
    const Shells& shells() const { return *shells_; } // (fixed while a stroke waits: numbers of points, no places)
    const ScreenSculpt::View& view() const { return v_; }
    float lift() const { return lift_; }
    size_t freed() const { return counted(Freed); } // covered at the pixel, but not where they are, or under skin of their own: free
    const std::shared_ptr<const std::vector<float>>& depth() const { return depth_; }
    size_t found() const { return counted(Found); } // covered, of all asked so far
    std::string counts() const; // shells, and of the points asked so far: facing away, not behind the picture, own rays cast, covered; pixels asked; own rays for skin of their own in between, or no cover at their spot

private:
    struct Front {
        uint32_t shell; // ~0u: nothing there
        float z;        // along the view's axis
    };
    Front front(int px, int py) const;                         // what the pixel's ray meets first, kept
    bool rayCovers(uint32_t point, const glm::vec3& x, const glm::vec3& toward, float away) const; // (`away`: of the eye)
    bool coveredAtPixel(float px, float py, float z, uint32_t own) const;
    bool openInPicture(float px, float py, float z) const;     // the picture shows nothing in front of a point there, round about neither
    bool ask(uint32_t point, bool pixels) const;
    bool coveredByRay(uint32_t point) const;
    struct Told { // a point a pixel covers: where on the picture, how deep
        uint32_t point;
        float x, y, z;
    };
    struct Kept;
    void overTile(std::span<const Told> tile, std::span<uint8_t> over) const; // `over`: which shells lie over each point at its spot, its own, another one
    const Mesh& mesh_;
    const Shown shownAt_;
    const BVH& bvh_;
    ScreenSculpt::View v_;
    std::shared_ptr<const std::vector<float>> depth_;
    std::shared_ptr<const Shells> shells_;
    // Each thread counts in a place of its own: at millions of points ten threads adding to one number took longer than two.
    enum Count { Asked, Away, Open, Rays, Found, Pixels, Skin, Freed, Counts };
    struct Tally {
        std::atomic<size_t> of[Counts]{};
        char apart[256 - Counts * sizeof(std::atomic<size_t>)]; // (no two threads' on one cache line, 128 bytes at most)
    };
    void count(Count c) const;
    size_t counted(Count c) const;
    mutable std::array<Tally, 64> tallies_;
    mutable std::shared_ptr<Kept> kept_; // what atLay() keeps for rest()
    mutable std::shared_ptr<std::atomic<uint64_t>> store_; // one a pixel, 0: not asked yet; null: not the lay yet, or no store
    bool pixelsWanted_ = true;
    glm::mat4 back_{1.0f};
    glm::vec3 eye_{0.0f}, axis_{0.0f, 0.0f, 1.0f};
    float lift_ = 0.0f;
    bool ortho_ = false, ok_ = false;
};

// The radius in the mesh's units of a brush of `pixels` at pixel (x, y) of the picture (y up), from the surface it shows there, or where it
// shows none there, from the nearest thing shown.
float brushInMesh(const ScreenSculpt::View& v, std::span<const float> depth, float x, float y, float pixels);

// The view as a stroke's mirror image has it, for CoveredShells of its own (`depth` null: no picture shows what that eye sees).
ScreenSculpt::View viewOfImage(ScreenSculpt::View v, const SymCopy& copy);

// What a stroke asks on the pen's side, and on its mirror image's (`copy` null: no image, and `image` null).
struct CoveredSides {
    std::shared_ptr<const CoveredShells> own, image;
};
// Without an image: `depth` first, then rays. With one both sides ask by rays alone: no picture shows what the image's eye sees, and what the pen's might
// say of a few points beside an outline (something thinner than a pixel) would be asked on one side only. One such point on one side, and every dab over it has a plane of its own on each: from the
// second stroke on the model's sides grew unlike.
CoveredSides coveredSides(const Mesh& mesh, const BVH& bvh, const ScreenSculpt::View& v, std::shared_ptr<const std::vector<float>> depth, std::shared_ptr<const Shells> shells, float brush,
                          const SymCopy* copy);

// Takes into `weights`, as "not there", every point in the stroke's reach that `covered` says so of, held (masked) ones too. -> how many.
// `image`: in reach of the stroke's mirror image instead, for Scratch::imageWeights (a list of its own, begun with the same mask).
size_t dropCoveredShells(const Mesh& mesh, const ScreenSculpt& pic, const CoveredShells& covered, PictureWeights& weights, const SymCopy* image = nullptr,
                         const std::function<bool()>& stopped = {}); // `stopped`: as ScreenSculpt::Scratch::stopped; the rest isn't asked then

} // namespace sf
