// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Optimistic screen-space strokes (research, docs/design/core-200m.md §7b N1; SF_SCREEN_STROKE=1, off by default).
//
// The dabs of a stroke the solver hasn't placed yet (the same list the geometry preview draws, render/Ghost.h) are
// applied to the drawn view instead of to the geometry: after the view is resolved, one pass over the dabs' screen
// rectangles finds for each pixel the drawn surface point whose displaced position lands there (inverse warp over the
// view's depth), bends its normal by the kernels' gradients and re-shades its colour by the ratio of the Lit Sphere
// lookups at the bent and the original normal. Its cost is the brush's pixels, not the mesh. When the solver's result
// is uploaded those dabs leave the list, so the real surface takes over. Standard and Clay for now, Lit Sphere
// shading only; anything else draws the geometry preview as before.
#pragma once

#include "render/PictureSurface.h"
#include "render/GL.h"
#include "render/Ghost.h"

#include <glm/glm.hpp>

#include <array>
#include <functional>
#include <vector>

namespace sf {

class ScreenStroke {
public:
    ~ScreenStroke();
    void release();
    // True for the strokes this pass can draw (the rest keep the geometry preview).
    static bool supports(const GhostStroke& g) {
        return (g.kind == GhostKind::Standard || g.kind == GhostKind::Clay) && !g.dabs.empty();
    }
    // Applies `g` to the resolved view `resolveFbo` (single-sample colour) using the depth of `drawFbo` (the view's
    // target, any sample count), both `width` x `height`. `view`, `proj`, `viewport` as the frame drew them;
    // `lit sphere` the Lit Sphere texture, `lightRot` the shader's uLightRot. False when it couldn't (nothing drawn).
    bool apply(const GhostStroke& g, GLuint drawFbo, GLuint resolveFbo, int width, int height, const glm::mat4& view,
               const glm::mat4& proj, const glm::vec4& viewport, GLuint litsphere, const glm::mat3& lightRot);

private:
    bool ensure(int width, int height);
    GLuint prog_ = 0, vao_ = 0, fbo_ = 0, color_ = 0, depth_ = 0;
    int w_ = 0, h_ = 0;
    bool failed_ = false;
};

// A stroke whose dabs move the picture itself (core/ScreenSculpt.h; test only, SF_SCREEN_FIRST=1). hold() keeps the view
// as it was last drawn, colour and depth; draw() shows it with the surface moved toward the eye by `moved` pixels of
// depth, re-shaded by the ratio of the Lit Sphere lookups at the moved and the first normal. The mesh is not drawn.
class ScreenPicture {
public:
    void release();
    void forget();        // no picture is wanted for now: its textures, not the programs; hold() makes them anew
    size_t bytes() const; // what those hold on the card, at 4 bytes a pixel of depth
    // The same, taken before there is a picture: one texture or program each call, so no frame waits for all; true: all there, or not to be had.
    bool atHand(int width, int height, const glm::ivec2& picture, bool behind);
    bool failed() const { return failed_; }
    bool dabsFailed() const { return neverByDabs_ || surface_.failed(); } // this card can't move a picture by the dabs: for good
    // Its programs before the first press needs them, in kAheadParts pieces (each can take a long frame), the last one a tiny stroke on nothing.
    static constexpr int kAheadParts = PictureSurface::kPrograms + 2;
    static constexpr int kMaskedPart = kAheadParts; // one more, on a model with a mask: no press waits for it
    void hand();         // its programs to the driver, nothing asked back
    bool handed() const; // ... and it is done with them
    void handMasked() { surface_.handMasked(); }
    bool maskedHanded() const { return surface_.maskedHanded(); }
    void ahead(int part, const PictureSurface::Look& look);
    // Keeps the view of `drawFbo` (its depth) and `resolveFbo` (its colour), and reads the depths of `rect` (x, y, w, h).
    // `facts`, if any, draws the Part under the brush into the bound target (the mesh shader's FACTS); the depths are its own then.
    // `takes`: how much of a dab each pixel takes, 255 all, 0 masked; laid out as `depth`, empty without `facts`.
    bool hold(GLuint drawFbo, GLuint resolveFbo, int width, int height, const glm::ivec4& rect, std::vector<float>& depth, const std::function<bool()>& facts = {},
              std::vector<uint8_t>* takes = nullptr);
    // hold() in two: take() is the card's work alone, and the depths come by themselves: ask() sends for them, read() has them (false: not there yet, unless
    // it is to wait). Nothing but holdBehind() may come between.
    bool take(GLuint drawFbo, GLuint resolveFbo, int width, int height, const glm::ivec4& rect, const std::function<bool()>& facts);
    void ask();
    bool read(std::vector<float>& depth, bool wait);
    std::array<std::vector<uint8_t>, 5> all() const; // for the check: colour, facts, tint, what is behind and its depth
    // After hold(), where other Parts are in the view: the active Part's depth, drawn alone into `drawFbo`, is what moves from now on, and `depth` is its. What
    // hold() kept stays in front where it is nearer.
    bool holdAlone(GLuint drawFbo, std::vector<float>& depth);
    // The same for the card, whose hold() came with `facts`: the view without the active Part, just drawn into `drawFbo` and resolved into `resolveFbo`,
    // its colour and its depth. The surface goes behind it where it is farther.
    bool holdBehind(GLuint drawFbo, GLuint resolveFbo);
    bool hasFacts() const { return hasFacts_; }
    bool hasBehind() const { return hasBehind_; }
    // `moved`: rect.w x rect.h values, bottom row first; only x0..x1, y0..y1 changed since the last call.
    void setMoved(const float* moved, int x0, int y0, int x1, int y1, float pixelsPerDepth, bool ortho);
    // False too: a material that only the card's picture has (byDabs), or that needs what the pixels are and they aren't known.
    bool draw(GLuint target, const glm::mat4& proj, const PictureSurface::Look& look, bool unlit);
    bool knowsPixels() const { return hasFacts_; }
    // From here on the card moves the picture by the strokes' dabs (surface()), not by setMoved(). After hold(); false: this card can't.
    // `view`, `proj`: a pair, from the mesh's own space, `view` without a scale. `weights`: part of the mesh is masked.
    bool byDabs(const glm::mat4& view, const glm::mat4& proj, bool weights);
    // The card's share of that before the press, a piece each call (PictureSurface::beginAhead); true: nothing left.
    bool byDabsAhead(const glm::mat4& view, const glm::mat4& proj, bool weights, int side);
    PictureSurface& surface() { return surface_; }

private:
    void bind(GLuint prog, const glm::mat4& proj, GLuint litsphere, const glm::mat3& lightRot);
    void nothingMoved(); // moved_ for this picture, unless it is there: only setMoved() and its drawing need it
    glm::ivec2 movedFor_{0};
    bool movedReady_ = false;
    GLuint prog_ = 0, vao_ = 0, fbo_ = 0, color_ = 0, depth_ = 0, moved_ = 0;
    bool drawFacts(const std::function<bool()>& draw);
    void drawnOver();
    PictureSurface::Held heldFor(const glm::mat4& view, const glm::mat4& proj, bool weights) const;
    bool makeProgram();
    ProgramMaking making_;
    bool makeOwn(int width, int height); // each: true, its framebuffer bound, or incomplete
    bool makeFacts();
    bool makeBehind();
    GLuint factsFbo_ = 0, facts_ = 0, tint_ = 0; // what each pixel of the held picture is
    int factsW_ = 0, factsH_ = 0;
    bool hasFacts_ = false;
    GLuint aloneFbo_ = 0, alone_ = 0;
    int aloneW_ = 0, aloneH_ = 0;
    bool byItself_ = false; // alone_ is this picture's
    GLuint behindFbo_ = 0, behind_ = 0, behindDepth_ = 0; // the view without the active Part
    int behindW_ = 0, behindH_ = 0;
    bool hasBehind_ = false; // ... is this picture's
    int w_ = 0, h_ = 0;
    glm::ivec4 rect_{0};
    glm::ivec4 painted_{0}; // x0, y0, x1, y1 within rect_
    float f_ = 1.0f;
    bool ortho_ = false, failed_ = false, byDabs_ = false;
    GLuint asked_ = 0; // the depths on their way
    size_t askedBytes_ = 0;
    GLsync there_ = nullptr;
    PictureSurface surface_;
    bool neverByDabs_ = false; // (tests)
};

} // namespace sf
