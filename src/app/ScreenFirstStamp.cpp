// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Drag Stamp and Slide Stamp on the picture (ScreenFirst.cpp): each move of the pen takes the stamp back and lays it anew, on the picture only; the
// mesh gets the last one when the pen lifts. What dragRectTo and dragDotTo do on the mesh.
#include "app/App.h"

#include <algorithm>

namespace sf {

// The pen moved: only its newest place counts. It waits in the queue for the picture, as any dab.
void App::screenFirstStampTo(float x, float y) {
    dabQueue_.clear();
    queueDab({x, y, stampPressure_.hold(strokePressure())}); // (not the lift's falling pressure, #146)
    stampQueued_ = true;
    if (!interactiveStrokes_) drainStrokeDabs(0.0);
}

void App::screenFirstStampDab(float x, float y, float pressure) {
    picture_->pic.takeBack();
    const bool sized = strokeType_ == StrokeType::DragRect;
    const float drag = glm::distance(glm::vec2(x, y), dragAnchor_);
    if (sized && drag < 2.0f) return;
    if (!sized) { // (the rotate key held: it turns where it is)
        const bool rotating = slideRotateHeld();
        const glm::vec2 at = slideTurn_.position(rotating, glm::vec2(x, y));
        slideTurn_.turn(rotating, glm::vec2(x, y));
        x = at.x, y = at.y;
    }
    screenFirstStampAt(x, y, pressure);
}

void App::screenFirstStampAt(float x, float y, float pressure) {
    const CanvasRect c = canvasRect();
    const float scale = c.h > 0.0f ? picture_->pic.height() / c.h : 1.0f;
    const bool sized = strokeType_ == StrokeType::DragRect;
    const glm::vec2 at = sized ? dragAnchor_ : glm::vec2(x, y);
    ScreenSculpt::Dab d;
    d.x = (at.x - c.x) * scale;
    d.y = (c.h - (at.y - c.y)) * scale;
    if (!picture_->pic.shows(d.x, d.y)) return; // (off the model: no stamp, as on the mesh)
    d.radius = scale * (sized ? glm::distance(glm::vec2(x, y), dragAnchor_) : radiusPx_ * (pressureSizeOn() ? std::max(pressure, 0.05f) : 1.0f));
    d.strength = strokeIntensity() * (pressureStrengthOn() ? pressure : 1.0f);
    d.focal = focalShift_;
    d.brush = strokeBrush_;
    d.invert = strokeInvert_;
    const Uint64 t0 = SDL_GetTicksNS();
    if (!picture_->pic.dab(d)) return;
    picture_->dabMs += double(SDL_GetTicksNS() - t0) * 1e-6;
    stampCursor_ = lastDabScreen_ = glm::vec2(x, y);
    stampPlaced_ = true;
}

// The next stroke's press while the picture stands (screenFirstPressNow): what beginStroke sets for a stamp. False: another stroke type.
bool App::screenFirstStampPress(float x, float y) {
    if (strokeType_ != StrokeType::DragRect && strokeType_ != StrokeType::DragDot) return false;
    stampPressure_.reset();
    stampPlaced_ = firstDabPending_ = false;
    slideTurn_.reset();
    slideKeysAtStart_ = inputMods();
    dragAnchor_ = glm::vec2(x, y);
    if (strokeType_ == StrokeType::DragDot) screenFirstStampTo(x, y); // (a Drag Stamp appears once the drag gives it a size)
    return true;
}

// The pen lifted off the model, or back at the middle of a Drag Stamp: the last stamp there was, as on the mesh.
void App::screenFirstStampLast() {
    if (std::exchange(stampPlaced_, false) && picture_->pic.dabs() == 0) screenFirstStampAt(stampCursor_.x, stampCursor_.y, stampPressure_.hold(0.0f));
    stampPlaced_ = stampQueued_ = false;
}

} // namespace sf
