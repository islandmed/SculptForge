// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The picture under the pen as a surface on the graphics card: every pixel of the held view stands for the point of the model it showed. Each
// new dab moves those points once, within its box (render/DabShader.h), so a frame costs its new dabs and not the stroke. draw() shows
// the points as a surface at their new places, coloured from the held picture. Needs float render targets: begin() is false without.
#pragma once

#include "render/ProgramMaking.h"
#include "render/GL.h"
#include "render/PictureShade.h"

#include <glm/glm.hpp>

#include <array>
#include <span>
#include <vector>

namespace sf {

class PictureSurface {
public:
    struct Held { // what the surface starts from (ScreenPicture's, kept by it)
        GLuint color = 0, depth = 0;  // the target's size, `rect` of it (x, y, w, h) is the picture
        int width = 0, height = 0;
        glm::ivec4 rect{0};
        glm::mat4 view{1.0f}, proj{1.0f}; // from the mesh's own space
        GLuint facts = 0, tint = 0; // what each pixel is (the mesh shader's FACTS), or none: the normals from the depths then, nothing masked
        GLuint behind = 0, behindDepth = 0; // the view without this surface, where other Parts are shown: it goes behind them where it is farther (with `facts`), or none
        bool weights = false;       // some of it is masked
        bool operator==(const Held&) const = default;
    };
    struct Box { // pixels of the picture, y up
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        bool empty() const { return x0 >= x1 || y0 >= y1; }
    };
    struct News { // what a frame adds
        std::span<const std::array<glm::vec4, 5>> dabs; // ScreenSculpt::packed, in order, each followed by its image if it has one
        Box boxes[2];       // the pixels whose points they can reach, and (twice) those their images can; they may overlap
        bool twice = false; // there are images
        float aside = 0.0f; // the farthest any point has gone across the picture, pixels
        std::span<const std::array<glm::vec4, 5>> showing; // none or one, with its image: the begun share of the next dab, over all the dabs; the next News replaces it
        Box over[2];        // ... and its pixels, as `boxes`
    };
    enum class Anew : uint8_t { Changed, Everything, NoWay }; // (the test: all of it each time; NoWay: wrong on purpose, as if no point left its pixel)
    Anew anew = Anew::Changed;
    float step = 5.6568542f; // core/ScreenSculptMirror.cpp: kStep times the diagonal
    void release();
    bool atHand(const glm::ivec2& view, const glm::ivec2& picture); // a program or a texture that begin(), dabs() and draw() will want, one each call; true: all there
    void forget();        // its textures alone, the programs stay: the next begin() makes them anew
    size_t bytes() const; // what those hold on the card
    bool failed() const { return failed_; }
    bool begin(const Held& held);
    // begin()'s work before the press, a piece each call, then the room for boxes of `side` pixels; true: nothing left. begin() with the same `held` does only what is
    // missing, with any other all of it. stale(): what is in those textures has changed.
    bool beginAhead(const Held& held, int side);
    void stale() { pieces_ = 0; }
    std::vector<float> begunWith() const; // (the test: every point, normal and kept point as the card has them)
    int begunPieces() const { return pieces_; } // (for the log and the tests)
    static constexpr int kPieces = 3;
    static constexpr int kPrograms = 4; // those every stroke needs
    void linkNext() { if (!failed_ && !vao_) failed_ = !nextProgram(); } // one of its programs, before the first press needs it
    void hand();         // all of them to the driver, nothing asked back
    bool handed() const; // ... and it is done with them (or they never went)
    struct Look;
    // The one for a model with a mask, apart: it takes as long to make as all the others together, and no stroke waits for it (without it draw() is as on a model without one).
    void handMasked();
    bool maskedHanded() const { return programDone(making_[kPrograms]); }
    void linkMasked(const Look& look);
    void rehearse(const Look& look, bool masked = false); // a stroke of one dab on a picture of a few pixels: drivers finish a program at its first draw. Not while a picture stands
    void stroke(); // the next stroke begins, on what the ones before have left
    void dabs(const News& news);
    struct Look { // the material the picture is shaded anew with
        PictureMaterial material;
        uint64_t contents = 0;     // gl::textureUploads(): a texture keeps its number when what is in it changes
        bool pixelColour = false;  // the colour from Held::tint (paint, a texture, face groups), else the material's
        bool pixelSurface = false; // roughness and metal from Held::facts (a texture's), else the material's
        bool operator==(const Look&) const = default;
        bool plain() const { return material.kind == PictureMaterial::Kind::LitSphere && material.lights == 0 && material.lightLevels.y == 0.0f; } // the ratio of two lookups is all there is to it
        bool needsPixels() const { return !plain() && (pixelColour || pixelSurface); }
    };
    bool draw(GLuint target, const Look& look, bool unlit = false); // `unlit`: the held colours as they are
    bool draw(GLuint target, GLuint litsphere, const glm::mat3& lightRot, bool unlit = false) { // (a Lit Sphere, no light added)
        Look look;
        look.material.litsphere = litsphere, look.material.lightRot = lightRot;
        return draw(target, look, unlit);
    }
    // For the test: what draw() drew (colour with alpha 0 where nothing is, depth), within these boxes only.
    GLuint drawn() const { return out_.fbo; }
    const Box* drawnBoxes() const { return drawn_; }
    int frames() const { return frames_; } // drawn since begin()
    int wholeFrames() const { return wholes_; } // those of them with nothing kept from the one before

private:
    struct Texture { GLuint id = 0, fbo = 0; int w = 0, h = 0, each = 0; }; // each: bytes a pixel
    bool make(Texture& t, GLenum format, int w, int h);
    bool programs();
    bool nextProgram(); // false: it doesn't link
    ProgramMaking making_[kPrograms + 1];
    void handOne(int which);
    bool makeOut(int w, int h);
    void lay(const News& news, int around);
    bool beginPiece(const Held& held);
    bool room(int w, int h, bool clay = false);
    int pieces_ = 0; // of begin(), done for held_ and not used yet
    GLuint start_ = 0, dab_ = 0, draw_ = 0, drawPulled_ = 0, copy_ = 0, vao_ = 0, moveFbo_ = 0, scratchFbo_ = 0, outDepth_ = 0;
    Texture place_, normal_, began_, toPlace_, toNormal_, toBegan_, out_; // began_: the places as this stroke began. Of the picture's size; the scratch pair as large as a box has been
    Held held_;
    Box moved_[2]; // where the surface isn't the held picture any more: the pen's side, its image's
    std::array<std::array<glm::vec4, 5>, 2> show_{};
    int shown_ = 0;
    Box drawn_[2];
    // draw() keeps what it drew: anew only what changed since, or all of it where the look did.
    Box fresh_[2], kept_[2], begun_[2]; // kept_: what was drawn_ the last time; begun_: where the begun dab showed the last time (it is gone again by the next)
    int around_ = 0;          // the farthest any point is from its pixel, and one
    bool whole_ = true, lastUnlit_ = false;
    int frames_ = 0, wholes_ = 0;
    float lastStep_ = 0.0f;
    Look last_;
    bool failed_ = false, maskedFailed_ = false;
};

} // namespace sf
