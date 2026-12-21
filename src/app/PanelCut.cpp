// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Cut (#101, #91; core/Cut.h): the Cut shapes sit in the Ctrl+Shift brush picker next to Select Rectangle and
// Select Lasso. Ctrl+Shift+drag a line, lasso or rectangle (Alt turns a line round); Cut Polyline places points
// with Ctrl+Shift+click. Tool > Cut picks the mode (Away, In, Add, Clip, Split) and the depth. Each cut is one "cut" command
// with the shape in normalised device coordinates and the current view, mirrored by the symmetry.
#include "app/App.h"
#include "app/I18n.h"
#include "app/Ui.h"

#include <cmath>
#include <cstdio>

namespace sf {

namespace {

constexpr float kCloseRadiusPx = 9.0f; // a Polyline click this close to its first point closes it

const char* modeName(int mode) { return mode == 1 ? "in" : mode == 2 ? "add" : mode == 3 ? "clip" : mode == 4 ? "split" : "away"; }

// Which side of a -> b a line (or the first segment of an open polyline) cuts: the left in NDC (y up), which is the
// left on the screen too; `flip` takes the right.
ImVec2 sideOf(ImVec2 a, ImVec2 b, bool flip) {
    const float dx = b.x - a.x, dy = b.y - a.y, len = std::max(std::hypot(dx, dy), 1e-3f);
    // Screen y runs down: the left of the drawing direction is (dy, -dx).
    return flip ? ImVec2(-dy / len, dx / len) : ImVec2(dy / len, -dx / len);
}

} // namespace

void App::runCut(const char* shape, const std::vector<ImVec2>& path, bool closed, bool flip) {
    const CanvasRect c = canvasRect();
    if (c.w <= 0.0f || c.h <= 0.0f || path.size() < 2) return;
    std::string points;
    char buf[48];
    for (const ImVec2& p : path) {
        std::snprintf(buf, sizeof buf, "%s%.5f %.5f", points.empty() ? "" : " ", double((p.x - c.x) / c.w * 2.0f - 1.0f),
                      double(1.0f - (p.y - c.y) / c.h * 2.0f));
        points += buf;
    }
    const glm::mat4 vp = partCamera().projection() * partCamera().view();
    std::string matrix;
    for (int i = 0; i < 16; ++i) {
        std::snprintf(buf, sizeof buf, "%s%.9g", i ? " " : "", double(vp[i / 4][i % 4]));
        matrix += buf;
    }
    runCommand("cut", withSymmetryArgs({{"shape", std::string(shape)},
                                        {"points", points},
                                        {"mode", std::string(modeName(cutMode_))},
                                        {"depth", double(cutDepth_)},
                                        {"closed", closed},
                                        {"flip", flip},
                                        {"view_proj", matrix}}));
}

void App::cutMouseUp() {
    if (!selectMoved_) return; // a click cuts nothing
    const bool alt = (inputMods() & SDL_KMOD_ALT) != 0;
    std::vector<ImVec2> path = selectPath_;
    const ImVec2 mouse(mouseX_, mouseY_);
    switch (selectShape_) {
    case SelectShape::CutLine: runCut("line", {path.front(), mouse}, false, alt); break;
    case SelectShape::CutRect: runCut("rect", {path.front(), mouse}, false, false); break;
    case SelectShape::CutLasso:
        path.push_back(mouse);
        if (path.size() >= 3) runCut("lasso", path, true, false);
        break;
    case SelectShape::CutCircle: { // the ellipse is a closed lasso of 128 points (#213)
        const DragEllipse e = selectEllipse();
        if (!e.valid()) break;
        path.clear();
        for (const glm::vec2& p : ellipsePolygon(e)) path.push_back(ImVec2(p.x, p.y));
        runCut("lasso", path, true, false);
        break;
    }
    default: break;
    }
}

// Cut Polyline (Ctrl+Shift) and Polyline Mask (Ctrl) place their points here; polylineIsMask_ says whose they are.
bool App::cutPolylineMouseDown(float x, float y, SDL_Keymod mod) {
    const bool ctrl = (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0, shift = (mod & SDL_KMOD_SHIFT) != 0;
    if (!cutPolyline_.empty() && polylineIsMask_ && maskShape_ != SelectShape::Polyline) cutPolyline_.clear(); // another shape was picked
    if (cutPolyline_.empty()) {
        const bool cut = ctrl && shift && hideShape_ == SelectShape::CutPolyline;
        const bool mask = ctrl && !shift && maskShape_ == SelectShape::Polyline;
        if ((!cut && !mask) || previewLod_ >= 0) return false;
        if (mask && gizmoActive() && gizmoHandleAt(x, y) != GizmoHandle::None) return false; // Ctrl+drag a handle copies (Gizmo.cpp)
        polylineIsMask_ = mask;
    }
    if (cutPolyline_.size() >= 3 && std::hypot(x - cutPolyline_.front().x, y - cutPolyline_.front().y) < kCloseRadiusPx * uiScale_) {
        finishCutPolyline(true);
        return true;
    }
    if (!cutPolyline_.empty() && mouseClicks_ >= 2) { // double-click: end it (a Cut open, a mask closed), at this point
        finishCutPolyline(false);
        return true;
    }
    if (cutPolyline_.empty() || std::hypot(x - cutPolyline_.back().x, y - cutPolyline_.back().y) > 2.0f)
        cutPolyline_.push_back(ImVec2(x, y));
    status_ = polylineIsMask_
                  ? "Polyline Mask: click to add points, the first point to close, double-click or Enter to end, Backspace for the last point, Esc to drop"
                  : "Cut Polyline: click to add points, the first point to close, double-click or Enter to end, Backspace for the last point, Esc to drop";
    return true;
}

bool App::cutPolylineKey(SDL_Keycode key) {
    if (cutPolyline_.empty()) return false;
    const char* name = polylineIsMask_ ? "Polyline Mask" : "Cut Polyline";
    if (key == SDLK_ESCAPE) {
        cutPolyline_.clear();
        status_ = std::string(name) + " dropped";
        if (strokeLatch() != StrokeLatch::None) { // one Esc: the points go and so does the latch the popup left on
            setStrokeLatch(StrokeLatch::None);
            status_ = std::string(name) + " dropped, Modifiers off: strokes sculpt";
        }
        return true;
    }
    if (key == SDLK_BACKSPACE) { // the last point back
        cutPolyline_.pop_back();
        return true;
    }
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        finishCutPolyline(false);
        return true;
    }
    return false;
}

void App::finishCutPolyline(bool closed) {
    if (polylineIsMask_) {
        finishMaskPolyline();
        return;
    }
    std::vector<ImVec2> path;
    path.swap(cutPolyline_);
    if (path.size() < (closed ? 3u : 2u)) return;
    runCut("polyline", path, closed, (inputMods() & SDL_KMOD_ALT) != 0);
}

// The points close into a polygon that masks like a lasso: inside masked, Alt unmasked, none of the model covered clears the mask.
void App::finishMaskPolyline() {
    std::vector<ImVec2> path;
    path.swap(cutPolyline_);
    if (path.size() < 3) return;
    runPolygon("mask_lasso", path, maskShapeArgs((inputMods() & SDL_KMOD_ALT) != 0));
}

void App::drawCutOverlay() {
    const bool dragging = drag_ == Drag::Select && selectMoved_ && !selectPath_.empty() && isCutShape(selectShape_);
    if (!dragging && cutPolyline_.empty()) return;
    const bool alt = (inputMods() & SDL_KMOD_ALT) != 0;
    // Orange: what the cut takes away (Away, In); blue: what it adds (Add); green: what Clip presses flat (the
    // shaded side of a line), or for a closed shape the outline it presses the outside onto.
    const bool clip = cutMode_ == 3;
    const ImU32 line = cutMode_ == 2 ? IM_COL32(120, 220, 255, 235) : clip ? IM_COL32(140, 230, 120, 235) : IM_COL32(255, 150, 70, 235);
    const ImU32 fill = cutMode_ == 2 ? IM_COL32(120, 220, 255, 45) : clip ? IM_COL32(140, 230, 120, 40) : IM_COL32(255, 150, 70, 45);
    const ImU32 closedFill = clip ? IM_COL32(0, 0, 0, 0) : fill; // (Clip keeps a closed shape's inside as it is)
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const CanvasRect c = canvasRect();
    dl->PushClipRect(ImVec2(c.x, c.y), ImVec2(c.x + c.w, c.y + c.h), true);
    const ImVec2 mouse(mouseX_, mouseY_);
    const float far = (c.w + c.h) * 2.0f;
    // A line or open polyline: the path, and the side it cuts shaded out to the canvas edge.
    auto openPath = [&](std::vector<ImVec2> path, bool flip) {
        if (path.size() < 2) return;
        const ImVec2 s = sideOf(path[0], path[1], flip), e = sideOf(path[path.size() - 2], path.back(), flip);
        const ImVec2 d0(path[1].x - path[0].x, path[1].y - path[0].y), d1(path.back().x - path[path.size() - 2].x,
                                                                         path.back().y - path[path.size() - 2].y);
        const float l0 = std::max(std::hypot(d0.x, d0.y), 1e-3f), l1 = std::max(std::hypot(d1.x, d1.y), 1e-3f);
        const ImVec2 start(path[0].x - d0.x / l0 * far, path[0].y - d0.y / l0 * far);
        const ImVec2 end(path.back().x + d1.x / l1 * far, path.back().y + d1.y / l1 * far);
        std::vector<ImVec2> poly{start};
        poly.insert(poly.end(), path.begin(), path.end());
        poly.push_back(end);
        poly.push_back(ImVec2(end.x + e.x * far, end.y + e.y * far));
        poly.push_back(ImVec2(start.x + s.x * far, start.y + s.y * far));
        dl->AddConcavePolyFilled(poly.data(), int(poly.size()), fill);
        dl->AddPolyline(path.data(), int(path.size()), line, ImDrawFlags_None, 2.0f);
    };
    if (!cutPolyline_.empty()) {
        std::vector<ImVec2> path = cutPolyline_;
        path.push_back(mouse);
        const bool closing = cutPolyline_.size() >= 3 &&
                             std::hypot(mouse.x - cutPolyline_.front().x, mouse.y - cutPolyline_.front().y) < kCloseRadiusPx * uiScale_;
        if (polylineIsMask_) { // the mask polygon, drawn as the Lasso Mask is: a dark veil masks, blue unmasks (Alt)
            if (closing) path.pop_back();
            const ImU32 mline = alt ? IM_COL32(120, 200, 255, 230) : IM_COL32(230, 230, 230, 230);
            fillEvenOdd(dl, path, alt ? IM_COL32(120, 200, 255, 35) : IM_COL32(0, 0, 0, 70));
            dl->AddPolyline(path.data(), int(path.size()), mline, ImDrawFlags_Closed, 1.5f);
            for (const ImVec2& p : cutPolyline_) dl->AddCircleFilled(p, 3.5f * uiScale_, mline);
            dl->AddCircle(cutPolyline_.front(), kCloseRadiusPx * uiScale_, mline, 0, 1.0f);
            dl->PopClipRect();
            return;
        }
        if (closing) {
            path.back() = cutPolyline_.front();
            dl->AddConcavePolyFilled(path.data(), int(path.size()), closedFill);
            dl->AddPolyline(path.data(), int(path.size()), line, ImDrawFlags_Closed, 2.0f);
        } else {
            openPath(path, alt);
        }
        for (const ImVec2& p : cutPolyline_) dl->AddCircleFilled(p, 3.5f * uiScale_, line);
        dl->AddCircle(cutPolyline_.front(), kCloseRadiusPx * uiScale_, line, 0, 1.0f);
    } else if (selectShape_ == SelectShape::CutLine) {
        openPath({selectPath_.front(), mouse}, alt);
    } else if (selectShape_ == SelectShape::CutRect) {
        const ImVec2 a = selectPath_.front();
        const ImVec2 p0(std::fmin(a.x, mouse.x), std::fmin(a.y, mouse.y)), p1(std::fmax(a.x, mouse.x), std::fmax(a.y, mouse.y));
        dl->AddRectFilled(p0, p1, closedFill);
        dl->AddRect(p0, p1, line, 0.0f, 0, 2.0f);
    } else if (selectShape_ == SelectShape::CutCircle) {
        drawCircleShape(dl, selectEllipse(), closedFill, line, 2.0f * uiScale_);
    } else {
        std::vector<ImVec2> path = selectPath_;
        path.push_back(mouse);
        dl->AddConcavePolyFilled(path.data(), int(path.size()), closedFill);
        dl->AddPolyline(path.data(), int(path.size()), line, ImDrawFlags_Closed, 2.0f);
    }
    dl->PopClipRect();
}

// Circle Mask, Select Circle and Cut Circle share these two options (#213); each is also on a key while dragging.
void App::drawCircleOptions(const char* scope) {
    ImGui::PushID(scope);
    ImGui::Checkbox(tr("Draw from corner##circle"), &circleFromCorner_);
    ui::HelpText("Draw from corner", nullptr,
                 tr("The press and the cursor are opposite corners of the circle's box, not its centre. Cut Circle: Alt at "
                    "the press turns it on for one drag."),
                 "Tool > Masking");
    ImGui::Checkbox(tr("Keep round##circle"), &circleRound_);
    ui::HelpText("Keep round", nullptr,
                 tr("Always a perfect circle. Shift while dragging flips it for that drag (Select and Cut already hold "
                    "Shift: letting go of it flips)."),
                 "Tool > Masking");
    ImGui::PopID();
}

void App::drawCutSection() {
    ImGui::TextDisabled("%s", tr("Ctrl+Shift+drag a Cut shape"));
    ui::Segmented(*this, {"cut.line", "cut.lasso"}); // two rows: the names fit a narrow tray
    ui::Segmented(*this, {"cut.rect", "cut.circle", "cut.polyline"});
    if (hideShape_ == SelectShape::CutCircle) drawCircleOptions("cut");
    ui::Segmented(*this, {"cut.away", "cut.in", "cut.add"});
    ui::Segmented(*this, {"cut.clip", "cut.split"});
    if (cutMode_ == 1 || cutMode_ == 2) {
        ImGui::SetNextItemWidth(-1);
        ui::SliderInside("##cutdepth", &cutDepth_, 0.01f, 1.0f, tr("Depth %.2f"));
        ui::HelpText("Depth", nullptr, tr("How deep Cut In goes, or how far Cut Add stands out, as a share of the Part's size."),
                     "Tool > Cut");
    }
    // Trim unmasked: keep what is masked, trim the rest away. One labelled button, nothing to set (Ctrl+Z brings it back).
    ImGui::Spacing();
    ui::ActionButton(*this, "geometry.trim_unmasked", ImVec2(-1, 0));
    if (!doc_.mesh.hasMask()) ImGui::TextDisabled("%s", tr("Mask the part to keep first (Tool > Masking)"));
}

} // namespace sf
