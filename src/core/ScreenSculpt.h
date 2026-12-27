// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stroke worked out on the picture (test only, SF_SCREEN_FIRST=1). While the pen is down the dabs move the depths of
// what the view shows, so a dab costs the brush's pixels and not the mesh; when the pen lifts, the same dabs are laid
// once on the mesh's points. The two follow one rule, so the shape on the mesh is the shape that was shown.
//
// Everything moves along its own line of sight and so stays on its pixel. Depths are kept in pixels: for a perspective
// view z = -F ln(d / d0), F the focal length in pixels, d the distance along the view's axis. One unit of z is then as
// long as one pixel is wide at any distance, and the brush is round in (x, y, z).
#pragma once

#include "core/Mesh.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <span>
#include <vector>

namespace sf {

class ScreenSculpt {
public:
    static constexpr float kBackground = -1.0e9f; // a pixel that shows no surface

    struct View {
        glm::mat4 view{1.0f}, proj{1.0f}; // from the mesh's own space
        int width = 0, height = 0;        // pixels
    };
    struct Dab {
        float x = 0.0f, y = 0.0f; // pixels, y up
        float radius = 1.0f;      // pixels
        float strength = 0.5f;    // Intensity times pressure, 0..1
        float focal = 0.0f;       // Falloff
        float share = 1.0f;       // of a whole dab, where dabs lie closer than the brush's usual spacing
        bool clay = false, invert = false;
    };
    struct Rect {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        bool empty() const { return x0 >= x1 || y0 >= y1; }
        void add(const Rect& o);
    };

    // From the view's depth buffer (width x height, bottom row first, 1 = nothing), for a brush of `radius` pixels. False:
    // nothing to paint on.
    bool begin(const View& v, std::span<const float> depth, float radius, bool clay = false);
    // The next stroke, on the picture as `before` has left it (which it may be laying on the mesh meanwhile).
    void beginOn(const ScreenSculpt& before, float radius, bool clay = false);
    bool shows(float x, float y) const; // the surface, at this pixel
    // Lays one dab: where the pen is, or, off the surface but the brush still over it, at the nearest place it shows. False: nothing there.
    bool dab(const Dab& d);
    // How far each pixel has moved toward the eye since begin(), all the strokes since then together, in pixels of depth.
    std::span<const float> moved() const { return shown_.empty() ? moved_ : shown_; }
    // Clay only (empty for Standard): how much of each pixel's depth below Clay's plane this stroke's dabs have left, 1 = untouched. What lies
    // hidden under the pixel is drawn to the plane by the same share.
    std::span<const float> kept() const { return kept_; }
    Rect takeChanged(); // the pixels moved since the last call
    float pixelsPerDepth() const { return f_; }
    bool orthographic() const { return ortho_; }
    float height() const { return float(v_.height); } // pixels
    size_t pixels() const { return z_.size(); }
    size_t dabs() const { return dabs_; }
    size_t beyond() const { return beyond_; } // lay(): points it had to hold back to what the picture moved; must be 0
    const std::string& layLog() const { return layLog_; } // what lay() spent its time on

    // The points the stroke moves and by how much; `mesh` is as it was at begin(), with the strokes before this one on it. What the picture did not show follows its
    // neighbours along the surface, so nothing tears.
    struct Scratch { // kept between strokes: as large as the mesh
        std::vector<uint32_t> slot; // per point: its place among a stroke's nodes
    };
    void lay(const Mesh& mesh, Scratch& scratch, std::vector<uint32_t>& points, std::vector<glm::vec3>& moves);
    // Finished strokes that are not on the mesh yet, one after the other, for a shader that moves the mesh's points as lay() will
    // (ScreenSculptWait.cpp). Empty: nothing to show before the mesh has it.
    struct Waiting {
        std::vector<glm::vec4> data;
        glm::mat4 view{1.0f}, proj{1.0f};
        Rect box;          // the pixels they reach
        float most = 0.0f; // the farthest any of it moves, pixels
    };
    static Waiting waiting(std::span<const ScreenSculpt* const> strokes);
    static void waitedMove(const Waiting& w, glm::vec3& at, glm::vec3& normal); // the shader's rule on the CPU
    void clear();

private:
    // What hangs together with the place under the pen: a dab over an overlap moves the sheet the pen is on, not both.
    struct Sheet {
        int n = 0;
        float from = 0.0f, inv = 0.0f;
        std::vector<glm::vec2> cells; // depth, share (0..1)
        float share(float dx, float dy, float z) const;
    };
    struct Laid {
        bool clay = false;
        float x = 0, y = 0, r = 1, at = 0, invR = 1, focal = 0;
        float push = 0;                              // Standard
        float sign = 1, base = 0, sx = 0, sy = 0, pull = 0, deepest = 0; // Clay: the plane it fills up to, how much of the gap, and of how deep a one
        std::shared_ptr<const Sheet> sheet;
        bool held = false; // an edge is near enough to hold it back
        float share = 1, ox = 0, oy = 0; // of a whole dab; from the sheet's middle to this one's
        float add(float dx, float dy, float z) const;
        float plane(float dx, float dy) const { return base + sx * dx + sy * dy; }
    };
    // How far a stroke may move each place (8 pixel cells): as far as the view's border is away. Beyond it nothing moves.
    struct Edges {
        int nx = 0, ny = 0;
        std::vector<float> most; // empty: no edges
        float at(float x, float y) const;
    };
    void findEdges(float radius);
    struct Node { // a point in the stroke's box, and how far it moves (NaN: not shown, not known yet)
        uint32_t point = 0;
        float way = 0.0f;
    };
    // The stroke's dabs for lay(): a slow pen lays many small shares of one close together, and those are taken as one. `at` lists, per
    // tile of the picture, the ones that reach it.
    struct Together {
        std::vector<Laid> dabs;
        std::vector<uint32_t> first, at;
        int nx = 0;
    };
    Together together() const;
    float wayAt(const Together& t, float x, float y, float z) const; // the dabs, one after the other, on a point at this place of the picture and this depth
    void follow(const Mesh& mesh, std::vector<uint32_t>& slot, std::vector<Node>& nodes);
    std::shared_ptr<const Sheet> sheetUnder(float x, float y, float r, float at, bool clay) const;

    View v_;
    bool ortho_ = false;
    float f_ = 1.0f, d0_ = 1.0f;
    std::vector<float> z0_, z_, moved_;
    std::vector<float> kept_;
    std::vector<float> before_, shown_; // on another stroke's picture: moved before this one, and in all
    size_t dabs_ = 0, beyond_ = 0;
    std::vector<Laid> laid_; // the stroke's dabs as the picture took them
    float widest_ = 0.0f; // the largest radius of this stroke's dabs, in pixels
    std::string layLog_;
    Rect painted_; // all the stroke moved
    Rect changed_;
    Edges edges_;
};

} // namespace sf
