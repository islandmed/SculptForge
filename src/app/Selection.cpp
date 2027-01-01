// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Screen selections: the rectangle and lasso drags shared by visibility
// (Ctrl+Shift, see PanelFace groups.cpp) and masking (Ctrl with MaskLasso or
// MaskRect, see PanelMasking.cpp). This file tracks and draws the shape; the
// panels decide what a click or a finished drag does. The selection itself
// runs as hide_rect / hide_lasso / mask_rect / mask_lasso commands with the
// shape in normalised device coordinates and the current view.
#include "app/App.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace sf {

namespace {

constexpr float kClickSlopPx = 4.0f;    // movement that turns a click into a drag
constexpr float kLassoSpacingPx = 3.0f; // lasso points closer than this to the last one are skipped

std::string matrixString(const glm::mat4& m) {
    std::string s;
    char buf[32];
    for (int i = 0; i < 16; ++i) {
        std::snprintf(buf, sizeof buf, "%s%.9g", i ? " " : "", double(m[i / 4][i % 4]));
        s += buf;
    }
    return s;
}

} // namespace

// Fills a polygon with the even-odd rule, the inside test the selection uses, one pixel row at a
// time (ImGui's concave fill expects a simple polygon; a hand-drawn lasso often crosses itself).
void App::fillEvenOdd(ImDrawList* dl, const std::vector<ImVec2>& poly, ImU32 color) {
    if (poly.size() < 3) return;
    float top = poly[0].y, bottom = poly[0].y;
    for (const ImVec2& p : poly) {
        top = std::fmin(top, p.y);
        bottom = std::fmax(bottom, p.y);
    }
    std::vector<float> xs;
    for (float y = std::floor(top) + 0.5f; y < bottom; y += 1.0f) {
        xs.clear();
        for (size_t i = 0; i < poly.size(); ++i) {
            const ImVec2 a = poly[i], b = poly[(i + 1) % poly.size()];
            if ((a.y > y) != (b.y > y)) xs.push_back(a.x + (y - a.y) / (b.y - a.y) * (b.x - a.x));
        }
        std::sort(xs.begin(), xs.end());
        for (size_t i = 0; i + 1 < xs.size(); i += 2)
            dl->AddRectFilled(ImVec2(xs[i], y - 0.5f), ImVec2(xs[i + 1], y + 0.5f), color);
    }
}

void App::drawCircleShape(ImDrawList* dl, const DragEllipse& e, ImU32 fill, ImU32 line, float width) const {
    if (!e.valid()) return;
    std::vector<ImVec2> rim;
    for (const glm::vec2& p : ellipsePolygon(e, 96)) rim.push_back(ImVec2(p.x, p.y));
    if ((fill >> IM_COL32_A_SHIFT) != 0) dl->AddConvexPolyFilled(rim.data(), int(rim.size()), fill);
    dl->AddPolyline(rim.data(), int(rim.size()), line, ImDrawFlags_Closed, width);
    const float arm = 4.0f * uiScale_; // the centre, so a drag from the centre shows where it is
    dl->AddLine(ImVec2(e.centre.x - arm, e.centre.y), ImVec2(e.centre.x + arm, e.centre.y), line, 1.0f);
    dl->AddLine(ImVec2(e.centre.x, e.centre.y - arm), ImVec2(e.centre.x, e.centre.y + arm), line, 1.0f);
}

void App::beginSelection(float x, float y, SelectTarget target, SelectShape shape) {
    boxPress_.reset(); // (cutPress sets its own after this)
    selectTarget_ = target;
    selectShape_ = shape;
    selectPath_.assign(1, ImVec2(x, y));
    selectMoved_ = false;
    selectSpace_ = false;
    selectLast_ = ImVec2(x, y);
    selectCorner_ = circleFromCorner_ != (shape == SelectShape::CutCircle && (inputMods() & SDL_KMOD_ALT) != 0);
    selectShiftAtPress_ = (inputMods() & SDL_KMOD_SHIFT) != 0;
    drag_ = Drag::Select;
}

DragEllipse App::selectEllipse() const {
    const bool shiftChanged = ((inputMods() & SDL_KMOD_SHIFT) != 0) != selectShiftAtPress_;
    const ImVec2 press = selectPath_.front();
    return dragEllipse({press.x, press.y}, {mouseX_, mouseY_}, selectCorner_, circleRound_ != shiftChanged);
}

void App::selectionMove(float x, float y) {
    const ImVec2 start = selectPath_.front();
    const float dx = x - selectLast_.x, dy = y - selectLast_.y;
    selectLast_ = ImVec2(x, y);
    if (!selectMoved_ && std::abs(x - start.x) < kClickSlopPx && std::abs(y - start.y) < kClickSlopPx) return;
    if (selectMoved_ && selectSpace_) { // Space (#214): the cursor is the shape's moving end, so the rest slides with it
        for (ImVec2& p : selectPath_) {
            p.x += dx;
            p.y += dy;
        }
        return;
    }
    selectMoved_ = true;
    if (selectShape_ != SelectShape::Lasso && selectShape_ != SelectShape::CutLasso) return; // a rectangle or line only needs the cursor
    const ImVec2 last = selectPath_.back();
    if (std::hypot(x - last.x, y - last.y) >= kLassoSpacingPx) selectPath_.push_back(ImVec2(x, y));
}

void App::selectionMouseUp() {
    const std::optional<HeldPointer> press = std::exchange(boxPress_, std::nullopt);
    if (press && !selectMoved_ && strokesWaiting()) { // (a click: what is under it is known once the strokes are on the mesh)
        holdPress(*press);
        heldPointer_.push_back(heldNow(HeldPointer::Up, mouseX_, mouseY_));
        status_ = drainStatus();
    } else if (isCutShape(selectShape_))
        cutMouseUp(); // PanelCut.cpp
    else if (selectTarget_ == SelectTarget::Hide)
        facegroupMouseUp();
    else if (selectTarget_ == SelectTarget::Poly)
        polySelectMouseUp(); // PanelPolygon.cpp
    else
        maskSelectMouseUp();
    selectPath_.clear();
    selectSpace_ = false;
}

bool App::runPolygon(const char* lassoCommand, const std::vector<ImVec2>& path, Args args) {
    const CanvasRect c = canvasRect();
    if (c.w <= 0.0f || c.h <= 0.0f || path.size() < 3) return false;
    // Window pixels -> normalised device coordinates (y up).
    args["view_proj"] = matrixString(partCamera().projection() * partCamera().view());
    std::string points;
    char buf[48];
    for (const ImVec2& p : path) {
        const float x = (p.x - c.x) / c.w * 2.0f - 1.0f, y = 1.0f - (p.y - c.y) / c.h * 2.0f;
        std::snprintf(buf, sizeof buf, "%s%.5f %.5f", points.empty() ? "" : " ", double(x), double(y));
        points += buf;
    }
    args["points"] = points;
    runInteractive([&] { runCommand(lassoCommand, args); }); // (strokes still being laid: it waits for them as it is now, the hand does not)
    return true;
}

bool App::runSelection(const char* rectCommand, const char* lassoCommand, Args args) {
    const CanvasRect c = canvasRect();
    if (c.w <= 0.0f || c.h <= 0.0f || selectPath_.empty()) return false;
    // Window pixels -> normalised device coordinates (y up).
    auto ndc = [&](ImVec2 p) { return glm::vec2((p.x - c.x) / c.w * 2.0f - 1.0f, 1.0f - (p.y - c.y) / c.h * 2.0f); };
    if (selectShape_ == SelectShape::Lasso || selectShape_ == SelectShape::Circle) {
        std::vector<ImVec2> path;
        if (selectShape_ == SelectShape::Circle) { // the ellipse goes through the lasso command as a 128-sided polygon
            const DragEllipse e = selectEllipse();
            if (!e.valid()) return false;
            for (const glm::vec2& p : ellipsePolygon(e)) path.push_back(ImVec2(p.x, p.y));
        } else {
            path = selectPath_;
            path.push_back(ImVec2(mouseX_, mouseY_));
        }
        return runPolygon(lassoCommand, path, std::move(args));
    }
    args["view_proj"] = matrixString(partCamera().projection() * partCamera().view());
    const glm::vec2 a = ndc(selectPath_.front()), b = ndc(ImVec2(mouseX_, mouseY_));
    args["x0"] = double(a.x);
    args["y0"] = double(a.y);
    args["x1"] = double(b.x);
    args["y1"] = double(b.y);
    runInteractive([&] { runCommand(rectCommand, args); });
    return true;
}

void App::drawSelectionOverlay() {
    drawCutOverlay(); // the Cut shapes draw their own (PanelCut.cpp)
    if (drag_ != Drag::Select || !selectMoved_ || selectPath_.empty() || isCutShape(selectShape_)) return;
    // Visibility: green keeps the inside, red hides it (Alt). Mask: a dark veil masks, blue unmasks (Alt).
    const bool alt = (inputMods() & SDL_KMOD_ALT) != 0;
    ImU32 line, fill;
    if (selectTarget_ == SelectTarget::Hide) {
        line = alt ? IM_COL32(255, 110, 110, 230) : IM_COL32(120, 230, 140, 230);
        fill = alt ? IM_COL32(255, 110, 110, 40) : IM_COL32(120, 230, 140, 30);
    } else if (selectTarget_ == SelectTarget::Poly) { // Polygon mode: orange like its selection, red while Ctrl removes
        const bool ctrl = (inputMods() & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
        line = ctrl ? IM_COL32(255, 96, 80, 230) : IM_COL32(255, 168, 48, 230);
        fill = ctrl ? IM_COL32(255, 96, 80, 30) : IM_COL32(255, 168, 48, 30);
    } else {
        line = alt ? IM_COL32(120, 200, 255, 230) : IM_COL32(230, 230, 230, 230);
        fill = alt ? IM_COL32(120, 200, 255, 35) : IM_COL32(0, 0, 0, 70);
    }
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const CanvasRect c = canvasRect();
    dl->PushClipRect(ImVec2(c.x, c.y), ImVec2(c.x + c.w, c.y + c.h), true);
    const ImVec2 start = selectPath_.front(), mouse(mouseX_, mouseY_);
    if (selectShape_ == SelectShape::Lasso) {
        std::vector<ImVec2> path = selectPath_;
        path.push_back(mouse);
        fillEvenOdd(dl, path, fill);
        dl->AddPolyline(path.data(), int(path.size()), line, ImDrawFlags_Closed, 1.5f);
    } else if (selectShape_ == SelectShape::Circle) {
        drawCircleShape(dl, selectEllipse(), fill, line, 1.5f * uiScale_);
    } else {
        const ImVec2 p0(std::fmin(start.x, mouse.x), std::fmin(start.y, mouse.y));
        const ImVec2 p1(std::fmax(start.x, mouse.x), std::fmax(start.y, mouse.y));
        dl->AddRectFilled(p0, p1, fill);
        dl->AddRect(p0, p1, line, 0.0f, 0, 1.5f);
    }
    dl->PopClipRect();
}

} // namespace sf
