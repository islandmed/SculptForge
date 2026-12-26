// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Strokes on the picture (core/ScreenSculpt.h), test only: SF_SCREEN_FIRST=1, off otherwise. On a heavy mesh a Standard or
// Clay stroke moves the picture under the pen, and is laid on the mesh once, when the pen lifts, through the stroke's
// normal undo record. Strokes it doesn't take are drawn as always; the log says why.
#include "app/App.h"

#include "core/Image.h"
#include "render/GL.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>

namespace sf {

namespace {

double msSince(Uint64 t0) { return double(SDL_GetTicksNS() - t0) * 1e-6; }

} // namespace

bool App::screenFirstOn() {
    static const bool on = [] {
        const char* v = std::getenv("SF_SCREEN_FIRST");
        return v && *v == '1';
    }();
    return on;
}

const char* App::screenFirstRefusal() {
    static const size_t least = [] { // (SF_SCREEN_FIRST_VERTICES: tests with a small mesh)
        const char* v = std::getenv("SF_SCREEN_FIRST_VERTICES");
        return v && *v ? size_t(std::max(1LL, std::atoll(v))) : size_t(2'000'000);
    }();
    const Mesh& mesh = doc_.mesh;
    if (!strokeSculpt_ || strokePaint_ || strokeMask_ || strokeFaceGroup_) return "it paints or masks";
    if (strokeRecipe() || (strokeBrush_ != BrushType::Standard && strokeBrush_ != BrushType::Clay)) return "the brush";
    if (strokeType_ != StrokeType::Dots && strokeType_ != StrokeType::LazyMouse) return "the stroke type";
    if (!doc_.brushAlpha.empty() || (alphaPool_ && !alphaPool_->empty()) || rollStroke_ || doc_.stencil.active()) return "an alpha or a stencil";
    if (!accumulate_ || autoMask_.any() || uiPrefs_.connectedOnly || uiPrefs_.viewFalloff || uiPrefs_.contactFacing || uiPrefs_.visibleOnly) return "a brush option";
    if (Sculptor::copies(symmetry_).size() != 1) return "symmetry";
    if (mesh.vertexCount() < least) return "the mesh is light";
    if (mesh.micro || mesh.multires || mesh.hasMask() || mesh.hasHidden() || !mesh.layers.empty() || doc_.sculptor.dyntopo.enabled) return "levels, layers, a mask, hidden faces or Dynamic";
    if (doc_.sculptor.partBlend || doc_.partCount() != 1) return "more than one Part";
    if (doc_.activePartInfo().transform != glm::mat4(1.0f) || &displayedMesh() != &doc_.mesh) return "the Part is placed or previewed";
    if (uiPrefs_.splitView || uiPrefs_.viewResolution != 100 || renderSettings_.litsphere < 0 || renderSettings_.pbr() || renderSettings_.unlit) return "the view";
    return nullptr;
}

void App::screenFirstBegin() {
    screenFirst_ = ScreenFirst::Off;
    renderer_.dropPicture();
    if (!screenFirstOn()) return;
    if (const char* why = screenFirstRefusal()) {
        SDL_Log("picture stroke: not this one (%s)", why);
        return;
    }
    screenFirst_ = ScreenFirst::Waiting;
    screenFirstWaits_ = 0;
}

bool App::screenFirstReady(bool last) {
    if (screenFirst_ != ScreenFirst::Waiting) return true;
    // The picture must show the mesh as it is now, from here: else the next frame's.
    const Uint64 t0 = SDL_GetTicksNS();
    ScreenSculpt::View v;
    const bool fresh = !doc_.mesh.topologyDirty && doc_.mesh.dirtyBegin >= doc_.mesh.dirtyEnd && !perf_.proxyNow;
    if (fresh && renderer_.holdPicture(partCamera(), screenDepth_, v.width, v.height, v.view, v.proj)) {
        const double read = msSince(t0);
        if (screenSculpt_.begin(v, screenDepth_, radiusPx_ * float(v.height) / std::max(canvasRect().h, 1.0f))) {
            screenFirst_ = ScreenFirst::Painting;
            screenFirstCamera_ = partCamera();
            if (const char* to = std::getenv("SF_PICTURE_SHOTS"); to && *to) screenFirstShot(to, 0);
            SDL_Log("picture stroke: %d x %d picture read in %.1f ms, ready in %.1f ms", v.width, v.height, read, msSince(t0));
            return true;
        }
    }
    if (!last && ++screenFirstWaits_ < 5) return false;
    SDL_Log("picture stroke: no picture to paint on, the mesh takes this stroke");
    renderer_.dropPicture();
    screenFirst_ = ScreenFirst::Off;
    return true;
}

bool App::screenFirstDab(float x, float y, float pressure) {
    const DabSettings st = dabSettings();
    if (pressure < 0.0f) pressure = strokePressure();
    pressure = st.pressureCurve.apply(pressure);
    const CanvasRect c = canvasRect();
    const float scale = c.h > 0.0f ? renderer_.pictureHeight() / c.h : 1.0f; // (the window's points to pixels)
    ScreenSculpt::Dab d;
    d.x = (x - c.x) * scale;
    d.y = (c.h - (y - c.y)) * scale;
    d.radius = st.radiusPx * scale * (st.pressureSize ? std::max(pressure, 0.05f) : 1.0f);
    d.strength = st.strength * (st.pressureStrength ? pressure : 1.0f);
    d.focal = st.focal;
    d.clay = st.brush == BrushType::Clay;
    d.invert = st.invert;
    // Dabs lie closer here than on the mesh: each does the part of a whole dab that its way is of the usual spacing.
    if (screenSculpt_.dabs() > 0)
        if (const float way = glm::distance(glm::vec2(x, y), lastDabScreen_); way > 0.01f) d.share = std::clamp(way / dabSpacingPx(st.radiusPx, 0.15f), 0.02f, 1.0f);
    lastDabScreen_ = glm::vec2(x, y);
    const Uint64 t0 = SDL_GetTicksNS();
    const bool hit = screenSculpt_.dab(d);
    screenFirstDabMs_ += msSince(t0);
    return hit;
}

void App::screenFirstShow() {
    if (screenFirst_ != ScreenFirst::Painting) return;
    const ScreenSculpt::Rect r = screenSculpt_.takeChanged();
    renderer_.setPictureMoved(screenSculpt_.moved().data(), r.x0, r.y0, r.x1, r.y1, screenSculpt_.pixelsPerDepth(), screenSculpt_.orthographic());
}

void App::screenFirstShot(const char* prefix, int which) { // 0 before, 1 as the pen left it, 2 the mesh, 3 turned
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window_, &w, &h);
    if (which < 2) drawSceneViews(w, h, perf_.samplesUsed);
    const Renderer::Viewport v = canvasViewport(w, h);
    Image img;
    img.width = v.w > 0 ? v.w : w;
    img.height = v.h > 0 ? v.h : h;
    img.rgba.resize(size_t(img.width) * size_t(img.height) * 4);
    gl::ReadPixels(v.w > 0 ? v.x : 0, v.w > 0 ? v.y : 0, img.width, img.height, GL_RGBA, GL_UNSIGNED_BYTE, img.rgba.data());
    const std::ptrdiff_t row = std::ptrdiff_t(img.width) * 4;
    for (int y = 0; y < img.height / 2; ++y) std::swap_ranges(img.rgba.begin() + y * row, img.rgba.begin() + (y + 1) * row, img.rgba.begin() + (img.height - 1 - y) * row);
    static int n = -1;
    static const char* const kNames[] = {"-before.png", "-picture.png", "-mesh.png", "-turned.png"};
    if (which == 0) ++n;
    std::string error;
    img.savePng(std::string(prefix) + "-" + std::to_string(n) + kNames[which], error);
}

void App::screenFirstRelease() {
    drainStrokeDabs(0.0);
    if (screenFirst_ != ScreenFirst::Painting) return;
    screenFirstShow();
    if (const char* to = std::getenv("SF_PICTURE_SHOTS"); to && *to) { // the picture as the pen left it, beside the mesh's next frame
        screenFirstShot(to, 1);
        screenFirstShots_ = 1;
    }
    screenFirstLift_ = SDL_GetTicksNS();
    screenFirst_ = ScreenFirst::Laying;
}

void App::screenFirstLay() {
    if (screenFirst_ != ScreenFirst::Painting && screenFirst_ != ScreenFirst::Laying) return;
    const Uint64 t0 = SDL_GetTicksNS();
    std::vector<uint32_t> points;
    std::vector<glm::vec3> moves;
    screenSculpt_.lay(doc_.mesh, points, moves);
    const double laid = msSince(t0);
    doc_.sculptor.moveVertices(doc_.mesh, doc_.bvh, points, moves);
    SDL_Log("picture stroke: %zu dabs (%.2f ms each) on %zu points in %.1f ms: laid %.1f (%s), moved with normals and tree %.1f", screenSculpt_.dabs(),
            screenSculpt_.dabs() ? screenFirstDabMs_ / double(screenSculpt_.dabs()) : 0.0, points.size(), msSince(t0), laid, screenSculpt_.layLog().c_str(), msSince(t0) - laid);
    screenFirst_ = ScreenFirst::Laid;
}

void App::screenFirstEnd() {
    if (screenFirst_ == ScreenFirst::Off) return;
    screenFirstLay();
    if (screenFirstLift_) SDL_Log("picture stroke: on the mesh and with the renderer %.1f ms after the lift", msSince(screenFirstLift_));
    screenFirstLift_ = 0;
    screenSculpt_.clear();
    screenFirstDabMs_ = 0.0;
    screenFirst_ = ScreenFirst::Off;
    renderer_.dropPicture();
}

} // namespace sf
