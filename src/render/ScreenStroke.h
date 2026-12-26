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

#include "render/GL.h"
#include "render/Ghost.h"

#include <glm/glm.hpp>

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
    bool failed() const { return failed_; }
    // Keeps the view of `drawFbo` (its depth) and `resolveFbo` (its colour), and reads the depths of `rect` (x, y, w, h). OpenGL ES reads no
    // depth buffer: there a pass writes each depth's 32 bits into a colour target, and the GPU copies that into a buffer while the app goes on.
    // False with reading(): not there yet, ask finish() (`wait`: until it is).
    bool hold(GLuint drawFbo, GLuint resolveFbo, int width, int height, const glm::ivec4& rect, std::vector<float>& depth, bool wait);
    bool finish(std::vector<float>& depth, bool wait);
    // OpenGL ES: the programs, before the first stroke needs them (a phone compiles them for seconds). One a call; nothing once they are there.
    void prepare();
    bool reading() const { return fence_ != nullptr; }
    void cancelRead();
    // `moved`: rect.w x rect.h values, bottom row first; only x0..x1, y0..y1 changed since the last call.
    void setMoved(const float* moved, int x0, int y0, int x1, int y1, float pixelsPerDepth, bool ortho);
    bool draw(GLuint target, const glm::mat4& proj, GLuint litsphere, const glm::mat3& lightRot);
    // What has moved, as a surface into another view of the scene just drawn (its framebuffer and viewport are bound): strokes the mesh does
    // not have yet. `proj`: the picture's; `turn`: from its eye space to that view's.
    bool drawTurned(const glm::mat4& proj, const glm::mat4& turn, const glm::mat4& toProj, GLuint litsphere, const glm::mat3& lightRot);

private:
    bool startRead(const glm::ivec4& rect);
    bool cannot(const char* what); // false, and for good
    void bind(GLuint prog, const glm::mat4& proj, GLuint litsphere, const glm::mat3& lightRot);
    GLuint prog_ = 0, turned_ = 0, vao_ = 0, fbo_ = 0, color_ = 0, depth_ = 0, moved_ = 0;
    int w_ = 0, h_ = 0;
    glm::ivec4 rect_{0};
    glm::ivec4 painted_{0}; // x0, y0, x1, y1 within rect_
    float f_ = 1.0f;
    bool ortho_ = false, failed_ = false, turnedFailed_ = false;
    // The read on OpenGL ES.
    GLuint bits_ = 0, bitsProg_ = 0, bitsFbo_ = 0, buffer_ = 0;
    glm::ivec2 bitsSize_{0};
    GLsync fence_ = nullptr;
    std::vector<float> check_; // SF_PICTURE_CHECK=1, desktop OpenGL: the same depths read straight
};

} // namespace sf
