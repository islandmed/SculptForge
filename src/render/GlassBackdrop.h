// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The blur behind the 2027 preview's glass panels. After the 3D view is on the window's frame and before the interface is drawn
// over it, the frame is brought down to a quarter of its size and blurred (a Gaussian across, then down); a panel then shows that
// texture under its tint, so the model reads through it softly instead of sharply. Costs a few small passes while a glass panel is
// on screen, nothing otherwise (capture() is only called then).
#pragma once

#include "render/GL.h"

namespace sf {

class GlassBackdrop {
public:
    ~GlassBackdrop();
    void release(); // the GL objects go here, with the context current
    // Makes the blurred texture at this size (cleared to a dark graphite until the first capture) so a panel drawn before the frame's
    // capture can point at it. False when this driver can't.
    bool prepare(int width, int height);
    // Reads the framebuffer being drawn to (the window's, or a capture target: multisampled is resolved first), `width` x `height` pixels, as drawn so far and blurs it by `radiusPx` window pixels
    // (the Gaussian's sigma). False when this driver can't (it stays off from then on: failed()).
    bool capture(int width, int height, float radiusPx);
    // The blurred frame, a quarter of the window's size, y up like the window; 0 until a capture worked. The texture keeps its name
    // when the window is resized, so a draw list built before this frame's capture still points at it.
    GLuint texture() const { return result_; }
    bool failed() const { return failed_; }

private:
    bool ensure(int width, int height);
    GLuint prog_ = 0, vao_ = 0;
    GLuint halfFbo_ = 0, half_ = 0, fullFbo_ = 0, full_ = 0; // (full: the multisampled source, resolved)
    GLuint fbo_[2] = {}, tex_[2] = {};
    GLuint result_ = 0;
    int w_ = 0, h_ = 0, fullW_ = 0, fullH_ = 0;
    GLint uSrc_ = -1, uSigma_ = -1, uStep_ = -1; // the blur's uniforms, looked up once
    bool verified_ = false;                      // a capture at this size ran without a GL error: the next ones skip glGetError
    bool failed_ = false;
};

} // namespace sf
