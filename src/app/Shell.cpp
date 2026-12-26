// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The classic shell (docs/ui-design.md §2, §3, §9): title strip, the
// alphabetical palette bar with its drop-downs, the four shelves around the
// canvas, the left and right trays with their dividers, customize-mode drag
// and drop, layout presets, and the actions behind all of it.
#include "app/App.h"
#include "ai/Http.h"
#include "app/NativeDialog.h"
#include "io/BridgeProtocol.h"

#include "app/AxisGizmo.h"
#include "app/BrandMark.h"
#include "app/Demo.h"
#include "app/Shell.h"
#include "app/Theme.h"
#include "app/LookSchemes.h"
#include "app/PrimitiveIcons.h"
#include "app/Ui.h"
#include "app/I18n.h"
#include "core/LitSphere.h"
#include "core/MemoryGuard.h"
#include "core/PartArray.h"
#include "core/Micro.h"
#include "core/Multires.h"
#include "core/VertexPaint.h"
#include "core/Texture.h"
#include "core/Utf8Path.h"

#include <IconsLucide.h>
#include <imgui_impl_sdl3.h>
#include <imgui_internal.h>

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <tuple>

#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <android/api-level.h>
#include <jni.h>
#endif

namespace sf {

namespace {

// Text with a Chinese, Japanese or Korean character (kana, ideographs, Hangul, full-width forms): the dense scripts.
bool hasWideText(const char* text) {
    for (const char* p = text; *p;) {
        unsigned int c = 0;
        p += ImTextCharFromUtf8(&c, p, nullptr);
        if ((c >= 0x2E80 && c <= 0x9FFF) || (c >= 0xAC00 && c <= 0xD7AF) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFF00 && c <= 0xFFEF))
            return true;
    }
    return false;
}

constexpr ImGuiWindowFlags kShellFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing |
                                         ImGuiWindowFlags_NoNav;

const char* const kShelfWindows[kShelfCount] = {"##TopShelf", "##LeftShelf", "##RightShelf", "##BottomShelf"};

CanvasRect g_focus; // the tile under the pointer this frame (Outlines on: its border a faint step lighter)

bool sameRect(const CanvasRect& a, const CanvasRect& b) {
    return a.w > 0.0f && a.h > 0.0f && std::abs(a.x - b.x) < 0.5f && std::abs(a.y - b.y) < 0.5f && std::abs(a.w - b.w) < 0.5f &&
           std::abs(a.h - b.h) < 0.5f;
}

// A tiled look's frame around one region: a thin border, Blueprint's corner marks.
void tileFrame(ImDrawList* dl, const CanvasRect& r, bool focused) {
    // Outlines (Preferences > Interface > Look): off draws nothing; only on marks the tile under the pointer, and
    // only with a faint step (applyLook's focusBorder), never a thicker or accent border.
    if (!theme::look.tiled || theme::look.outlines == 0 || r.w <= 0.0f || r.h <= 0.0f) return;
    focused = focused && theme::look.outlines == 2;
    const ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    const float s = atlas && !atlas->Fonts.empty() ? atlas->Fonts[0]->FontSize / 15.0f : 1.0f; // the UI scale
    const float t = std::max(1.0f, std::floor(s + 0.25f));
    const ImVec2 a(r.x, r.y), b(r.x + r.w, r.y + r.h);
    dl->PushClipRect(a, b, false);
    dl->AddRect(ImVec2(a.x + t * 0.5f, a.y + t * 0.5f), ImVec2(b.x - t * 0.5f, b.y - t * 0.5f),
                theme::u32(focused ? theme::focusBorder : theme::tileBorder), 0.0f, 0, t);
    if (theme::look.headers == theme::LookStyle::Headers::Grid) { // registration marks at the corners
        const float k = std::min(9.0f, std::min(r.w, r.h) * 0.3f);
        const ImU32 c = theme::u32(theme::accent, theme::look.outlines == 2 ? 0.75f : 0.35f);
        const float w = 2.0f * t;
        for (int i = 0; i < 4; ++i) {
            const float x = i & 1 ? b.x - w * 0.5f : a.x + w * 0.5f, y = i & 2 ? b.y - w * 0.5f : a.y + w * 0.5f;
            const float dx = i & 1 ? -k : k, dy = i & 2 ? -k : k;
            dl->AddLine(ImVec2(x, y), ImVec2(x + dx, y), c, w);
            dl->AddLine(ImVec2(x, y), ImVec2(x, y + dy), c, w);
        }
    }
    dl->PopClipRect();
}

// `frame` false: the caller draws the tile's frame itself, after the contents (shelves, #98).
bool beginShellWindow(const char* name, const CanvasRect& r, const ImVec4& bg, ImVec2 padding,
                      ImGuiWindowFlags extra = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse,
                      bool frame = true) {
    ImGui::SetNextWindowPos(ImVec2(r.x, r.y));
    ImGui::SetNextWindowSize(ImVec2(r.w, r.h));
    // Trays and side shelves scroll up and down only: a sideways wheel or swipe, or a widget a few pixels too wide,
    // never moves them sideways (dm4nd on Discord).
    if (r.h > r.w) ImGui::SetNextWindowScroll(ImVec2(0.0f, -1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f)); // the title strip is only 24 px high
    ImGui::PushStyleColor(ImGuiCol_WindowBg, bg);
    const bool open = ImGui::Begin(name, nullptr, kShellFlags | extra);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(4);
    if (open && frame) tileFrame(ImGui::GetWindowDrawList(), r, sameRect(r, g_focus));
    return open;
}

std::string lower(std::string s) {
    for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string brushActionId(BrushType t) {
    std::string name = lower(brushName(t));
    name.erase(std::remove(name.begin(), name.end(), ' '), name.end());
    return "brush." + name;
}

std::string shortCount(size_t n) {
    char buf[32];
    if (n >= 1000000) std::snprintf(buf, sizeof buf, "%.2fM", double(n) / 1e6);
    else if (n >= 10000) std::snprintf(buf, sizeof buf, "%.1fk", double(n) / 1e3);
    else std::snprintf(buf, sizeof buf, "%zu", n);
    return buf;
}

// Two dashed outlines are how customize mode marks what can be rearranged.
void dashedRect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float dash) {
    auto line = [&](ImVec2 p, ImVec2 q) {
        const float len = std::hypot(q.x - p.x, q.y - p.y);
        for (float t = 0.0f; t < len; t += dash * 2.0f) {
            const float u0 = t / len, u1 = std::min(len, t + dash) / len;
            dl->AddLine(ImVec2(p.x + (q.x - p.x) * u0, p.y + (q.y - p.y) * u0),
                        ImVec2(p.x + (q.x - p.x) * u1, p.y + (q.y - p.y) * u1), col);
        }
    };
    line(a, ImVec2(b.x, a.y));
    line(ImVec2(b.x, a.y), b);
    line(b, ImVec2(a.x, b.y));
    line(ImVec2(a.x, b.y), a);
}

// A shaded clay ball with a mark that hints at what the brush does: the placeholder until a rendered
// thumbnail is ready (ThumbnailCache).
void drawBrushIcon(ImDrawList* dl, ImVec2 c, float r, int type) {
    const ImVec4 clay(0.62f, 0.57f, 0.52f, 1.0f); // the Soft Clay look, while the rendered thumbnail is pending
    constexpr int kLayers = 14;
    for (int k = 0; k < kLayers; ++k) {
        const float t = float(k) / float(kLayers - 1);
        const float rr = r * (1.0f - t * 0.82f);
        const ImVec2 o(c.x - r * 0.32f * t, c.y - r * 0.34f * t);
        const float shade = 0.32f + 0.80f * std::pow(t, 0.8f);
        dl->AddCircleFilled(o, rr, theme::u32(ImVec4(clay.x * shade, clay.y * shade, clay.z * shade, 1.0f)), 32);
    }
    if (type < 0) return;
    const ImU32 hi = IM_COL32(245, 240, 232, 150), lo = IM_COL32(40, 36, 32, 150);
    auto curve = [&](float dy, ImU32 col, float thick) {
        ImVec2 pts[12];
        for (int i = 0; i < 12; ++i) {
            const float u = float(i) / 11.0f;
            pts[i] = ImVec2(c.x - r * 0.62f + r * 1.24f * u, c.y + dy + std::sin(u * 6.28f) * r * 0.16f);
        }
        dl->AddPolyline(pts, 12, col, 0, thick);
    };
    const float w = std::max(1.5f, r * 0.11f);
    switch (BrushType(type)) {
    case BrushType::Crease:
    case BrushType::SharpCrease: // a groove: dark line with a lit lower lip
        curve(0.0f, lo, w);
        curve(w * 0.9f, hi, w * 0.5f);
        break;
    case BrushType::Smooth: dl->AddCircleFilled(ImVec2(c.x - r * 0.2f, c.y - r * 0.2f), r * 0.35f, IM_COL32(255, 240, 230, 40), 24); break;
    case BrushType::SmoothPeaks: { // the waves with their crests cut off flat: the hollows stay
        ImVec2 pts[12];
        for (int i = 0; i < 12; ++i) {
            const float u = float(i) / 11.0f;
            pts[i] = ImVec2(c.x - r * 0.62f + r * 1.24f * u, c.y + std::max(std::sin(u * 6.28f) * r * 0.16f, -r * 0.06f));
        }
        dl->AddPolyline(pts, 12, hi, 0, w);
        break;
    }
    case BrushType::Move:
    case BrushType::Tendril:
    case BrushType::Nudge: {
        const ImVec2 a(c.x - r * 0.45f, c.y + r * 0.35f), b(c.x + r * 0.45f, c.y - r * 0.35f);
        dl->AddLine(a, b, hi, w);
        dl->AddTriangleFilled(b, ImVec2(b.x - r * 0.32f, b.y + r * 0.02f), ImVec2(b.x - r * 0.05f, b.y + r * 0.3f), hi);
        break;
    }
    case BrushType::Inflate: dl->AddCircle(c, r * 0.45f, hi, 24, w); break;
    case BrushType::Cloth: // folds: three soft waves
        for (float dy : {-0.28f, 0.0f, 0.28f}) curve(r * dy, hi, w * 0.7f);
        break;
    case BrushType::KelvinGrab: { // a soft bulge with a drag arrow
        dl->AddCircle(c, r * 0.5f, hi, 32, w * 0.6f);
        const ImVec2 a(c.x - r * 0.1f, c.y + r * 0.1f), b(c.x + r * 0.5f, c.y - r * 0.5f);
        dl->AddLine(a, b, hi, w);
        dl->AddTriangleFilled(b, ImVec2(b.x - r * 0.3f, b.y + r * 0.02f), ImVec2(b.x - r * 0.02f, b.y + r * 0.3f), hi);
        break;
    }
    case BrushType::KelvinTwist: { // a swirl
        ImVec2 pts[24];
        for (int i = 0; i < 24; ++i) {
            const float t = float(i) / 23.0f, ang = t * 5.0f, rr = r * (0.1f + 0.45f * t);
            pts[i] = ImVec2(c.x + std::cos(ang) * rr, c.y - std::sin(ang) * rr);
        }
        dl->AddPolyline(pts, 24, hi, 0, w);
        break;
    }
    case BrushType::KelvinScale: // four arrows pointing in
        for (int k = 0; k < 4; ++k) {
            const float ang = 0.785f + 1.5708f * float(k);
            const ImVec2 o(c.x + std::cos(ang) * r * 0.6f, c.y + std::sin(ang) * r * 0.6f);
            const ImVec2 i(c.x + std::cos(ang) * r * 0.2f, c.y + std::sin(ang) * r * 0.2f);
            dl->AddLine(o, i, hi, w * 0.8f);
        }
        break;
    case BrushType::KelvinSnake: { // a tapering hook
        ImVec2 pts[12];
        for (int i = 0; i < 12; ++i) {
            const float t = float(i) / 11.0f;
            pts[i] = ImVec2(c.x - r * 0.4f + r * 0.8f * t, c.y + r * 0.35f - r * 0.75f * t * t);
        }
        for (int i = 0; i + 1 < 12; ++i) dl->AddLine(pts[i], pts[i + 1], hi, w * (1.4f - float(i) / 11.0f));
        break;
    }
    case BrushType::DetailClone: // a row of stamps
        for (int k = -1; k <= 1; ++k)
            dl->AddCircleFilled(ImVec2(c.x + r * 0.42f * float(k), c.y + r * 0.12f * float(k)), r * 0.16f, hi, 16);
        break;
    case BrushType::Pinch:
        dl->AddLine(ImVec2(c.x - r * 0.5f, c.y - r * 0.4f), ImVec2(c.x, c.y), hi, w);
        dl->AddLine(ImVec2(c.x + r * 0.5f, c.y - r * 0.4f), ImVec2(c.x, c.y), hi, w);
        break;
    case BrushType::Flatten:
    case BrushType::Trim:
        dl->AddLine(ImVec2(c.x - r * 0.55f, c.y - r * 0.25f), ImVec2(c.x + r * 0.55f, c.y - r * 0.25f), hi, w);
        dl->AddLine(ImVec2(c.x - r * 0.55f, c.y - r * 0.25f + w), ImVec2(c.x + r * 0.55f, c.y - r * 0.25f + w), lo, w * 0.6f);
        break;
    default: // raised strokes: lit crest with a shadow under it
        curve(w * 0.9f, lo, w * 0.8f);
        curve(0.0f, hi, w);
        break;
    }
}

// Glyph centred in a box, in `font` (or the current one).
// (A lone icon is centred by its ink: ui::CentredGlyph.)
void centredText(ImDrawList* dl, ImFont* font, ImVec2 a, ImVec2 b, ImU32 col, const char* text) {
    ui::CentredGlyph(dl, font ? font : ImGui::GetFont(), a, b, col, text);
}

// Text clipped to `width` with an ellipsis, by whole characters (a Chinese name cut mid-character drew U+FFFD).
std::string elide(ImFont* font, const std::string& text, float width) {
    if (font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, text.c_str()).x <= width) return text;
    std::string s = text;
    while (!s.empty() && font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, (s + "...").c_str()).x > width) {
        // One whole UTF-8 character: its continuation bytes, then its lead byte (half a Chinese character drew as "?").
        while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back();
        if (!s.empty()) s.pop_back();
    }
    return s + "...";
}

// A rail caption: whole words, smaller where it must (down to 65 %), cut only past that. False when it was cut.
bool captionFit(ImDrawList* dl, ImFont* font, ImVec2 a, ImVec2 b, ImU32 col, const std::string& text) {
    if (!font) font = ImGui::GetFont();
    const float width = b.x - a.x, full = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, text.c_str()).x;
    if (full <= width) {
        centredText(dl, font, a, b, col, text.c_str());
        return true;
    }
    const float size = std::max(font->FontSize * 0.65f, font->FontSize * width / full);
    const bool whole = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str()).x <= width + 0.5f;
    const std::string shown = whole ? text : elide(font, text, width * font->FontSize / size);
    const ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, shown.c_str());
    dl->AddText(font, size, ImVec2(std::floor((a.x + b.x - ts.x) * 0.5f), std::floor((a.y + b.y - ts.y) * 0.5f)), col, shown.c_str());
    return whole;
}

// A left shelf caption: at its font's size, else smaller down to 80 % of it (still readable), else none, so a
// column shrunk to fit (App::shelfFit_) never shows a cut word ("Stan..."); the tile's tooltip names it then.
// Returns false when it was left out.
bool fitCaption(ImDrawList* dl, ImFont* font, ImVec2 a, ImVec2 b, ImU32 col, const std::string& text) {
    if (!font) font = ImGui::GetFont();
    const float width = b.x - a.x;
    const float full = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, text.c_str()).x;
    float size = font->FontSize;
    if (full > width) {
        size = std::floor(font->FontSize * width / std::max(full, 1.0f)); // text width scales with the size
        if (size < font->FontSize * 0.8f) return false;
    }
    const ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str());
    dl->AddText(font, size, ImVec2(std::floor((a.x + b.x - ts.x) * 0.5f), std::floor((a.y + b.y - ts.y) * 0.5f)), col, text.c_str());
    return true;
}

constexpr float kPointsReadoutW = 190.0f; // the ActiveTris / TotalTris readout at the right of the top shelf, unscaled
constexpr float kMicroReadoutW = 100.0f;  // ... and its "Micro 300.00M" in front while a visible Part has a micro level (#125)

// The micro triangles of the visible Parts (core/Micro.h).
size_t visibleMicroTriangles(const Document& doc) {
    size_t micro = 0;
    for (int i = 0; i < doc.partCount(); ++i)
        if (doc.parts[size_t(i)].visible) micro += microTriangleCount(doc.partMesh(i));
    return micro;
}
float pointsReadoutW(const Document& doc) { return kPointsReadoutW + (visibleMicroTriangles(doc) ? kMicroReadoutW : 0.0f); }

bool segmentPair(const std::string& a, const std::string& b) {
    auto group = [](const std::string& id) {
        if (id == "draw.sculpt" || id == "draw.paint") return 1;
        if (id == "tool.draw" || id == "tool.move" || id == "tool.scale" || id == "tool.rotate" || id == "tool.gizmo_all")
            return 5;
        if (id == "draw.raise" || id == "draw.lower") return 2;
        if (id.rfind("transform.symmetry_", 0) == 0) return 3;
        if (id.rfind("draw.pressure_", 0) == 0) return 4;
        return 0;
    };
    return group(a) != 0 && group(a) == group(b);
}

} // namespace

int brushTypeOfAction(std::string_view id) {
    for (int i = 0; i < int(BrushType::Count); ++i)
        if (id == brushActionId(BrushType(i))) return i;
    return -1;
}

// The right shelf's view toggles: the ones that fold into its View button when the shelf doesn't fit.
// Right shelf tiles shorter than this (logical px; the shelf shrunk to fit a short window) show their icon alone.
constexpr float kCaptionTileH = 34.0f;

static bool foldsIntoView(const std::string& item, bool calm = false) {
    if (item == "view.turntable" || item == "view.ortho" || item == "view.floor_grid" || item == "view.flat_shading" || item == "view.unlit") return true;
    // The calm 2027 layout: the rail keeps Undo, Redo, Frame, the three camera buttons and Solo (chet9999 and wacom could not find it in
    // the View button, 12-21); the rest wait in the View button (lit while one is on).
    return calm && (item == "view.wire" || item == "view.facegroups" || item == "view.mask" || item == "view.vertexpaint" || item == "view.micro" ||
                    item == "view.splats");
}

// ---------------------------------------------------------------------------
// Button looks (ui::ActionButton)
// ---------------------------------------------------------------------------

bool drawShelfTile(App& app, const Action& a, ImVec2 size) {
    const bool on = a.checked && a.checked();
    const std::string label = trAction(a.id, a.label); // the interface language (I18n.h)
    const std::string id = label + "##" + a.id;
    const float s = app.uiScale_;
    const int type = brushTypeOfAction(a.id);
    const bool insertShape = a.id.rfind("brush.insert_", 0) == 0; // a primitive as a brush: its own shape drawn
    const int look = type >= 0 || a.id == "draw.paint" || a.id == "brush.facegroup" || insertShape ? 3 : 2; // picture tile, or icon over caption
    // Icon over a caption (right shelf) and thumbnail tiles (left and bottom shelves).
    if (size.x <= 0.0f) size.x = 44.0f * s;
    if (size.y <= 0.0f) size.y = 40.0f * s;
    const bool clicked = ImGui::InvisibleButton(id.c_str(), size);
    const bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    const bool disabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0;
    const ImVec2 p0 = ImGui::GetItemRectMin(), p1 = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float alpha = disabled ? 0.4f : 1.0f;
    ImFont* caption = look == int(ui::Look::IconLabel) ? app.fontTiny_ : app.fontSmall_;
    // On the left shelf (Stroke popup) a caption that doesn't fit is shrunk or left out, never cut (fitCaption).
    const bool leftShelf = std::strcmp(ImGui::GetCurrentWindow()->Name, kShelfWindows[kShelfLeft]) == 0;
    const float capH = caption ? caption->FontSize + 2.0f * s : 14.0f * s;
    if (look == int(ui::Look::IconLabel)) {
        // Right-shelf toggles are options (Mask, Paint, Wire): on is a raised grey with an accent bar down the
        // side that faces the canvas, off is quiet; only a mode action gets the accent fill.
        const bool mode = ui::IsModeAction(a.id);
        // Off: the fill eases into the accent-tinted hover (ui::DrawHover adds the look's ring).
        const float h = disabled ? 0.0f : ui::HoverAmount(ImGui::GetItemID(), hovered || ui::HoveredOrFocused(ImGui::GetItemID()));
        const ImVec4 rest = theme::frame, hot = theme::buttonHover;
        const ImVec4 eased(rest.x + (hot.x - rest.x) * h, rest.y + (hot.y - rest.y) * h, rest.z + (hot.z - rest.z) * h, 1.0f);
        const ImVec4 bg = on ? (mode ? (hovered ? theme::accentHover : theme::accent) : hovered ? theme::toggleOnHover : theme::toggleOn)
                             : held ? theme::buttonPressed : eased;
        dl->AddRectFilled(p0, p1, theme::u32(bg, alpha), theme::rounding(4.0f * s));
        if (on && !mode) ui::DrawOnMark(dl, p0, p1, true);
        // Two text levels only: actions and hovered items in text, options that are off in textOff (readable, so
        // off doesn't look disabled); disabled items are faded by alpha.
        const ImU32 fg = theme::u32(on ? (mode ? theme::textOnAccent : theme::textBright) : hovered || !a.checked ? theme::text : theme::textOff, alpha);
        if (!leftShelf && size.y < kCaptionTileH * s) { // shrunk to fit a short window: the icon alone
            centredText(dl, app.fontIcons_, p0, p1, fg, a.icon ? a.icon : "?");
            if (hovered) ui::ShortcutTooltip(label, app.actions().shortcutText(a.id), true); // (icon alone: the name, and its key)
            return clicked;
        }
        centredText(dl, app.fontIcons_, p0, ImVec2(p1.x, p1.y - capH + 2.0f * s), fg, a.icon ? a.icon : "?");
        // Captions that fit the column for actions named in full elsewhere (menus, the command palette).
        const char* shortName = a.id == "view.turntable" ? "Turn" : a.id == "view.ortho" ? "Ortho" : a.id == "view.floor_grid" ? "Floor"
                                : a.id == "view.flat_shading" ? "Flat" : nullptr;
        const std::string shown = shortName ? std::string(tr(shortName)) : label;
        if (!leftShelf) {
            if (!captionFit(dl, caption, ImVec2(p0.x + 1.0f * s, p1.y - capH), ImVec2(p1.x - 1.0f * s, p1.y - 1.0f * s), fg, shown)) ++app.p27_.captionsCut;
        } else if (!fitCaption(dl, caption, ImVec2(p0.x + 1.0f * s, p1.y - capH), ImVec2(p1.x - 1.0f * s, p1.y - 1.0f * s), fg, label) && hovered)
            ui::ShortcutTooltip(label, app.actions().shortcutText(a.id), true);
        return clicked;
    }
    // Tile: a square picture (brush thumbnail or icon) with the name under it.
    const float pic = std::min(size.x, size.y - capH);
    const ImVec2 q0(p0.x + (size.x - pic) * 0.5f, p0.y), q1(q0.x + pic, q0.y + pic);
    ui::TileLiftScope lift; // the tile lifts on hover; the layout stays
    lift.lift = ui::BeginTileLift(p0, p1);
    dl->AddRectFilled(p0, p1, theme::u32(hovered ? theme::buttonHover : theme::tile, hovered ? 0.55f : 0.0f), theme::rounding(4.0f * s));
    ImTextureID tex = type >= 0 ? app.brushThumbnail(type) : ImTextureID(0);
    if (a.id == "draw.paint") { // the Paint brush's own preview (Pickers.cpp)
        BrushItem paint;
        paint.kind = BrushItem::Kind::Paint;
        tex = PickerUi::thumbnail(app, paint);
    }
    if (tex) {
        dl->AddImageRounded(tex, ImVec2(q0.x + 2 * s, q0.y + 2 * s), ImVec2(q1.x - 2 * s, q1.y - 2 * s), ImVec2(0, 0),
                            ImVec2(1, 1), IM_COL32(255, 255, 255, int(255 * alpha)), theme::rounding(4.0f * s));
    } else if (type >= 0) {
        drawBrushIcon(dl, ImVec2((q0.x + q1.x) * 0.5f, (q0.y + q1.y) * 0.5f), pic * 0.36f, type);
    } else if (insertShape) {
        const float icon = pic * 0.62f;
        drawPrimitiveIcon(dl, ImVec2(q0.x + (pic - icon) * 0.5f, q0.y + (pic - icon) * 0.5f), icon, a.id.substr(13),
                          theme::u32(on ? theme::accent : theme::text, alpha));
    } else if (a.id == "brush.facegroup") { // the Face group brush: a disc in the colour of the group it paints next
        const glm::vec3 gc = linearToSrgb(facegroupColor(app.faceGroupShown()));
        dl->AddCircleFilled(ImVec2((q0.x + q1.x) * 0.5f, (q0.y + q1.y) * 0.5f), pic * 0.36f, theme::u32(ImVec4(gc.x, gc.y, gc.z, 1.0f), alpha), 32);
        centredText(dl, app.fontIcons_, q0, q1, IM_COL32(40, 40, 40, int(230 * alpha)), a.icon ? a.icon : "?");
    } else {
        dl->AddCircleFilled(ImVec2((q0.x + q1.x) * 0.5f, (q0.y + q1.y) * 0.5f), pic * 0.36f, theme::u32(theme::tile), 32);
        centredText(dl, app.fontIcons_, q0, q1, theme::u32(on ? theme::accent : theme::text, alpha), a.icon ? a.icon : "?");
    }
    if (on) dl->AddRect(p0, p1, theme::u32(theme::accent), theme::rounding(4.0f * s), 0, 2.0f * s);
    // The hotkey digit (1-9, 0) in the corner shows brush shortcuts.
    const std::string key = app.actions().shortcutText(a.id);
    if (key.size() == 1 && caption)
        dl->AddText(caption, caption->FontSize, ImVec2(p0.x + 3 * s, p0.y + 1 * s), theme::u32(theme::textDim), key.c_str());
    // The Shift / Ctrl brush (Shift+click / Ctrl+click a tile, ModifierBrush.cpp): a small badge in the top right.
    if (type >= 0 && app.fontTiny_) {
        float y = p0.y + 1.0f * s;
        for (ModifierSlot slot : {ModifierSlot::Shift, ModifierSlot::Ctrl}) {
            if (app.modifierBrushes().brush(slot) != type) continue;
            ImFont* f = app.fontTiny_;
            const char* text = modifierSlotName(slot);
            const ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.0f, text);
            const ImVec2 b1(p1.x - 1.0f * s, y + ts.y + 1.0f * s), b0(b1.x - ts.x - 4.0f * s, y);
            dl->AddRectFilled(b0, b1, theme::u32(theme::accent, alpha), theme::rounding(3.0f * s));
            dl->AddText(f, f->FontSize, ImVec2(b0.x + 2.0f * s, b0.y + 0.5f * s), theme::u32(theme::textOnAccent, alpha), text);
            y = b1.y + 1.0f * s;
        }
    }
    if (leftShelf) {
        if (!fitCaption(dl, caption, ImVec2(p0.x, p1.y - capH), p1, theme::u32(on ? theme::accent : theme::text, alpha), label) &&
            hovered)
            ui::ShortcutTooltip(label, app.actions().shortcutText(a.id), true);
    } else {
        centredText(dl, caption, ImVec2(p0.x, p1.y - capH), p1, theme::u32(on ? theme::accent : theme::text, alpha),
                    elide(caption ? caption : ImGui::GetFont(), label, size.x).c_str());
    }
    return clicked;
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

void App::registerShellActions() {
    auto add = [this](Action a) { actions_.add(std::move(a)); };
    auto flag = [this](std::string id, std::string label, const char* icon, std::string palette, std::string shortcut,
                       bool* value, std::string description, std::function<bool()> enabled = nullptr) {
        Action a;
        a.id = std::move(id);
        a.label = std::move(label);
        a.icon = icon;
        a.palette = std::move(palette);
        a.shortcut = std::move(shortcut);
        a.description = std::move(description);
        a.run = [value] { *value = !*value; };
        a.checked = [value] { return *value; };
        a.enabled = std::move(enabled);
        actions_.add(std::move(a));
    };

    // Brushes: 1-9 and 0 pick the first ten, as before.
    static const char* const kBrushHelp[] = {
        "Raises the surface along the stroke; Alt digs in.",
        "Builds up clay that fills the hollows first.",
        "Relaxes the surface. Hold Shift to smooth with any brush.",
        "Grabs the surface under the cursor and pulls it along.",
        "Swells the surface outward along its normals.",
        "Cuts a sharp crease; Alt raises a ridge.",
        "Presses the surface toward a plane.",
        "Pulls the surface toward the stroke to tighten edges.",
        "A sharp V-shaped crease with the sides pinched in.",
        "Square, flat-topped clay strokes for blocking in forms.",
        "Pulls the surface out into horns and tendrils.",
        "Trim: shaves away everything above a plane.",
        "Raises the surface to one fixed height per stroke; overlaps never stack.",
        "Slides the surface sideways along the stroke.",
        "Vector displacement: one Drag Stamp stamps a whole shape with overhangs (horn, ear curl, scales, nostril, or "
        "your own from a VDM plane). Pick the map under Brush > Vector Displacement.",
        "Elastic move (Kelvinlets): drags the surface like real clay, with no falloff edge; Squash makes it bulge.",
        "Elastic twist: drag right to turn the surface clockwise around where you pressed, left to turn it back.",
        "Elastic pinch / swell: drag left to pinch the surface toward where you pressed, right to swell it.",
        "Elastic Tendril: pulls smooth, tapering horns and tendrils out along the stroke.",
        "Stamps the VDM brush's map along the stroke, each copy turned to follow it. Capture one with Capture from view.",
        "Pulls the surface back toward the morph target, a selection set's shape (Tool > Selection Sets > Morph "
        "Target); Alt pushes away. Works at any subdivision level.",
        "Moves the surface like fabric: drag it and it folds where it bunches up. Mode and fabric in Brush > Cloth.",
        "Smooths only the high points: lowers what sticks out above the surrounding surface and leaves the hollows alone.",
    };
    static_assert(std::size(kBrushHelp) == size_t(BrushType::Count));
    for (int i = 0; i < int(BrushType::Count); ++i) {
        const BrushType type = BrushType(i);
        Action a;
        a.id = brushActionId(type);
        a.label = brushLabel(type);
        a.icon = ICON_LC_BRUSH;
        a.palette = "Brush";
        a.shortcut = i < 9 ? std::to_string(i + 1) : i == 9 ? "0" : "";
        a.description = kBrushHelp[i];
        a.run = [this, type] {
            brush_ = type;
            doc_.activeBrush = -1;
            paintMode_ = false;
            const std::string guides = leaveGuides(); // leaves the QRemesh Guides brush
            edgesMode_ = false;  // and Edges mode
            faceGroupMode_ = false; // and the Face group brush
            if (polyMode_) setPolyMode(false); // and Polygon mode (PanelPolygon.cpp)
            maskBrush_.on = false;
            // and Draw Tube / Append > Insert, the same brush picked again too; the status says what was left
            if (leaveDrawModesStatus().empty() && !guides.empty()) status_ = "Left " + guides + ": brushes sculpt again";
            if (gizmoActive()) setGizmoMode(GizmoMode::Off); // and the gizmo: the brush sculpts again
        };
        a.checked = [this, type] { return brush_ == type && doc_.activeBrush < 0 && !paintMode_ && !guidesMode_ && !faceGroupMode_; };
        add(std::move(a));
    }
    add({"draw.sculpt", "Sculpt", nullptr,
         "Brushes change the shape. Turn on Rgb to paint colour at the same time.", "Draw", "", "",
         [this] { paintMode_ = false; }, [this] { return !paintMode_; }, nullptr});
    add({"draw.paint", "Paint", ICON_LC_PAINTBRUSH,
         "Paint colour without sculpting. Alt paints back to white, Shift still smooths.",
         "Draw", "P", "", [this] { paintMode_ = !paintMode_; }, [this] { return paintMode_; }, nullptr});
    add({"draw.raise", "Add", nullptr, "Brushes add to the surface. Hold Alt to subtract for one stroke.", "Draw", "", "",
         [this] { invertToggle_ = false; }, [this] { return !invertToggle_; }, nullptr});
    add({"draw.lower", "Sub", nullptr, "Brushes subtract from the surface. Hold Alt to add for one stroke.", "Draw", "", "",
         [this] { invertToggle_ = true; }, [this] { return invertToggle_; }, nullptr});
    flag("draw.rgb", "Rgb", nullptr, "Draw", "", &paintRgb_, "Sculpt brushes also paint the colour.");
    flag("draw.front_faces", "Front", nullptr, "Brush", "", &frontFacesOnly_,
         "Front faces only: brushes leave the far side of thin parts alone.");
    flag("draw.connected_only", "Connected only", nullptr, "Brush", "", &uiPrefs_.connectedOnly,
         "Brushes only reach the surface joined to the point under the cursor, within the brush size: the other leg, "
         "the next finger or a lip across a gap stay as they are. Saved with the "
         "preferences and the project.");
    flag("draw.accumulate", "Accumulate", nullptr, "Brush", "", &accumulate_,
         "This brush's own switch. Off: within one stroke a point moves at most as far as a single dab moves it, so a crossing "
         "or a second pass over the same spot leaves what one dab would, and a single pass is shallower too (its own dabs "
         "overlap): raise Intensity to make up for it. On (the default): strokes pile up as before. Only for the brushes that "
         "build on the surface.");
    flag("draw.view_falloff", "View falloff", nullptr, "Brush", "", &uiPrefs_.viewFalloff,
         "The brush falloff is measured on screen, as a cylinder along the view. Move and Grab reach everything "
         "inside the brush circle, through the model and out the back; the other brushes stop about 1.5 to 3 brush "
         "radii behind the surface under the cursor. Turn on Connected only too to keep it to one piece.");
    flag("draw.surface_distance", "Surface distance", nullptr, "Brush", "", &uiPrefs_.surfaceDistance,
         "Move and Elastic Grab measure the falloff along the surface from the point you grab, not through space: a lip "
         "under the cursor does not carry the other lip that lies inside the brush circle, and the cheek under the nose "
         "follows while the lip below stays. The reach is fixed when you press, so a long drag keeps to the patch it took "
         "hold of. Off (the default): the falloff is measured in space. Saved with the preferences, the project and brush files.");
    flag("draw.visible_surface", "Visible surface only", nullptr, "Brush", "", &uiPrefs_.visibleOnly,
         "A brush moves only the surface you can see: what the model covers along the view (the inside of an eye, the mouth "
         "behind the lips, the far wall of a deep fold) stays as it is. Off (the default): brushes reach everything inside "
         "the brush. Saved with the preferences, the project and brush files.");
    flag("draw.blend_parts", "Blend across Parts", nullptr, "Brush", "", &uiPrefs_.blendParts,
         "Smooth and Dynamic strokes blend the Part you sculpt into the shown Parts it overlaps. With Dynamic on, a stroke "
         "that starts where another Part crosses this one first merges the two into one Part (the originals are kept, hidden; "
         "Undo brings them back), so the seam remeshes and smooths away. With Dynamic off, Smooth rounds this Part into the "
         "other along the seam and keeps them apart. Off at first. Saved with the preferences and the project.");
    flag("draw.contact_facing", "Contact facing", nullptr, "Brush", "", &uiPrefs_.contactFacing,
         "The surface under the cursor decides what moves: the falloff is measured along the surface, so the far wall "
         "of a narrow slot or the other side of a fold stays as it is while the rim under the cursor follows. Facing "
         "angle (180 at first) also fades surface turned away from it: full strength up to half of it, none past it. "
         "Smooth forms move as without it. Move and Grab still reach everything. Saved with the preferences and the project.");
    add({"draw.dynamic", "Dynamic", nullptr,
         "Dynamic topology: brushes add triangles where they need detail and remove them "
         "where they don't, so you can pull out horns or fingers without stretching. Detail sets how small the "
         "triangles get; zoom in or shrink the brush for finer ones. Needs a mesh without subdivision levels; quads "
         "under the brush become triangles; UVs and the painted texture are kept.",
         "Draw", "", "dyntopo", [this] { setDynamic(!doc_.sculptor.dyntopo.enabled); },
         [this] { return doc_.sculptor.dyntopo.enabled; }, nullptr});
    add({"draw.dynamic_freeze", "Freeze Levels + Dynamic", nullptr,
         "Keep the subdivision level shown as a plain mesh, delete the other levels and turn Dynamic on (one undo "
         "step for the levels: Ctrl+Z brings them back).",
         "Draw", "", "dyntopo", [this] { freezeLevelsAndDynamic(); }, nullptr,
         [this] { return bool(doc_.mesh.multires); }});
    // Masking and visibility selection shapes (Tool > Masking, Tool > Visibility), named.
    auto shape = [this](std::string id, std::string label, std::string palette, SelectShape* target, SelectShape value,
                        std::string description) {
        actions_.add({std::move(id), std::move(label), nullptr, std::move(description), std::move(palette), "", "",
                      [this, target, value] {
                          // Its button again while the stroke popup latched this very shape: off (users press what they turned on)
                          const StrokeLatch latch = strokeLatch();
                          if (*target == value && latch == (target == &maskShape_ ? StrokeLatch::Mask : StrokeLatch::Select))
                              setStrokeLatch(StrokeLatch::None);
                          *target = value;
                      },
                      [target, value] { return *target == value; }, nullptr});
    };
    shape("mask.pen", "Mask Pen", "Tool > Masking", &maskShape_, SelectShape::Pen,
          "Ctrl+drag paints the mask with the brush; Ctrl+Alt+drag erases it. Ctrl+drag on the background clears it.");
    shape("mask.lasso", "Lasso Mask", "Tool > Masking", &maskShape_, SelectShape::Lasso,
          "Ctrl+drag draws a lasso and masks everything inside it; Ctrl+Alt+drag unmasks. The far side is included.");
    shape("mask.rect", "Rectangle Mask", "Tool > Masking", &maskShape_, SelectShape::Rect,
          "Ctrl+drag draws a rectangle and masks everything inside it; Ctrl+Alt+drag unmasks. The far side is included.");
    shape("mask.circle", "Circle Mask", "Tool > Masking", &maskShape_, SelectShape::Circle,
          "Ctrl+drag a circle from its centre and masks everything inside it; Ctrl+Alt+drag unmasks. Shift while dragging "
          "keeps it round; drag from a corner with the option in Tool > Masking. The far side is included.");
    shape("mask.polyline", "Polyline Mask", "Tool > Masking", &maskShape_, SelectShape::Polyline,
          "Ctrl+click points and click the first one (or press Enter) to close the polygon and mask everything inside it; "
          "Ctrl+Alt unmasks. Backspace takes back the last point, Esc drops it. The far side is included.");
    shape("select.rect", "Select Rectangle", "Tool > Visibility", &hideShape_, SelectShape::Rect,
          "Ctrl+Shift+drag a rectangle to keep what's inside and hide the rest; add Alt to hide the inside.");
    shape("select.lasso", "Select Lasso", "Tool > Visibility", &hideShape_, SelectShape::Lasso,
          "Ctrl+Shift+drag a lasso to keep what's inside and hide the rest; add Alt to hide the inside.");
    shape("select.circle", "Select Circle", "Tool > Visibility", &hideShape_, SelectShape::Circle,
          "Ctrl+Shift+drag a circle from its centre to keep what's inside and hide the rest; add Alt to hide the inside. "
          "Let go of Shift while dragging to keep it round.");
    // Cut (PanelCut.cpp, core/Cut.h): the same Ctrl+Shift drag, cutting instead of hiding.
    shape("cut.line", "Cut Line", "Tool > Cut", &hideShape_, SelectShape::CutLine,
          "Ctrl+Shift+drag a line: the shaded side is cut (Alt: the other side). Away removes it through the whole "
          "Part and closes the cut flat; In steps it down by Depth; Add raises it; Clip presses it flat onto the line.");
    shape("cut.lasso", "Cut Lasso", "Tool > Cut", &hideShape_, SelectShape::CutLasso,
          "Ctrl+Shift+drag a lasso: Away cuts a hole through the Part, In a pocket Depth deep, Add raises the shape, "
          "Clip presses what lies outside it onto its outline.");
    shape("cut.rect", "Cut Rectangle", "Tool > Cut", &hideShape_, SelectShape::CutRect,
          "Ctrl+Shift+drag a rectangle: Away cuts a hole through the Part, In a pocket Depth deep, Add a block, Clip "
          "presses what lies outside it onto its edges.");
    shape("cut.circle", "Cut Circle", "Tool > Cut", &hideShape_, SelectShape::CutCircle,
          "Ctrl+Shift+drag a circle from its centre (Alt at the press: from a corner): Away cuts a round hole through the "
          "Part, In a pocket Depth deep, Add a round boss, Clip presses what lies outside it onto its rim. Let go of Shift "
          "while dragging to keep it round.");
    shape("cut.polyline", "Cut Polyline", "Tool > Cut", &hideShape_, SelectShape::CutPolyline,
          "Ctrl+Shift+click points: click the first point to cut the polygon, double-click or Enter to cut along an "
          "open bent line (Alt: the other side), Esc to drop it.");
    auto cutMode = [this](std::string id, std::string label, int mode, std::string description) {
        actions_.add({std::move(id), std::move(label), nullptr, std::move(description), "Tool > Cut", "", "",
                      [this, mode] { cutMode_ = mode; }, [this, mode] { return cutMode_ == mode; }, nullptr});
    };
    cutMode("cut.away", "Away", 0, "Remove what the shape covers, through the whole Part, and close the cut with a flat cap.");
    cutMode("cut.in", "In", 1, "Cut a flat-bottomed pocket Depth deep where the shape covers the Part.");
    cutMode("cut.add", "Add", 2, "Add the shape, extruded Depth out of the surface, joined to the Part.");
    cutMode("cut.clip", "Clip", 3,
            "Remove nothing: press the shaded side of a line, or everything outside a lasso or rectangle, flat onto "
            "the shape's outline, through the whole Part (#102). Hard-surface planes and clean silhouettes; the mask "
            "holds parts back.");
    cutMode("cut.split", "Split", 4,
            "Remove nothing: cut the faces along the shape's outline and give what lies inside it (the left of a line) a "
            "new Face group, for each group it crosses. Use it to mark a region, then hide, mask or Split it.");
    flag("draw.pressure_strength", "Pressure > Strength", nullptr, "Draw > Tablet", "", &pressureStrength_,
         "Pen pressure scales the brush strength.");
    flag("draw.pressure_size", "Pressure > Size", nullptr, "Draw > Tablet", "", &pressureSize_,
         "Pen pressure scales the brush size.");
    // (Polygon mode follows them too: its Extrude, Inset, Bevel, Delete, Flip and Gizmo moves of the selection mirror.)
    flag("transform.symmetry_x", "X", nullptr, "Transform", "X", &symmetry_.x, "Mirror strokes across X (left and right).");
    flag("transform.symmetry_y", "Y", nullptr, "Transform", "", &symmetry_.y, "Mirror strokes across Y (top and bottom).");
    flag("transform.symmetry_z", "Z", nullptr, "Transform", "", &symmetry_.z, "Mirror strokes across Z (front and back).");
    flag("transform.symmetry_radial", "R", nullptr, "Transform", "", &symmetry_.radialEnabled,
         "Radial symmetry: repeat strokes around an axis (Radial Copies copies, Transform palette).");
    flag("transform.symmetry_local", "Local", nullptr, "Transform", "", &symmetry_.local,
         "Local symmetry: mirror and turn strokes about the active Part's centre instead of the world origin.");
    add({"transform.set_local_axes", "Set local axes from gizmo", nullptr,
         "Local symmetry for a head that is already turned (in its file, or imported turned): turn the gizmo to match it "
         "(Orient > Surface, then Alt+drag a rotate ring: the gizmo turns, the model stays), then click this. The mirror "
         "planes of Local symmetry take the gizmo's axes. One undo step; saved with the project.",
         "Transform", "", "set_local_axes",
         [this] {
             const glm::mat3 f = gizmoFrame();
             char buf[192];
             std::snprintf(buf, sizeof buf, "%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g", double(f[0].x), double(f[0].y),
                           double(f[0].z), double(f[1].x), double(f[1].y), double(f[1].z), double(f[2].x), double(f[2].y),
                           double(f[2].z));
             runCommand("set_local_axes", {{"matrix", std::string(buf)}});
         },
         nullptr, [this] { return gizmoActive() && gizmo_.orientSurface; }});
    add({"transform.reset_local_axes", "Reset local axes", nullptr,
         "Local symmetry follows the active Part's position and turn (turning the whole Part turns its axes): set its "
         "axes back to the world's X, Y and Z. One undo step.",
         "Transform", "", "reset_local_axes", [this] { runCommand("reset_local_axes", {}); }, nullptr,
         [this] { return doc_.mesh.frame.axes != glm::mat3(1.0f); }});
    for (int axis = 0; axis < 3; ++axis) { // the axis radial copies turn around
        Action a;
        a.id = std::string("transform.radial_axis_") + char('x' + axis);
        a.label = std::string(1, char('X' + axis)) + " axis";
        a.palette = "Transform";
        a.description = std::string("Radial symmetry turns its copies around the ") + char('X' + axis) +
                        (axis == 1 ? " axis (up, the default)." : " axis.");
        a.run = [this, axis] { symmetry_.radialAxis = axis; };
        a.checked = [this, axis] { return symmetry_.radialAxis == axis; };
        actions_.add(std::move(a));
    }
    registerAiActions(); // AI Brush, Generate 3D: only while AI is on (PanelAi.cpp)
    registerPolicyTestCommand(); // (UI tests only)
    if (ai::httpTransportAvailable()) // (the iPad and Android apps have no transport for it: no dead button, ai/Http.h)
        flag("ui.brush_gallery", "Community brushes", ICON_LC_GLOBE, "Brush", "", &showBrushGallery_,
             "Browse, search and install brushes other sculptors shared.");

    // View (right shelf, Render palette). Frame keeps F; its short label fits the right shelf.
    add({"view.frame", "Frame", ICON_LC_SCAN, "Fit the whole model in the view. Classic sculpting keys, with several Parts: F frames the active Part, F twice quickly frames the whole scene.", "Transform", "F", "",
         [this] { frameKeyPress(); }, nullptr, nullptr});
        flag("view.wire", "Wire", ICON_LC_GRID_3X3, "Render", "", &renderSettings_.wireframe,
         "Wireframe: show the polygons of the active Part (Shift+F).");
    flag("view.facegroups", "Groups", ICON_LC_SHAPES, "Render", "", &renderSettings_.showFaceGroups,
         "Colour each face group of the active Part.");
    flag("view.mask", "Mask", ICON_LC_DROPLET, "Render", "", &renderSettings_.showMask,
         "Show or hide the mask (masked areas drawn darker). Hiding it keeps the mask: masked areas stay protected "
         "from brushes until you clear it.");
    if (const Action* shown = actions_.find("view.mask")) { // say so, since a hidden mask still protects (#43)
        Action a = *shown;
        a.run = [this] {
            renderSettings_.showMask = !renderSettings_.showMask;
            status_ = renderSettings_.showMask ? "Mask shown" : "Mask hidden (still masking; Clear Mask removes it)";
        };
        actions_.add(std::move(a));
    }
    add({"view.floor_grid", "Floor grid", ICON_LC_GRID_2X2,
         "A faint grid on the floor the model stands on (its lowest point, Y up), fading into the distance: a "
         "reference for perspective and lining up Parts; the red and blue lines are the X and Z axes. It moves when "
         "a stroke or a move ends (Floor grid at Y=0 keeps it still). Off by default; saved automatically.",
         "Render", "", "", [this] { uiPrefs_.floorGrid = renderSettings_.floorGrid = !renderSettings_.floorGrid; },
         [this] { return renderSettings_.floorGrid; }, nullptr});
    add({"view.symmetry_line", "Show symmetry line", ICON_LC_FLIP_HORIZONTAL_2,
         "Draw the line where each Symmetry plane (X, Y or Z; with Local, the Part's own) cuts the active Part, so you "
         "see where strokes mirror. Seen from the side a plane is a line. Off by default; saved automatically.",
         "Render", "", "symmetry_line", [this] { runCommand("symmetry_line", {}); },
         [this] { return uiPrefs_.showSymmetryLine; }, nullptr});
    add({"view.floor_grid_fixed", "Floor grid at Y=0", ICON_LC_GRID_2X2,
         "Keep the floor grid at world height zero (Y=0) instead of under the lowest point of the visible Parts: a "
         "fixed reference while you move Parts up and down or work on a base. Off by default (the grid follows the "
         "model); saved automatically.",
         "Render", "", "", [this] { uiPrefs_.floorGridFixed = !uiPrefs_.floorGridFixed; },
         [this] { return uiPrefs_.floorGridFixed; }, nullptr});
    // The right shelf's view toggles (foirgairwolf on Discord): each flips a setting that lives elsewhere.
    add({"view.turntable", "Turntable", ICON_LC_ORBIT,
         "Rotation drags turn the view like a turntable, the model upright (on), or freely about the screen's axes "
         "(off). The same as View > Orbit lock: Y (turntable) or Free. Saved with the preferences.",
         "Render", "", "orbit_lock",
         [this] { runCommand("orbit_lock", {{"axis", std::string(uiPrefs_.orbitLock == 1 ? "free" : "y")}}); },
         [this] { return uiPrefs_.orbitLock == 1; }, nullptr});
    add({"view.flat_shading", "Flat shading", ICON_LC_GEM,
         "Flat shading (on): every polygon shows its own face. Off: smooth shading, the default. The same as "
         "Material > Smooth | Flat; Parts set to Smooth or Flat keep their own. A preference, saved automatically.",
         "Render", "", "set_shading",
         [this] { runCommand("set_shading", {{"mode", std::string(renderSettings_.flatShading ? "smooth" : "flat")}}); },
         [this] { return renderSettings_.flatShading; }, nullptr});
    add({"view.unlit", "Unlit", ICON_LC_LIGHTBULB_OFF,
         "Unlit view (on): the base colour alone, with no lighting, Lit Sphere or PBR shading, so painted colour reads "
         "exactly as stored. Works with vertex paint, texture paint and PBR; the mask and wireframe still draw. Saved "
         "with the project.",
         "Render", "Alt+L", "set_unlit", [this] { runCommand("set_unlit", {}); },
         [this] { return renderSettings_.unlit; }, nullptr});
    flag("view.micro", "Micro", ICON_LC_MICROSCOPE, "Render", "", &renderSettings_.showMicro,
         "Show or hide the micro detail: off draws the surface under it, faster on a big level. Strokes on a micro level wait while it is hidden; the level itself is kept.");
    flag("view.vertexpaint", "Paint", ICON_LC_PALETTE, "Render", "", &renderSettings_.showVertexPaint,
         "Show vertex paint colours (off: plain material).");
    // Shading (Material palette, Tool > Viewport Look): the scene's, and the active Part's own.
    // Viewport shading (Material > Viewport Shading): Lit Sphere or PBR.
    add({"view.shading_lit_sphere", "Lit Sphere", nullptr,
         "Lit Sphere shading (the default): the chosen material sphere or the studio lights, made for reading forms "
         "while sculpting.",
         "Material > Viewport Shading", "", "viewport_shading",
         [this] { runCommand("viewport_shading", {{"mode", std::string("lit_sphere")}}); },
         [this] { return !renderSettings_.pbr(); }, nullptr});
    add({"view.shading_pbr", "PBR", nullptr,
         "PBR shading: the texture's material channels (base colour, roughness, metallic, normal, height, AO, emissive) "
         "lit by an environment, as a game engine or renderer shows them. Meshes without a material use the roughness "
         "and metallic set here.",
         "Material > Viewport Shading", "", "viewport_shading",
         [this] { runCommand("viewport_shading", {{"mode", std::string("pbr")}}); },
         [this] { return renderSettings_.pbr(); }, nullptr});
    add({"view.pbr_toggle", "PBR", nullptr,
         "The PBR view on and off: on shows the texture's material channels lit by an environment, off is the Lit "
         "Sphere shading again (the same as Material > Viewport Shading).",
         "Quick Menu", "", "viewport_shading",
         [this] { runCommand("viewport_shading", {{"mode", std::string(renderSettings_.pbr() ? "lit_sphere" : "pbr")}}); },
         [this] { return renderSettings_.pbr(); }, nullptr});
    add({"material.smooth", "Smooth", nullptr,
         "Smooth shading (the default): normals blend across polygons, so the surface reads as one form.", "Material", "",
         "", [this] { runCommand("set_shading", {{"mode", std::string("smooth")}}); },
         [this] { return !renderSettings_.flatShading; }, nullptr});
    add({"material.flat", "Flat", nullptr,
         "Flat shading: every polygon shows its own face, so the mesh's structure and each stroke's effect on it read "
         "clearly. Parts set to Smooth or Flat keep their own. A preference, saved automatically.",
         "Material", "", "", [this] { runCommand("set_shading", {{"mode", std::string("flat")}}); },
         [this] { return renderSettings_.flatShading; }, nullptr});
    // The view's background (#21; Preferences > Display, Render palette).
    add({"view.background_gradient", "Gradient", nullptr,
         "The view's background is the charcoal radial gradient (the default).", "Preferences > Display", "",
         "set_background", [this] { runCommand("set_background", {{"mode", std::string("gradient")}}); },
         [this] { return renderSettings_.gradientBackground; }, nullptr});
    add({"view.background_flat", "Flat Colour", nullptr,
         "The view's background is one solid colour (pick it below), without the gradient. A preference, saved "
         "automatically; projects keep their own.",
         "Preferences > Display", "", "set_background",
         [this] { runCommand("set_background", {{"mode", std::string("flat")}}); },
         [this] { return !renderSettings_.gradientBackground; }, nullptr});
    auto partShading = [this, &add](const char* id, const char* label, Shading mode, const char* description) {
        add({id, label, nullptr, description, "Material > This Part", "", "part_shading",
             [this, mode] { runCommand("part_shading", {{"mode", std::string(shadingName(mode))}}); },
             [this, mode] { return doc_.activePartInfo().shading == mode; }, nullptr});
    };
    partShading("part.shading_default", "Scene", Shading::Default,
                   "The active Part follows the scene's shading (Smooth | Flat above).");
    partShading("part.shading_smooth", "Smooth", Shading::Smooth,
                   "The active Part always shades smooth, whatever the scene's shading. Saved in the project.");
    partShading("part.shading_flat", "Flat", Shading::Flat,
                   "The active Part always shades flat (faceted), whatever the scene's shading. Saved in the project.");
    // Its own Lit Sphere material (part_material): the material picker's This Part gives it one; this takes it back.
    add({"part.material_scene", "Scene material", ICON_LC_SUN,
         "The active Part follows the scene's material again (the material picker's Scene | This Part gives a Part a Lit "
         "Sphere of its own). Saved in the project.",
         "Material > This Part", "", "part_material",
         [this] { runCommand("part_material", {{"material", std::string("scene")}}); },
         [this] { return doc_.activePartInfo().litsphere == kLitSphereScene; }, nullptr});
    add({"part.material_scene_all", "Scene material for every Part", ICON_LC_SUN,
         "Every Part follows the scene's material again: one material for the whole scene, as before any Part had its own.",
         "Material > This Part", "", "part_material",
         [this] { runCommand("part_material", {{"material", std::string("scene")}, {"all", true}}); },
         [this] {
             for (const Part& s : doc_.parts)
                 if (s.litsphere != kLitSphereScene) return false;
             return true;
         },
         nullptr});
    // Glass, water, diamond (core/PartGlass.h): a preset sets the look, the sliders below the row refine it.
    auto partGlass = [this, &add](const char* id, const char* label, const char* preset, const char* description) {
        const std::string name = preset;
        add({id, label, nullptr, description, "Material > This Part", "", "part_glass",
             [this, name] { runCommand("part_glass", {{"preset", name}}); },
             [this, name] {
                 const PartGlass& g = doc_.activePartInfo().glass;
                 GlassPreset p;
                 return name == "none" ? !g.active() : g.active() && parseGlassPreset(name, p) && std::abs(g.ior - glassPresetIor(p)) < 0.005f;
             },
             nullptr});
    };
    partGlass("part.glass_off", "Off", "none", "The active Part is an ordinary opaque Part again.");
    partGlass("part.glass_water", "Water", "water",
              "Make the active Part water: see-through with an index of 1.33 and a faint blue-green tint that deepens where it is thick. "
              "The view bends the scene behind it by that index (screen space) with Fresnel reflections. Saved in the project and in glTF.");
    partGlass("part.glass_glass", "Glass", "glass",
              "Make the active Part glass: see-through with an index of 1.5. The view bends the scene behind it by that index "
              "(screen space) with Fresnel reflections. Saved in the project and in glTF.");
    partGlass("part.glass_diamond", "Diamond", "diamond",
              "Make the active Part diamond: see-through with an index of 2.42, so its edges mirror the environment strongly. "
              "Fire and caustics are not drawn in the view: the Render Bridge renders those. Saved in the project and in glTF.");
    flag("view.mesh", "Show Mesh", ICON_LC_BOX, "Render", "", &renderSettings_.showMesh, "Draw the sculpt.");
    add({"view.fullscreen", "Fullscreen", ICON_LC_MAXIMIZE, "Fill the screen with SculptForge (again: back to a window).",
         "Render", "F11", "",
         [this] {
             if (cleanView_) { // F11 in Clean view leaves both: a window without its menu bar would be a trap
                 cleanViewWasFullscreen_ = false;
                 setCleanView(false);
                 return;
             }
             SDL_SetWindowFullscreen(window_, !(SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN));
         },
         [this] { return (SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) != 0; }, nullptr});
    add({"view.clean", "Clean view", ICON_LC_SCAN, "Fullscreen with only the 3D view: no menu bar, shelves, trays or status bar (again, or Esc: back).",
         "Render", "Shift+F11", "", [this] { setCleanView(!cleanView_); }, [this] { return cleanView_; },
         [] {
#ifdef __ANDROID__
             return false; // (the touch layout stays as it is)
#else
             return true;
#endif
         }});
    add({"view.splats", "Splats", ICON_LC_SPARKLE, "Show the Gaussian splat capture.", "Render", "", "",
         [this] { renderSettings_.showSplats = !renderSettings_.showSplats; },
         [this] { return renderSettings_.showSplats; }, [this] { return !doc_.splats.empty(); }});
    add({"part.solo", "Solo", ICON_LC_SCAN_EYE, "Show only the active Part (again: show the others).",
         "Tool > Parts", "Alt+S", "part_solo", [this] { runCommand("part_solo"); },
         [this] { return doc_.soloHides(); },
         [this] { return doc_.partCount() > 1; }});
    add({"nav.move", "Move", ICON_LC_HAND, "Drag on this button to pan the view (or Alt+drag the background).",
         "Transform", "", "", nullptr, nullptr, nullptr});
    add({"nav.zoom", "Zoom", ICON_LC_ZOOM_IN, "Drag up and down on this button to zoom (or use the mouse wheel).",
         "Transform", "", "", nullptr, nullptr, nullptr});
    add({"nav.rotate", "Rotate", ICON_LC_ROTATE_3D, "Drag on this button to orbit the view (or drag the background).",
         "Transform", "", "", nullptr, nullptr, nullptr});

    // Files and editing (File / Edit palettes).
    add({"file.import", "Import", ICON_LC_IMPORT, "Add a model file as a new Part.", "Tool", "", "",
         [this] {
             static const SDL_DialogFileFilter filters[] = {
                 {"Models", "obj;fbx;glb;gltf;ply;stl;" SF_BRIDGE_MESH_EXTS ";usda;usd;usdz"}, {"All files", "*"}};
             sf::dialogs::openFile(
                 [](void* user, const char* const* files, int) {
                     if (files && files[0]) static_cast<App*>(user)->queueFile(FileAction::AppendPart, files[0]);
                 },
                 this, window_, filters, 2, nullptr, false);
         },
         nullptr, nullptr});
    add({"file.export", "Export", ICON_LC_UPLOAD,
         "Save the model in a format you pick: OBJ, STL, GLB, USD, FBX and more (the same as File > Import / Export).", "Tool", "", "",
         [this] { exportFormatsRequested_ = true; }, nullptr, nullptr});
    add({"file.watch_usd", "Watch USD file...", nullptr,
         "Open a USD file as Parts and reload them each time the file is saved again (a scene another program keeps saving, a script's "
         "output). A Part you changed here asks first. Local files only.",
         "File", "", "",
         [this] {
             static const SDL_DialogFileFilter filters[] = {{"USD files", "usda;usd;usdz"}, {"All files", "*"}};
             sf::dialogs::openFile(
                 [](void* user, const char* const* files, int) {
                     wakeMainLoop();
                     if (files && files[0]) static_cast<App*>(user)->queueFile(FileAction::WatchUsd, files[0]);
                 },
                 this, window_, filters, 2, nullptr, false);
         },
         nullptr, [this] { return !usdWatch_.active(); }});
    add({"file.stop_watch_usd", "Stop watching USD file", nullptr,
         "Leave the watched USD file's Parts as they are: they no longer reload when it is saved.", "File", "", "",
         [this] { stopUsdWatch(); }, nullptr, [this] { return usdWatch_.active(); }});
    add({"file.export_obj", "Export OBJ...", nullptr, "Save the visible Parts as Wavefront OBJ.", "File", "", "",
         [this] { saveFileDialog(FileAction::SaveObj); }, nullptr, nullptr});
    add({"file.export_lods", "Export LOD Chain...", nullptr, "One GLB per level of detail.", "File", "", "",
         [this] { saveFileDialog(FileAction::ExportLods); }, nullptr, nullptr});
    add({"file.export_usd", "Export USD / USDZ...", nullptr, "OpenUSD for Apple, Omniverse and film pipelines.", "File",
         "", "", [this] { saveFileDialog(FileAction::ExportUsd); }, nullptr, nullptr});
    add({"file.export_fbx_plain", "Export FBX...", nullptr,
         "Save the visible Parts as a plain FBX: UVs, layers as blend shapes, the painted texture beside it; no LODs.",
         "File", "", "", [this] { saveFileDialog(FileAction::ExportFbx); }, nullptr, nullptr});
    add({"file.export_fbx", "Export FBX for Unreal...", nullptr, "FBX sized and named for Unreal Engine, with LODs.",
         "File", "", "", [this] { saveFileDialog(FileAction::ExportUnreal); }, nullptr, nullptr});
    add({"file.save_splats", "Save Splats...", nullptr, "Save the Gaussian splats (PLY, glTF or USD).", "File", "", "",
         [this] { saveFileDialog(FileAction::SaveSplats); }, nullptr, [this] { return !doc_.splats.empty(); }});
    add({"file.quit", "Quit", ICON_LC_LOG_OUT, "Close SculptForge (asks to save changes first).", "File", "Ctrl+Q", "",
         [this] { requestQuit(); }, nullptr, nullptr});
    add({"geometry.remesh", "Voxel Remesh", nullptr,
         "Rebuild as an even surface: merges parts, fixes scans and generated models. Gaps under about a voxel close; wider gaps stay open, so run Fill Holes first (Solidify for a flat shell).",
         "Tool > Remesh", "", "remesh",
         [this] { startVoxelRemesh(); }, nullptr, [this] { return !voxelRemesh_; }});
    // Quick Remesh (#121): Shift+R, and N held while clicking or dragging on the background (quickRemeshDragDown).
    // Neither key is taken in any input style (Input.cpp applyInputStyle).
    add({"geometry.quick_remesh", "Quick Remesh", nullptr,
         "Remesh the active Part at the Voxel Remesh resolution, in the background (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it).",
         "Tool > Remesh", "Shift+R", "",
         [this] {
             if (quickRemeshOn() || quickMenu_.open) quickRemesh(RemeshTrigger::Quick); // (the Quick Menu's button always works)
             else status_ = "Quick Remesh is off: turn it on in Tool > Remesh";
         },
         nullptr, nullptr});
    add({"geometry.quick_remesh_drag", "Quick Remesh (hold and drag)", nullptr,
         "Hold this key and click or drag on the background to remesh the active Part; hold it and drag on the model to refresh "
         "only the stretched triangles under the brush at the Part's detail (on by default in the SculptForge layout, off in "
         "Classic; Tool > Remesh > Quick Remesh switches it).",
         "Tool > Remesh", "N", "",
         [this] {
             const std::string key = actions_.shortcutText("geometry.quick_remesh_drag");
             status_ = !quickRemeshOn() ? "Quick Remesh is off: turn it on in Tool > Remesh"
                       : key.empty()         ? "Quick Remesh: give this a key in Preferences > Hotkeys, then hold it and drag on the background (the model: refresh the topology under the brush)"
                                             : "Quick Remesh: hold " + key + " and click or drag on the background; on the model it refreshes the stretched topology under the brush";
         },
         nullptr, nullptr});
    add({"geometry.to_splats", "Sculpt to Splats", nullptr, "Turn the sculpt into Gaussian splats.", "Splats", "",
         "mesh_to_splats", [this] { runCommand("mesh_to_splats"); }, nullptr, nullptr});
    add({"color.fill", "Fill", ICON_LC_PAINT_BUCKET, "Fill the unmasked area with the colour.", "Color", "",
         "paint_fill", [this] {
             rememberPaintColor(doc_.paintColor);
             runCommand("paint_fill", {{"color", colorToHex(doc_.paintColor)}});
         }, nullptr, nullptr});

    add({"color.eyedropper", "Eyedropper", ICON_LC_PIPETTE,
         "Tap or click the model to take its colour as the paint colour, then go on with the same brush. Works with touch, pen "
         "and mouse. With a mouse, C over the model does the same without the button.",
         "Color", "", "", [this] { setEyedropper(!eyedropperArmed_); }, [this] { return eyedropperArmed_; }, nullptr});

    // The shell itself.
    add({"ui.toggle_shelves", "Shelves", ICON_LC_MAXIMIZE,
         "Hide or show the shelves and trays around the canvas.", "Preferences", "Tab", "",
         [this] {
             // Over a shelf: that shelf alone goes, in any combination with the others. Over the line where one went: that
             // shelf comes back. Anywhere else: what shelf-by-shelf presses hid comes back, else everything hides (as before).
             if (layout_.focusMode) { // (Tab in a clean workspace: the panels come back, as the one key that always did)
                 setFocusMode(false);
                 return;
             }
             const ImVec2 m = ImGui::GetIO().MousePos;
             const CanvasRect* shelves[] = {&shell_.topShelf, &shell_.leftShelf, &shell_.rightShelf, &shell_.bottomShelf};
             static const int kShelfEdges[] = {kEdgeTopShelf, kEdgeLeftShelf, kEdgeRightShelf, kEdgeBottomShelf};
             int over = -1;
             bool onHandle = false;
             if (layout_.shelvesVisible && !layout_.customize)
                 for (int k : {kShelfTop, kShelfLeft, kShelfRight, kShelfBottom}) {
                     const EdgeSlot& h = shell_.edge[kShelfEdges[k]];
                     if (h.present && !h.open && h.hit.contains(m.x, m.y)) over = k, onHandle = true;
                     else if (!onHandle && shelves[k]->w > 0.0f && shelves[k]->h > 0.0f && shelves[k]->contains(m.x, m.y)) over = k;
                 }
             if (over >= 0) {
                 setShelfHidden(over, !onHandle);
                 return;
             }
             if (layout_.shelvesHidden) {
                 layout_.shelvesHidden = 0;
                 for (const bool right : {true, false}) // (the Tool panel folded to its grabber comes back with the shelves)
                     if (!(right ? layout_.rightTray : layout_.leftTray).empty() && !(right ? layout_.rightTrayOpen : layout_.leftTrayOpen)) setTrayOpen(right, true);
             } else {
                 layout_.shelvesVisible = !layout_.shelvesVisible;
                 if (layout_.shelvesVisible && uiPrefs_.preview2027) // (the 2027 preview: a Tool panel folded to its edge line comes back with the shelves, as the line above)
                     for (const bool right : {true, false})
                         if (!(right ? layout_.rightTray : layout_.leftTray).empty() && !(right ? layout_.rightTrayOpen : layout_.leftTrayOpen)) setTrayOpen(right, true);
             }
             updateCameraAspect();
         },
         [this] { return layout_.shelvesVisible; }, nullptr});
    // Focus mode: every shelf, tray and edge grabber out of sight at once, the menu bar stays; the same key (or View > Show all panels)
    // brings them all back as they were (each shelf's own folded state is never touched). Desktop only; a new session never starts in it.
    add({"ui.focus_mode", "Hide all panels", ICON_LC_MAXIMIZE,
         "Hide every shelf, tray and edge grabber for a clean workspace; the menu bar stays. The same key (or View > Show all panels) brings them back as they were.",
         "Render", "Shift+Tab", "", [this] { setFocusMode(!layout_.focusMode); }, [this] { return layout_.focusMode; },
         [this] { return !touchLayout(); }});
    add({"ui.focus_mode_off", "Show all panels", ICON_LC_MAXIMIZE, "Bring every shelf, tray and edge grabber back as they were (Shift+Tab does the same).",
         "Render", "", "", [this] { setFocusMode(false); }, nullptr, [this] { return layout_.focusMode; }});
    // Each shelf on its own (Preferences > Saving & Layouts, the tabs on the canvas edge): any combination, saved with the layout.
    {
        static const char* const kNames[] = {"Top shelf", "Left shelf", "Right shelf", "Bottom shelf"};
        static const char* const kIds[] = {"ui.shelf.top", "ui.shelf.left", "ui.shelf.right", "ui.shelf.bottom"};
        for (int k = 0; k < kShelfCount; ++k)
            add({kIds[k], kNames[k], nullptr, "Show or hide this shelf on its own. Tab over a shelf hides it; its tab on the canvas edge brings it back.",
                 "Preferences", "", "",
                 [this, k] {
                     if (!layout_.shelvesVisible) { // everything was hidden: asking for one shelf brings back that one
                         layout_.shelvesVisible = true;
                         layout_.shelvesHidden = 15 & ~(1 << k);
                         updateCameraAspect();
                     } else {
                         setShelfHidden(k, !(layout_.shelvesHidden & (1 << k)));
                     }
                 },
                 [this, k] { return layout_.shelvesVisible && !(layout_.shelvesHidden & (1 << k)); }, nullptr});
    }
    add({"ui.menu_size", "Menu size", ICON_LC_MENU, "Make the menus smaller or larger: Compact, Normal or Large (Preferences > Interface).",
         "Preferences", "", "",
         [this] {
             auto& open = layout_.openSubpalettes; // (its Interface section has it: open, with Preferences)
             if (std::find(open.begin(), open.end(), "preferences.interface") == open.end()) open.push_back("preferences.interface");
             revealSection_ = "menu_size"; // (drawMenuSizeControls scrolls to itself)
             if (const Action* a = actions().find("ui.palette.preferences"); a && a->run) a->run();
             redrawIn(0.0);
         },
         nullptr, nullptr});
    add({"ui.menus", "Menus", ICON_LC_MENU, "Show or hide the palette bar under the title.", "Preferences", "", "",
         [this] {
             layout_.paletteBarVisible = !layout_.paletteBarVisible;
             noteLayoutChanged();
         },
         [this] { return layout_.paletteBarVisible; }, nullptr});
    add({"ui.tray.left", "Left tray", ICON_LC_PANEL_LEFT, "Open or close the left tray (or click its divider).",
         "Preferences", "", "",
         [this] { setTrayOpen(false, !trayShown(false)); },
         [this] { return layout_.leftTrayOpen; }, nullptr});
    add({"ui.tray.right", "Right tray", ICON_LC_PANEL_RIGHT, "Open or close the right tray (or click its divider).",
         "Preferences", "", "",
         [this] { setTrayOpen(true, !trayShown(true)); },
         [this] { return layout_.rightTrayOpen && (!shell_.narrow || layout_.rightTrayPeek); }, nullptr});
    static const char* const kPresetHelp[] = {
        "Standard layout: Tool palette in the right tray, shelves around the canvas.",
        "Sculpt layout: both trays closed for the largest canvas.",
        "Wide layout: Brush, Stroke and Alpha in the left tray, Tool and Material in the right one.",
    };
    for (int i = 0; i < 3; ++i)
        add({"ui.preset." + std::to_string(i + 1), std::to_string(i + 1), nullptr, kPresetHelp[i], "Preferences > Layout", "",
             "", [this, i] { applyPreset(i); }, nullptr, nullptr});
    // Preferences > Interface > Look: the looks and the two layouts, also from F3 and scripts (ui_look).
    for (int i = 0; i < int(looks::LookId::Count); ++i) {
        const looks::LookId look = looks::LookId(i);
        if (look == looks::LookId::Ember) continue; // the 2027 preview's look: Preferences > Experimental (ui_2027)
        add({std::string("ui.look.") + looks::lookKey(look), std::string("Look: ") + looks::lookName(look), ICON_LC_PALETTE,
             std::string("Switch the interface to the ") + looks::lookName(look) + " look (Preferences > Interface > Look).",
             "Preferences > Interface > Look", "", "",
             [this, i] {
                 uiPrefs_.look.look = i;
                 if (i != 0) setShellLayout(1); // the looks come with the SculptForge layout (Preferences can switch back)
                 lookDirty_ = true;
             },
             [this, i] { return uiPrefs_.look.look == i; }, nullptr});
    }
    add({"ui.layout.sculptforge", "SculptForge layout", ICON_LC_LAYOUT_DASHBOARD,
         "Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf.",
         "Preferences > Interface > Look", "", "", [this] { setShellLayout(1); lookDirty_ = true; },
         [this] { return uiPrefs_.shellLayout == 1; }, nullptr});
    add({"ui.layout.classic", "Classic layout", ICON_LC_LAYOUT_TEMPLATE,
         "The alphabetical palette bar and the two-row top shelf, as experienced sculptors expect.", "Preferences > Interface > Look", "",
         "", [this] { setShellLayout(0); lookDirty_ = true; }, [this] { return uiPrefs_.shellLayout == 0; }, nullptr});
    commands_.add({"ui_look",
                   "Interface look and layout (Preferences > Interface > Look). Only changes how the interface looks.",
                   {{"look", ParamSpec::Type::String, "classic, forge, phosphor or blueprint (default: unchanged).", false},
                    {"scheme", ParamSpec::Type::String,
                     "Forge Terminal's colours: neutral, tokyo_night, catppuccin_mocha, gruvbox_dark, nord, rose_pine, kanagawa or everforest.",
                     false},
                    {"custom", ParamSpec::Type::Bool, "Custom colours on or off (accent, panel and text below; any look).", false},
                    {"accent", ParamSpec::Type::String, "Custom colours: the accent as #rrggbb.", false},
                    {"panel", ParamSpec::Type::String, "Custom colours: the panel background as #rrggbb.", false},
                    {"text", ParamSpec::Type::String, "Custom colours: the text as #rrggbb.", false},
                    {"match_omarchy", ParamSpec::Type::Bool, "Forge Terminal: match the desktop theme (the current Omarchy theme's colours, Linux).", false},
                    {"phosphor", ParamSpec::Type::String, "Phosphor's colour: green or amber.", false},
                    {"effects", ParamSpec::Type::Bool, "Phosphor's scanlines and glow (on the interface only).", false},
                    {"outlines", ParamSpec::Type::String, "The tiled looks' panel borders: off, subtle (the default) or on.", false},
                    {"outline_opacity", ParamSpec::Type::Number, "How strong those borders are, 0-100 (default 100).", false},
                    {"popup_colors", ParamSpec::Type::String, "Pop-up colours: role (the default) or plain.", false},
                    {"layout", ParamSpec::Type::String, "sculptforge or classic (default: the look's, else unchanged).", false},
                    {"card", ParamSpec::Type::Bool, "Show the one-time \"SculptForge has a new look\" card (for tests).", false},
                    {"newer_rows", ParamSpec::Type::Bool, "Show the menu rows added after 0.13.0 (default: by layout).", false},
                    {"view_figure", ParamSpec::Type::Bool, "Show the View Figure in the corner (for tests; default: unchanged).", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       theme::LookSettings& l = uiPrefs_.look;
                       int layoutKind = uiPrefs_.shellLayout;
                       if (a.contains("view_figure")) setShowViewFigure(argBool(a, "view_figure", true));
                       if (a.contains("look")) {
                           const std::string key = argString(a, "look");
                           const looks::LookId id = looks::lookFromKey(key);
                           if (id == looks::LookId::Classic && key != "classic") return {false, "look must be classic, forge, phosphor or blueprint"};
                           if (id == looks::LookId::Ember) return {false, "the Ember look belongs to the 2027 interface: use ui_2027"};
                           l.look = int(id);
                           if (id != looks::LookId::Classic) layoutKind = 1;
                       }
                       if (a.contains("scheme")) {
                           const std::string key = argString(a, "scheme");
                           if (!looks::findScheme(key)) return {false, "Unknown scheme " + key};
                           l.scheme = key;
                       }
                       if (a.contains("custom")) l.custom = argBool(a, "custom", false);
                       for (const auto& [key, field] : {std::pair{"accent", &l.customColours.accent}, std::pair{"panel", &l.customColours.panel},
                                                        std::pair{"text", &l.customColours.text}}) {
                           if (!a.contains(key)) continue;
                           if (!looks::parseHex(argString(a, key), *field)) return {false, std::string(key) + " must be a colour like \"#f0882e\" (quote it in a script: 5e81ac alone reads as a number)"};
                       }
                       if (a.contains("match_omarchy")) l.matchOmarchy = argBool(a, "match_omarchy", false);
                       if (a.contains("phosphor")) l.amber = argString(a, "phosphor") == "amber";
                       if (a.contains("effects")) l.effects = argBool(a, "effects", false);
                       if (a.contains("outlines")) {
                           const std::string o = argString(a, "outlines");
                           if (o != "off" && o != "subtle" && o != "on") return {false, "outlines must be off, subtle or on"};
                           l.outlines = o == "off" ? 0 : o == "on" ? 2 : 1;
                       }
                       if (a.contains("outline_opacity"))
                           l.outlineOpacity = std::clamp(float(argNumber(a, "outline_opacity", 100.0)) / 100.0f, 0.0f, 1.0f);
                       if (a.contains("popup_colors")) {
                           const std::string pc = argString(a, "popup_colors");
                           if (pc != "role" && pc != "plain") return {false, "popup_colors must be role or plain"};
                           l.rolePopups = pc == "role";
                       }
                       if (a.contains("layout")) {
                           const std::string k = argString(a, "layout");
                           if (k != "sculptforge" && k != "classic") return {false, "layout must be sculptforge or classic"};
                           layoutKind = k == "sculptforge" ? 1 : 0;
                       }
                       if (a.contains("newer_rows")) uiPrefs_.newerMenuRows = argBool(a, "newer_rows", false) ? 1 : 0;
                       setShellLayout(layoutKind);
                       lookDirty_ = true;
                       if (a.contains("card")) newLookCard_ = argBool(a, "card", false);
                       return {true, std::string("Look: ") + looks::lookName(looks::LookId(l.look)) +
                                         (layoutKind == 1 ? ", SculptForge layout" : ", Classic layout")};
                   }});
    commands_.add({"ui_2027",
                   "The 2027 interface (Preferences > Interface): the Ember look, Tools and the bar. On by default; off puts "
                   "the Classic look and layout back as they were.",
                   {{"on", ParamSpec::Type::Bool, "Turn the preview on or off (default: unchanged).", false},
                    {"light", ParamSpec::Type::Bool, "The light variant, Daylight Atelier.", false},
                    {"solid", ParamSpec::Type::Bool, "Solid panels instead of tinted glass.", false},
                    {"shelf", ParamSpec::Type::Bool, "Show (true) or fold (false) Tools.", false},
                    {"dock", ParamSpec::Type::Bool, "Show (true) or fold (false) the bar.", false},
                    {"flyout", ParamSpec::Type::String, "Open a family's flyout: build, carve, smooth, move, trim or detail; none closes it.", false},
                    {"left_handed", ParamSpec::Type::Bool, "The left-handed layout (for tests).", false},
                    {"calm", ParamSpec::Type::Bool, "The calm layout (one home for each control; the left rail and the brush row fold). Default on with the preview.", false},
                    {"more_space", ParamSpec::Type::Bool, "More space: every panel away, the dock as one pill (Shift+Tab).", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       if (a.contains("left_handed")) layout_.leftHanded = argBool(a, "left_handed", false);
                       if (a.contains("light")) uiPrefs_.preview2027Light = argBool(a, "light", false);
                       if (a.contains("solid")) uiPrefs_.preview2027Solid = argBool(a, "solid", false);
                       if (a.contains("shelf")) uiPrefs_.preview2027Hidden = argBool(a, "shelf", true) ? (uiPrefs_.preview2027Hidden & ~1) : (uiPrefs_.preview2027Hidden | 1);
                       if (a.contains("dock")) uiPrefs_.preview2027Hidden = argBool(a, "dock", true) ? (uiPrefs_.preview2027Hidden & ~2) : (uiPrefs_.preview2027Hidden | 2);
                       if (a.contains("on")) setPreview2027(argBool(a, "on", false));
                       if (a.contains("calm")) {
                           uiPrefs_.preview2027Calm = argBool(a, "calm", true);
                           setCalm2027(uiPrefs_.preview2027Calm);
                       }
                       if (a.contains("more_space")) setFocusMode(argBool(a, "more_space", false));
                       if (a.contains("flyout")) {
                           const std::string key = argString(a, "flyout");
                           p27_.flyout = -1;
                           for (int f = 0; f < ui2027::kFamilyCount; ++f)
                               if (key == ui2027::familyKey(ui2027::Family(f)) && ui2027::familyHasVariants(ui2027::Family(f))) p27_.flyout = f;
                           if (p27_.flyout < 0 && key != "none") return {false, "flyout must be build, carve, smooth, move, trim, detail or none"};
                       }
                       lookDirty_ = true;
                       return {true, uiPrefs_.preview2027 ? std::string("2027 on") : std::string("2027 off")};
                   }});

    int count = 0;
    const PaletteDef* list = palettes(count);
    for (int i = 0; i < count; ++i) {
        const std::string id = list[i].id;
        add({"ui.palette." + id, list[i].name, list[i].icon,
             std::string("Open the ") + list[i].name + " palette (click its tray icon to keep it in a tray).", "Palettes",
             id == "preferences" ? "Ctrl+," : "", // (Cmd+, on macOS, where apps keep their settings, #111)
             "",
             [this, id] {
                 if (openTrayHolding(id)) return;
                 if (paletteInShownTray(id)) {
                     showInTray(id);
                     return;
                 }
                 int n = 0;
                 const PaletteDef* all = palettes(n);
                 float x = shell_.paletteBar.x + 8.0f * uiScale_;
                 for (int k = 0; k < n && all[k].id != id; ++k) // under its name in the bar
                     x += ImGui::CalcTextSize(all[k].name).x + 2.0f * 8.0f * uiScale_;
                 dropdown_ = id;
                 dropdownX_ = x;
                 openDropdown_ = true;
             },
             nullptr, nullptr});
    }
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

App::SafeInsets App::safeInsets() const {
    if (safeInsetsTest_) return safeInsetsTestValue_;
    SafeInsets in;
    in.t = topInset();
    SDL_Rect safe{};
    int w = 0, h = 0;
    SDL_GetWindowSize(window_, &w, &h);
    if (SDL_GetWindowSafeArea(window_, &safe) && safe.w > 0 && safe.h > 0) {
        in.l = float(std::max(safe.x, 0));
        in.r = float(std::max(w - safe.x - safe.w, 0));
        in.b = float(std::max(h - safe.y - safe.h, 0));
    }
    return in;
}

CanvasRect App::safeRect() const {
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const SafeInsets in = safeInsets();
    return {in.l, in.t, std::max(screen.x - in.l - in.r, 1.0f), std::max(screen.y - in.t - in.b, 1.0f)};
}

float App::topInset() const {
    if (safeInsetsTest_) return safeInsetsTestValue_.t;
    // Laptop camera notches cover the top of a window that fills the screen (MacBooks since 2021).
    if (uiPrefs_.cameraNotch == 2 || hideUi_ || !options_.uiTest.empty() || !options_.recordPath.empty()) return 0.0f;
    // macOS (and any platform that knows) reports the safe area itself.
    SDL_Rect safe{};
    if (SDL_GetWindowSafeArea(window_, &safe) && safe.y > 0) return float(safe.y);
    // Linux on Apple laptops (Asahi): notched MacBooks are 16:10 plus the band beside the notch, so a display
    // taller than 16:10 has that band at its top. Only a window covering the whole display reaches it.
    static const bool appleLaptop = [] {
        std::ifstream f("/proc/device-tree/model", std::ios::binary);
        std::string model((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        return model.find("MacBook") != std::string::npos;
    }();
    SDL_Rect bounds{};
    int ww = 0, wh = 0;
    const SDL_DisplayID display = SDL_GetDisplayForWindow(window_);
    if (!display || !SDL_GetDisplayBounds(display, &bounds)) return 0.0f;
    SDL_GetWindowSize(window_, &ww, &wh);
    const float band = float(bounds.h) - float(bounds.w) * 10.0f / 16.0f;
    const bool coversDisplay = ww >= bounds.w && wh >= bounds.h;
    const bool notched = band > bounds.h * 0.02f && band < bounds.h * 0.06f;
    if (uiPrefs_.cameraNotch == 1) return notched ? band : 32.0f * uiScale_;
    return appleLaptop && notched && coversDisplay ? band : 0.0f;
}

// The camera starts at Camera's defaults, made for a wide window: on a phone held upright the 3D view between the
// shelves is narrower than the model, which then filled it edge to edge (Hameron, Pixel, 11-12: "nothing visible").
// Once the first frame knows the view's shape the starting model is framed into it, when the default view would cut it
// off (a wide desktop window keeps the view it always had). Turning the phone frames it again while nobody moved
// the camera.
void App::fitStartView(bool resized) {
    if (resized) {
        if (!autoFramed_ || camera_.distance != autoFramedDistance_ || camera_.target != autoFramedTarget_) return;
    } else {
        const Camera def;
        if (camera_.distance != def.distance || camera_.target != def.target || camera_.shift != def.shift) return;
    }
    const AABB b = sceneBounds();
    if (!b.valid()) return;
    const glm::vec3 e = b.extent();
    const float half = 0.5f * std::max(e.x, e.y);
    const float halfH = camera_.distance * std::tan(camera_.fovY * 0.5f);
    const float halfW = halfH * std::max(camera_.aspect, 1e-3f);
    if (!resized && half * 1.05f <= std::min(halfH, halfW)) { // fits as it is: left alone, but watched for a turn
        autoFramed_ = true;
        autoFramedDistance_ = camera_.distance;
        autoFramedTarget_ = camera_.target;
        return;
    }
    frameView(b);
    autoFramed_ = true;
    autoFramedDistance_ = camera_.distance;
    autoFramedTarget_ = camera_.target;
}

void App::logWindowGeometry() const {
    int w = 0, h = 0, pw = 0, ph = 0;
    SDL_GetWindowSize(window_, &w, &h);
    SDL_GetWindowSizeInPixels(window_, &pw, &ph);
    SDL_Rect safe{};
    SDL_GetWindowSafeArea(window_, &safe);
    const CanvasRect c = canvasRect();
    SDL_Log("window %dx%d (%dx%d px, density %.2f, display scale %.2f), safe area %d,%d %dx%d, UI scale %.2f, canvas %.0f,%.0f %.0fx%.0f, "
            "palm guard %s",
            w, h, pw, ph, double(SDL_GetWindowPixelDensity(window_)), double(SDL_GetWindowDisplayScale(window_)), safe.x, safe.y,
            safe.w, safe.h, double(uiScale_), double(c.x), double(c.y), double(c.w), double(c.h),
            uiPrefs_.tablet.palmRejection ? "on" : "off");
#ifdef SF_IOS
    const ImGuiIO& io = ImGui::GetIO();
    SDL_Log("window flags 0x%llx, ImGui display %.0fx%.0f scale %.2f,%.2f", static_cast<unsigned long long>(SDL_GetWindowFlags(window_)),
            double(io.DisplaySize.x), double(io.DisplaySize.y), double(io.DisplayFramebufferScale.x), double(io.DisplayFramebufferScale.y));
#endif
}

ShellGeometry App::shellGeometry() const {
    int w = 0, h = 0;
    SDL_GetWindowSize(window_, &w, &h);
    return computeShell(layout_, float(w), float(h), uiScale_, topInset(), shellMetrics());
}

CanvasRect App::canvasRect() const {
    if (replayCanvas_) return *replayCanvas_; // (a held press: the canvas it was drawn in)
    return uiPrefs_.splitView ? splitPaneRect(splitActive_) : wholeCanvasRect();
}

CanvasRect App::wholeCanvasRect() const {
    int w = 0, h = 0;
    SDL_GetWindowSize(window_, &w, &h);
    if (hideUi_) return {0.0f, 0.0f, float(std::max(w, 1)), float(std::max(h, 1))};
    CanvasRect c = computeShell(layout_, float(w), float(h), uiScale_, topInset(), shellMetrics()).canvas;
    // On whole framebuffer pixels, as canvasViewport draws it: with a fractional rect (HiDPI, UI scales) the view
    // was drawn up to half a pixel from where the rays for the brush were cast.
    int pw = 0, ph = 0;
    if (w > 0 && h > 0 && SDL_GetWindowSizeInPixels(window_, &pw, &ph) && pw > 0 && ph > 0) {
        const float sx = float(pw) / float(w), sy = float(ph) / float(h);
        const float x0 = std::round(c.x * sx) / sx, x1 = std::round((c.x + c.w) * sx) / sx;
        const float y0 = std::round(c.y * sy) / sy, y1 = std::round((c.y + c.h) * sy) / sy;
        c = {x0, y0, std::max(x1 - x0, 1.0f / sx), std::max(y1 - y0, 1.0f / sy)};
    }
    return c;
}

glm::vec4 App::freeCanvasArea() const {
    const CanvasRect c = canvasRect();
    if (hideUi_ || c.w < 1.0f || c.h < 1.0f) return glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
    float top = c.y, bottom = c.y + c.h;
    if (libraryBrowser_.open()) { // as drawTimeline places the strip beside it (along the whole canvas's edge: with the
        const CanvasRect whole = wholeCanvasRect(); // view split, it covers only the pane on that edge)
        const float lib = std::min(LibraryBrowser::height(layout_, uiScale_), whole.h);
        if (layout_.libraryBottom) bottom = std::min(bottom, whole.y + whole.h - lib);
        else top = std::max(top, whole.y + lib);
    }
    if (timelineStripY_ >= 0.0f) { // the strip (or its tab) as last drawn
        if (uiPrefs_.timelineTop) top = std::max(top, timelineStripY_ + timelineStripH_);
        else bottom = std::min(bottom, timelineStripY_);
    } else if (!timelineDrawn_) { // not drawn yet (the model at startup): as the bare compact strip will be (margin, row)
        const float h = (6.0f + 2.0f * 3.0f + 20.0f) * uiScale_;
        if (uiPrefs_.timelineTop) top += h;
        else bottom -= h;
    }
    float left = c.x, right = c.x + c.w;
    if (uiPrefs_.preview2027 && calm2027() && touchLayout()) { // the floating panels of the 2027 layout: the dock below, an open Tool Shelf at the side
        if (p27_.dock.h > 0.0f) bottom = std::min(bottom, p27_.dock.y - 8.0f * uiScale_);
        if (phone2027()) { // a phone: above the pill's band, and beside the thumb column
            if (p27_.floorY > 0.0f) bottom = std::min(bottom, p27_.floorY - 8.0f * uiScale_);
            if (p27_.rail.w > 0.0f && p27_.rail.w < 0.6f * c.w) { // the thumb cluster at a side
                const bool onRight = p27_.rail.x > c.x + c.w * 0.5f;
                const float inset = onRight ? c.x + c.w - p27_.rail.x : p27_.rail.x + p27_.rail.w - c.x;
                const bool sideways = c.w > c.h && c.w - 2.0f * inset > 0.3f * c.w; // (the model stays in the middle)
                if (sideways || onRight) right = std::min(right, c.x + c.w - inset);
                if (sideways || !onRight) left = std::max(left, c.x + inset);
            }
        }
        if (p27_.shelf.h > 100.0f * uiScale_ && p27_.shelf.x + p27_.shelf.w < c.x + c.w * 0.5f) left = std::max(left, p27_.shelf.x + p27_.shelf.w);
    }
    // Nothing sensible left (a tiny window): the whole canvas.
    if (bottom - top < c.h * 0.25f) return glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
    return glm::vec4((left - c.x) / c.w, (top - c.y) / c.h, (right - c.x) / c.w, (bottom - c.y) / c.h);
}

void App::frameView(const AABB& box, bool tight) {
    camera_.frame(box, freeCanvasArea(), tight ? Camera::kTightFramePad : 1.1f);
    noteFramed2027();
}

// Every point the view shows, in world space: the corners of each shown Part's triangles that are not hidden (its array's
// copies too), and a box round the splats. `part` >= 0: that Part alone.
void App::forEachShownPoint(int part, const std::function<void(const glm::vec3&)>& fn) const {
    const auto addMesh = [&fn](const Mesh& m, const glm::mat4& t, bool moved) {
        const auto put = [&](uint32_t v) { fn(moved ? glm::vec3(t * glm::vec4(m.positions[v], 1.0f)) : m.positions[v]); };
        if (m.hasHidden()) {
            for (size_t i = 0; i < m.triangles.size(); ++i)
                if (!m.triangleHidden(uint32_t(i))) put(m.triangles[i].x), put(m.triangles[i].y), put(m.triangles[i].z);
        } else {
            for (uint32_t v = 0; v < m.positions.size(); ++v) put(v);
        }
    };
    const std::vector<int> cutters = part < 0 ? hiddenCutters() : std::vector<int>();
    for (int i = 0; i < doc_.partCount(); ++i) {
        if (part >= 0 ? i != part : !doc_.parts[size_t(i)].visible || std::find(cutters.begin(), cutters.end(), i) != cutters.end()) continue;
        const Mesh& m = doc_.partMesh(i);
        if (!m.vertexCount()) continue;
        addMesh(m, doc_.parts[size_t(i)].transform, doc_.parts[size_t(i)].moved());
        for (const glm::mat4& t : partArrayCopies(doc_, i)) addMesh(m, t, true);
    }
    if (part < 0 && !doc_.splats.empty() && renderSettings_.showSplats) {
        const AABB b = doc_.splats.bounds(0.9f);
        if (b.valid())
            for (int c = 0; c < 8; ++c) fn(glm::vec3(c & 1 ? b.max.x : b.min.x, c & 2 ? b.max.y : b.min.y, c & 4 ? b.max.z : b.min.z));
    }
}

// The second F in a row: this view's own angle and lens, as close as the shown geometry's projected outline allows
// (nothing clipped, about 1% of the free area left over on the limiting axis). `part` -1 = every shown Part.
// False when there is nothing to fit.
bool App::frameSilhouette(int part) {
    Camera::SilhouetteFit fit(camera_, freeCanvasArea());
    forEachShownPoint(part, [&fit](const glm::vec3& p) { fit.add(p); });
    return fit.apply(camera_);
}

void App::frameShown(int part, bool tight) {
    glm::vec3 centre;
    float radius;
    doc_.shownSphere(part, centre, radius, hiddenCutters());
    if (part < 0 && !doc_.splats.empty() && renderSettings_.showSplats) { // the splats' main body too
        const AABB s = doc_.splats.bounds(0.9f);
        if (s.valid()) {
            if (radius < 0.0f) centre = s.center(), radius = 0.0f;
            for (int c = 0; c < 8; ++c)
                radius = std::max(radius, glm::length(glm::vec3(c & 1 ? s.max.x : s.min.x, c & 2 ? s.max.y : s.min.y,
                                                                c & 4 ? s.max.z : s.min.z) - centre));
        }
    }
    if (radius < 0.0f) { // nothing shown (everything hidden): the old fit, so F still goes somewhere
        frameView(part < 0 ? sceneBounds() : doc_.partBounds(part), tight);
        return;
    }
    camera_.frameSphere(centre, radius, freeCanvasArea(),
                         tight ? Camera::kTightShownMargin : Camera::kShownMargin);
}

void App::canvasRay(float x, float y, glm::vec3& origin, glm::vec3& dir) const {
    const CanvasRect c = canvasRect();
    camera_.screenRay(x - c.x, y - c.y, c.w, c.h, origin, dir);
}

void App::partRay(float x, float y, glm::vec3& origin, glm::vec3& dir) const {
    const CanvasRect c = canvasRect();
    partCamera().screenRay(x - c.x, y - c.y, c.w, c.h, origin, dir);
}

Renderer::Viewport App::canvasViewport(int fbWidth, int fbHeight) const { return canvasViewportOf(canvasRect(), fbWidth, fbHeight); }

Renderer::Viewport App::canvasViewportOf(const CanvasRect& c, int fbWidth, int fbHeight) const {
    if (hideUi_ && !uiPrefs_.splitView) return {}; // (the whole window; split panes are inset even then)
    int w = 0, h = 0;
    SDL_GetWindowSize(window_, &w, &h);
    if (w <= 0 || h <= 0) return {};
    const float sx = float(fbWidth) / float(w), sy = float(fbHeight) / float(h);
    Renderer::Viewport v;
    v.x = int(std::lround(c.x * sx));
    v.w = std::max(1, int(std::lround((c.x + c.w) * sx)) - v.x);
    const int top = int(std::lround(c.y * sy)), bottom = int(std::lround((c.y + c.h) * sy));
    v.y = fbHeight - bottom;
    v.h = std::max(1, bottom - top);
    v.surround = glm::vec3(theme::shellBg.x, theme::shellBg.y, theme::shellBg.z);
    return v;
}

void App::updateCameraAspect() {
    const CanvasRect c = canvasRect();
    camera_.aspect = c.w / std::max(c.h, 1.0f);
    if (uiPrefs_.splitView) {
        const CanvasRect o = splitPaneRect(1 - splitActive_);
        otherCamera_.aspect = o.w / std::max(o.h, 1.0f);
    }
}

// The one-time "Layout changes save themselves - ..." hint comes from watchLayoutChanges (Config.cpp),
// which compares the layout with the stored one; shell edits only need to change layout_.
void App::noteLayoutChanged() {}

void App::applyPreset(int preset) {
    UiLayout l = standardLayout(uiPrefs_.shellLayout);
    l.customize = layout_.customize;
    l.consoleOpen = layout_.consoleOpen;
    l.consoleHeight = layout_.consoleHeight;
    l.libraryOpen = layout_.libraryOpen;
    l.libraryRows = layout_.libraryRows;
    l.libraryTile = layout_.libraryTile;
    l.libraryTab = layout_.libraryTab;
    l.libraryBottom = layout_.libraryBottom;
    l.leftHanded = layout_.leftHanded;
    l.myPanel = layout_.myPanel; // what you built is not a preset's to change
    static const char* const kNames[] = {"Standard", "Sculpt", "Wide"};
    if (preset == 1) {
        l.leftTrayOpen = l.rightTrayOpen = false;
    } else if (preset == 2) {
        l.leftTrayOpen = true;
        l.leftTray = {"brush", "stroke", "alpha"};
        l.rightTray = {"tool", "material"};
    }
    layout_ = std::move(l);
    collapsedPalettes_.clear();
    dropdown_.clear();
    status_ = std::string("Layout: ") + kNames[std::clamp(preset, 0, 2)]; // (the layout saves itself)
    lastCommandOk_ = true;
}

// A palette that lives in the right tray while that tray is folded away (a touch layout starts that way): asking for it opens the tray.
bool App::openTrayHolding(const std::string& id) {
    if (!touchLayout()) return false; // (a desktop or any narrow window without fingers: the drop-down, as before)
    const std::vector<std::string>& tray = layout_.rightTray;
    if (std::find(tray.begin(), tray.end(), id) == tray.end() || trayShown(true)) return false;
    setTrayOpen(true, true);
    flashPalette_ = id;
    flashStart_ = ImGui::GetTime();
    return true;
}

bool App::paletteInShownTray(const std::string& id) const {
    if (!shell_.shelves) return false; // (every tray hidden, as in focus mode: the menu opens the palette in its drop-down, the way back stays reachable)
    return std::count(layout_.leftTray.begin(), layout_.leftTray.end(), id) ||
           ((!shell_.narrow || (layout_.rightTrayPeek && !layout_.leftTrayOpen)) &&
            std::count(layout_.rightTray.begin(), layout_.rightTray.end(), id));
}

// Open as the layout has it; on a narrow window, as drawn (the right tray is hidden there until asked for).
bool App::trayShown(bool right) const {
    if (!shell_.narrow) return right ? layout_.rightTrayOpen : layout_.leftTrayOpen;
    return (right ? shell_.rightTray : shell_.leftTray).w > 0.0f;
}

// Opens or closes a tray: one tap on its divider, its action, or a palette's header icon. A narrow window (a tablet:
// 760-1000 logical px, upright 450-800) holds one tray at a time and the right one only once asked for, so opening one
// there closes the other, and what the tap changes is what is drawn, not the stored "open" the wide layout keeps.
void App::setTrayOpen(bool right, bool open) {
    if (shell_.narrow) {
        if (right) {
            layout_.rightTrayPeek = open;
            if (open) layout_.rightTrayOpen = true, layout_.leftTrayOpen = false;
            else layout_.rightTrayOpen = false;
        } else {
            layout_.leftTrayOpen = open;
            if (open) layout_.rightTrayPeek = false;
        }
    } else {
        (right ? layout_.rightTrayOpen : layout_.leftTrayOpen) = open;
        layout_.rightTrayPeek = false;
    }
    noteLayoutChanged();
}

void App::removePaletteFromTrays(const std::string& id) {
    for (auto* tray : {&layout_.leftTray, &layout_.rightTray}) tray->erase(std::remove(tray->begin(), tray->end(), id), tray->end());
}

void App::autoCollapseTray(bool right, const std::string& keep) {
    if (!(right ? uiPrefs_.autoCollapseRight : uiPrefs_.autoCollapseLeft)) return;
    for (const std::string& other : right ? layout_.rightTray : layout_.leftTray)
        if (other != keep && std::find(collapsedPalettes_.begin(), collapsedPalettes_.end(), other) == collapsedPalettes_.end())
            collapsedPalettes_.push_back(other);
}

void App::leaveTray(const std::string& id) {
    int side = -1; // 0 left tray, 1 right
    size_t at = 0;
    for (int k = 0; k < 2; ++k) {
        const std::vector<std::string>& tray = k ? layout_.rightTray : layout_.leftTray;
        if (const auto it = std::find(tray.begin(), tray.end(), id); it != tray.end()) side = k, at = size_t(it - tray.begin());
    }
    const bool collapsed = std::count(collapsedPalettes_.begin(), collapsedPalettes_.end(), id) > 0;
    removePaletteFromTrays(id);
    noteLayoutChanged();
    const PaletteDef* def = findPalette(id);
    if (side < 0 || !def) return;
    char text[192];
    std::snprintf(text, sizeof text, tr("%s left the tray"), tr(paletteTitle(*def)));
    showUndoNote(text, [this, id, side, at, collapsed] {
        removePaletteFromTrays(id);
        std::vector<std::string>& tray = side ? layout_.rightTray : layout_.leftTray;
        tray.insert(tray.begin() + std::ptrdiff_t(std::min(at, tray.size())), id);
        if (collapsed) collapsedPalettes_.push_back(id);
        setTrayOpen(side == 1, true);
        flashPalette_ = id;
        flashStart_ = ImGui::GetTime();
        noteLayoutChanged();
    });
}

void App::movePaletteToTray(const std::string& id, bool right) {
    removePaletteFromTrays(id);
    (right ? layout_.rightTray : layout_.leftTray).push_back(id);
    setTrayOpen(right, true);
    collapsedPalettes_.erase(std::remove(collapsedPalettes_.begin(), collapsedPalettes_.end(), id), collapsedPalettes_.end());
    autoCollapseTray(right, id);
    if (dropdown_ == id) {
        dropdown_.clear();
        ImGui::ClosePopupsExceptModals();
    }
    flashPalette_ = id;
    flashStart_ = ImGui::GetTime();
    noteLayoutChanged();
}

// A palette kept in a tray, asked for by name: its tray opens if it is folded away (a flash in a closed tray shows nothing),
// scrolls to it and flashes it. True when the tray had to be opened.
bool App::showInTray(const std::string& id) {
    const bool left = std::find(layout_.leftTray.begin(), layout_.leftTray.end(), id) != layout_.leftTray.end();
    const bool shut = !trayShown(!left);
    if (shut) setTrayOpen(!left, true);
    collapsedPalettes_.erase(std::remove(collapsedPalettes_.begin(), collapsedPalettes_.end(), id), collapsedPalettes_.end());
    flashPalette_ = id;
    flashStart_ = ImGui::GetTime();
    return shut;
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void App::drawCanvasFrame() {
    const CanvasRect c = shell_.canvas;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (theme::look.tiled) { // the 3D view is a tile too: its border just outside it, in the gap
        const float t = std::max(1.0f, std::floor(uiScale_));
        const CanvasRect frame{c.x - t, c.y - t, c.w + 2.0f * t, c.h + 2.0f * t};
        tileFrame(dl, frame, sameRect(c, g_focus));
        return;
    }
    dl->AddRect(ImVec2(c.x - 1.0f, c.y - 1.0f), ImVec2(c.x + c.w + 1.0f, c.y + c.h + 1.0f), theme::u32(theme::canvasBorder));
}

// A shelf or tray folding or opening (not a window resize, a drag or a theme change) eases there instead of jumping: shell_ becomes the
// blend of the regions it left and the ones it is going to (blendShell), and the loop keeps drawing until it arrives (owner 12-10,
// "smooth short fold/unfold"). Reduce motion, a UI test (unless it asks with `shell_motion on`) and the first frame skip it.
void App::animateShell(const ImVec2& window) {
    const bool dragging = layout_.sheetDragH > 0.0f || ImGui::IsMouseDragging(ImGuiMouseButton_Left, 3.0f * uiScale_);
    // What counts as a fold: the shelves Tab hid, the trays, the sheet, Customize, the shelves' master switch.
    const int sig = layout_.shelvesHidden | (layout_.leftTrayOpen ? 16 : 0) | (layout_.rightTrayOpen ? 32 : 0) |
                    (layout_.rightTrayPeek ? 64 : 0) | (layout_.shelvesVisible ? 128 : 0) | (layout_.sheetStep == 1 ? 256 : 0) |
                    (layout_.customize ? 512 : 0) | (layout_.focusMode ? 1024 : 0); // (more space glides too: the 3D view eases to its new room)
    const bool motion = !uiPrefs_.reduceMotion && (options_.uiTest.empty() || shellMotionInTest_) && !cleanView_;
    const bool sameWindow = shellLast_.scale == shell_.scale && shellLast_.canvas.w > 0.0f &&
                            std::fabs((shellLast_.title.w) - shell_.title.w) < 0.5f;
    const double now = ImGui::GetTime();
    if (shellFoldSig_ >= 0 && sig != shellFoldSig_ && motion && sameWindow && !dragging) {
        shellFrom_ = shellLast_; // (mid-way: from where it is now)
        shellAnimStart_ = now;
        shellAnimating_ = true;
    }
    shellFoldSig_ = sig;
    if (shellAnimating_) {
        const float t = float((now - shellAnimStart_) / double(kShellAnimSeconds));
        if (!motion || !sameWindow || t >= 1.0f) {
            shellAnimating_ = false;
            updateCameraAspect(); // (arrived: the camera follows the final canvas)
        } else {
            const ShellGeometry target = shell_;
            shell_ = blendShell(shellFrom_, target, easeOutCubic(t), window.x, window.y);
            redrawIn(0.0);
            updateCameraAspect();
        }
    }
    shellLast_ = shell_;
}

CanvasRect App::clearOfOverlaidShelves(CanvasRect c) const {
    if (!shell_.overlaySides || !shell_.shelves) return c;
    float left = c.x, right = c.x + c.w;
    for (const CanvasRect* r : {&shell_.leftShelf, &shell_.rightShelf}) {
        if (!(r->w > 0.0f && r->h > 0.0f)) continue;
        if (r->x + r->w * 0.5f < c.x + c.w * 0.5f) left = std::max(left, r->x + r->w);
        else right = std::min(right, r->x);
    }
    if (right - left < 0.25f * c.w) return c; // (nothing left to sit in: a phone with both shelves out keeps the whole width)
    return {left, c.y, right - left, c.h};
}

void App::drawShell() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    applyPendingLayoutOp(); // (Revert / Reset / Import asked last frame)
    p27_.captionsCut = 0;
    tickSwitch2027();
    if (!uiPrefs_.preview2027) ++p27_.oldLookFrames; // (2027 from the very first frame: none, on a new install or once switched)
    if (!pendingIniRestore_.empty()) { // Back to my layout: where every ImGui window was (at the top of the frame, none is being drawn)
        const std::string ini = std::move(pendingIniRestore_);
        pendingIniRestore_.clear();
        ImGui::LoadIniSettingsFromMemory(ini.c_str(), ini.size());
    }
    if (lookDirty_) { // Preferences > Interface > Look changed: applied here, outside any pushed style
        lookDirty_ = false;
        applyLook();
    }
    shell_ = computeShell(layout_, vp->Size.x, vp->Size.y, uiScale_, topInset(), shellMetrics());
    if (touchShelfDefaultsPending_) { // a new install on a phone (short side under kPhoneShortSide logical px): the model gets the room, the pills bring the shelves back
        touchShelfDefaultsPending_ = false;
        if (std::min(vp->Size.x, vp->Size.y) / uiScale_ < shell::kPhoneShortSide) {
            layout_.shelvesHidden |= vp->Size.x > vp->Size.y ? 15 : 6; // held sideways every shelf, upright the two sides (the brush row stays)
            noteLayoutChanged();
            updateCameraAspect();
            shell_ = computeShell(layout_, vp->Size.x, vp->Size.y, uiScale_, topInset(), shellMetrics());
        }
    }
    animateShell(vp->Size);
    {
        const ImVec2 m = ImGui::GetIO().MousePos;
        g_focus = {};
        for (const CanvasRect* r : {&shell_.title, &shell_.paletteBar, &shell_.benchBar, &shell_.topShelf, &shell_.leftShelf, &shell_.rightShelf,
                                    &shell_.bottomShelf, &shell_.leftTray, &shell_.rightTray, &shell_.console, &shell_.canvas})
            if (r->w > 0.0f && r->h > 0.0f && r->contains(m.x, m.y)) g_focus = *r;
        focusRect_ = g_focus;
    }
    if (shell_.notchBand.h > 0.0f) // the band beside the camera: plain shell colour, so it reads as part of the bezel
        ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(shell_.notchBand.w, shell_.notchBand.h),
                                                      theme::u32(theme::shellBg));
    // Splats arriving (file, command or AI agent) bring their palette into the right tray.
    if (doc_.splatsVersion != seenSplatsVersion_) {
        seenSplatsVersion_ = doc_.splatsVersion;
        if (!doc_.splats.empty() && std::count(layout_.leftTray.begin(), layout_.leftTray.end(), "splats") +
                                            std::count(layout_.rightTray.begin(), layout_.rightTray.end(), "splats") ==
                                        0)
            layout_.rightTray.push_back("splats");
    }
    if (status_ != statusShown_) {
        statusShown_ = status_;
        statusSince_ = ImGui::GetTime();
        if (!lastCommandOk_) redrawIn(6.05); // the error colour below goes after 6 s, idle or not
    }
    if (cleanView_) return; // Clean view: only the 3D view (the pop-ups and overlays are drawn by the caller)
    drawLookChrome();
    drawCanvasFrame();
    if (sculptForgeLayout()) drawStatusBar(shell_);
    else drawTitleStrip(shell_);
    if (layout_.paletteBarVisible && !sculptForgeLayout()) drawPaletteBar(shell_);
    if (shell_.benchBar.h > 0.0f) drawBenchBar(shell_.benchBar);
    if (shell_.shelves) {
        const CanvasRect* shelves[] = {&shell_.topShelf, &shell_.leftShelf, &shell_.rightShelf, &shell_.bottomShelf};
        for (int k : {kShelfTop, kShelfLeft, kShelfRight, kShelfBottom})
            if (shelves[k]->w > 0.0f && shelves[k]->h > 0.0f) drawShelf(k, *shelves[k]); // empty: hidden (#139)
        if (shell_.leftTray.w > 0.0f) drawTray(false, shell_.leftTray);
        if (shell_.rightTray.w > 0.0f) drawTray(true, shell_.rightTray);
        drawDivider(false, shell_.leftDivider);
        drawDivider(true, shell_.rightDivider);
    }
    if (sculptForgeLayout()) drawTaskMenu();
    else drawPaletteDropdown();
    drawPhoneMenu();
    finishShelfDrag();
    finishMyPanelDrag();
}

void App::drawTitleStrip(const ShellGeometry& g) {
    const float s = uiScale_;
    if (!beginShellWindow("##TitleStrip", g.title, theme::shellBg, ImVec2(8.0f * s, 0.0f))) {
        ImGui::End();
        return;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float h = g.title.h;
    dl->AddLine(ImVec2(g.title.x, g.title.y + h - 1.0f), ImVec2(g.title.x + g.title.w, g.title.y + h - 1.0f),
                theme::u32(theme::border));
    const float textY = std::floor((h - ImGui::GetTextLineHeight()) * 0.5f);
    const float buttonH = h - 6.0f * s;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f * s, (buttonH - ImGui::GetFontSize()) * 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f * s, 0.0f));

    // App mark and name.
    barSpans_.clear(); // (UI tests check that nothing overlaps)
    { // the cube app icon (the same in every look), a little taller than the name
        const float m = std::round(std::min(ImGui::GetFontSize() * 1.3f, h - 4.0f * s));
        ImGui::SetCursorPos(ImVec2(8.0f * s, std::floor((h - m) * 0.5f)));
        brand::appMarkItem(m);
    }
    const float brandX = ImGui::GetItemRectMin().x;
    ImGui::SameLine(0.0f, 6.0f * s);
    ImGui::SetCursorPosY(textY);
    if (fontBold_) ImGui::PushFont(fontBold_);
    ImGui::TextUnformatted(tr("SculptForge"));
    if (fontBold_) ImGui::PopFont();
    barSpans_.push_back({brandX, ImGui::GetItemRectMax().x});
    const float nameEnd = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x; // (the cursor is on the next line)

    // Right-aligned controls: the support heart, QuickSave, layout presets, Menus, search. Measured first. A window
    // too narrow for it all (1024 px at 200 % UI scale) never overlaps: things give way in this order: the heart, the
    // version, the layout presets, Save Snapshot, the search field (to its icon), Send to Maya, then the document name.
    const ImGuiStyle& st = ImGui::GetStyle();
    auto buttonW = [&](const char* label) { return ImGui::CalcTextSize(label, nullptr, true).x + st.FramePadding.x * 2.0f; };
    bool quickSave = actions_.find("file.quicksave") != nullptr;
    bool maya = !uiPrefs_.mayaFolder.empty(); // the Maya bridge is on (#42): one click sends back
    bool presets = true, docName = true;
    bool heart = supportHeartShown(); // Help > Support SculptForge (a member's badge); no room needed for it
    const float heartW = buttonH;
    float searchW = 150.0f * s;
    // Minimise and close, at the far right: only in a desktop window (iPad and Android apps are full screen: no window).
    const bool windowButtons = !touchLayout();
    const float windowButtonW = windowButtons ? buttonH + 6.0f * s : 0.0f;
    const bool mayaLink = mayaLink_ != nullptr; // the Maya Live link is on: its ember chip turns it off
    const std::string linkLabel = std::string(ICON_LC_RADIO " ") + tr("Live link on") + "##mayalink.chip";
    std::string name = doc_.path.empty() ? std::string(tr("Untitled"))
                                         : fileNameUtf8(doc_.path);
    if (unsaved()) name += " *";
    auto rightWidth = [&] {
        float w = searchW + buttonW(tr(ICON_LC_MENU " Menus")) + 8.0f * s + 10.0f * s + (windowButtons ? 2.0f * windowButtonW + 2.0f * s : 0.0f);
        if (presets) w += 3.0f * (buttonH + 2.0f * s) + 10.0f * s;
        if (heart) w += heartW + 8.0f * s;
        if (quickSave) w += buttonW(tr("Save Snapshot")) + 8.0f * s;
        if (maya) w += buttonW((std::string(ICON_LC_SEND "  ") + tr("Send to Maya")).c_str()) + 8.0f * s;
        if (mayaLink) w += buttonW(linkLabel.c_str()) + 8.0f * s;
        return w;
    };
    auto fits = [&] { return nameEnd + (docName ? 16.0f * s + buttonW(name.c_str()) : 0.0f) + 14.0f * s + rightWidth() + 8.0f * s <= g.title.w; };
    { // the heart goes first: before the version beside the name gives way
        const ShownVersion v = appShownVersion();
        if (fontSmall_) ImGui::PushFont(fontSmall_);
        const float versionW = 6.0f * s + ImGui::CalcTextSize(v.number.c_str()).x +
                               (v.tag.empty() ? 0.0f : ImGui::CalcTextSize(v.tag.c_str()).x + 4.0f * s);
        if (fontSmall_) ImGui::PopFont();
        if (nameEnd + versionW + 16.0f * s + buttonW(name.c_str()) + 14.0f * s + rightWidth() + 8.0f * s > g.title.w) heart = false;
    }
    if (!fits()) presets = false;
    if (!fits()) quickSave = false;
    if (!fits()) searchW = buttonH + 4.0f * s;
    if (!fits()) maya = false;
    if (!fits()) docName = false;
    const float rightX = g.title.w - 8.0f * s - rightWidth();

    // The version, small and dim beside the name (support screenshots); a beta's or a dev build's tag in the accent.
    // The first thing a narrow window drops.
    if (presets) {
        const ShownVersion v = appShownVersion();
        if (fontSmall_) ImGui::PushFont(fontSmall_);
        const float numW = ImGui::CalcTextSize(v.number.c_str()).x;
        const float tagW = v.tag.empty() ? 0.0f : ImGui::CalcTextSize(v.tag.c_str()).x + 4.0f * s;
        if (nameEnd + 6.0f * s + numW + tagW + 16.0f * s + buttonW(name.c_str()) + 14.0f * s < rightX) {
            const float y = std::floor((h - ImGui::GetTextLineHeight()) * 0.5f) + 1.0f * s;
            ImGui::SameLine(0.0f, 6.0f * s);
            ImGui::SetCursorPosY(y);
            ImGui::TextDisabled("%s", v.number.c_str());
            const float vx = ImGui::GetItemRectMin().x;
            if (!v.tag.empty()) {
                ImGui::SameLine(0.0f, 4.0f * s);
                ImGui::SetCursorPosY(y);
                ImGui::TextColored(theme::accent, "%s", v.tag.c_str());
            }
            barSpans_.push_back({vx, ImGui::GetItemRectMax().x});
        }
        if (fontSmall_) ImGui::PopFont();
    }

    // Document name; click saves.
    if (docName) {
        ImGui::SameLine(0.0f, 16.0f * s);
        ImGui::SetCursorPosY((h - buttonH) * 0.5f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::headerHover);
        if (ImGui::Button((name + "##docname").c_str(), ImVec2(0, buttonH))) saveProjectAs(false);
        ImGui::PopStyleColor(2);
        ui::HelpTextKey(*this, "Project", "file.save", "Click to save the project. * means it has unsaved changes.", "Title");
        barSpans_.push_back({ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().x});
    }

    // Info readout and the status message, elided to fit: secondary, so in the 12 px font.
    ImGui::SameLine(0.0f, 14.0f * s);
    const float infoX = ImGui::GetCursorPosX();
    ImFont* const regularFont = ImGui::GetFont();
    size_t tris = 0, verts = 0;
    for (int i = 0; i < doc_.partCount(); ++i) {
        tris += doc_.partMesh(i).triangleCount();
        verts += doc_.partMesh(i).vertexCount();
    }
    char info[256];
    std::snprintf(info, sizeof info, tr("Verts %s   Tris %s   Part %s (%d/%d)   Layer %s%s%s"),
                  shortCount(verts).c_str(), shortCount(tris).c_str(), doc_.activePartInfo().name.c_str(),
                  doc_.activePart + 1, doc_.partCount(),
                  doc_.activeLayer >= 0 && doc_.activeLayer < int(doc_.mesh.layers.size())
                      ? doc_.mesh.layers[size_t(doc_.activeLayer)].name.c_str()
                      : tr("Base"),
                  doc_.splats.empty() ? "" : tr("   Splats "), doc_.splats.empty() ? "" : shortCount(doc_.splats.size()).c_str());
    if (renderer_.coarsePreviewOnly()) { // (a mesh over the triangle budget whose full detail won't fit a still frame)
        std::strncat(info, "   ", sizeof info - std::strlen(info) - 1);
        std::strncat(info, tr("Preview detail"), sizeof info - std::strlen(info) - 1);
    }
    if (renderSettings_.unlit) { // the mode stays in view while it is on (#168)
        std::strncat(info, "   ", sizeof info - std::strlen(info) - 1);
        std::strncat(info, tr("Unlit"), sizeof info - std::strlen(info) - 1);
    }
    // A dense character (Chinese, Japanese, Korean: a Part named 頭, or those UIs' labels) is a grey smudge at 12 px: that
    // readout takes the regular face; Latin keeps the small one, so its line is as it was.
    ImFont* const infoFont = hasWideText(info) ? regularFont : fontSmall_;
    if (infoFont) ImGui::PushFont(infoFont);
    infoFontPx_ = ImGui::GetFontSize();
    ImGui::SetCursorPosY(std::floor((h - ImGui::GetTextLineHeight()) * 0.5f));
    // The frame rate gets a fixed-width slot, refreshed twice a second: a number that changes width every frame
    // would make everything after it (the status message) jitter.
    if (ImGui::GetTime() - fpsShownAt_ > 0.5 || fpsShown_ < 0.0f) {
        fpsShown_ = ImGui::GetIO().Framerate;
        fpsShownAt_ = ImGui::GetTime();
    }
    char fps[32];
    std::snprintf(fps, sizeof fps, "%.0f fps", fpsShown_);
    const float fpsSlot = ImGui::CalcTextSize("0000 fps").x;
    const float avail = rightX - infoX - 16.0f * s;
    const float infoW = ImGui::CalcTextSize(info).x + 18.0f * s + fpsSlot;
    if (infoW < avail) {
        ImGui::TextDisabled("%s", info);
        ImGui::SameLine(0.0f, 18.0f * s);
        const float slotX = ImGui::GetCursorPosX();
        ImGui::SetCursorPosX(slotX + fpsSlot - ImGui::CalcTextSize(fps).x); // right-aligned in the slot
        ImGui::TextDisabled("%s", fps);
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::SetCursorPosX(slotX + fpsSlot);
        // A navigation hold key down (Preferences > Navigation): its move, in the accent colour, until it is let go.
        const std::string hold = navHoldLabel();
        const std::string msg = layout_.customize ? std::string(tr("Customize: Ctrl+Alt+drag to move or remove items"))
                                : !hold.empty()   ? hold
                                                  : std::string(tr(status_));
        statusCut_ = false;
        if (!msg.empty() && avail - infoW > 60.0f * s) {
            // The status message is what just happened, so it stands out from the readout: the regular font, in
            // the bright text colour (still elided to the space the small-font readout leaves).
            ImGui::SameLine(0.0f, 20.0f * s);
            if (infoFont) ImGui::PopFont();
            ImGui::SetCursorPosY(std::floor((h - ImGui::GetTextLineHeight()) * 0.5f));
            const bool error = !layout_.customize && !lastCommandOk_ && ImGui::GetTime() - statusSince_ < 6.0;
            ImGui::PushStyleColor(ImGuiCol_Text, layout_.customize || !hold.empty() ? theme::accent : error ? theme::danger : theme::textBright);
            const std::string shownMsg = elide(ImGui::GetFont(), msg, avail - infoW - 20.0f * s);
            statusCut_ = shownMsg != msg;
            ImGui::TextUnformatted(shownMsg.c_str());
            ImGui::PopStyleColor();
            const ImVec2 noteA = ImGui::GetItemRectMin(), noteC = ImGui::GetItemRectMax();
            const bool benchNote = !uiPrefs_.benchTabs && msg.rfind(tr("Bench:"), 0) == 0; // "Bench: Sculpt" (no tabs to show it)
            if (benchNote) { // a click on it lists the Benches (and brings the tabs back)
                ImGui::SetCursorScreenPos(noteA);
                if (ImGui::InvisibleButton("##bench.note", ImVec2(noteC.x - noteA.x, noteC.y - noteA.y))) ImGui::OpenPopup("##bench.chiplist");
                if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ui::HelpText("Bench", nullptr, "The Bench you work on: tap to switch to another stage of your work (Sculpt, Paint, Pose, "
                                               "Topology, Render or your own). Every tool stays in the menus and search.", "Benches");
                benchListPopup(ImVec2(noteA.x, noteC.y));
            } else if (ImGui::IsItemHovered() && msg.size() > 40) {
                ImGui::SetTooltip("%s", msg.c_str());
            }
            if (infoFont) ImGui::PushFont(infoFont);
        }
    } else if (avail > 40.0f * s) {
        ImGui::TextDisabled("%s", elide(ImGui::GetFont(), info, avail).c_str());
    }
    if (infoFont) ImGui::PopFont();

    // QuickSave, the layout presets and Menus are small dark chips with readable labels: buttons, but quieter than
    // the shelves (Menus on is an option: raised grey with an underline). 1 2 3 are segments of one control.
    ImGui::SetCursorPos(ImVec2(rightX, (h - buttonH) * 0.5f));
    ImGui::PushStyleColor(ImGuiCol_Button, theme::toggleOff);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::toggleOffHover);
    ImGui::PushStyleColor(ImGuiCol_Text, theme::textOff);
    if (heart) {
        drawSupportHeart(ImVec2(ImGui::GetWindowPos().x + rightX, ImGui::GetWindowPos().y + (h - buttonH) * 0.5f), heartW, dl);
        ImGui::SameLine(0.0f, 8.0f * s);
    }
    if (mayaLink) {
        ImGui::PushStyleColor(ImGuiCol_Button, theme::accent);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::accentHover);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.05f, 0.03f, 1.0f));
        if (ImGui::Button(linkLabel.c_str(), ImVec2(0, buttonH))) stopMayaLink();
        ImGui::PopStyleColor(3);
        ui::HelpText("Live link on", nullptr, "Click to turn the Maya Live link off.", "Top bar");
        ImGui::SameLine(0.0f, 8.0f * s);
    }
    if (maya) {
        ui::ActionButton(*this, "file.send_maya", ImVec2(0, buttonH), ui::Look::IconLabel);
        ImGui::SameLine(0.0f, 8.0f * s);
    }
    if (quickSave) {
        ui::ActionButton(*this, "file.quicksave", ImVec2(0, buttonH));
        ImGui::SameLine(0.0f, 8.0f * s);
    }
    for (int i = 1; i <= 3 && presets; ++i) {
        ui::ActionButton(*this, ("ui.preset." + std::to_string(i)).c_str(), ImVec2(buttonH + 2.0f * s, buttonH));
        ui::HelpAction(*this, ("ui.preset." + std::to_string(i)).c_str());
        ImGui::SameLine(0.0f, i < 3 ? 1.0f * s : 8.0f * s); // 10 px in all, as rightWidth counts
    }
    const float controlsX = ImGui::GetCursorScreenPos().x; // (Live link, Send to Maya, Save Snapshot and 1 2 3 start at rightX)
    ui::ActionButton(*this, "ui.menus", ImVec2(0, buttonH), ui::Look::IconLabel);
    ImGui::PopStyleColor(3);
    ImGui::SameLine(0.0f, 8.0f * s);
    // Search: a field-looking button that opens the command palette (F3).
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool clicked = ImGui::InvisibleButton("##search", ImVec2(searchW, buttonH));
        const bool hovered = ImGui::IsItemHovered();
        dl->AddRectFilled(p, ImVec2(p.x + searchW, p.y + buttonH), theme::u32(hovered ? theme::frameHover : theme::frame), theme::rounding(3.0f * s));
        if (searchW < 150.0f * s) { // a narrow window: just the icon
            ui::CentredGlyph(dl, nullptr, p, ImVec2(p.x + searchW, p.y + buttonH), theme::u32(theme::textDim), ICON_LC_SEARCH);
        } else {
            const float ty = p.y + (buttonH - ImGui::GetFontSize()) * 0.5f;
            dl->AddText(ImVec2(p.x + 7.0f * s, ty), theme::u32(theme::textDim), tr(ICON_LC_SEARCH "  Search"));
            const ImVec2 kw = ImGui::CalcTextSize("F3");
            dl->AddText(ImVec2(p.x + searchW - kw.x - 7.0f * s, ty), theme::u32(theme::textDim, 0.8f), "F3");
        }
        if (clicked) {
            if (const Action* a = actions_.find("ui.command_palette"); a && a->run) a->run();
        }
        ui::HelpTextKey(*this, "Search", "ui.command_palette", "Find any command, brush or material by name and run it.", "Title");
    }
    // Window controls: minimise, and close (asks to save changes first). None on a full-screen touch app.
    ImGui::SameLine(0.0f, 10.0f * s);
    for (int k = 0; k < (windowButtons ? 2 : 0); ++k) {
        const bool close = k == 1;
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool clicked = ImGui::InvisibleButton(close ? "Close##window" : "Minimize##window", ImVec2(windowButtonW, buttonH));
        const bool hovered = ImGui::IsItemHovered();
        if (hovered)
            dl->AddRectFilled(p, ImVec2(p.x + windowButtonW, p.y + buttonH),
                              theme::u32(close ? theme::danger : theme::frameHover), theme::rounding(3.0f * s));
        const char* glyph = close ? ICON_LC_X : ICON_LC_MINUS;
        ui::CentredGlyph(dl, nullptr, p, ImVec2(p.x + windowButtonW, p.y + buttonH),
                         theme::u32(hovered && close ? theme::text : theme::textDim), glyph);
        if (close) {
            if (clicked) requestQuit();
            ui::HelpAction(*this, "file.quit");
        } else {
            if (clicked) SDL_MinimizeWindow(window_);
            ui::HelpText("Minimize", nullptr, "Minimize the SculptForge window.", "Title");
        }
        if (!close) ImGui::SameLine(0.0f, 2.0f * s);
    }
    barSpans_.push_back({ImGui::GetWindowPos().x + rightX, controlsX}); // the chips left of Menus
    barSpans_.push_back({controlsX, ImGui::GetItemRectMax().x});          // Menus, search, window buttons
    ImGui::PopStyleVar(2);
    ImGui::End();
}

bool App::benchChipMode() const {
    if (!sculptForgeLayout() || !(benchTabsShown() || bench2027Base())) return false;
    int w = 0, h = 0;
    SDL_GetWindowSize(window_, &w, &h);
    const float sc = std::max(uiScale_, 0.01f);
    return float(w) / sc < 760.0f || float(h) / sc < 560.0f;
}

float App::benchBarHeight() const {
    if (!benchTabsShown() || cleanView_ || benchChipMode() || bench2027Base()) return 0.0f; // (the 2027 row lives in the menu bar)
#if defined(__ANDROID__) || defined(SDL_PLATFORM_IOS)
    return 48.0f; // fingers: 48 dp tap targets
#else
    return benchTouch_ ? 48.0f : shell::kBenchBarH;
#endif
}

// The Bench tabs (Benches.h): one per Bench, icon and name, the active one lit with the accent underline; + for a new
// one or a shared file. A right-click or a long press (finger, pen) on a tab opens its menu: rename, duplicate,
// reset, save as file, delete. A window too narrow for every name shows the icons, the active tab keeps its name.
void App::drawBenchBar(const CanvasRect& r) {
    const float s = uiScale_;
    if (!beginShellWindow("##BenchBar", r, theme::shellBg, ImVec2(0.0f, 0.0f))) {
        ImGui::End();
        return;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddLine(ImVec2(r.x, r.y + r.h - 0.5f), ImVec2(r.x + r.w, r.y + r.h - 0.5f), theme::u32(theme::border));
    const float pad = 12.0f * s, gap = 2.0f * s, iconGap = 6.0f * s;
    const float tabH = r.h - 1.0f;
    ImFont* font = ImGui::GetFont();
    const float fs = ImGui::GetFontSize();
    auto width = [&](const char* text) { return font->CalcTextSizeA(fs, FLT_MAX, 0.0f, text).x; };
    std::vector<std::string> names;
    float full = 0.0f, icons = 0.0f;
    for (const Bench& b : benches_.benches) {
        names.push_back(benchShownName(b));
        const BenchDef* def = findBuiltinBench(b.id);
        const float iw = width(def ? def->icon : ICON_LC_STAR);
        full += 2.0f * pad + iw + iconGap + width(names.back().c_str()) + gap;
        icons += 2.0f * pad + iw + gap;
    }
    const float plusW = tabH;
    const bool compact = 8.0f * s + full + plusW > r.w; // icons only, the active tab keeps its name
    float x = r.x + 8.0f * s;
    const ImGuiIO& io = ImGui::GetIO();
    std::string pick, menu;
    for (size_t i = 0; i < benches_.benches.size(); ++i) {
        const Bench& b = benches_.benches[i];
        const BenchDef* def = findBuiltinBench(b.id);
        const char* icon = def ? def->icon : ICON_LC_STAR;
        const bool active = b.id == benches_.active;
        const bool label = !compact || active;
        const float w = 2.0f * pad + width(icon) + (label ? iconGap + width(names[i].c_str()) : 0.0f);
        if (x + w > r.x + r.w - plusW) break; // (never over the +; the menus and Ctrl+number still reach it)
        ImGui::SetCursorScreenPos(ImVec2(x, r.y));
        const std::string id = names[i] + "##bench." + b.id;
        const bool pressed = ImGui::InvisibleButton(id.c_str(), ImVec2(w, tabH), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        const bool hovered = ImGui::IsItemHovered();
        const bool held = ImGui::IsItemActive() && io.MouseDownDuration[0] > 0.5f && io.MouseDragMaxDistanceSqr[0] < 100.0f * s * s;
        ImGui::LogText("%s", names[i].c_str());
        if ((pressed && ImGui::IsMouseReleased(ImGuiMouseButton_Right)) || (held && benchMenu_.empty())) {
            menu = b.id;
            ImGui::ClearActiveID();
        } else if (pressed && !held) {
            if (active) menu = b.id; // the active tab again: its menu (no right button on a finger or pen)
            else pick = b.id;
        }
        const ImVec2 a = ImGui::GetItemRectMin(), c = ImGui::GetItemRectMax();
        if (active) dl->AddRectFilled(a, c, theme::u32(theme::panelBg));
        else if (hovered) dl->AddRectFilled(a, c, theme::u32(theme::headerHover, 0.7f));
        if (active) dl->AddRectFilled(ImVec2(a.x, c.y - 2.0f * s), c, theme::u32(theme::accent));
        const ImU32 col = theme::u32(active ? theme::textBright : hovered ? theme::text : theme::textDim);
        const float ty = std::floor(a.y + (tabH - fs) * 0.5f);
        dl->AddText(font, fs, ImVec2(a.x + pad, ty), active ? theme::u32(theme::accent) : col, icon);
        if (label) dl->AddText(font, fs, ImVec2(a.x + pad + width(icon) + iconGap, ty), col, names[i].c_str());
        const std::string help = std::string(def ? tr(def->help) : tr("Your own Bench: its trays and shelves as you left them.")) + " " +
                                 tr("Click it again (or right-click) to rename, duplicate, reset or share it. Every tool stays in the menus and F3.");
        ui::HelpText(names[i].c_str(), nullptr, help.c_str(), "Benches");
        x += w + gap;
    }
    // + : a new Bench (a copy of this one) or a shared file.
    ImGui::SetCursorScreenPos(ImVec2(x + 4.0f * s, r.y));
    const bool plus = ImGui::InvisibleButton("New Bench##bench.new", ImVec2(plusW, tabH));
    {
        const ImVec2 a = ImGui::GetItemRectMin(), c = ImGui::GetItemRectMax();
        const bool hovered = ImGui::IsItemHovered();
        if (hovered) dl->AddRectFilled(a, c, theme::u32(theme::headerHover, 0.7f));
        const ImVec2 ts = ImGui::CalcTextSize(ICON_LC_PLUS);
        dl->AddText(ImVec2(std::floor((a.x + c.x - ts.x) * 0.5f), std::floor((a.y + c.y - ts.y) * 0.5f)),
                    theme::u32(hovered ? theme::textBright : theme::textDim), ICON_LC_PLUS);
        ui::DelayedTooltip(tr("A Bench of your own (a copy of this one), or open a Bench file someone shared."));
    }
    if (plus) ImGui::OpenPopup("##bench.plus");
    if (ImGui::BeginPopup("##bench.plus")) {
        if (ImGui::MenuItem(tr(ICON_LC_COPY "  New Bench from this one"))) newBench();
        if (ImGui::MenuItem(tr(ICON_LC_LAYOUT_GRID "  New Bench with every tool"))) newBench("", true);
        if (ImGui::MenuItem(tr(ICON_LC_UPLOAD "  Open Bench file..."))) importBenchDialog();
        ImGui::EndPopup();
    }
    benchMenuPopup(menu);
    ImGui::End();
    if (!pick.empty()) switchBench(pick);
}

void App::benchMenuPopup(const std::string& menu) {
    const float s = uiScale_;
    if (!menu.empty()) {
        benchMenu_ = menu;
        const Bench* b = findBench(menu);
        benchRename_ = b ? benchShownName(*b) : std::string();
        ImGui::OpenPopup("##bench.menu");
    }
    if (ImGui::BeginPopup("##bench.menu")) {
        Bench* b = findBench(benchMenu_);
        if (!b) {
            ImGui::CloseCurrentPopup();
        } else {
            ImGui::TextDisabled("%s", benchShownName(*b).c_str());
            if (!b->builtIn()) {
                char buf[64];
                std::snprintf(buf, sizeof buf, "%s", benchRename_.c_str());
                ImGui::SetNextItemWidth(200.0f * s);
                if (ImGui::InputText("##bench.rename", buf, sizeof buf)) benchRename_ = buf;
                if (ImGui::IsItemDeactivatedAfterEdit() && !benchRename_.empty()) {
                    b->name = benchRename_.substr(0, 40);
                    noteLayoutChanged();
                }
                ImGui::SameLine();
                ImGui::TextDisabled("%s", tr("Name"));
            }
            const std::string id = benchMenu_;
            if (ImGui::MenuItem(tr(ICON_LC_COPY "  Duplicate"))) newBench(id);
            if (ImGui::MenuItem(tr(ICON_LC_ROTATE_CCW "  Reset this Bench"))) resetBench(id);
            if (ImGui::MenuItem(tr(ICON_LC_DOWNLOAD "  Save Bench as file..."))) exportBenchDialog(id);
            if (!b->builtIn() && ImGui::MenuItem(tr(ICON_LC_TRASH_2 "  Delete this Bench"))) deleteBench(id);
            ImGui::Separator();
            if (ImGui::MenuItem(tr(ICON_LC_EYE_OFF "  Hide the Bench tabs"))) {
                uiPrefs_.benchTabs = false;
                status_ = "Bench tabs hidden - View > Bench tabs brings them back";
                updateCameraAspect();
            }
        }
        ImGui::EndPopup();
    } else {
        benchMenu_.clear();
    }
}

float App::drawBenchChip(float x, float y, float h) {
    const float s = uiScale_;
    const Bench* active = findBench(benches_.active);
    if (!active) return x;
    const BenchDef* def = findBuiltinBench(active->id);
    const char* icon = def ? def->icon : ICON_LC_STAR;
    const std::string name = benchShownName(*active);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float pad = 10.0f * s;
    const float w = pad + ImGui::CalcTextSize(icon).x + 6.0f * s + ImGui::CalcTextSize(name.c_str()).x + 6.0f * s +
                    ImGui::CalcTextSize(ICON_LC_CHEVRON_DOWN).x + pad;
    ImGui::SetCursorScreenPos(ImVec2(x, y));
    const bool pressed = ImGui::InvisibleButton((name + "##bench.chip").c_str(), ImVec2(w, h));
    const bool hovered = ImGui::IsItemHovered();
    ImVec2 a = ImGui::GetItemRectMin(), c = ImGui::GetItemRectMax();
    if (touchLayout()) { // (what is seen: about 32 pt, the menu text's row; what is tapped: the whole height, 44 pt)
        const float seen = std::min(h, ImGui::GetFontSize() + 11.0f * s);
        a.y = std::floor(a.y + (h - seen) * 0.5f);
        c.y = a.y + seen;
    }
    const float ph = c.y - a.y;
    const bool ember = bench2027Base(); // (the 2027 layout: the same Ember pill as the Bench row's active Bench)
    if (ember) {
        dl->AddRectFilled(a, c, theme::u32(theme::accent, hovered ? 1.0f : 0.92f), theme::rounding(ph * 0.5f));
    } else {
        dl->AddRectFilled(a, c, theme::u32(hovered ? theme::headerHover : theme::header, 0.9f), theme::rounding(4.0f * s));
        dl->AddRectFilled(ImVec2(a.x + 4.0f * s, c.y - 2.0f * s), ImVec2(c.x - 4.0f * s, c.y), theme::u32(theme::accent));
    }
    if (touchLayout()) dl->AddRect(a, c, theme::u32(theme::accent, 0.6f), theme::rounding(4.0f * s), 0, std::max(1.0f, 1.5f * s)); // (no hover on a finger: an outline says it is a button)
    const float ty = std::floor(a.y + (ph - ImGui::GetFontSize()) * 0.5f);
    float tx = a.x + pad;
    dl->AddText(ImVec2(tx, ty), theme::u32(ember ? theme::textOnAccent : theme::accent), icon);
    tx += ImGui::CalcTextSize(icon).x + 6.0f * s;
    dl->AddText(ImVec2(tx, ty), theme::u32(ember ? theme::textOnAccent : theme::textBright), name.c_str());
    tx += ImGui::CalcTextSize(name.c_str()).x + 6.0f * s;
    dl->AddText(ImVec2(tx, ty), theme::u32(ember ? theme::textOnAccent : touchLayout() ? theme::textBright : theme::textDim), ICON_LC_CHEVRON_DOWN);
    ImGui::LogText("%s", name.c_str());
    ui::HelpText("Bench", nullptr, "The Bench you work on: tap to switch to another stage of your work (Sculpt, Paint, Pose, "
                                   "Topology, Render or your own). Every tool stays in the menus and search.", "Benches");
    if (pressed) ImGui::OpenPopup("##bench.chiplist");
    benchListPopup(ImVec2(a.x, c.y));
    return c.x;
}

// The 2027 layout's Bench row (calm): in the menu bar after the menus. The active Bench is an Ember pill with its name, the others are icons
// (name on hover and in the list), + a new one or a shared file; a right-click or a long press on a Bench: rename, duplicate, reset, share,
// delete; drag one of your own Benches to put it elsewhere among yours (the built-ins keep their order). Folded (a narrow bar, More space):
// the one pill that opens the list. Returns its right edge.
float App::drawBenchStrip2027(float x, float y, float h, bool full) {
    const float s = uiScale_;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImGuiIO& io = ImGui::GetIO();
    // The divider: the group is a thing apart from the menus (their Sculpt, Paint and Render are not these).
    dl->AddLine(ImVec2(std::floor(x) + 0.5f, y + 3.0f * s), ImVec2(std::floor(x) + 0.5f, y + h - 3.0f * s), theme::u32(theme::tileBorder));
    x += 8.0f * s;
    if (!full) {
        benchStripCellW_ = 0.0f;
        benchStripH_ = h;
        return drawBenchChip(x, y, h);
    }
    const float cellW = std::max(touchLayout() ? 44.0f : 26.0f, 26.0f) * s, pad = 10.0f * s, iconGap = 6.0f * s;
    benchStripCellW_ = cellW;
    benchStripH_ = h;
    ImFont* font = ImGui::GetFont();
    const float fs = ImGui::GetFontSize();
    std::string pick, menu;
    struct Cell { size_t i; float x, w; };
    std::vector<Cell> cells;
    float cx = x;
    for (size_t i = 0; i < benches_.benches.size(); ++i) {
        const bool active = benches_.benches[i].id == benches_.active;
        const BenchDef* def = findBuiltinBench(benches_.benches[i].id);
        const float w = active ? 2.0f * pad + ImGui::CalcTextSize(def ? def->icon : ICON_LC_STAR).x + iconGap +
                                     ImGui::CalcTextSize(benchShownName(benches_.benches[i]).c_str()).x
                               : cellW;
        cells.push_back({i, cx, w});
        cx += w;
    }
    int dropAt = -1; // while one of your own is dragged: the place it would take
    if (!benchDrag_.empty()) {
        float best = 1e9f;
        for (const Cell& c : cells) {
            if (benches_.benches[c.i].builtIn()) continue;
            const float d = std::abs(io.MousePos.x - (c.x + c.w * 0.5f));
            if (d < best) { best = d; dropAt = int(c.i); }
        }
    }
    for (const Cell& c : cells) {
        const Bench& b = benches_.benches[c.i];
        const BenchDef* def = findBuiltinBench(b.id);
        const char* icon = def ? def->icon : ICON_LC_STAR;
        const std::string name = benchShownName(b);
        const bool active = b.id == benches_.active;
        ImGui::SetCursorScreenPos(ImVec2(c.x, y));
        const std::string id = name + "##bench." + b.id;
        const bool pressed = ImGui::InvisibleButton(id.c_str(), ImVec2(c.w, h), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        const bool hovered = ImGui::IsItemHovered();
        const bool held = ImGui::IsItemActive() && io.MouseDownDuration[0] > 0.5f && io.MouseDragMaxDistanceSqr[0] < 100.0f * s * s;
        ImGui::LogText("%s", name.c_str());
        if (ImGui::IsItemActive() && !b.builtIn() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 6.0f * s)) benchDrag_ = b.id;
        const bool dragged = benchDrag_ == b.id;
        if (dragged) {
            // (a drag is no click: nothing to pick or open; the drop is settled after the loop, wherever the button is let go)
        } else if ((pressed && ImGui::IsMouseReleased(ImGuiMouseButton_Right)) || (held && benchMenu_.empty())) {
            menu = b.id;
            ImGui::ClearActiveID();
        } else if (pressed && !held) {
            if (active) menu = b.id; // the active one again: its menu (a finger or pen has no right button)
            else pick = b.id;
        }
        if (dragged) benchDragTo_ = dropAt;
        const ImVec2 a = ImGui::GetItemRectMin(), e = ImGui::GetItemRectMax();
        if (active) dl->AddRectFilled(a, e, theme::u32(theme::accent), theme::rounding(h * 0.5f));
        else if (hovered || dragged) dl->AddRectFilled(a, e, theme::u32(theme::headerHover, 0.8f), theme::rounding(h * 0.5f));
        const ImU32 col = theme::u32(active ? theme::textOnAccent : hovered ? theme::textBright : theme::textDim);
        const float ty = std::floor(a.y + (h - fs) * 0.5f);
        const float iw = ImGui::CalcTextSize(icon).x;
        if (active) {
            dl->AddText(font, fs, ImVec2(a.x + pad, ty), col, icon);
            dl->AddText(font, fs, ImVec2(a.x + pad + iw + iconGap, ty), col, name.c_str());
        } else {
            dl->AddText(font, fs, ImVec2(std::floor(a.x + (c.w - iw) * 0.5f), ty), col, icon);
        }
        const std::string title = std::string(tr("Bench:")) + " " + name;
        const std::string help = std::string(def ? tr(def->help) : tr("Your own Bench: its trays and shelves as you left them.")) + " " +
                                 tr("Click it again (or right-click) to rename, duplicate, reset or share it. Every tool stays in the menus and F3.");
        ui::DelayedTooltip((title + "\n" + help).c_str()); // (a tooltip only: the status line would repeat the Bench pill)
    }
    if (dropAt >= 0 && benchDragTo_ >= 0 && !benchDrag_.empty()) { // the insert mark, on the near side of the Bench it would pass
        for (const Cell& c : cells)
            if (int(c.i) == dropAt) {
                const float mx = io.MousePos.x < c.x + c.w * 0.5f ? c.x : c.x + c.w;
                dl->AddRectFilled(ImVec2(mx - 1.0f * s, y), ImVec2(mx + 1.0f * s, y + h), theme::u32(theme::accent));
            }
    }
    if (!benchDrag_.empty() && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) { // let go: the Bench takes the place it hovered, or none
        if (benchDragTo_ >= 0) reorderBench(benchDrag_, benchDragTo_);
        benchDrag_.clear();
        benchDragTo_ = -1;
    }
    // + : a new Bench (a copy of this one) or a shared file.
    ImGui::SetCursorScreenPos(ImVec2(cx + 2.0f * s, y));
    const bool plus = ImGui::InvisibleButton("New Bench##bench.new", ImVec2(cellW, h));
    {
        const ImVec2 a = ImGui::GetItemRectMin(), e = ImGui::GetItemRectMax();
        const bool hovered = ImGui::IsItemHovered();
        if (hovered) dl->AddRectFilled(a, e, theme::u32(theme::headerHover, 0.8f), theme::rounding(h * 0.5f));
        const ImVec2 ts = ImGui::CalcTextSize(ICON_LC_PLUS);
        dl->AddText(ImVec2(std::floor((a.x + e.x - ts.x) * 0.5f), std::floor((a.y + e.y - ts.y) * 0.5f)),
                    theme::u32(hovered ? theme::textBright : theme::textDim), ICON_LC_PLUS);
        ui::HelpText("New Bench", nullptr, "A Bench of your own (a copy of this one), or open a Bench file someone shared.", "Benches");
    }
    if (plus) ImGui::OpenPopup("##bench.plus");
    if (ImGui::BeginPopup("##bench.plus")) {
        if (ImGui::MenuItem(tr(ICON_LC_COPY "  New Bench from this one"))) newBench();
        if (ImGui::MenuItem(tr(ICON_LC_LAYOUT_GRID "  New Bench with every tool"))) newBench("", true);
        if (ImGui::MenuItem(tr(ICON_LC_UPLOAD "  Open Bench file..."))) importBenchDialog();
        ImGui::EndPopup();
    }
    benchMenuPopup(menu);
    if (!pick.empty()) switchBench(pick);
    return cx + 2.0f * s + cellW;
}

// The list the chip opens (also from the Classic title strip's "Bench:" note): every Bench, then this Bench's menu, new ones
// and the tabs' own switch. Drawn in the window that opened "##bench.chiplist".
void App::benchListPopup(ImVec2 at) {
    const float s = uiScale_;
    std::string pick, menu;
    ImGui::SetNextWindowPos(at);
    // Compact (owner 12-20: it covered the iPad): one short line per Bench, only as wide as its longest label, about a quarter of the
    // view high (never under four and a half rows); the rest scrolls, by finger too.
    const float rowH = touchLayout() ? 36.0f * s : std::round(ImGui::GetFontSize() * 1.6f);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, std::max(4.5f * rowH, 0.27f * ImGui::GetIO().DisplaySize.y)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f * s, 4.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f * s, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
    if (ImGui::BeginPopup("##bench.chiplist")) {
        ImGui::SetWindowFontScale(0.9f);
        for (const Bench& b : benches_.benches) {
            const BenchDef* d = findBuiltinBench(b.id);
            const std::string label = std::string(d ? d->icon : ICON_LC_STAR) + "  " + benchShownName(b) + "##benchrow." + b.id;
            if (ImGui::Selectable(label.c_str(), b.id == benches_.active, ImGuiSelectableFlags_NoPadWithHalfSpacing,
                                  ImVec2(0.0f, rowH)))
                pick = b.id; // (no half-spacing pad: the active row's fill is the row, artist-qa 12-06)
        }
        ImGui::Separator();
        if (ImGui::Selectable(tr(ICON_LC_SETTINGS "  This Bench..."), false, 0, ImVec2(0, rowH))) menu = benches_.active;
        if (ImGui::Selectable(tr(ICON_LC_COPY "  New Bench from this one"), false, 0, ImVec2(0, rowH))) newBench();
        if (ImGui::Selectable(tr(ICON_LC_LAYOUT_GRID "  New Bench with every tool"), false, 0, ImVec2(0, rowH))) newBench("", true);
        if (ImGui::Selectable(tr(ICON_LC_UPLOAD "  Open Bench file..."), false, 0, ImVec2(0, rowH))) importBenchDialog();
        if (!uiPrefs_.benchTabs) {
            ImGui::Separator();
            if (ImGui::Selectable(tr("Bench tabs"), false, 0, ImVec2(0, rowH))) {
                uiPrefs_.benchTabs = true;
                updateCameraAspect();
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(3);
    benchMenuPopup(menu);
    if (!pick.empty()) switchBench(pick);
}

void App::drawPaletteBar(const ShellGeometry& g) {
    const float s = uiScale_;
    if (!beginShellWindow("##PaletteBar", g.paletteBar, theme::shellBg, ImVec2(8.0f * s, 0.0f))) {
        ImGui::End();
        return;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddLine(ImVec2(g.paletteBar.x, g.paletteBar.y + g.paletteBar.h - 1.0f),
                ImVec2(g.paletteBar.x + g.paletteBar.w, g.paletteBar.y + g.paletteBar.h - 1.0f), theme::u32(theme::border));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f * s, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
    int count = 0;
    const PaletteDef* list = palettes(count);
    // File and Edit first and Help last, where every other desktop app has them, the rest A to Z in between.
    // classic purists can switch to strict alphabetical order in Preferences > Interface.
    std::vector<int> order;
    if (!uiPrefs_.alphabeticalPalettes)
        for (const char* first : {"file", "edit"})
            for (int i = 0; i < count; ++i)
                if (std::string_view(list[i].id) == first) order.push_back(i);
    int help = -1;
    for (int i = 0; i < count; ++i) {
        if (!uiPrefs_.alphabeticalPalettes && std::string_view(list[i].id) == "help") help = i; // last, as usual
        else if (std::string_view(list[i].id) == "mypanel" && layout_.myPanel.empty() && !paletteInShownTray("mypanel") &&
                 dropdown_ != "mypanel")
            continue; // (empty and not in use: off the bar, which is full on a tablet; Edit > My Panel opens it)
        else if (std::find(order.begin(), order.end(), i) == order.end()) order.push_back(i);
    }
    if (help >= 0) order.push_back(help);
    for (size_t k = 0; k < order.size(); ++k) {
        const int i = int(k);
        const PaletteDef& p = list[order[k]];
        const bool inTray = paletteInShownTray(p.id);
        const bool open = dropdown_ == p.id;
        ImGui::PushStyleColor(ImGuiCol_Button, open ? theme::header : ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::headerHover);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, theme::header);
        ImGui::PushStyleColor(ImGuiCol_Text, inTray ? theme::accent : open ? theme::textHover : theme::text);
        const bool gap = !uiPrefs_.alphabeticalPalettes && (k == 2 || (help >= 0 && k + 1 == order.size()));
        if (i) ImGui::SameLine(0.0f, gap ? 10.0f * s : -1.0f); // small gaps after File, Edit and before Help
        const std::string label = std::string(tr(p.name)) + "##palette." + p.id;
        // While a drop-down is open, the click that closes it (ImGui swallows that one) opens another palette
        // when it lands on that palette's name, as in a menu bar; on the open palette's own name it just closes.
        const bool pressed = ImGui::Button(label.c_str(), ImVec2(0, g.paletteBar.h - 1.0f));
        const bool switchTo = !dropdown_.empty() && !open && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
                              ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup);
        if (pressed || switchTo) {
            if (openTrayHolding(p.id)) { // (its tray opened)
            } else if (inTray) {
                showInTray(p.id);
            } else if (!open) {
                dropdown_ = p.id;
                dropdownX_ = ImGui::GetItemRectMin().x;
                openDropdown_ = true;
            }
        }
        ImGui::PopStyleColor(4);
        ui::HelpAction(*this, ("ui.palette." + std::string(p.id)).c_str());
    }
    ImGui::PopStyleVar(3);
    ImGui::End();
}

// ---------------------------------------------------------------------------
// Looks and the SculptForge layout (Preferences > Interface > Look)
// ---------------------------------------------------------------------------

// Clean view: fullscreen, then the shell draws nothing but the 3D view (shellMetrics, drawShell). Leaving puts the window
// back as it was; the trays, shelves and menu bar were never changed. Esc leaves too (App::onKey, after every other use of it).
void App::setCleanView(bool on) {
    if (on == cleanView_) return;
    cleanView_ = on;
    const bool full = (SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) != 0;
    if (on) {
        cleanViewWasFullscreen_ = full;
        if (!full) SDL_SetWindowFullscreen(window_, true);
        dropdown_.clear(); // (a menu open under the bar goes with it)
        openDropdown_ = false;
#ifdef __ANDROID__
        toastInViewport(tr("Tap with four fingers to leave Clean view"), 2.5); // (no Esc key on a touch screen)
#else
        std::string key = "Esc";
        const std::vector<Chord> chords = parseChords(actions_.shortcutText("view.clean"));
        if (!chords.empty()) key = chordText(chords.front());
        std::string hint = tr("Press %s to leave Clean view");
        if (const size_t at = hint.find("%s"); at != std::string::npos) hint.replace(at, 2, key);
        toastInViewport(hint, 2.0);
#endif
    } else {
        viewportToast_.clear(); // (the "Press ... to leave" note goes with it)
        if (!cleanViewWasFullscreen_ && full) SDL_SetWindowFullscreen(window_, false);
    }
    updateCameraAspect();
    redrawIn(0.0);
}

// The band at the window's bottom the system keeps for itself and the shell stays out of: the iPad's home indicator, Android's navigation bar (its swipe
// up leaves the app, so a tile there would be hit by half of it). UI tests: home_indicator PX.
float App::homeIndicatorInset() const {
    if (homeIndicatorTest_ >= 0.0f) return homeIndicatorTest_;
#if defined(SF_IOS) || defined(__ANDROID__) // (Android: the gesture bar or the 3-button bar, when the window runs under it; 0 when the window ends above it)
    return safeInsets().b;
#else
    return 0.0f;
#endif
}

ShellMetrics App::shellMetrics() const {
    const float gap = theme::look.tiled ? theme::look.gap : 0.0f;
    if (sculptForgeLayout()) {
        ShellMetrics m = sculptForgeMetrics(gap);
        m.bare = cleanView_;
        m.noShelves = phone2027();
        m.benchBarH = benchBarHeight();
        m.bottomInset = homeIndicatorInset();
        m.overlaySides = touchLayout();
        if (touchLayout() && bench2027Base()) m.titleH = std::max(m.titleH, 52.0f); // (the Bench pill is the only Bench switcher on touch: a 44 pt target inside the bar)
        if (phone2027()) m.titleH = std::max(m.titleH, 64.0f); // (File and Save, 52 dp)
        if (libraryBrowser_.open() && !cleanView_) m.libraryH = LibraryBrowser::height(layout_, uiScale_); // (overlaid side shelves start below it)
        if (touchLayout() && !shell_.narrow) m.rightDividerW = shell::kTouchDividerW; // (a narrow window: the handle floats over the canvas, drawTrayHandle)
        if (calm2027() && !phone2027() && gap <= 0.0f) { // the tool row and the view rail are the right panel's header
            bool view = false, wide = false;
            for (const std::string& id : layout_.rightShelf) {
                if (id == "sep") continue;
                if (foldsIntoView(id, true)) view = true;
                else if (id.rfind("control:", 0) == 0 || id.rfind("widget.tile.", 0) == 0 || id == "widget.color") wide = true;
                else ++m.headerRail;
            }
            m.headerRail = wide ? 0 : m.headerRail + (view ? 1 : 0); // (a slider or a tile on the rail: it needs its column)
            if (touchLayout()) m.headerCell = m.headerRailRowH = 44.0f, m.headerTopH = 52.0f;
        }
        return m;
    }
    ShellMetrics m;
    m.bare = cleanView_;
    m.noShelves = phone2027();
    m.benchBarH = benchBarHeight();
    m.bottomInset = homeIndicatorInset();
    m.overlaySides = touchLayout();
    if (libraryBrowser_.open() && !cleanView_) m.libraryH = LibraryBrowser::height(layout_, uiScale_); // (overlaid side shelves start below it)
    if (touchLayout() && !shell_.narrow) m.rightDividerW = shell::kTouchDividerW; // (a narrow window: the handle floats over the canvas, drawTrayHandle)
    m.gap = gap;
    if (gap > 0.0f) m.dividerW = 0.0f; // the gaps beside the trays are the dividers
    return m;
}

namespace {
// `from` moved to another shell layout: that layout's standard shelves; the trays, the console and the Library stay.
UiLayout relayout(const UiLayout& from, int layoutKind) {
    UiLayout l = standardLayout(layoutKind);
    l.customize = from.customize;
    l.leftTray = from.leftTray;
    l.rightTray = from.rightTray;
    l.leftTrayOpen = from.leftTrayOpen;
    l.rightTrayOpen = from.rightTrayOpen;
    l.rightTrayPeek = from.rightTrayPeek;
    l.leftTrayWidth = from.leftTrayWidth;
    l.rightTrayWidth = from.rightTrayWidth;
    l.leftShelfWidth = from.leftShelfWidth;
    l.sheetStep = from.sheetStep;
    l.openSubpalettes = from.openSubpalettes;
    l.consoleOpen = from.consoleOpen;
    l.consoleHeight = from.consoleHeight;
    l.libraryOpen = from.libraryOpen;
    l.libraryRows = from.libraryRows;
    l.libraryTile = from.libraryTile;
    l.libraryTab = from.libraryTab;
    l.libraryBottom = from.libraryBottom;
    l.leftHanded = from.leftHanded;
    l.shelfTiles = from.shelfTiles;
    return l;
}
} // namespace

void App::setShellLayout(int layoutKind) {
    layoutKind = std::clamp(layoutKind, 0, 1);
    if (uiPrefs_.shellLayout == layoutKind) return;
    const int before = uiPrefs_.shellLayout;
    uiPrefs_.shellLayout = layoutKind;
    layout_ = relayout(layout_, layoutKind);
    // The preference saves itself (#117): the saved layout follows it, or the next start would pair the new
    // layout kind with the old kind's shelves.
    if (storedLayout_.isObject()) {
        UiLayout stored;
        std::string err;
        if (fromJson(storedLayout_, stored, err, before)) storedLayout_ = toJson(relayout(stored, layoutKind));
    }
    dropdown_.clear();
    updateCameraAspect();
}

void App::applyLook() {
    std::string message;
    // From a fresh style: the looks set colours and some sizes, and ScaleAllSizes on the style of an earlier call
    // would scale what they leave alone once more each time (the minimum window size grew until the Sculpt
    // Timeline strip covered the axis gizmo at 2400x1350).
    const float hoverDelay = ImGui::GetStyle().HoverDelayNormal; // Preferences > Interface (Ui.cpp)
    ImGui::GetStyle() = ImGuiStyle();
    ImGui::GetStyle().HoverDelayNormal = hoverDelay;
    theme::LookSettings lookNow = uiPrefs_.look;
    if (uiPrefs_.preview2027) { // the 2027 preview (Ui2027.cpp) wears the Ember look; the saved look is left as it is for when it goes off
        lookNow.look = int(looks::LookId::Ember);
        lookNow.emberLight = uiPrefs_.preview2027Light;
        lookNow.custom = false;
    }
    theme::applyLook(lookNow, &message);
    {
        ImGuiStyle& st = ImGui::GetStyle();
        const ImGuiStyle unscaled = st;
        st.ScaleAllSizes(uiScale_);
        if (uiScale_ < 1.0f) { // below 100 %: the room around the text shrinks less than the text (UiScale.h)
            const float pad = compactPadScale(uiScale_);
            st.FramePadding = ImVec2(std::round(unscaled.FramePadding.x * pad), std::round(unscaled.FramePadding.y * pad));
            st.ScrollbarSize = std::round(unscaled.ScrollbarSize * pad);
            st.GrabMinSize = std::round(unscaled.GrabMinSize * pad);
            st.TouchExtraPadding = ImVec2(std::round(unscaled.TouchExtraPadding.x * pad), std::round(unscaled.TouchExtraPadding.y * pad));
        }
    }
    const bool mono = theme::look.monoLabels || theme::look.monoAll;
    if (fontInterSmall_) {
        fontSmall_ = mono && fontMonoSmall_ ? fontMonoSmall_ : fontInterSmall_;
        fontTiny_ = mono && fontMonoTiny_ ? fontMonoTiny_ : fontInterTiny_;
        fontBold_ = mono && fontMonoBold_ ? fontMonoBold_ : fontInterBold_;
    }
    ImGui::GetIO().FontDefault = theme::look.monoAll && fontMono_ ? fontMono_ : nullptr; // nullptr: Inter, the first font
    ImVec4 centre, edge; // the 3D view's gradient background (a flat background the user picked stays as it is)
    theme::lookViewportGradient(centre, edge);
    renderSettings_.gradientCentre = glm::vec3(centre.x, centre.y, centre.z);
    renderSettings_.gradientEdge = glm::vec3(edge.x, edge.y, edge.z);
    if (!message.empty()) {
        status_ = message;
        lastCommandOk_ = false;
    }
    updateCameraAspect();
    redrawIn(0.0);
}

// The wallpaper in a tiled look's gaps, and Phosphor's optional effects. Nothing here ever covers the 3D view.
void App::drawLookChrome() {
    if (!theme::look.tiled) return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float W = vp->Size.x, H = vp->Size.y, s = uiScale_;
    const CanvasRect& c = shell_.canvas;
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    const ImU32 wall = theme::u32(theme::gapBg);
    // Four bands around the canvas.
    bg->AddRectFilled(ImVec2(0, 0), ImVec2(W, c.y), wall);
    bg->AddRectFilled(ImVec2(0, c.y + c.h), ImVec2(W, H), wall);
    bg->AddRectFilled(ImVec2(0, c.y), ImVec2(c.x, c.y + c.h), wall);
    bg->AddRectFilled(ImVec2(c.x + c.w, c.y), ImVec2(W, c.y + c.h), wall);
    if (theme::look.headers == theme::LookStyle::Headers::Grid) { // drafting paper in the gaps
        const float step = 12.0f * s;
        const ImU32 fine = theme::u32(theme::accent, 0.07f), major = theme::u32(theme::accent, 0.16f);
        auto outsideCanvas = [&](float x0, float y0, float x1, float y1) { return x1 <= c.x || x0 >= c.x + c.w || y1 <= c.y || y0 >= c.y + c.h; };
        for (int i = 0; float(i) * step < W; ++i) {
            const float x = std::floor(float(i) * step) + 0.5f;
            const ImU32 col = i % 5 == 0 ? major : fine;
            if (outsideCanvas(x, 0, x + 1, H)) bg->AddLine(ImVec2(x, 0), ImVec2(x, H), col);
            else {
                bg->AddLine(ImVec2(x, 0), ImVec2(x, c.y), col);
                bg->AddLine(ImVec2(x, c.y + c.h), ImVec2(x, H), col);
            }
        }
        for (int i = 0; float(i) * step < H; ++i) {
            const float y = std::floor(float(i) * step) + 0.5f;
            const ImU32 col = i % 5 == 0 ? major : fine;
            if (outsideCanvas(0, y, W, y + 1)) bg->AddLine(ImVec2(0, y), ImVec2(W, y), col);
            else {
                bg->AddLine(ImVec2(0, y), ImVec2(c.x, y), col);
                bg->AddLine(ImVec2(c.x + c.w, y), ImVec2(W, y), col);
            }
        }
    }
    if (theme::look.glow && theme::look.outlines == 2 && g_focus.w > 0.0f) { // a soft phosphor bloom around the focused tile, in the gap
        for (int k = 1; k <= 4; ++k) {
            const float d = float(k) * s;
            bg->AddRect(ImVec2(g_focus.x - d, g_focus.y - d), ImVec2(g_focus.x + g_focus.w + d, g_focus.y + g_focus.h + d),
                        theme::u32(theme::accent, 0.28f / float(k)), 0.0f, 0, 1.0f * s);
        }
    }
    if (theme::look.scanlines) { // over the chrome (shells, menus, pop-ups), never over the 3D view
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        const float step = std::max(2.0f, std::floor(3.0f * s));
        const ImU32 line = IM_COL32(0, 0, 0, 46);
        for (float y = 0.5f; y < H; y += step) {
            if (y < c.y || y > c.y + c.h) fg->AddLine(ImVec2(0, y), ImVec2(W, y), line);
            else {
                fg->AddLine(ImVec2(0, y), ImVec2(c.x - 1.0f, y), line);
                fg->AddLine(ImVec2(c.x + c.w + 1.0f, y), ImVec2(W, y), line);
            }
        }
    }
}

namespace {

std::string upper(std::string s) {
    for (auto& c : s) c = char(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

struct StatusModule {
    const char* icon;
    std::string label; // "brush"
    std::string value; // "Clay"
    bool mode = false; // the mode block (filled with the accent)
};

} // namespace

namespace {
std::string navHoldLabelText(int move) {
    switch (move) {
    case 0: return upper(tr("Hold to orbit"));
    case 1: return upper(tr("Hold to pan"));
    case 2: return upper(tr("Hold to zoom"));
    default: return {};
    }
}
} // namespace

std::string App::navHoldLabel() const { return navHoldLabelText(navHoldMove_); }

void App::drawStatusBar(const ShellGeometry& g) {
    const float s = uiScale_;
    if (!beginShellWindow("##TitleStrip", g.title, theme::shellBg, ImVec2(0.0f, 0.0f))) {
        ImGui::End();
        return;
    }
    if (phone2027()) { // a phone: File, the name and whether it is saved, Save (PhoneMenu.cpp)
        drawPhoneStrip(g);
        ImGui::End();
        return;
    }
    using Status = theme::LookStyle::Status;
    const Status style = theme::look.status == Status::Plain ? Status::Modules : theme::look.status;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 o(g.title.x, g.title.y);
    const float h = g.title.h;
    const float inset = theme::look.tiled ? std::max(1.0f, std::floor(s)) : 0.0f; // inside the tile border
    if (!theme::look.tiled)
        dl->AddLine(ImVec2(o.x, o.y + h - 1.0f), ImVec2(o.x + g.title.w, o.y + h - 1.0f), theme::u32(theme::border));
    if (theme::look.headers == theme::LookStyle::Headers::Grid) { // Blueprint: the bar is a drawing's title block
        const float step = 6.0f * s;
        for (float x = o.x + step; x < o.x + g.title.w; x += step)
            dl->AddLine(ImVec2(std::floor(x) + 0.5f, o.y + inset), ImVec2(std::floor(x) + 0.5f, o.y + h - inset), theme::u32(theme::accent, 0.035f));
    }
    // The bar's readouts in the look's small font: monospace in the looks, Inter in Classic.
    ImFont* monoSmall = theme::look.id != 0 && fontMonoSmall_ ? fontMonoSmall_ : fontSmall_ ? fontSmall_ : ImGui::GetFont();
    ImFont* bold = fontBold_ ? fontBold_ : ImGui::GetFont();
    auto textW = [](ImFont* f, const std::string& t) { return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.0f, t.c_str()).x; };
    auto textAt = [&](ImFont* f, float x, const ImVec4& col, const std::string& t) {
        dl->AddText(f, f->FontSize, ImVec2(std::floor(x), std::floor(o.y + (h - f->FontSize) * 0.5f)), theme::u32(col), t.c_str());
        return x + textW(f, t);
    };

    // Brand: the cube app icon, the name.
    float x = o.x + 12.0f * s;
    {
        const float m = std::round(std::min(ImGui::GetFontSize() * 1.3f, h - 4.0f * s));
        brand::appMark(dl, ImVec2(std::floor(x), std::floor(o.y + (h - m) * 0.5f)), m);
        x += m + 6.0f * s;
    }
    const bool caps = style == Status::Terminal;
    x = textAt(bold, x, theme::textBright, caps ? "SCULPTFORGE" : "SculptForge");
    if (benchChipMode()) x = drawBenchChip(x + 10.0f * s, o.y + inset + 3.0f * s, h - 2.0f * inset - 6.0f * s); // (phones: the Bench tabs fold in here)
    // The version, small and dim beside the name (support screenshots); a beta's or a dev build's tag in the accent.
    const ShownVersion version = appShownVersion();
    const float versionW = 6.0f * s + textW(monoSmall, version.number) + (version.tag.empty() ? 0.0f : 4.0f * s + textW(monoSmall, version.tag));
    const float brandEnd = x;
    const bool divider = style == Status::TitleBlock || style == Status::Terminal;
    const float menusGap = (style == Status::TitleBlock ? 14.0f : 18.0f) * s + (divider ? 8.0f * s : 0.0f);

    // The task menus, measured.
    int menuCount = 0;
    const TaskMenuDef* menus = taskMenus(menuCount);
    const int openMenu = dropdown_.empty() ? -1 : taskMenuOf(dropdown_);
    ImFont* menuFont = style == Status::Modules ? ImGui::GetFont() : monoSmall;
    std::vector<float> menuWs(static_cast<size_t>(menuCount), 0.0f);
    for (int i = 0; i < menuCount; ++i)
        menuWs[size_t(i)] = textW(menuFont, style == Status::Modules ? std::string(tr(menus[i].name)) : upper(tr(menus[i].name))) +
                            16.0f * s + (style == Status::Modules ? 2.0f : 0.0f) * s;

    // Right side, measured first: window controls, search, the layout presets as workspaces, then the modules.
    const float buttonH = h - 2.0f * inset - 8.0f * s;
    const bool windowButtons = !touchLayout(); // (a full-screen iPad or Android app has no window to minimise or close)
    const float winW = windowButtons ? buttonH + 8.0f * s : 0.0f;
    float right = o.x + g.title.w - 6.0f * s - inset;
    const float closeX = windowButtons ? right - 2.0f * winW - 2.0f * s : right;
    right = windowButtons ? closeX - 10.0f * s : closeX;
    const float wsW = buttonH + 4.0f * s;
    // The Maya Live link is on: its ember chip, left of the workspaces; it turns the link off (always shown while on:
    // the rest gives way first).
    const std::string linkLabel = std::string(ICON_LC_RADIO) + " " + (caps ? upper(tr("Live link on")) : std::string(tr("Live link on")));
    const float linkW = textW(monoSmall, linkLabel) + 16.0f * s;
    const bool mayaLink = mayaLink_ != nullptr;
    // A window too narrow for it all (1024 px at 200 % UI scale) never overlaps: things give way in this order: the
    // version, the workspaces, the search field (to its icon), then the last menus (into a >> button).
    float searchW = 150.0f * s;
    const float moreW = buttonH;
    // Turbo's bolt (View > Turbo, our own drawing, orange when on) and the hardware tier chip (opens Preferences >
    // Performance), left of the layout presets. A narrow window drops the chip after the version, then the bolt, then
    // the presets (View > Turbo and the Performance panel stay).
    const float boltW = buttonH;
    const std::string tierText = tierChipLabel();
    const std::string tierLabel = tierText.empty() ? std::string() : std::string(ICON_LC_GAUGE) + " " + (caps ? upper(tr(tierText.c_str())) : std::string(tr(tierText.c_str())));
    const float tierW = tierLabel.empty() ? 0.0f : textW(monoSmall, tierLabel) + 16.0f * s;
    // Save on touch (first-session finding: an iPad has no Ctrl+S, and Save was two taps down in the File menu): a labelled
    // chip with the state (an orange dot: unsaved changes, a check: saved) and an arrow for Save As. It outlasts the
    // version, the tier chip, the bolt and the presets; only the menus fold (behind >>) to make room for it.
    const std::string saveWord = tr("Save"), savedWord = tr("Saved");
    const float saveMainW = 14.0f * s + 6.0f * s + std::max(textW(monoSmall, saveWord), textW(monoSmall, savedWord)) + 18.0f * s;
    const float saveW = saveMainW + buttonH;
    const bool saveShown = touchLayout() && g.title.w >= 500.0f * s && !benchChipMode();
    // The 2027 Bench row (benchStrip2027): after the menus. Full (the active Bench a pill, the rest icons) from 1280 logical px; a narrower bar or
    // More space: the one pill + list. Its width is kept out of the menus' way, so the menus fold behind >> before it is ever cut.
    int stripForm = 0;
    float stripW = 0.0f;
    if (bench2027Base() && !benchChipMode()) {
        const float cellW = std::max(touchLayout() ? 44.0f : 26.0f, 26.0f) * s;
        const Bench* ab = findBench(benches_.active);
        const BenchDef* ad = ab ? findBuiltinBench(ab->id) : nullptr;
        const std::string an = ab ? benchShownName(*ab) : std::string();
        const char* ai = ad ? ad->icon : ICON_LC_STAR;
        const bool full = benchTabsShown() && float(g.title.w) / s >= 1280.0f && !moreSpace2027();
        stripForm = full ? 2 : 1;
        const float pillW = 20.0f * s + ImGui::CalcTextSize(ai).x + 6.0f * s + ImGui::CalcTextSize(an.c_str()).x;
        stripW = 8.0f * s + (full ? pillW + cellW * float(std::max<size_t>(benches_.benches.size(), 1)) + 4.0f * s
                                  : pillW + 12.0f * s + ImGui::CalcTextSize(ICON_LC_CHEVRON_DOWN).x + 8.0f * s);
    }
    benchStripForm_ = stripForm;
    auto menusRight = [&](bool presets, bool chip = false, bool bolt = false) { // where the menus must end
        return right - stripW - searchW - 10.0f * s - (saveShown ? saveW + 8.0f * s : 0.0f) - (presets && !bench2027Base() ? 3.0f * wsW + 2.0f * s + 14.0f * s : 0.0f) - // (the 2027 layout's Benches are its workspaces: no 1 2 3)
               (chip && tierW > 0.0f ? tierW + 8.0f * s : 0.0f) - (bolt ? boltW + 6.0f * s : 0.0f) -
               (mayaLink ? linkW + 10.0f * s : 0.0f) - 12.0f * s;
    };
    auto menusWidth = [&](int n) {
        float w = n < menuCount ? moreW : 0.0f;
        for (int i = 0; i < n; ++i) w += menuWs[size_t(i)];
        return w;
    };
    const bool showVersion = brandEnd + versionW + menusGap + menusWidth(menuCount) <= menusRight(true, true, true); // (the modules give way)
    const float menusX = brandEnd + (showVersion ? versionW : 0.0f) + menusGap;
    const bool tierChip = tierW > 0.0f && menusX + menusWidth(menuCount) <= menusRight(true, true, true);
    const bool boltShown = menusX + menusWidth(menuCount) <= menusRight(true, tierChip, true);
    const bool showPresets = !bench2027Base() && menusX + menusWidth(menuCount) <= menusRight(true, tierChip, boltShown);
    if (!showPresets && menusX + menusWidth(menuCount) > menusRight(false)) searchW = buttonH + 4.0f * s; // just the icon
    int shownMenus = menuCount;
    // (with the Bench chip on a phone every menu may go behind >>)
    while (shownMenus > (benchChipMode() ? 0 : 1) && menusX + menusWidth(shownMenus) > menusRight(false)) --shownMenus;
    const float searchX = right - searchW;
    right = searchX - 10.0f * s;
    const float presetsX = right - 3.0f * wsW - 2.0f * s;
    if (showPresets) right = presetsX - 14.0f * s;
    barSpans_.clear(); // (UI tests check that nothing overlaps)
    barSpans_.push_back({o.x + 12.0f * s, brandEnd});
    if (windowButtons) barSpans_.push_back({closeX, closeX + 2.0f * winW + 2.0f * s});
    barSpans_.push_back({searchX, searchX + searchW});
    if (showPresets) barSpans_.push_back({presetsX, presetsX + 3.0f * wsW + 2.0f * s});
    const float boltX = right - boltW;
    if (boltShown) {
        right = boltX - 6.0f * s;
        barSpans_.push_back({boltX, boltX + boltW});
    }
    const float tierX = right - tierW;
    if (tierChip) {
        right = tierX - 8.0f * s;
        barSpans_.push_back({tierX, tierX + tierW});
    }
    const float saveX = right - saveW;
    if (saveShown) {
        right = saveX - 10.0f * s;
        barSpans_.push_back({saveX, saveX + saveW});
    }

    if (showVersion) {
        const float vx = textAt(monoSmall, brandEnd + 6.0f * s, theme::textDim, version.number);
        const float end = version.tag.empty() ? vx : textAt(monoSmall, vx + 4.0f * s, theme::accent, version.tag);
        ImGui::LogText("%s", version.text().c_str()); // (UI tests read the bar)
        barSpans_.push_back({brandEnd + 6.0f * s, end});
        x += versionW;
    }
    x += (style == Status::TitleBlock ? 14.0f : 18.0f) * s;
    if (divider) {
        dl->AddLine(ImVec2(std::floor(x) + 0.5f, o.y + inset), ImVec2(std::floor(x) + 0.5f, o.y + h - inset), theme::u32(theme::tileBorder));
        x += 8.0f * s;
    }

    // The task menus. Opening one: the section shown last, else the first one; one that sits in a tray is already
    // on screen, so the menu opens on the next one (a menu whose sections are all in trays flashes the tray instead).
    auto openTaskMenu = [&](int i, float atX) {
        const TaskMenuDef& m = menus[i];
        auto inTray = [&](const std::string& id) { return paletteInShownTray(id); };
        std::string section = menuSection_[m.id];
        if (section.empty() || taskMenuOf(section) != i || inTray(section)) {
            section.clear();
            for (int k = 0; k < 6 && m.sections[k] && section.empty(); ++k)
                if (!inTray(m.sections[k])) section = m.sections[k];
        }
        if (section.empty()) {
            showInTray(m.sections[0]);
        } else {
            dropdown_ = section;
            menuX_ = atX;
            openDropdown_ = true;
        }
    };
    for (int i = 0; i < shownMenus; ++i) {
        const TaskMenuDef& m = menus[i];
        const std::string shown = style == Status::Modules ? std::string(tr(m.name)) : upper(tr(m.name));
        const float w = textW(menuFont, shown) + 16.0f * s;
        ImGui::SetCursorScreenPos(ImVec2(x, o.y + inset));
        const std::string id = std::string(tr(m.name)) + "##menu." + m.id;
        const bool pressed = ImGui::InvisibleButton(id.c_str(), ImVec2(w, h - 2.0f * inset));
        const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup);
        const bool open = openMenu == i;
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        if (open || hovered) {
            if (style == Status::Terminal && open) dl->AddRectFilled(a, b, theme::u32(theme::accent)); // inverse video
            else dl->AddRectFilled(a, b, theme::u32(open ? theme::selection : theme::headerHover, open ? 1.0f : 0.7f));
        }
        if (open && style != Status::Terminal) dl->AddRectFilled(ImVec2(a.x, b.y - 2.0f * s), b, theme::u32(theme::accent));
        const ImVec4 col = open ? (style == Status::Terminal ? theme::textOnAccent : theme::textBright) : theme::text;
        textAt(menuFont, a.x + 8.0f * s, col, shown);
        ImGui::LogText("%s", tr(m.name));
        ui::HelpText(m.name, nullptr, "Open this menu. Its sections are the palettes of the Classic layout.", "Menus");
        barSpans_.push_back({a.x, b.x});
        // Click to open or close; while one is open, pointing at another menu switches to it, as in a menu bar.
        const bool switchTo = openMenu >= 0 && !open && hovered;
        if (pressed || switchTo) {
            if (open && pressed) dropdown_.clear();
            else openTaskMenu(i, a.x);
        }
        x += w + (style == Status::Modules ? 2.0f : 0.0f) * s;
    }
    if (shownMenus < menuCount) { // the menus that don't fit, behind >>
        ImGui::SetCursorScreenPos(ImVec2(x, o.y + inset));
        const bool pressed = ImGui::InvisibleButton("##menu.more", ImVec2(moreW, h - 2.0f * inset));
        const bool hovered = ImGui::IsItemHovered();
        const bool open = openMenu >= shownMenus;
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        if (open || hovered) dl->AddRectFilled(a, b, theme::u32(open ? theme::selection : theme::headerHover, open ? 1.0f : 0.7f));
        if (open) dl->AddRectFilled(ImVec2(a.x, b.y - 2.0f * s), b, theme::u32(theme::accent));
        centredText(dl, nullptr, a, b, theme::u32(open || hovered ? theme::textBright : theme::text), ICON_LC_CHEVRONS_RIGHT);
        ui::HelpText("More menus", nullptr, "The menus that don't fit in the window's width.", "Menus");
        barSpans_.push_back({a.x, b.x});
        if (pressed) ImGui::OpenPopup("##menu.more.list");
        ImGui::SetNextWindowPos(ImVec2(a.x, b.y));
        if (ImGui::BeginPopup("##menu.more.list")) {
            { // (the rows' spacing goes before EndPopup: it belongs to the list's window)
                const ui::TouchRows rows(ui::kTouchRowPitch * s);
                for (int i = shownMenus; i < menuCount; ++i)
                    if (ImGui::Selectable((std::string(tr(menus[i].name)) + "##menu." + menus[i].id).c_str(), openMenu == i))
                        openTaskMenu(i, a.x);
            }
            ImGui::EndPopup();
        }
        x += moreW;
    }
    if (stripForm) { // the 2027 Bench row: after the menus, a subtle divider apart from them (Sculpt / Paint / Render are menus AND Benches)
        const float x0 = x + 4.0f * s;
        x = drawBenchStrip2027(x0, o.y + inset + 2.0f * s, h - 2.0f * inset - 4.0f * s, stripForm == 2);
        barSpans_.push_back({x0, x});
    }
    const float menusEnd = x + 12.0f * s;

    // The Maya bridge is on (#42): Send to Maya, one click, left of the workspaces; never over the menus (a narrow
    // window, #105, keeps File > Maya > Send to Maya), nor over the Live link chip that goes left of it.
    const std::string mayaLabel = std::string(ICON_LC_SEND) + " " + (caps ? upper(tr("Send to Maya")) : std::string(tr("Send to Maya")));
    const float mayaW = textW(monoSmall, mayaLabel) + 16.0f * s;
    const float mayaX = right - mayaW;
    const bool maya = !uiPrefs_.mayaFolder.empty() && mayaX - (mayaLink ? linkW + 10.0f * s : 0.0f) > menusEnd;
    if (maya) right = mayaX - 10.0f * s;
    const float linkX = right - linkW;
    if (mayaLink) right = linkX - 10.0f * s;
    if (maya) barSpans_.push_back({mayaX, mayaX + mayaW});
    if (mayaLink) barSpans_.push_back({linkX, linkX + linkW});
    // The quiet heart (Help > Support SculptForge; a member's badge), left of the rest: the first thing to give way,
    // while the modules still have their room beside the menus.
    const float heartW = buttonH, heartX = right - heartW;
    const bool heart = supportHeartShown() && heartX - menusEnd > 420.0f * s;
    if (heart) {
        right = heartX - 10.0f * s;
        barSpans_.push_back({heartX, heartX + heartW});
    }

    // Modules: mode, brush, document, triangles, frame rate.
    std::vector<StatusModule> mods;
    int lockMod = -1, holdMod = -1; // Camera locked / a navigation hold key's move, when shown
    bool modeRepeatsBench = false;  // the 2027 Bench row already says Sculpt / Paint: the orange mode tag would say it twice
    {
        const char* mode = paintMode_ ? "Paint" : "Sculpt";
        for (const char* t : {"tool.move", "tool.scale", "tool.rotate", "tool.gizmo_all"})
            if (const Action* a = actions_.find(t); a && a->checked && a->checked()) mode = a->label.c_str();
        if (const Bench* ab = findBench(benches_.active); ab && bench2027Base())
            modeRepeatsBench = (std::string_view(mode) == "Paint" && ab->mode == "paint") || (std::string_view(mode) == "Sculpt" && ab->mode == "sculpt");
        mods.push_back({ICON_LC_SQUARE_TERMINAL, "mode", upper(tr(mode)), true});
        std::string brush = brushName(brush_);
        if (doc_.activeBrush >= 0 && doc_.activeBrush < int(doc_.brushes.size())) brush = doc_.brushes[size_t(doc_.activeBrush)].name;
        mods.push_back({ICON_LC_BRUSH, "brush", brush});
        std::string name = doc_.path.empty() ? std::string(tr("Untitled"))
                                             : fileNameUtf8(doc_.path);
        if (unsaved()) name += " *";
        mods.push_back({ICON_LC_FILE, "file", name});
        size_t tris = 0;
        for (int i = 0; i < doc_.partCount(); ++i) tris += doc_.partMesh(i).triangleCount();
        // ... and the visible Parts' micro triangles beside them while there are any (#125): "20.5k + 5.24M micro".
        const size_t micro = visibleMicroTriangles(doc_);
        mods.push_back({ICON_LC_TRIANGLE, "tris", shortCount(tris) + (micro ? " + " + shortCount(micro) + " micro" : std::string())});
        if (ImGui::GetTime() - fpsShownAt_ > 0.5 || fpsShown_ < 0.0f) {
            fpsShown_ = ImGui::GetIO().Framerate;
            fpsShownAt_ = ImGui::GetTime();
        }
        char fps[16];
        std::snprintf(fps, sizeof fps, "%3.0f", fpsShown_);
        mods.push_back({ICON_LC_ACTIVITY, "fps", fps});
        // View > Lock camera (#62, Shift+L): left-drags on the background start strokes instead of turning the view.
        if (uiPrefs_.airStrokes) {
            lockMod = int(mods.size());
            mods.push_back({ICON_LC_LOCK, "camera", upper(tr("Camera locked")), true});
        }
    }
    // Memory beside them (sfmonitor, Oslen on Discord): this app's RAM and the system's free RAM, then the graphics
    // card's memory in use where its driver says. Once a second; the tooltip has the detail.
    sampleMemoryShown();
    const MemoryShown& mem = memShown_;
    int ramMod = -1, gpuMod = -1;
    if (mem.appBytes) {
        ramMod = int(mods.size());
        mods.push_back({ICON_LC_MEMORY_STICK, "ram", compactBytes(mem.appBytes) + (mem.freeBytes ? " / " + compactBytes(mem.freeBytes) + " " + tr("free") : std::string())});
    }
    if (mem.gpuTotalMB > mem.gpuFreeMB || mem.gpuFreeMB) {
        gpuMod = int(mods.size());
        mods.push_back({ICON_LC_GPU, "gpu", mem.gpuTotalMB > mem.gpuFreeMB ? compactBytes(size_t(mem.gpuTotalMB - mem.gpuFreeMB) << 20)
                                                                          : compactBytes(size_t(mem.gpuFreeMB) << 20) + " " + tr("free")});
    }
    // A Hold to orbit / pan / zoom key is down (Preferences > Navigation): the move it starts, the same label as above.
    // With a hold key bound the block keeps its place (the widest label's width, empty while no key is down), so the chips
    // beside it never shift when a key goes down or up. Only when the bar fits it with every chip shown: otherwise it has no
    // place at all (no chip moves or drops for it) and the label takes the status text's place while the key is down.
    bool holdBound = false;
    for (const char* id : kNavHoldActions) holdBound = holdBound || !actions_.shortcutText(id).empty();
    if (holdBound) {
        holdMod = int(mods.size());
        mods.push_back({ICON_LC_MOVE_3D, "hold", navHoldLabel(), true});
    }
    ImFont* labelFont = theme::look.id != 0 && fontMonoTiny_ ? fontMonoTiny_ : fontTiny_ ? fontTiny_ : monoSmall;
    auto moduleW = [&](const StatusModule& m) -> float {
        if (m.label == "hold") { // the reserved slot: as wide as the longest label, whichever is shown
            float w = 0.0f;
            for (int i = 0; i < kNavMoves; ++i) {
                const std::string v = navHoldLabelText(i);
                switch (style) {
                case Status::Terminal: w = std::max(w, textW(monoSmall, "[" + v + "]") + 10.0f * s); break;
                case Status::TitleBlock: w = std::max(w, textW(labelFont, upper(m.label)) + 6.0f * s + textW(monoSmall, v) + 20.0f * s); break;
                default: w = std::max(w, textW(monoSmall, v) + 20.0f * s); break;
                }
            }
            return w;
        }
        switch (style) {
        case Status::Terminal:
            return m.mode ? textW(monoSmall, "[" + m.value + "]") + 10.0f * s : textW(monoSmall, m.label + ":" + m.value);
        case Status::TitleBlock:
            return textW(labelFont, upper(m.label)) + 6.0f * s + textW(m.mode ? monoSmall : monoSmall, m.value) + 20.0f * s;
        default:
            return m.mode ? textW(monoSmall, m.value) + 20.0f * s : textW(monoSmall, std::string(m.icon) + " " + m.value);
        }
    };
    const float sepW = style == Status::Terminal ? textW(monoSmall, " | ") : style == Status::TitleBlock ? 0.0f : 16.0f * s;
    // Drop the least important modules (from the file name inwards) until they fit beside the menus.
    std::vector<int> shown = {0, 1, 2, 3, 4};
    if (bench2027Base()) shown.erase(std::remove(shown.begin(), shown.end(), 1), shown.end()); // (the 2027 Stroke Dock shows the brush: one home)
    if (modeRepeatsBench) shown.erase(shown.begin()); // (a Move / Scale / Rotate tool, or Paint in the Sculpt Bench, still shows: the Bench doesn't say it)
    for (int m : {holdMod, lockMod}) // Camera locked, then the held move, beside the mode (never dropped but in the narrowest bar)
        if (m >= 0) shown.insert(shown.begin() + 1, m);
    for (int m : {ramMod, gpuMod}) // after the triangles, before the frame rate
        if (m >= 0) shown.insert(std::find(shown.begin(), shown.end(), 4), m);
    auto total = [&] {
        float w = 0.0f;
        for (size_t k = 0; k < shown.size(); ++k) w += moduleW(mods[size_t(shown[k])]) + (k ? sepW : 0.0f);
        return w;
    };
    // Room kept for the status message: 120 px, or its own width (up to 260 px) for a message that asked for it
    // (statusWholeFor_: "Previous scene kept (File menu)" read "Previous scene ke..." at 1440 px). Every other message
    // is cut with its tooltip as before, so the chips never move for them.
    float msgRoom = 120.0f * s;
    if (!layout_.customize && !status_.empty() && status_ == statusWholeFor_) {
        const std::string text = std::string(style == Status::Terminal ? "> " : "") + std::string(tr(status_));
        msgRoom = std::max(msgRoom, std::min(textW(monoSmall, text) + 16.0f * s, 260.0f * s));
    }
    if (holdMod >= 0 && total() > right - menusEnd - msgRoom) { // no room for the slot beside every chip
        shown.erase(std::remove(shown.begin(), shown.end(), holdMod), shown.end());
        holdMod = -1;
    }
    for (int drop : {gpuMod, 2, ramMod, 4, 1}) { // (RAM outlasts the file name, and shrinks to the app's own before it goes)
        if (drop >= 0 && drop == ramMod && total() > right - menusEnd - msgRoom) mods[size_t(ramMod)].value = compactBytes(mem.appBytes);
        if (total() > right - menusEnd - msgRoom) shown.erase(std::remove(shown.begin(), shown.end(), drop), shown.end());
    }
    // A narrow window (#105: 800 logical px at Windows' 200 %): never over the menus; the triangles go, then the mode.
    for (int drop : {gpuMod, ramMod, 3, lockMod, holdMod, 0})
        if (total() > right - menusEnd) shown.erase(std::remove(shown.begin(), shown.end(), drop), shown.end());
    float mx = right - total();
    const float modulesX = mx;
    // (UI tests: where the chips start, not counting the memory chips, whose text changes width with the readings)
    statusModulesX_ = modulesX;
    statusChips_ = int(shown.size()) - (holdMod >= 0 ? 1 : 0); // (the hold block's slot is not a chip: it is only room)
    statusMemChips_ = 0;
    for (size_t k = 0; k < shown.size(); ++k)
        if (shown[k] == ramMod || shown[k] == gpuMod) {
            statusModulesX_ += moduleW(mods[size_t(shown[k])]) + sepW;
            ++statusMemChips_;
        }
    std::vector<std::tuple<int, float, float>> memSpans; // (module, x0, x1): the memory modules' tooltip

    for (size_t k = 0; k < shown.size(); ++k) {
        const StatusModule& m = mods[size_t(shown[k])];
        const float w = moduleW(m);
        if (!m.value.empty()) ImGui::LogText("%s", m.value.c_str()); // (UI tests read the bar)
        if (shown[k] == holdMod && m.value.empty()) { // the reserved slot, no key down: nothing drawn, the space kept
            mx += w + (k ? sepW : 0.0f);
            continue;
        }
        if (k) {
            if (style == Status::Terminal) textAt(monoSmall, mx, theme::textDim, " | ");
            mx += sepW;
        }
        const float y0 = o.y + inset, y1 = o.y + h - inset;
        switch (style) {
        case Status::Terminal:
            if (m.mode) {
                dl->AddRectFilled(ImVec2(mx, y0 + 5.0f * s), ImVec2(mx + w, y1 - 5.0f * s), theme::u32(theme::accent));
                textAt(monoSmall, mx + 5.0f * s, theme::textOnAccent, "[" + m.value + "]");
            } else {
                const float lx = textAt(monoSmall, mx, theme::textDim, m.label + ":");
                textAt(monoSmall, lx, theme::text, m.value);
            }
            break;
        case Status::TitleBlock: {
            dl->AddLine(ImVec2(std::floor(mx) + 0.5f, y0), ImVec2(std::floor(mx) + 0.5f, y1), theme::u32(theme::tileBorder));
            const float lx = textAt(labelFont, mx + 10.0f * s, theme::textDim, upper(m.label)) + 6.0f * s;
            textAt(monoSmall, lx, m.mode ? theme::accent : theme::textBright, m.value);
            break;
        }
        default:
            if (m.mode) {
                dl->AddRectFilled(ImVec2(mx, y0 + 4.0f * s), ImVec2(mx + w, y1 - 4.0f * s), theme::u32(theme::accent));
                textAt(monoSmall, mx + 10.0f * s, theme::textOnAccent, m.value);
            } else {
                const float ix = textAt(monoSmall, mx, theme::accent, m.icon);
                textAt(monoSmall, ix + textW(monoSmall, " "), theme::text, m.value);
            }
        }
        if (shown[k] == ramMod || shown[k] == gpuMod) memSpans.push_back({shown[k], mx, mx + w});
        mx += w;
    }
    if (!shown.empty()) barSpans_.push_back({modulesX, mx});
    for (const auto& [m, x0, x1] : memSpans) {
        ImGui::SetCursorScreenPos(ImVec2(x0, o.y + (h - buttonH) * 0.5f));
        ImGui::InvisibleButton(m == ramMod ? "##status.ram" : "##status.gpu", ImVec2(std::max(x1 - x0, 1.0f), buttonH));
        if (ImGui::IsItemHovered()) {
            std::string tip = std::string(tr("RAM used by SculptForge")) + ": " + memoryText(mem.appBytes);
            if (mem.freeBytes)
                tip += "\n" + std::string(tr("RAM free")) + ": " + memoryText(mem.freeBytes) +
                       (mem.totalBytes ? " / " + memoryText(mem.totalBytes) : std::string());
            if (mem.gpuTotalMB > mem.gpuFreeMB)
                tip += "\n" + std::string(tr("Graphics card memory in use (all programs)")) + ": " +
                       memoryText(size_t(mem.gpuTotalMB - mem.gpuFreeMB) << 20) + " / " + memoryText(size_t(mem.gpuTotalMB) << 20);
            else if (mem.gpuFreeMB)
                tip += "\n" + std::string(tr("Graphics card memory free")) + ": " + memoryText(size_t(mem.gpuFreeMB) << 20);
            else
                tip += "\n" + std::string(tr("This graphics card doesn't report its memory use"));
            tip += "\n" + std::string(tr("Updated every second"));
            ImGui::SetTooltip("%s", tip.c_str());
        }
    }
    if (style == Status::TitleBlock)
        dl->AddLine(ImVec2(std::floor(mx + 10.0f * s) + 0.5f, o.y + inset), ImVec2(std::floor(mx + 10.0f * s) + 0.5f, o.y + h - inset),
                    theme::u32(theme::tileBorder));

    // The status message between the menus and the modules: what just happened.
    {
        // (a hold key down with no slot in this bar: its move stands in for the text until it is let go)
        const std::string hold = holdMod < 0 && holdBound ? navHoldLabel() : std::string();
        const std::string msg = layout_.customize ? std::string(tr("Customize: Ctrl+Alt+drag to move or remove items"))
                                : !hold.empty()   ? hold
                                                  : std::string(tr(status_));
        const float avail = modulesX - menusEnd - 16.0f * s;
        statusCut_ = false;
        if (!msg.empty() && avail > 60.0f * s) {
            const bool error = !layout_.customize && !lastCommandOk_ && ImGui::GetTime() - statusSince_ < 6.0;
            const std::string text = (style == Status::Terminal ? "> " : "") + msg;
            const std::string shown = elide(monoSmall, text, avail);
            statusCut_ = shown != text;
            if (!hold.empty()) ImGui::LogText("%s", hold.c_str()); // (UI tests read the bar)
            textAt(monoSmall, menusEnd, !hold.empty() ? theme::accent : error ? theme::danger : theme::textDim, shown);
            // Cut short: the whole message on hover (as the status bar's), e.g. a remesh's notes at the end.
            if (shown != text && ImGui::IsMouseHoveringRect(ImVec2(menusEnd, o.y), ImVec2(menusEnd + avail, o.y + h)))
                ImGui::SetTooltip("%s", msg.c_str());
        }
    }

    if (saveShown) {
        const float y = o.y + (h - buttonH) * 0.5f;
        const bool dirty = unsaved();
        ImGuiStorage* store = ImGui::GetStateStorage();
        const ImGuiID longId = ImGui::GetID("##save.longpress");
        ImGui::SetCursorScreenPos(ImVec2(saveX, y));
        const bool pressed = ImGui::InvisibleButton((saveWord + "##file.save_chip").c_str(), ImVec2(saveMainW, buttonH));
        const bool mainHovered = ImGui::IsItemHovered();
        const bool held = ImGui::IsItemActive();
        const ImVec2 p = ImGui::GetItemRectMin();
        bool openMenu = false;
        const bool wasLong = store->GetBool(longId, false);
        if (held && !wasLong && ImGui::GetIO().MouseDownDuration[0] >= 0.45f) { // a long press (finger or Pencil): the menu, not a save
            store->SetBool(longId, true);
            openMenu = true;
        }
        if (!held) store->SetBool(longId, false);
        if (pressed && !wasLong) {
            if (const Action* a = actions_.find("file.save"); a && a->run) {
                actions_.touch(a->id);
                a->run();
            }
        }
        ui::HelpTextKey(*this, "Save", "file.save",
                        "Saves the project. The orange dot means unsaved changes, the check means everything is saved. Long-press, or use the arrow beside it, for Save As.",
                        "File");
        ImGui::SetCursorScreenPos(ImVec2(saveX + saveMainW, y));
        if (ImGui::InvisibleButton("##file.save_more", ImVec2(buttonH, buttonH))) openMenu = true;
        const bool moreHovered = ImGui::IsItemHovered();
        ui::HelpText("Save options", nullptr, "Save, Save As and a quick snapshot of the model.", "File");
        const ImVec2 q(p.x + saveW, p.y + buttonH);
        dl->AddRectFilled(p, q, theme::u32(dirty ? theme::accent : theme::frame, dirty ? 0.22f : 1.0f), 3.0f * s);
        if (mainHovered || moreHovered || held) dl->AddRectFilled(p, q, theme::u32(theme::frameHover, 0.5f), 3.0f * s);
        dl->AddRect(p, q, theme::u32(dirty ? theme::accent : theme::tileBorder), 3.0f * s, 0, std::max(1.0f, s));
        dl->AddLine(ImVec2(p.x + saveMainW, p.y + 5.0f * s), ImVec2(p.x + saveMainW, q.y - 5.0f * s), theme::u32(theme::tileBorder));
        const ImVec2 g0(p.x + 8.0f * s + 7.0f * s, p.y + buttonH * 0.5f); // the state glyph's centre
        if (dirty) {
            dl->AddCircleFilled(g0, 4.0f * s, theme::u32(theme::accent));
        } else {
            const float t = std::max(1.25f, 1.6f * s);
            const ImVec2 pts[3] = {ImVec2(g0.x - 4.5f * s, g0.y), ImVec2(g0.x - 1.2f * s, g0.y + 3.5f * s), ImVec2(g0.x + 4.8f * s, g0.y - 3.8f * s)};
            dl->AddPolyline(pts, 3, theme::u32(theme::textDim), 0, t);
        }
        const std::string& word = dirty ? saveWord : savedWord;
        textAt(monoSmall, p.x + 8.0f * s + 14.0f * s + 6.0f * s, theme::textBright, word);
        centredText(dl, nullptr, ImVec2(p.x + saveMainW, p.y), q, theme::u32(theme::textBright), ICON_LC_CHEVRON_DOWN);
        ImGui::LogText("%s", dirty ? "Save (unsaved changes)" : "Saved"); // (UI tests read the bar)
        if (openMenu) ImGui::OpenPopup("##save.menu");
        ImGui::SetNextWindowPos(ImVec2(p.x, o.y + h));
        if (ImGui::BeginPopup("##save.menu")) {
            { // (the row style pops before the popup ends)
                const ui::TouchRows rows(ui::kTouchRowPitch * s);
                for (const char* id : {"file.save", "file.save_as", "file.quicksave"}) {
                    const Action* a = actions_.find(id);
                    if (!a || !a->run) continue;
                    if (ImGui::Selectable((std::string(tr(a->label.c_str())) + "##save.menu." + id).c_str())) {
                        actions_.touch(a->id);
                        ImGui::CloseCurrentPopup();
                        a->run();
                    }
                }
            }
            ImGui::EndPopup();
        }
    }
    if (tierChip) {
        ImGui::SetCursorScreenPos(ImVec2(tierX, o.y + (h - buttonH) * 0.5f));
        const bool clicked = ImGui::InvisibleButton((std::string(tr("Performance tier")) + "##perf.tier_chip").c_str(), ImVec2(tierW, buttonH));
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 p = ImGui::GetItemRectMin();
        dl->AddRect(p, ImVec2(p.x + tierW, p.y + buttonH), theme::u32(hovered ? theme::accent : theme::tileBorder), 3.0f * s);
        if (hovered) dl->AddRectFilled(p, ImVec2(p.x + tierW, p.y + buttonH), theme::u32(theme::frameHover, 0.6f), 3.0f * s);
        textAt(monoSmall, p.x + 8.0f * s, hovered ? theme::textBright : theme::textDim, tierLabel);
        ImGui::LogText("%s", tierLabel.c_str());
        if (clicked) openPerformancePrefs();
        ui::HelpText("Performance tier", nullptr,
                     "The hardware tier SculptForge runs at on this computer. Click for what it turns on and to change it "
                     "(Preferences > Performance).",
                     "Status bar");
    }
    if (boltShown) {
        // The bolt: two triangles of our own; orange when on; a short pop when it is switched.
        ImGui::SetCursorScreenPos(ImVec2(boltX, o.y + (h - buttonH) * 0.5f));
        const bool clicked = ImGui::InvisibleButton((std::string(tr("Turbo")) + "##view.turbo").c_str(), ImVec2(boltW, buttonH));
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 p = ImGui::GetItemRectMin();
        const bool on = turboOn();
        if (hovered) dl->AddRectFilled(p, ImVec2(p.x + boltW, p.y + buttonH), theme::u32(theme::frameHover, 0.7f), 3.0f * s);
        const float since = float(ImGui::GetTime() - turboToggledAt_);
        const float pop = since >= 0.0f && since < 0.3f ? 1.0f + 0.12f * std::sin(since / 0.3f * 3.14159f) : 1.0f;
        const float u = buttonH * 0.30f * pop; // half height of the bolt
        const ImVec2 c(p.x + boltW * 0.5f, p.y + buttonH * 0.5f);
        const ImU32 col = theme::u32(on ? theme::accent : hovered ? theme::textBright : theme::textDim);
        const float bx[6] = {0.30f, -0.50f, -0.04f, -0.30f, 0.50f, 0.04f}, by[6] = {-1.0f, 0.14f, 0.14f, 1.0f, -0.14f, -0.14f};
        ImVec2 bolt[6];
        for (int k = 0; k < 6; ++k) bolt[k] = ImVec2(c.x + bx[k] * u, c.y + by[k] * u);
        if (on) dl->AddConcavePolyFilled(bolt, 6, col);
        else dl->AddPolyline(bolt, 6, col, ImDrawFlags_Closed, std::max(1.0f, 1.25f * s));
        ImGui::LogText("%s", on ? "Turbo on" : "Turbo off");
        if (clicked) {
            if (const Action* a = actions_.find("view.turbo"); a && a->run) {
                actions_.touch(a->id);
                a->run();
            }
        }
        ui::HelpAction(*this, "view.turbo");
    }
    if (mayaLink) {
        ImGui::SetCursorScreenPos(ImVec2(linkX, o.y + (h - buttonH) * 0.5f));
        const bool clicked = ImGui::InvisibleButton((std::string(tr("Live link on")) + "##mayalink.chip").c_str(), ImVec2(linkW, buttonH));
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 p = ImGui::GetItemRectMin();
        dl->AddRectFilled(p, ImVec2(p.x + linkW, p.y + buttonH), theme::u32(hovered ? theme::accentHover : theme::accent));
        textAt(monoSmall, p.x + 8.0f * s, ImVec4(0.08f, 0.05f, 0.03f, 1.0f), linkLabel);
        if (clicked) stopMayaLink();
        ui::HelpText("Live link on", nullptr, "Click to turn the Maya Live link off.", "Status bar");
    }
    if (maya) {
        ImGui::SetCursorScreenPos(ImVec2(mayaX, o.y + (h - buttonH) * 0.5f));
        const bool clicked = ImGui::InvisibleButton((std::string(tr("Send to Maya")) + "##file.send_maya").c_str(), ImVec2(mayaW, buttonH));
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 p = ImGui::GetItemRectMin();
        dl->AddRectFilled(p, ImVec2(p.x + mayaW, p.y + buttonH), theme::u32(hovered ? theme::frameHover : theme::frame));
        if (theme::look.tiled) dl->AddRect(p, ImVec2(p.x + mayaW, p.y + buttonH), theme::u32(theme::tileBorder));
        textAt(monoSmall, p.x + 8.0f * s, hovered ? theme::textBright : theme::text, mayaLabel);
        if (clicked) {
            if (const Action* a = actions_.find("file.send_maya"); a && a->run) {
                actions_.touch(a->id);
                a->run();
            }
        }
        ui::HelpAction(*this, "file.send_maya");
    }

    if (heart) drawSupportHeart(ImVec2(heartX, o.y + (h - buttonH) * 0.5f), heartW, dl);

    // Layout presets 1 2 3, drawn as workspaces.
    for (int i = 1; i <= 3 && showPresets; ++i) {
        const std::string id = "ui.preset." + std::to_string(i);
        ImGui::SetCursorScreenPos(ImVec2(presetsX + float(i - 1) * (wsW + 1.0f * s), o.y + (h - buttonH) * 0.5f));
        const Action* a = actions_.find(id);
        const bool clicked = ImGui::InvisibleButton((std::to_string(i) + "##" + id).c_str(), ImVec2(wsW, buttonH));
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 a0 = ImGui::GetItemRectMin(), a1 = ImGui::GetItemRectMax();
        if (hovered) dl->AddRectFilled(a0, a1, theme::u32(theme::headerHover));
        const std::string n = std::to_string(i);
        textAt(monoSmall, a0.x + (wsW - textW(monoSmall, n)) * 0.5f, hovered ? theme::textBright : theme::textDim, n);
        if (clicked && a && a->run) a->run();
        ui::HelpAction(*this, id.c_str());
    }

    // Search: opens the command palette (F3), which also finds every palette of the Classic layout.
    {
        ImGui::SetCursorScreenPos(ImVec2(searchX, o.y + (h - buttonH) * 0.5f));
        const bool clicked = ImGui::InvisibleButton("##search", ImVec2(searchW, buttonH));
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 p = ImGui::GetItemRectMin();
        dl->AddRectFilled(p, ImVec2(p.x + searchW, p.y + buttonH), theme::u32(hovered ? theme::frameHover : theme::frame));
        if (theme::look.tiled) dl->AddRect(p, ImVec2(p.x + searchW, p.y + buttonH), theme::u32(theme::tileBorder));
        if (searchW < 150.0f * s) { // a narrow window: just the icon
            centredText(dl, nullptr, p, ImVec2(p.x + searchW, p.y + buttonH), theme::u32(theme::textDim), ICON_LC_SEARCH);
        } else {
            const char* prompt = style == Status::Terminal ? "> search" : style == Status::TitleBlock ? ICON_LC_SEARCH " SEARCH" : ICON_LC_SEARCH " search";
            textAt(monoSmall, p.x + 8.0f * s, theme::textDim, prompt);
            textAt(monoSmall, p.x + searchW - textW(monoSmall, "F3") - 8.0f * s, theme::accent, "F3");
        }
        if (clicked) {
            if (const Action* a = actions_.find("ui.command_palette"); a && a->run) a->run();
        }
        ui::HelpTextKey(*this, "Search", "ui.command_palette", "Find any command, palette, brush or material by name and run it.", "Title");
    }

    // Window controls: minimise, and close (asks to save changes first).
    for (int k = 0; k < (windowButtons ? 2 : 0); ++k) {
        const bool close = k == 1;
        ImGui::SetCursorScreenPos(ImVec2(closeX + float(k) * (winW + 2.0f * s), o.y + (h - buttonH) * 0.5f));
        const bool clicked = ImGui::InvisibleButton(close ? "Close##window" : "Minimize##window", ImVec2(winW, buttonH));
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 p = ImGui::GetItemRectMin();
        if (hovered) dl->AddRectFilled(p, ImVec2(p.x + winW, p.y + buttonH), theme::u32(close ? theme::danger : theme::frameHover));
        centredText(dl, nullptr, p, ImVec2(p.x + winW, p.y + buttonH), theme::u32(hovered && close ? theme::labelOnFill(theme::danger) : theme::textDim),
                    close ? ICON_LC_X : ICON_LC_MINUS);
        if (close) {
            if (clicked) requestQuit();
            ui::HelpAction(*this, "file.quit");
        } else {
            if (clicked) SDL_MinimizeWindow(window_);
            ui::HelpText("Minimize", nullptr, "Minimize the SculptForge window.", "Title");
        }
    }
    ImGui::End();
}

// My Panel open as a drop-down while an Alt-press starts a drag from somewhere else (the drag that fills it): the press
// would close it (ImGui focuses the window pressed), so it is opened again, and the drop has its target. Only with Alt.
static bool keepMyPanelDropdown(const std::string& dropdown) {
    return dropdown == "mypanel" && ui::AltHeld() && !ui::CtrlHeld() && ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
           !ImGui::IsPopupOpen("##palettedropdown");
}

// A task menu's drop-down: its sections (palettes) down the left, the chosen one beside them, under its header (whose
// tray icon still pins it to a tray). dropdown_ is the chosen palette, so ui.palette.* and F3 open it in its menu.
void App::drawTaskMenu() {
    if (openDropdown_) {
        ImGui::OpenPopup("##palettedropdown");
        openDropdown_ = false;
    }
    if (dropdown_.empty()) return;
    const bool reopen = keepMyPanelDropdown(dropdown_); // (without taking the focus: that would end the drag's source item)
    if (reopen) ImGui::OpenPopup("##palettedropdown");
    const int menuIndex = taskMenuOf(dropdown_);
    const PaletteDef* def = findPalette(dropdown_);
    if (menuIndex < 0 || !def) {
        dropdown_.clear();
        return;
    }
    int count = 0;
    const TaskMenuDef& menu = taskMenus(count)[menuIndex];
    menuSection_[menu.id] = dropdown_;
    int sections = 0;
    while (sections < 6 && menu.sections[sections]) ++sections;
    const float s = uiScale_;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    float listW = sections > 1 ? 168.0f * s : 0.0f, bodyW = 320.0f * s;
    const float pad = std::round(6.0f * s);
    float w = listW + bodyW + 2.0f * pad + (sections > 1 ? pad : 0.0f);
    const float sb = ImGui::GetStyle().ScrollbarSize;
    // Narrower than the menu (a phone, upright or not): the sections become a row of tabs over the body and the menu takes
    // the window's width, so nothing runs off the left edge (the menu used to start left of the window, its sections out of reach).
    const float roomW = std::max(160.0f * s, std::floor(vp->Size.x - sb - 8.0f * s));
    const bool stacked = w > roomW;
    if (stacked) {
        listW = 0.0f;
        w = roomW;
        bodyW = w - 2.0f * pad;
    }
    const float y = shell_.title.y + shell_.title.h + (theme::look.tiled ? 2.0f * s : 0.0f);
    float x = menuX_;
    if (x <= 0.0f) { // opened by F3 or a key: under its name in the status bar
        x = shell_.title.x + 150.0f * s;
        for (int i = 0; i < menuIndex; ++i) x += ImGui::CalcTextSize(taskMenus(count)[i].name).x + 18.0f * s;
    }
    // A menu taller than the space under the bar scrolls, and widens by the scrollbar: content that fits the width (the
    // Paint menu's colour picker and swatches) would otherwise get shorter under the scrollbar, stop scrolling, grow
    // again, and the menu jittered every frame (#bug-reports 11-06, 1280x720 fullscreen).
    ImGui::SetNextWindowPos(ImVec2(std::max(4.0f * s, std::min(x, vp->Size.x - w - sb - 4.0f * s)), y));
    // Stacked, it ends above the bottom brush row with a strip of the 3D view showing: a menu as wide as the window would otherwise
    // cover all of it on a phone, and a tap outside (the way it closes on fingers) would have nowhere to land.
    const float lowest = vp->Size.y - 8.0f * s - homeIndicatorInset();
    float bottom = lowest;
    if (stacked) // (never past the window on a short one: a phone held sideways)
        bottom = std::min(lowest, std::max(y + 160.0f * s, (shell_.bottomShelf.h > 0.0f ? shell_.bottomShelf.y : lowest) - 56.0f * s));
    ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0), ImVec2(w + sb, bottom - y));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
    const bool open = ImGui::BeginPopup("##palettedropdown", reopen ? ImGuiWindowFlags_NoFocusOnAppearing : 0);
    ImGui::PopStyleVar();
    if (!open) {
        dropdown_.clear();
        menuX_ = 0.0f;
        menuRect_ = ImVec4();
        return;
    }
    {
        const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        const ImVec4 r(wp.x, wp.y, ws.x, ws.y);
        if (menuRect_.z > 0.0f && (r.x != menuRect_.x || r.y != menuRect_.y || r.z != menuRect_.z || r.w != menuRect_.w)) ++menuRectChanges_;
        menuRect_ = r;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (sections > 1) {
        ImGui::BeginGroup();
        ImFont* capFont = fontTiny_ ? fontTiny_ : ImGui::GetFont();
        if (!stacked) { // (stacked: the menu's name is lit in the bar right above)
            ImGui::PushFont(capFont);
            ImGui::TextColored(theme::textDim, "%s", upper(tr(menu.name)).c_str());
            ImGui::PopFont();
        }
        // Stacked (a narrow window): the sections as tabs in rows over the body, as many to a row as fit their names.
        const float rowH = ui::TouchLayout() ? ui::kTouchRowPitch * s : 28.0f * s;
        int perRow = 1;
        float tabW = listW;
        if (stacked) {
            float widest = 0.0f;
            for (int k = 0; k < sections; ++k) widest = std::max(widest, ImGui::CalcTextSize(tr(taskSectionTitle(menu, k))).x);
            const float spacing = ImGui::GetStyle().ItemSpacing.x;
            perRow = std::clamp(int((bodyW + spacing) / (widest + 46.0f * s + spacing)), 1, sections);
            tabW = std::floor((bodyW - spacing * float(perRow - 1)) / float(perRow));
        }
        for (int k = 0; k < sections; ++k) {
            const PaletteDef* p = findPalette(menu.sections[k]);
            if (!p) continue;
            const std::string title = tr(taskSectionTitle(menu, k));
            if (stacked && k % perRow) ImGui::SameLine();
            const bool current = dropdown_ == p->id;
            const bool inTray = paletteInShownTray(p->id);
            const bool clicked = ImGui::InvisibleButton((title + "##section." + p->id).c_str(), ImVec2(tabW, rowH)) && !ui::PressSwiped();
            const bool hovered = ImGui::IsItemHovered();
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            if (current || hovered || stacked)
                dl->AddRectFilled(a, b, theme::u32(current ? theme::selection : hovered ? theme::headerHover : theme::header,
                                                   current || !hovered ? 1.0f : 0.6f), stacked ? theme::rounding(3.0f * s) : 0.0f);
            if (current && stacked) dl->AddRectFilled(ImVec2(a.x, b.y - 2.0f * s), b, theme::u32(theme::accent));
            else if (current) dl->AddRectFilled(a, ImVec2(a.x + 2.0f * s, b.y), theme::u32(theme::accent));
            const float ty = std::floor(a.y + (rowH - ImGui::GetFontSize()) * 0.5f);
            dl->AddText(ImVec2(a.x + 10.0f * s, ty), theme::u32(current ? theme::accent : theme::textDim), taskSectionIcon(menu, k));
            dl->AddText(ImVec2(a.x + 34.0f * s, ty), theme::u32(current ? theme::textBright : theme::text), title.c_str());
            if (inTray) dl->AddText(ImVec2(b.x - 22.0f * s, ty), theme::u32(theme::textDim), ICON_LC_PANEL_RIGHT);
            if (clicked) {
                if (inTray) {
                    const bool wasShut = showInTray(p->id);
                    if (wasShut) ImGui::CloseCurrentPopup(); // (the menu would cover the tray it opened)
                } else {
                    dropdown_ = p->id;
                }
            }
            ui::HelpText(title.c_str(), nullptr, inTray ? "This palette is in a tray: click to find it there." : "Show this section.",
                         tr(menu.name));
        }
        ImGui::EndGroup();
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        if (stacked) {
            const float lineY = std::floor(b.y + pad * 0.5f) + 0.5f;
            dl->AddLine(ImVec2(a.x, lineY), ImVec2(a.x + bodyW, lineY), theme::u32(theme::tileBorder));
            ImGui::Dummy(ImVec2(0.0f, pad * 0.5f));
        } else {
            const float lineX = std::floor(b.x + pad * 0.5f) + 0.5f;
            dl->AddLine(ImVec2(lineX, a.y), ImVec2(lineX, std::max(b.y, ImGui::GetWindowPos().y + ImGui::GetWindowHeight() - pad)),
                        theme::u32(theme::tileBorder));
            ImGui::SameLine(0.0f, pad);
        }
    }
    ImGui::BeginGroup();
    def = findPalette(dropdown_); // a section click may have changed it
    if (def) {
        Demo::pushScope(def->name);
        if (def->scope) Demo::pushScope(def->scope);
        const std::string id = dropdown_;
        if (PanelWindow* panel = findPanel("palette." + id)) { // in a window of its own (PanelWindows.cpp)
            ImGui::TextDisabled("%s", tr("In a window of its own"));
            if (panel->window && ImGui::Button(tr(ICON_LC_SQUARE_ARROW_OUT_UP_RIGHT "  Show it"))) SDL_RaiseWindow(panel->window);
            ImGui::SameLine();
            if (ImGui::Button(tr(ICON_LC_PANEL_TOP "  Back in the main window"))) dockPanel("palette." + id);
        } else if (paletteHeader(id.c_str(), false, true)) {
            drawPaletteBody(id);
        }
        if (def->scope) Demo::popScope();
        Demo::popScope();
    }
    ImGui::EndGroup();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape) && !conflictPopupOpened_ && !ImGui::IsAnyItemActive()) ImGui::CloseCurrentPopup(); // (Esc answering the shortcut box closes only it)
    ImGui::EndPopup();
}

bool App::paletteHeader(const char* id, bool inTray, bool right) {
    const PaletteDef* def = findPalette(id);
    if (!def) return false;
    const float s = uiScale_;
    const float h = 24.0f * s;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    const bool collapsed = inTray && std::count(collapsedPalettes_.begin(), collapsedPalettes_.end(), id) > 0;
    using Headers = theme::LookStyle::Headers;
    const Headers headers = theme::look.headers;
    const bool canDetach = !touchLayout(); // (a phone or tablet app has one window: no pop-out to another monitor)
    if (headers != Headers::Ascii) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), theme::u32(theme::header), theme::rounding(3.0f * s));
    if (headers == Headers::Grid) { // drafting grid in the header, a cyan base line
        const float step = 6.0f * s;
        const ImU32 g = theme::u32(theme::accent, 0.10f);
        for (float x = p.x + step; x < p.x + w; x += step) dl->AddLine(ImVec2(std::floor(x) + 0.5f, p.y), ImVec2(std::floor(x) + 0.5f, p.y + h), g);
        for (float y = p.y + step; y < p.y + h; y += step) dl->AddLine(ImVec2(p.x, std::floor(y) + 0.5f), ImVec2(p.x + w, std::floor(y) + 0.5f), g);
        dl->AddLine(ImVec2(p.x, p.y + h - 0.5f), ImVec2(p.x + w, p.y + h - 0.5f), theme::u32(theme::accent, 0.8f));
    } else if (headers == Headers::Bar) { // a terminal pane's title: the accent rule under it
        dl->AddLine(ImVec2(p.x, p.y + h - 0.5f), ImVec2(p.x + w, p.y + h - 0.5f), theme::u32(theme::accent, 0.7f));
    }

    // Tray icon: in a drop-down it moves the palette into the right tray (Shift: left) or can be dragged to one;
    // in a tray it sends the palette back to the bar.
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    const bool iconClicked = ImGui::InvisibleButton("##totray", ImVec2(h, h)) && !ui::PressSwiped();
    const bool iconHovered = ImGui::IsItemHovered();
    if (!inTray && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoDisableHover)) {
        ImGui::SetDragDropPayload("SF_PALETTE", id, std::strlen(id) + 1);
        ImGui::Text(ICON_LC_PANEL_RIGHT "  %s", tr(paletteTitle(*def)));
        ImGui::EndDragDropSource();
    }
    if (inTray) ui::HelpText("Back to the palette bar", nullptr, "Take this palette out of the tray.", tr(paletteTitle(*def)));
    else
        ui::HelpText("Move to the tray", nullptr,
                     "Keep this palette in the right tray (Shift+click: left tray), or drag the icon onto a tray.", tr(paletteTitle(*def)));
    centredText(dl, nullptr, p, ImVec2(p.x + h, p.y + h), theme::u32(iconHovered ? theme::accentHover : theme::textDim),
                inTray ? (right ? ICON_LC_PANEL_RIGHT : ICON_LC_PANEL_LEFT) : ICON_LC_PANEL_RIGHT);
    ImGui::SameLine();
    const bool titleClicked = ImGui::InvisibleButton("##title", ImVec2(std::max(1.0f, w - (canDetach ? 3.0f : 2.0f) * h), h)) && !ui::PressSwiped();
    const bool titleHovered = ImGui::IsItemHovered();
    if (fontBold_) ImGui::PushFont(fontBold_);
    {
        std::string title = tr(paletteTitle(*def));
        if (theme::look.upperHeaders)
            for (auto& c : title) c = char(std::toupper(static_cast<unsigned char>(c)));
        if (headers == Headers::Ascii) title = "[ " + title + " ]";
        const ImVec2 tp(p.x + h + 2.0f * s, p.y + (h - ImGui::GetFontSize()) * 0.5f);
        const ImVec4 col = titleHovered && inTray ? theme::textHover : headers == Headers::Bar || headers == Headers::Ascii ? theme::accent : theme::text;
        dl->AddText(tp, theme::u32(col), title.c_str());
        if (headers == Headers::Ascii) { // [ TOOL ]--------------- up to the end icon
            const float x0 = tp.x + ImGui::CalcTextSize(title.c_str()).x + 4.0f * s, x1 = p.x + w - h - 2.0f * s;
            ImFont* f = ImGui::GetFont();
            const float cw = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.0f, "\xe2\x94\x80").x;
            std::string run;
            for (float x = x0; cw > 0.0f && x + cw <= x1; x += cw) run += "\xe2\x94\x80";
            dl->AddText(ImVec2(x0, tp.y), theme::u32(theme::accent, 0.55f), run.c_str());
        }
    }
    ImGui::LogText("%s", tr(paletteTitle(*def)));
    if (fontBold_) ImGui::PopFont();
    ImGui::SameLine();
    // Its own window, to keep on another monitor (PanelWindows.cpp, docs/design/detach-panels.md).
    bool detachClicked = false;
    if (canDetach) {
        detachClicked = ImGui::InvisibleButton("##detach", ImVec2(h, h));
        const bool detachHovered = ImGui::IsItemHovered();
        ui::HelpText("Open in its own window", nullptr,
                     "Move this palette to a window of its own, to keep on another monitor or a pen display. Close that window "
                     "to bring it back. It opens there next time too.",
                     tr(paletteTitle(*def)));
        ui::DelayedTooltip("Open in its own window");
        centredText(dl, nullptr, ImVec2(p.x + w - 2.0f * h, p.y), ImVec2(p.x + w - h, p.y + h),
                    theme::u32(detachHovered ? theme::textHover : theme::textDim), ICON_LC_SQUARE_ARROW_OUT_UP_RIGHT);
        ImGui::SameLine();
    }
    const bool endClicked = ImGui::InvisibleButton(inTray ? "##collapse" : "##close", ImVec2(h, h)) && !ui::PressSwiped();
    const bool endHovered = ImGui::IsItemHovered();
    centredText(dl, nullptr, ImVec2(p.x + w - h, p.y), ImVec2(p.x + w, p.y + h),
                theme::u32(endHovered ? theme::textHover : theme::textDim),
                inTray ? (collapsed ? ICON_LC_CHEVRON_RIGHT : ICON_LC_CHEVRON_DOWN) : ICON_LC_X);
    ImGui::PopStyleVar();
    ImGui::Dummy(ImVec2(0, 2.0f * s));

    if (detachClicked) {
        if (!inTray) ImGui::CloseCurrentPopup();
        detachPanel(std::string("palette.") + id);
        return false;
    }
    if (iconClicked) {
        if (inTray) {
            leaveTray(id);
            return false;
        }
        movePaletteToTray(id, (SDL_GetModState() & SDL_KMOD_SHIFT) == 0);
        return false;
    }
    if (inTray && (titleClicked || endClicked)) {
        if (collapsed) {
            collapsedPalettes_.erase(std::remove(collapsedPalettes_.begin(), collapsedPalettes_.end(), id), collapsedPalettes_.end());
            autoCollapseTray(right, id);
        } else {
            collapsedPalettes_.push_back(id);
        }
        return collapsed;
    }
    if (!inTray && endClicked) {
        dropdown_.clear();
        ImGui::CloseCurrentPopup();
        return false;
    }
    return !collapsed;
}

void App::drawPaletteBody(const std::string& id) {
    const PaletteDef* def = findPalette(id);
    if (!def) return;
    ImGui::PushID(def->id);
    ui::PinPalette(def->id); // its controls are My Panel entries (Ui.h)
    if (pinAuditOpenAll_) ImGui::PushClipRect(ImVec2(-1e5f, -1e5f), ImVec2(1e5f, 1e5f), false); // (audit_pins: nothing is scrolled out of sight)
    const bool readOnly = ui::BeginPaletteItems();
    (this->*(def->draw))();
    ui::EndPaletteItems(readOnly);
    if (pinAuditOpenAll_) ImGui::PopClipRect();
    ui::PinPalette("");
    ImGui::PopID();
}

// The window under a press. A finger's press comes with its first move: ImGui's own hover is still where the last finger lifted.
ImGuiWindow* App::windowUnderPress(float x, float y) const {
    if (!touchLayout()) return ImGui::GetCurrentContext()->HoveredWindow;
    ImGuiWindow* w = nullptr;
    ImGui::FindHoveredWindowEx(ImVec2(x, y), false, &w, nullptr);
    return w;
}

// Fingers: a press outside the open menus closes them when it lifts as a tap; a swipe that starts there does nothing at all (it used to
// close the page someone was scrolling, on the touch-down). So the finger's mouse events wait here. True: this event goes no further.
bool App::touchOutsideMenus(const SDL_Event& e) {
    if (!touchLayout()) return false;
    TouchOutside& t = touchOutside_;
    if (e.type == SDL_EVENT_FINGER_CANCELED) t.held = false; // (no mouse release comes for it)
    if (e.type == SDL_EVENT_FINGER_DOWN && touch_.fingers() > 0) t.swiped = true; // a second finger: not a tap
    if (e.type == SDL_EVENT_MOUSE_MOTION) {
        if (!t.held || e.motion.which != SDL_TOUCH_MOUSEID) return false;
        if (std::hypot(e.motion.x - t.down.button.x, e.motion.y - t.down.button.y) > 8.0f * uiScale_) t.swiped = true;
        return true;
    }
    if ((e.type != SDL_EVENT_MOUSE_BUTTON_DOWN && e.type != SDL_EVENT_MOUSE_BUTTON_UP) || e.button.which != SDL_TOUCH_MOUSEID ||
        e.button.button != SDL_BUTTON_LEFT)
        return false;
    ImGuiContext* g = ImGui::GetCurrentContext();
    if (!g) return false;
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        t.held = false;
        if (g->OpenPopupStack.Size == 0) return false;
        const ImGuiWindow* under = windowUnderPress(e.button.x, e.button.y);
        const ImGuiWindow* root = under ? under->RootWindow : nullptr;
        for (const ImGuiPopupData& p : g->OpenPopupStack) {
            if (!p.Window) continue;
            if (p.Window->Flags & ImGuiWindowFlags_Modal) return false;
            // On a menu, or in the window that opened it (a list opened from a page): the press is theirs.
            if (root && (root == p.Window->RootWindow || (p.Window->ParentWindow && root == p.Window->ParentWindow->RootWindow))) return false;
        }
        t = {true, false, e};
        return true;
    }
    if (!t.held) return false;
    t.held = false;
    redrawIn(0.0);
    if (t.swiped || g->OpenPopupStack.Size == 0) return true;
    // A tap: the press it held back happens now, and this lift after it. On the 3D view it only closes the menu: no dab.
    closePopupsOnPressOutside(t.down);
    if (!windowUnderPress(t.down.button.x, t.down.button.y)) return true;
    lastInputPen_ = false;
    ImGui::GetIO().AddMousePosEvent(t.down.button.x, t.down.button.y); // (where the finger is was held back too)
    ImGui_ImplSDL3_ProcessEvent(&t.down);
    return false;
}

bool App::closePopupsOnPressOutside(const SDL_Event& e) {
    if (e.type != SDL_EVENT_MOUSE_BUTTON_DOWN) return false;
    ImGuiContext* g = ImGui::GetCurrentContext();
    if (!g || g->OpenPopupStack.Size == 0) return false;
    const float x = e.button.x, y = e.button.y;
    auto inside = [&](float rx, float ry, float rw, float rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; };
    const ImGuiWindow* under = windowUnderPress(x, y);
    const ImGuiWindow* hovered = under ? under->RootWindow : nullptr;
    for (const ImGuiPopupData& p : g->OpenPopupStack) {
        if (!p.Window) continue;
        if (p.Window->Flags & ImGuiWindowFlags_Modal) return false; // (a modal dialog keeps its clicks: Esc or its buttons)
        // Its own press: over it as ImGui sees it (an auto-sized popup grows a frame after its content), or in its rect.
        if (hovered == p.Window->RootWindow || inside(p.Window->Pos.x, p.Window->Pos.y, p.Window->Size.x, p.Window->Size.y))
            return false;
        // A press in the window that opened it: ImGui's first (a combo's own button closes it, an item acts). A menu
        // still open when that frame ends was not closed by it (ImGui keeps one when the press lands on an item, #210):
        // closeParentPressPopup closes it then.
        if (hovered && p.Window->ParentWindow && hovered == p.Window->ParentWindow->RootWindow) {
            parentPress_ = {p.PopupId, p.OpenFrameCount};
            return false;
        }
    }
    const bool palette = !dropdown_.empty();
    if (palette) {
        const ImVec4 r = sculptForgeLayout() ? menuRect_ : dropdownRect_;
        if (r.z > 0.0f && inside(r.x, r.y, r.z, r.w)) return false;
        for (const CanvasRect& bar : {shell_.paletteBar, shell_.title})
            if (inside(bar.x, bar.y, bar.w, bar.h)) return false; // (the menu names switch to another menu or close this one)
    }
    ImGui::ClosePopupToLevel(0, false);
    ImGui::FocusWindow(nullptr); // (a focused popup, even closed, blocks hovering the rest for a frame: the press)
    // On the bare canvas the press starts a stroke: ImGui still wants the mouse from the frame the popup was open.
    // (Not for a context menu or combo list: that press only closes it, no accidental stroke, #210. A palette menu's
    // press still acts, mode matrix.)
    const bool bare = !hovered || (hovered->Flags & ImGuiWindowFlags_Popup);
    if (bare) ImGui::GetIO().WantCaptureMouse = false;
    if (dropdown_ == "mypanel" && ui::AltHeld() && !ui::CtrlHeld()) return false; // an Alt-drag into it starts here: it comes back (keepMyPanelDropdown)
    const bool spent = bare && !palette && e.button.button == SDL_BUTTON_LEFT;
    dropdown_.clear();
    dropdownRect_ = ImVec4();
    menuX_ = 0.0f;
    menuRect_ = ImVec4();
    return spent;
}

void App::closeParentPressPopup() {
    const auto press = std::exchange(parentPress_, {});
    ImGuiContext* g = ImGui::GetCurrentContext();
    if (!press.first || !g) return;
    for (int i = 0; i < g->OpenPopupStack.Size; ++i)
        if (g->OpenPopupStack[i].PopupId == press.first && g->OpenPopupStack[i].OpenFrameCount == press.second) {
            ImGui::ClosePopupToLevel(i, false);
            return;
        }
}

bool App::closeTopPopupOnEscape() {
    ImGuiContext* g = ImGui::GetCurrentContext();
    // (With a palette drop-down open, its Esc closes it and what it holds together. A modal dialog keeps its Esc.)
    if (!g || g->OpenPopupStack.Size == 0 || !dropdown_.empty()) return false;
    if (shortcutConflictOpen() || !capturingShortcut_.empty()) return false; // (the shortcut editor's own Esc, Config.cpp)
    for (const ImGuiPopupData& p : g->OpenPopupStack)
        if (p.Window && (p.Window->Flags & ImGuiWindowFlags_Modal)) return false;
    if (phoneMenuUp()) return true;
    ImGui::ClosePopupToLevel(g->OpenPopupStack.Size - 1, true);
    return true;
}

void App::drawPaletteDropdown() {
    if (PanelWindow* panel = dropdown_.empty() ? nullptr : findPanel("palette." + dropdown_)) {
        // In a window of its own: that window comes up instead of a drop-down (PanelWindows.cpp).
        if (panel->window) SDL_RaiseWindow(panel->window);
        dropdown_.clear();
        openDropdown_ = false;
        return;
    }
    if (openDropdown_) {
        ImGui::OpenPopup("##palettedropdown");
        openDropdown_ = false;
    }
    if (dropdown_.empty()) return;
    const bool reopen = keepMyPanelDropdown(dropdown_); // (without taking the focus: that would end the drag's source item)
    if (reopen) ImGui::OpenPopup("##palettedropdown");
    const PaletteDef* def = findPalette(dropdown_);
    if (!def) {
        dropdown_.clear();
        return;
    }
    const float s = uiScale_;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float w = 300.0f * s;
    // Below the top shelf, not over it: the palette drops past the tool rows onto the canvas, so Draw | Move |
    // Sculpt and the sliders stay visible and usable while it is open (Tab hides the shelves: then under the bar).
    const CanvasRect& top = shell_.topShelf;
    const float y = top.h > 0.0f ? top.y + top.h + 2.0f * s : shell_.paletteBar.y + shell_.paletteBar.h;
    ImGui::SetNextWindowPos(ImVec2(std::clamp(dropdownX_, 4.0f * s, vp->Size.x - w - 4.0f * s), y));
    ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0), ImVec2(w, vp->Size.y - y - 8.0f * s - homeIndicatorInset()));
    // Whole-pixel padding: auto-fit truncates sizes, and a fraction of a pixel too little shows a scrollbar.
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(std::round(6.0f * s), std::round(6.0f * s)));
    const bool open = ImGui::BeginPopup("##palettedropdown", reopen ? ImGuiWindowFlags_NoFocusOnAppearing : 0);
    ImGui::PopStyleVar();
    if (!open) {
        dropdown_.clear();
        dropdownRect_ = ImVec4();
        return;
    }
    {
        const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        dropdownRect_ = ImVec4(wp.x, wp.y, ws.x, ws.y);
    }
    Demo::pushScope(def->name);
    if (def->scope) Demo::pushScope(def->scope);
    const std::string id = dropdown_;
    if (paletteHeader(id.c_str(), false, true)) drawPaletteBody(id);
    if (def->scope) Demo::popScope();
    Demo::popScope();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape) && !conflictPopupOpened_ && !ImGui::IsAnyItemActive()) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void App::drawTray(bool right, const CanvasRect& r) {
    const float s = uiScale_;
    std::vector<std::string>& list = right ? layout_.rightTray : layout_.leftTray;
    // A bottom sheet wider than a phone-sized block: the palettes sit in a centred block, not stretched edge to edge.
    const float padX = shell_.sheet ? std::max(6.0f * s, (r.w - shell::kSheetContentMaxW * s) * 0.5f) : 6.0f * s;
    if (!beginShellWindow(right ? "##RightTray" : "##LeftTray", r, theme::panelBg, ImVec2(padX, 6.0f * s), 0)) {
        ImGui::End();
        return;
    }
    const std::vector<std::string> ids = list; // headers may move palettes out
    for (const std::string& id : ids) {
        const PaletteDef* def = findPalette(id);
        if (!def) continue;
        if (PanelWindow* panel = findPanel("palette." + id)) {
            // In a window of its own (PanelWindows.cpp): a line that says so where it was, not a gap in the tray.
            ImGui::PushID(id.c_str());
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s  %s", tr(def->name), tr("In a window of its own"));
            if (panel->window) {
                if (ImGui::SmallButton(tr(ICON_LC_SQUARE_ARROW_OUT_UP_RIGHT "  Show it"))) SDL_RaiseWindow(panel->window);
                ImGui::SameLine();
            }
            if (ImGui::SmallButton(tr(ICON_LC_PANEL_TOP "  Back in the main window"))) dockPanel("palette." + id);
            ImGui::Dummy(ImVec2(0, 4.0f * s));
            ImGui::PopID();
            continue;
        }
        ImGui::PushID(id.c_str());
        Demo::pushScope(def->name);
        if (def->scope) Demo::pushScope(def->scope);
        const ImVec2 top = ImGui::GetCursorScreenPos();
        if (flashPalette_ == id) {
            const double t = ImGui::GetTime() - flashStart_;
            if (t < 0.05) ImGui::SetScrollHereY(0.0f);
            if (t < 0.9) {
                const float a = float(0.45 * (1.0 - t / 0.9));
                ImGui::GetWindowDrawList()->AddRectFilled(top, ImVec2(top.x + ImGui::GetContentRegionAvail().x, top.y + 24.0f * s),
                                                          theme::u32(theme::accent, a), theme::rounding(3.0f * s));
            } else {
                flashPalette_.clear();
            }
        }
        if (paletteHeader(id.c_str(), true, right)) {
            drawingTray_ = true; // (the Bench's Tool sections)
            benchHidden_ = 0;
            drawPaletteBody(id);
            drawingTray_ = false;
            if (id == "tool" && calm2027()) { // the 2027 right panel: "All tools - N more", a search box (Palettes.cpp)
                drawAllTools2027();
            } else if (benchHidden_ > 0) { // the sections this Bench leaves out: one quiet row, never a silent gap
                const std::string more = std::string(tr("More sections")) + "##bench.more";
                ImGui::PushStyleColor(ImGuiCol_Text, theme::textDim);
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
                const bool all = ImGui::Button(more.c_str(), ImVec2(-1.0f, 0.0f));
                { // the count, right-aligned in the row: "+18"
                    const std::string n = "+" + std::to_string(benchHidden_);
                    const ImVec2 a = ImGui::GetItemRectMin(), c = ImGui::GetItemRectMax();
                    const ImVec2 ts = ImGui::CalcTextSize(n.c_str());
                    ImGui::GetWindowDrawList()->AddText(ImVec2(c.x - ts.x - 8.0f * s, std::floor((a.y + c.y - ts.y) * 0.5f)),
                                                        theme::u32(theme::textDim), n.c_str());
                }
                if (all) showAllBenchSections();
                ImGui::PopStyleColor(2);
                ui::HelpText("More sections", nullptr,
                             "This Bench shows the Tool sections for its stage. Click to show every section here; the Mesh menu and "
                             "F3 always have them all.",
                             "Benches");
            }
            ImGui::Dummy(ImVec2(0, 4.0f * s));
        }
        if (def->scope) Demo::popScope();
        Demo::popScope();
        ImGui::PopID();
    }
    if (list.empty()) {
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const char* hint = "Click a palette's " ICON_LC_PANEL_RIGHT " icon\nor drag it here";
        const ImVec2 ts = ImGui::CalcTextSize(hint);
        ImGui::SetCursorPos(ImVec2((avail.x - ts.x) * 0.5f + 6.0f * s, std::max(ImGui::GetCursorPosY(), avail.y * 0.4f)));
        ImGui::TextDisabled("%s", hint);
    }
    // The whole tray accepts palettes dragged by their header icon.
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (ImGui::BeginDragDropTargetCustom(window->Rect(), ImGui::GetID("##traydrop"))) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SF_PALETTE"))
            movePaletteToTray(static_cast<const char*>(payload->Data), right);
        ImGui::EndDragDropTarget();
    }
    ImGui::End();
}

void App::drawDivider(bool right, const CanvasRect& r) {
    if (r.w <= 0.0f) return;
    const float s = uiScale_;
    if (!beginShellWindow(right ? "##RightDivider" : "##LeftDivider", r, theme::shellBg, ImVec2(0, 0))) {
        ImGui::End();
        return;
    }
    const bool open = trayShown(right);
    const bool sheetGrip = open && shell_.sheet; // an upright window's bottom sheet: this is the strip along its top edge
    ImGui::InvisibleButton(right ? "##rightdivider" : "##leftdivider", ImVec2(r.w, r.h));
    const bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
    ImGuiIO& io = ImGui::GetIO();
    if (hovered || active) ImGui::SetMouseCursor(sheetGrip ? ImGuiMouseCursor_ResizeNS : ImGuiMouseCursor_ResizeEW); // (open or folded: a drag works on both, owner 12-11)
    // Dragging the grip resizes: the tray follows the pointer (its width, a sheet's height) and lets go at its steps (no lines are drawn over the view: owner 12-10)
    // (Compact, Full; below Compact it folds), and on release it snaps there. `raw` is what the pointer asked for, unclamped.
    ImGuiStorage* store = ImGui::GetStateStorage();
    const ImGuiID rawId = ImGui::GetID("##rawsize");
    float& width = right ? layout_.rightTrayWidth : layout_.leftTrayWidth;
    const float logicalW = io.DisplaySize.x / s;
    const float sheetNow = right ? shell_.rightTray.h / s : shell_.leftTray.h / s;
    if (open && ImGui::IsItemActivated()) store->SetFloat(rawId, sheetGrip ? sheetNow : trayWidth(width, logicalW));
    if (active && open && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 3.0f * s)) {
        const float delta = sheetGrip ? -io.MouseDelta.y : sideDragDelta(io.MouseDelta.x, right != layout_.leftHanded); // (the mirrored layout draws the right tray on the left)
        if (delta != 0.0f) {
            const float raw = store->GetFloat(rawId, sheetGrip ? sheetNow : trayWidth(width, logicalW)) + delta / s;
            store->SetFloat(rawId, raw);
            if (sheetGrip) layout_.sheetDragH = std::max(raw, 1.0f);
            else {
                width = dragTrayWidth(raw);
            }
            noteLayoutChanged();
        }
    }
    if (ImGui::IsItemDeactivated()) {
        if (io.MouseDragMaxDistanceSqr[0] < 9.0f * s * s) {
            setTrayOpen(right, !open);
        } else if (open) {
            const float raw = store->GetFloat(rawId, 0.0f);
            layout_.sheetDragH = 0.0f;
            if (sheetGrip) {
                const int step = snapStep(raw, shell_.sheetCompactH / s, shell_.sheetFullH / s);
                if (step == 0) setTrayOpen(right, false);
                else layout_.sheetStep = step;
            } else if (dragFoldsTray(raw)) {
                setTrayOpen(right, false); // (what stays stored is what it reopens to)
                width = shell::kTrayMinW;
            } else
                width = dragTrayWidth(raw); // (the width it was dragged to stays, and is saved with the layout)
            noteLayoutChanged();
        }
    }
    ui::HelpText(right ? "Right tray" : "Left tray", nullptr,
                 "Click to open or close the tray, drag to resize it. Palettes go in trays from their header icon.",
                 "Shell");
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float cx = std::floor(r.x + r.w * 0.5f), cy = r.y + r.h * 0.5f;
    const ImU32 grip = theme::u32(hovered || active ? theme::textBright : theme::textDim, hovered || active ? 0.9f : 0.5f); // (the panel's shade, never the accent)
    // (five dots: the grip that drags; a plain tap still opens or closes)
    auto dots = [&](bool horizontal) {
        for (int i = -2; i <= 2; ++i)
            dl->AddCircleFilled(horizontal ? ImVec2(cx + 7.0f * i * s, cy) : ImVec2(cx, cy + 7.0f * i * s), 1.6f * s, grip, 8);
    };
    if (sheetGrip) // (along the sheet's top edge; a tap closes it, a drag resizes it)
        dots(true);
    else if (open) // (an open tray's own edge; folded, its line on the model's edge is the handle: no second grip beside it, artist-qa 12-11)
        dots(false);
    ImGui::End();
}

// Focus mode (ui.focus_mode): the shell draws no shelf, tray or grabber while layout_.focusMode is on (ShellGeometry: shelves = false);
// shelvesHidden, the trays and every shelf's own state stay as they were, so leaving puts everything back exactly.
void App::setFocusMode(bool on) {
    if (on == layout_.focusMode) return;
    layout_.focusMode = on;
    updateCameraAspect();
    std::string key = "Shift+Tab";
    const std::vector<Chord> chords = parseChords(actions_.shortcutText("ui.focus_mode"));
    if (!chords.empty()) key = chordText(chords.front());
    std::string hint = tr("Press %s to bring the panels back");
    if (const size_t at = hint.find("%s"); at != std::string::npos) hint.replace(at, 2, key);
    if (!on && status_ == hint) status_.clear(); // (the panels are back: the menu bar's copy of the note must not outlive it, artist-qa 12-12)
    if (on && !layout_.focusHintSeen && touchLayout() && uiPrefs_.preview2027) { // (touch + 2027: the labeled Show panels pill is the way back, the key note would name a key it has not got)
        layout_.focusHintSeen = true;
        noteLayoutChanged();
    } else if (on && !layout_.focusHintSeen) { // once: say how to get the panels back (the menu bar and View > Show all panels stay too)
        layout_.focusHintSeen = true;
        toastInViewport(hint, 2.5);
        noteLayoutChanged();
    }
    redrawIn(0.0);
}

void App::setShelfHidden(int shelf, bool hidden) {
    const int bit = 1 << shelf;
    if (!hidden && shell_.libraryFolded && (shelf == kShelfLeft || shelf == kShelfRight) && !(layout_.shelvesHidden & bit) && libraryBrowser_.open()) {
        libraryBrowser_.toggle(); // (the open Library folded the shelf: its edge line brings it back by closing the Library, which restores what was open)
        return;
    }
    layout_.shelvesHidden = hidden ? (layout_.shelvesHidden | bit) : (layout_.shelvesHidden & ~bit);
    if (!hidden && (shelf == kShelfLeft || shelf == kShelfRight) && libraryBrowser_.open() && shellGeometry().libraryFolded)
        libraryBrowser_.toggle(); // (a shelf the person opens while the Library is up on a short window: the Library would fold it at once, so it closes instead)
    updateCameraAspect();
}

// The edges (owner 12-11, the edge language; ShellGeometry.h computeEdges): every shelf, tray and the Library keeps a thin line on its
// own edge toward the model, open or folded. Click or tap it: the panel opens or closes. Drag it: the panel follows and snaps on
// release (below its fold point it folds). All solid (owner 12-11), two halves apart by a gap; the panel's own shade, never the accent,
// no words, no tooltip ("the edge will imply that you can move it", owner 12-10). A touch layout has no hover: its lines are always
// drawn a little wider and their press zones are a finger's (44 pt / 48 dp, inward of the system's gesture margins).
EdgeMetrics App::edgeMetrics() const {
    const float s = uiScale_;
    const ImGuiIO& io = ImGui::GetIO();
    EdgeMetrics em;
    const bool touch = touchLayout();
    em.restW = (touch ? shell::kEdgeTouchRestW : shell::kEdgeRestW) * s;
    if (!touch) em.hitAcross = shell::kEdgeMouseHit * s;
    else if (io.MouseSource == ImGuiMouseSource_Pen) em.hitAcross = shell::kEdgePenHit * s; // (a pen's tip is precise: a stroke near the edge stays a stroke)
    else {
#if defined(SF_IOS)
        em.hitAcross = edgeFingerHit(s, 1.0f, 0.0f); // (window px are points on iOS)
#else
        const float density = touchDisplay_.w > 0 ? (displayScaleOverride_ > 0.0f ? displayScaleOverride_ : 1.0f)
                                                  : (window_ ? SDL_GetWindowDisplayScale(window_) : 1.0f);
        em.hitAcross = edgeFingerHit(s, 0.0f, density);
#endif
    }
    if (touch) {
        const SafeInsets in = safeInsets(), g = gestureInsets();
        em.insetL = std::max(in.l, g.l), em.insetR = std::max(in.r, g.r), em.insetT = in.t, em.insetB = in.b;
    }
    em.windowW = io.DisplaySize.x, em.windowH = io.DisplaySize.y;
    if (timelineStripH_ > 0.0f && !cleanView_) { // the History strip along the top or the bottom of the model
        if (timelineTopInset_ > 0.0f) em.topBand0 = timelineStripY_, em.topBand1 = timelineStripY_ + timelineStripH_;
        else em.bottomBand0 = timelineStripY_, em.bottomBand1 = timelineStripY_ + timelineStripH_;
        em.bandX0 = timelineBandX0_, em.bandX1 = timelineBandX1_;
    }
    if (uiPrefs_.showAxes && !cleanView_ && !moreSpace2027()) { // the corner gizmo's disc and the view's name under it
        const glm::vec2 c = axisGizmoCentre();
        const float r = kAxisGizmoDisc * axisGizmoUnit() + 4.0f * s;
        em.avoid[0] = {c.x - r, c.y - r, 2.0f * r, 2.0f * r + ImGui::GetFontSize() + 6.0f * s};
    }
    if (libraryBrowser_.open() && !cleanView_) em.libraryH = std::min(LibraryBrowser::height(layout_, s), shell_.canvas.h);
    return em;
}

// The system's gesture margins (Android's gesture navigation: a swipe in from the left or right edge is Back), window px. 0 elsewhere,
// with three-button navigation, and before Android 10. UI tests: `safe_area L T R B GL GR`.
App::SafeInsets App::gestureInsets() const {
    if (safeInsetsTest_) return gestureInsetsTestValue_;
    SafeInsets g;
#ifdef __ANDROID__
    static double at = -10.0;
    static SafeInsets cached;
    const double now = ImGui::GetTime();
    if (now - at > 1.0) { // (a JNI walk: once a second is plenty, it changes with the navigation mode only)
        at = now;
        cached = {};
        auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
        jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
        if (env && activity && android_get_device_api_level() >= 29) {
            auto call = [&](jobject o, const char* name, const char* sig) -> jobject {
                if (!o) return nullptr;
                jclass c = env->GetObjectClass(o);
                jmethodID m = c ? env->GetMethodID(c, name, sig) : nullptr;
                jobject r = m ? env->CallObjectMethod(o, m) : nullptr;
                if (c) env->DeleteLocalRef(c);
                if (env->ExceptionCheck()) env->ExceptionClear(), r = nullptr;
                return r;
            };
            jobject window = call(activity, "getWindow", "()Landroid/view/Window;");
            jobject decor = call(window, "getDecorView", "()Landroid/view/View;");
            jobject insets = call(decor, "getRootWindowInsets", "()Landroid/view/WindowInsets;");
            jobject sys = call(insets, "getSystemGestureInsets", "()Landroid/graphics/Insets;");
            if (sys) {
                jclass c = env->GetObjectClass(sys);
                jfieldID l = c ? env->GetFieldID(c, "left", "I") : nullptr, r = c ? env->GetFieldID(c, "right", "I") : nullptr;
                if (l && r) cached.l = float(env->GetIntField(sys, l)), cached.r = float(env->GetIntField(sys, r));
                if (env->ExceptionCheck()) env->ExceptionClear(), cached = {};
                if (c) env->DeleteLocalRef(c);
            }
            for (jobject o : {sys, insets, decor, window})
                if (o) env->DeleteLocalRef(o);
        }
    }
    g = cached;
#endif
    return g;
}

namespace {
// The size a drag on an edge works in, logical px: a tray's width, the left shelf's width, the bottom shelf's height, the Library's
// height; the right and top shelves have one size (a drag past kEdgeFlip opens or folds them, as the old tabs did).
constexpr float kEdgeFlip = 20.0f;
} // namespace

float App::edgeSize(int id) const {
    const float s = std::max(uiScale_, 0.01f), logicalW = ImGui::GetIO().DisplaySize.x / s;
    switch (id) {
    case kEdgeLeftTray: return trayWidth(layout_.leftTrayWidth, logicalW);
    case kEdgeRightTray: return trayWidth(layout_.rightTrayWidth, logicalW);
    case kEdgeLeftShelf: return leftShelfWidth(layout_.leftShelfWidth, logicalW);
    case kEdgeBottomShelf: return shell::bottomShelfSize(layout_.shelfTiles).shelfH;
    case kEdgeLibrary: return LibraryBrowser::height(layout_, 1.0f);
    default: return 0.0f;
    }
}

// Opens or folds the panel an edge stands for (a tap, a finished drag, Tab over it).
void App::setEdgeOpen(int id, bool open) {
    const bool wasOpen = shell_.edge[id].open;
    switch (id) {
    case kEdgeTopShelf: setShelfHidden(kShelfTop, !open); break;
    case kEdgeLeftShelf: setShelfHidden(kShelfLeft, !open); break;
    case kEdgeRightShelf: setShelfHidden(kShelfRight, !open); break;
    case kEdgeBottomShelf: setShelfHidden(kShelfBottom, !open); break;
    case kEdgeLeftTray: setTrayOpen(false, open); break;
    case kEdgeRightTray: setTrayOpen(true, open); break;
    case kEdgeLibrary: libraryBrowser_.setOpen(open); break;
    default: return;
    }
    if (wasOpen && !open && !layout_.handleHintSeen) { // the first fold: its line stays wide a moment, once (the first-fold cue)
        grabberCueUntil_ = ImGui::GetTime() + 2.0;
        edgeCue_ = id;
    }
    layout_.handleHintSeen = layout_.handleHintSeen || wasOpen != open;
    layout_.sculptHintSeen = true; // (they found the way themselves: no second hint)
    noteLayoutChanged();
}

// A drag on an edge: `raw` is the size the pointer asks for (logical px, unclamped). Live: the panel follows it.
void App::edgeDragTo(int id, float raw, bool release) {
    const float s = std::max(uiScale_, 0.01f), logicalW = ImGui::GetIO().DisplaySize.x / s;
    EdgeDrag& d = edgeDrag_;
    const bool open = shell_.edge[id].open;
    switch (id) {
    case kEdgeLeftTray:
    case kEdgeRightTray: {
        const bool right = id == kEdgeRightTray;
        float& width = right ? layout_.rightTrayWidth : layout_.leftTrayWidth;
        if (!open && raw >= shell::kFoldShare * shell::kTrayMinW && !release) setTrayOpen(right, true); // (pulled out far enough: it opens and follows)
        if (shell_.sheet || shell_.narrow) { // (one size there: open or folded)
            if (release && open && raw < shell::kFoldShare * shell::kTrayMinW) setEdgeOpen(id, false);
            break;
        }
        if (!release) {
            if (open || raw >= shell::kFoldShare * shell::kTrayMinW) {
                width = dragTrayWidth(raw);
            }
        } else if (dragFoldsTray(raw)) {
            if (open) setEdgeOpen(id, false); // (what stays stored is what it reopens to)
            width = d.startOpen ? d.start : width;
        } else
            width = dragTrayWidth(raw); // (it stays where it was let go: no jump to a step)
        noteLayoutChanged();
        break;
    }
    case kEdgeLeftShelf: {
        const float base = leftShelfWidth(0.0f, logicalW);
        if (!open && !release && raw >= shell::kFoldShare * base) setShelfHidden(kShelfLeft, false);
        if (!release) {
            if (open || raw >= shell::kFoldShare * base) {
                const float w = leftShelfWidth(raw, logicalW);
                layout_.leftShelfWidth = w <= base ? 0.0f : std::floor(w);
            }
        } else if (raw < shell::kFoldShare * base) {
            layout_.leftShelfWidth = d.startOpen && d.start > base ? d.start : 0.0f; // (it reopens at the width it had)
            if (open) setEdgeOpen(id, false);
        } else {
            const float w = leftShelfWidth(raw, logicalW); // (it stays where it was let go)
            layout_.leftShelfWidth = w <= base ? 0.0f : std::floor(w);
        }
        noteLayoutChanged();
        break;
    }
    case kEdgeBottomShelf: {
        const float small = shell::bottomShelfSize(0).shelfH, mid = shell::bottomShelfSize(1).shelfH, big = shell::bottomShelfSize(2).shelfH;
        if (!open && !release && raw >= shell::kFoldShare * small) setShelfHidden(kShelfBottom, false);
        if (release && raw < shell::kFoldShare * small) {
            if (open) setEdgeOpen(id, false);
            break;
        }
        if (open || raw >= shell::kFoldShare * small) {
            const int tiles = raw < 0.5f * (small + mid) ? 0 : raw < 0.5f * (mid + big) ? 1 : 2;
            if (tiles != layout_.shelfTiles) layout_.shelfTiles = tiles, noteLayoutChanged();
        }
        break;
    }
    case kEdgeLibrary: {
        const LibraryFit f = libraryFit(raw, d.startTile);
        if (!f.closed) {
            if (!open && !release) libraryBrowser_.setOpen(true);
            layout_.libraryRows = f.rows, layout_.libraryTile = f.tile;
        } else if (release) {
            layout_.libraryRows = d.startRows, layout_.libraryTile = d.startTile; // (it reopens at the size it had)
            if (open) setEdgeOpen(id, false);
        }
        noteLayoutChanged();
        break;
    }
    default: { // the right and top shelves: one size; a pull of kEdgeFlip px across opens or folds them, as soon as it is made
        const float moved = raw - (d.startOpen ? d.start : 0.0f);
        if (!release && ((!open && moved >= kEdgeFlip) || (open && moved <= -kEdgeFlip))) {
            setEdgeOpen(id, !open);
            d.cancelled = true; // (done: the rest of this drag does nothing)
        }
        break;
    }
    }
}

void App::drawEdges() {
    static const char* const kWindows[kEdgeCount] = {"##EdgeTopShelf", "##EdgeLeftShelf", "##EdgeRightShelf", "##EdgeBottomShelf",
                                                     "##EdgeLeftTray", "##EdgeRightTray", "##EdgeLibrary"};
    static const char* const kIds[kEdgeCount] = {"##edge.top",       "##edge.left",       "##edge.right",  "##edge.bottom",
                                                 "##edge.lefttray",  "##edge.righttray",  "##edge.library"};
    const float s = uiScale_;
    ImGuiIO& io = ImGui::GetIO();
    const bool touch = touchLayout();
    computeEdges(shell_, layout_, edgeMetrics());
    // The one-time bubbles sit beside a line, centred on it; the corner gizmo (its disc and the view's name under it) may lie in their way
    // (a fresh phone: the cue covered "Front view"): the bubble slides along the line's side to clear it, its arrow still on the line.
    const CanvasRect gizmo = edgeMetrics().avoid[0];
    auto clearOfGizmo = [&gizmo, s](float bx, float bw, float by, float bh, float lineY) {
        if (gizmo.w > 0.0f && gizmo.h > 0.0f && bx < gizmo.x + gizmo.w && bx + bw > gizmo.x && by < gizmo.y + gizmo.h && by + bh > gizmo.y)
            by = lineY >= gizmo.y + 0.5f * gizmo.h ? gizmo.y + gizmo.h + 4.0f * s : gizmo.y - bh - 4.0f * s; // (the line below it: under it; above it: over it)
        return by;
    };
    handleHintDrawn_ = false;
    // The bubbles are drawn over everything: skip one while a titled window (a panel such as Generate 3D) lies under its rect.
    auto windowCovers = [](float bx, float by, float bw, float bh) {
        for (const ImGuiWindow* w : ImGui::GetCurrentContext()->Windows)
            if (w->WasActive && !w->Hidden && !(w->Flags & (ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_Popup)) &&
                w->Name[0] != '#' && bx < w->Pos.x + w->Size.x && bx + bw > w->Pos.x && by < w->Pos.y + w->Size.y && by + bh > w->Pos.y)
                return true;
        return false;
    };
    if (edgeDrag_.id >= 0 && !ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsMouseReleased(ImGuiMouseButton_Left))
        edgeDrag_ = {}; // (its edge went away under it: a sheet opened, Clean view)
    { // a side shelf that comes out over the canvas (a narrow touch window) goes above the History strip, once, when it appears
        static int lastHidden = -1;
        if (shell_.overlaySides)
            for (const int k : {kShelfLeft, kShelfRight})
                if (shell_.shelves && !(layout_.shelvesHidden & (1 << k)) && (lastHidden < 0 || (lastHidden & (1 << k))))
                    if (ImGuiWindow* w = ImGui::FindWindowByName(kShelfWindows[k])) ImGui::BringWindowToDisplayFront(w);
        lastHidden = layout_.shelvesHidden;
    }
    const double now = ImGui::GetTime();
    const bool buttons = ImGui::IsMouseDown(0) || ImGui::IsMouseDown(1) || ImGui::IsMouseDown(2); // (a stroke or an orbit near an edge does not light it)
    const bool cue = now < grabberCueUntil_;
    if (cue) redrawIn(std::max(0.02, grabberCueUntil_ - now + 0.02));
    ImGuiWindow* library = ImGui::FindWindowByName(tr("Library")); // (the lines keep clear of the History strip: computeEdges)
    // The line's colour: the shell's own, a shade lighter (a shade darker on a light panel); brighter when hot.
    auto shade = [&](float lift) {
        const ImVec4 panel = theme::shellBg;
        const float lum = 0.2126f * panel.x + 0.7152f * panel.y + 0.0722f * panel.z, to = lum > 0.5f ? 0.0f : 1.0f;
        return ImVec4(panel.x + (to - panel.x) * lift, panel.y + (to - panel.y) * lift, panel.z + (to - panel.z) * lift, 1.0f);
    };
    foldChips_.clear();
    for (int id = 0; id < kEdgeCount; ++id) {
        const EdgeSlot& e = shell_.edge[id];
        EdgeLook& look = edgeLook_[id];
        look.drawn = false;
        if (!e.present) {
            look.ease = 0.0f;
            continue;
        }
        if (!e.open && id != kEdgeLibrary) foldChips_.push_back(e.hit); // (a folded shelf or tray: a closed Library is its usual state)
        ImGui::SetNextWindowPos(ImVec2(e.hit.x, e.hit.y));
        ImGui::SetNextWindowSize(ImVec2(e.hit.w, e.hit.h));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
        const bool shown = ImGui::Begin(kWindows[id], nullptr, kShellFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(3);
        if (!shown) {
            ImGui::End();
            continue;
        }
        if (library && library->Active) { // just above the Library strip (its own edge reaches into it), below what came later (palettes, pop-ups)
            ImGuiContext& gc = *ImGui::GetCurrentContext();
            ImGuiWindow* self = ImGui::GetCurrentWindow();
            const int li = ImGui::FindWindowDisplayIndex(library), ei = ImGui::FindWindowDisplayIndex(self);
            if (li >= 0 && ei >= 0 && ei < li) {
                gc.Windows.erase(gc.Windows.Data + ei);
                gc.Windows.insert(gc.Windows.Data + li, self); // (the Library moved down one: this lands right after it)
            }
        }
        ImGui::PushItemFlag(ImGuiItemFlags_NoNav | ImGuiItemFlags_NoTabStop, true); // (no keyboard focus ring: nothing orange)
        ImGui::InvisibleButton(kIds[id], ImVec2(e.hit.w, e.hit.h));
        ImGui::PopItemFlag();
        ui::NoHoverRing(ImGui::GetItemID());
        const bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
        const bool vertical = e.side < 2;
        const float sign = e.side == 0 || e.side == 2 ? 1.0f : -1.0f; // (inward: toward the model)
        // The state machine: a press, then a tap (released within the slop) or a drag across; a drag along the edge first is not ours.
        if (ImGui::IsItemActivated()) {
            edgeDrag_ = {};
            edgeDrag_.id = id;
            edgeDrag_.startOpen = e.open;
            edgeDrag_.start = e.open ? edgeSize(id) : 0.0f;
            edgeDrag_.startTile = layout_.libraryTile;
            edgeDrag_.startRows = layout_.libraryRows;
            if (id == kEdgeLeftShelf) edgeDrag_.start = e.open ? edgeSize(id) : 0.0f;
            edgeDrag_.cancelled = ui::TapClosedPopup(); // (a tap outside an open menu closes the menu only: the brush row stayed folded)
        }
        EdgeDrag& d = edgeDrag_;
        if (d.id == id && (active || ImGui::IsItemDeactivated())) {
            const ImVec2 delta(io.MousePos.x - io.MouseClickedPos[0].x, io.MousePos.y - io.MouseClickedPos[0].y);
            const float across = (vertical ? delta.x : delta.y) * sign, along = vertical ? delta.y : delta.x;
            const float slop = 8.0f * s;
            if (!d.dragging && !d.cancelled) {
                if (std::fabs(along) > slop && std::fabs(along) > 1.5f * std::fabs(across)) d.cancelled = true;
                else if (std::fabs(across) >= slop) d.dragging = true;
            }
            const bool release = ImGui::IsItemDeactivated();
            if (d.dragging && !d.cancelled && !d.startOpen && across / s >= kEdgeFlip) { // pulled out of a fold: it opens at its own size, then follows
                setEdgeOpen(id, true);
                d.startOpen = true;
                d.start = edgeSize(id) - across / s;
                // (done for every panel: it comes back at the size it had, as a tap brings it, however far the pull goes; a second pull from
                // the open edge resizes it. A pull that kept widening it opened at 168 what a tap opened at 88: GitHub #278 follow-up, artist-qa 12-17)
                d.cancelled = true;
            }
            if (d.dragging && !d.cancelled) edgeDragTo(id, d.start + across / s, release);
            else if (release && !d.dragging && !d.cancelled) setEdgeOpen(id, !e.open); // a tap
            if (release) d = {};
        }
        // Hot: under the pointer (a mouse, a hovering pen) or held; on touch only while held.
        const bool hot = active || (hovered && !buttons && !touch) || (cue && edgeCue_ == id);
        const float to = hot ? 1.0f : 0.0f;
        look.ease = uiPrefs_.reduceMotion ? to : to > look.ease ? std::min(to, look.ease + io.DeltaTime / 0.12f) : std::max(to, look.ease - io.DeltaTime / 0.15f);
        if (look.ease != to) redrawIn(0.016);
        look.drawn = look.ease > 0.5f;
        if (hovered || active) ImGui::SetMouseCursor(vertical ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS); // (the resize arrow, open or folded: a drag works on both, owner 12-11)
        // The line: at rest its quiet width; hot, wider and brighter. Drawn over the whole window (it may lie past this window's edge).
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->PushClipRectFullScreen();
        const float restW = vertical ? e.line.w : e.line.h, hotW = (touch ? shell::kEdgeTouchHotW : shell::kEdgeHotW) * s;
        const float w = restW + (hotW - restW) * look.ease;
        const float restAlpha = touch ? 0.70f : 0.40f, alpha = restAlpha + (1.0f - restAlpha) * look.ease;
        const ImU32 col = theme::u32(shade(0.35f - 0.10f * look.ease), alpha);
        // (the line hugs the edge: it grows into the model, never past the edge)
        const float x0 = e.side == 1 ? e.line.x + e.line.w - w : e.line.x, y0 = e.side == 3 ? e.line.y + e.line.h - w : e.line.y;
        const ImVec2 a(x0, y0), b(vertical ? x0 + w : e.line.x + e.line.w, vertical ? e.line.y + e.line.h : y0 + w);
        const float r = std::min(w * 0.5f, 2.0f * s);
        dl->AddRectFilled(a, b, col, r);
        dl->PopClipRect();
        // The one-time bubble beside the folded left shelf's line on a touch screen: said once, gone for good after a tap or a while.
        if (id == kEdgeLeftShelf && !e.open && touch && !uiPrefs_.preview2027 && !shell_.libraryFolded && !layout_.handleHintSeen && !firstLoadState().blocked && !firstLoadNotesPending()) {
            static double hintSince = 0.0;
            if (hintSince <= 0.0) hintSince = now;
            if (now - hintSince > 20.0) {
                layout_.handleHintSeen = true;
                noteLayoutChanged();
            } else {
                redrawIn(20.0 - (now - hintSince) + 0.05);
                const char* text = tr("Tap to show the tools");
                const float pad = 8.0f * s;
                const ImVec2 ts = ImGui::CalcTextSize(text);
                const bool onLeft = e.side == 0;
                const float bw = ts.x + 2.0f * pad, bh = ts.y + 1.5f * pad, my = e.line.y + e.line.h * 0.5f;
                const float bx = onLeft ? e.hit.x + e.hit.w + 8.0f * s : e.hit.x - 8.0f * s - bw;
                const float by = clearOfGizmo(bx, bw, my - bh * 0.5f, bh, my);
                const float ay = std::clamp(my, by + 7.0f * s, by + bh - 7.0f * s); // (the arrow stays on the bubble's side, pointing along to the line)
                if (!windowCovers(bx, by, bw, bh)) {
                    handleHintDrawn_ = true;
                    ImDrawList* fg = ImGui::GetForegroundDrawList();
                    const ImU32 bc = theme::u32(theme::accent);
                    fg->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), bc, theme::rounding(6.0f * s));
                    const float tx = onLeft ? bx : bx + bw, dx = onLeft ? -7.0f * s : 7.0f * s;
                    fg->AddTriangleFilled(ImVec2(tx, ay - 5.0f * s), ImVec2(tx, ay + 5.0f * s), ImVec2(tx + dx, ay), bc);
                    fg->AddText(ImVec2(bx + pad, by + 0.75f * pad), theme::u32(theme::textOnAccent), text);
                }
            }
        }
        // The second time: the first stroke on a phone while the tools are folded and the first bubble is long gone (said for 6 s, once, never again).
        if (id == kEdgeLeftShelf && !e.open && touch && !uiPrefs_.preview2027 && std::min(io.DisplaySize.x, io.DisplaySize.y) / s < shell::kPhoneShortSide) {
            static double sculptHintAt = 0.0;
            if (sculptHintAt <= 0.0 && drag_ == Drag::Stroke && layout_.handleHintSeen && !layout_.sculptHintSeen) {
                sculptHintAt = now;
                layout_.sculptHintSeen = true;
                noteLayoutChanged();
            }
            if (sculptHintAt > 0.0 && now - sculptHintAt < 6.0) {
                redrawIn(6.05 - (now - sculptHintAt));
                const char* text = tr("Tap to show the tools");
                const float pad = 8.0f * s;
                const ImVec2 ts = ImGui::CalcTextSize(text);
                const float bw = std::min(ts.x + 2.0f * pad, std::max(io.DisplaySize.x - e.hit.x - 16.0f * s, 80.0f * s)), bh = ts.y + 1.5f * pad;
                const float bx = e.side == 0 ? e.hit.x + e.hit.w + 8.0f * s : e.hit.x - 8.0f * s - bw;
                const float lineY = e.line.y + e.line.h * 0.5f, by = clearOfGizmo(bx, bw, lineY - bh * 0.5f, bh, lineY);
                if (!windowCovers(bx, by, bw, bh)) {
                    ImDrawList* fg = ImGui::GetForegroundDrawList();
                    fg->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), theme::u32(theme::accent), theme::rounding(6.0f * s));
                    fg->PushClipRect(ImVec2(bx, by), ImVec2(bx + bw, by + bh), true);
                    fg->AddText(ImVec2(bx + pad, by + 0.75f * pad), theme::u32(theme::textOnAccent), text);
                    fg->PopClipRect();
                }
            }
        }
        ImGui::End();
    }
}

// ---------------------------------------------------------------------------
// Shelves
// ---------------------------------------------------------------------------

void App::drawShelf(int shelf, const CanvasRect& r) {
    const float s = uiScale_;
    // (the 2027 header: the right shelf lies down as wrapped rows of buttons)
    const bool railRow = shelf == kShelfRight && shell_.railInHeader;
    const bool header = railRow || (shelf == kShelfTop && shell_.topInHeader);
    const bool vertical = !railRow && (shelf == kShelfLeft || shelf == kShelfRight);
    railCellW_ = 0.0f;
    if (railRow) {
        shelfFit_[kShelfRight] = touchLayout() ? 1.1f : 1.0f; // (40 px buttons, 44 under a finger)
        const float cell = (touchLayout() ? 44.0f : 36.0f) * s, avail = r.w - 8.0f * s, gap = 2.0f * s;
        const int n = std::max(1, shellMetrics().headerRail), perRow = std::max(1, int((avail + gap) / (cell + gap)));
        const int cols = std::min(n, perRow);
        railCellW_ = std::floor((avail - float(cols - 1) * gap) / float(cols));
    }
    const ImVec2 pad = shelf == kShelfTop      ? ImVec2(6.0f * s, 4.0f * s)
                       : shelf == kShelfBottom ? ImVec2(6.0f * s, 3.0f * s)
                       : shelf == kShelfLeft   ? ImVec2(6.0f * s, 6.0f * s)
                       : railRow               ? ImVec2(4.0f * s, 2.0f * s)
                                               : ImVec2(4.0f * s, 6.0f * s);
    if (!beginShellWindow(kShelfWindows[shelf], r, header ? theme::panelBg : theme::shellBg, pad,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse, false)) {
        ImGui::End();
        return;
    }
    std::vector<std::string>& items = shelf == kShelfTop    ? layout_.topShelf
                                      : shelf == kShelfLeft  ? layout_.leftShelf
                                      : shelf == kShelfRight ? layout_.rightShelf
                                                             : layout_.bottomShelf;
    const std::vector<std::string> list = items; // items may be removed from their own context menu
    std::vector<ImRect> rects;
    std::vector<int> indices;
    if (shelf == kShelfBottom) {
        const int tiles = int(std::count_if(list.begin(), list.end(), [](const std::string& id) { return id != "sep" && id != "row"; }));
        const float avail = r.w - 2.0f * pad.x - 48.0f * s; // the [+] tile is narrower
        const shell::BottomShelfSize size = shell::bottomShelfSize(layout_.shelfTiles);
        float tileW = avail / float(std::max(tiles - 1, 1)) - 4.0f * s;
        // Fingers: a row that runs past the window scrolls whatever the tiles' width, so there they keep a width their names
        // fit (owner 12-13, Pixel: "the bottom interface looks squished": every tile at 44 dp, each name cut to "Clay Bl...").
        if (touchLayout() && tileW < size.tileMinW * s) tileW = 72.0f * s;
        bottomTileW_ = std::clamp(tileW, size.tileMinW * s, size.tileMaxW * s);
    }
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f * s, 4.0f * s));
    bool lineStart = true;
    int prevShown = -1; // the last item drawn on this line (contextual items may be skipped)
    const bool folded = shelf == kShelfRight && (rightShelfFolded_ || calm2027()) && !layout_.customize; // (calm: the view toggles share one View button)
    bool foldShown = false, flashFold = false;
    ImRect viewFoldRect;
    // A one-row top shelf too narrow even with its icons alone (an iPad's 1032 pt): the last items go behind a labeled More
    // button, never cut off. The sliders and everything up to Intensity always stay (topShelfFold_, settled after the layout).
    const bool foldable = shelf == kShelfTop && !layout_.customize && std::find(list.begin(), list.end(), "row") == list.end();
    int shownCount = 0, keepCount = 0, foldFrom = int(list.size());
    if (foldable) {
        int toolsEnd = 0, groupEnd = 0; // after the transform tools; after the first group (the mode buttons)
        for (int i = 0; i < int(list.size()); ++i) {
            if (!shelfItemShown(shelf, list[size_t(i)])) continue;
            ++shownCount;
            if (toolsEnd == 0 && list[size_t(i)] == "tool.gizmo_all") toolsEnd = shownCount;
            if (groupEnd == 0 && shownCount > 1 && list[size_t(i)] == "sep") groupEnd = shownCount - 1;
        }
        // other items than it was measured with, or a turned screen: measure from the start again
        if (const float screen = ImGui::GetIO().DisplaySize.x; shownCount != topShelfItems_ || screen != topShelfScreen_) {
            topShelfItems_ = shownCount;
            topShelfScreen_ = screen;
            topShelfFold_ = 0;
            topShelfCompact_ = topShelfTight_ = false;
            redrawIn(0.0);
        }
        // The mode and the tools stay; on a shelf without the tools (a Bench's) the first group does, and the rest can fold.
        keepCount = toolsEnd ? toolsEnd : groupEnd ? groupEnd : std::min(2, shownCount);
        const int fold = std::min(topShelfFold_, shownCount - keepCount);
        if (fold > 0) {
            int n = 0;
            for (int i = 0; i < int(list.size()); ++i)
                if (shelfItemShown(shelf, list[size_t(i)]) && ++n == shownCount - fold + 1) {
                    foldFrom = i;
                    while (foldFrom > 0 && list[size_t(foldFrom - 1)] == "sep") --foldFrom; // (no separator left hanging at the end)
                    break;
                }
        }
    }
    topShelfPaired_ = true;
    std::vector<int> moreItems;
    const bool flashHere = shelfFlash_.shelf == shelf && !shelfFlash_.item.empty();
    int flashHow = 0; // where the item just added is (settleShelfFlash): 1 drawn, 2 behind More / View, 3 not shown
    ImRect flashRect;
    for (int i = foldFrom; i < int(list.size()); ++i)
        if (list[size_t(i)] == "widget.strength") topShelfPaired_ = false; // (Intensity behind More: Size has the row's width alone)
    for (int i = 0; i < int(list.size()); ++i) {
        const std::string& item = list[size_t(i)];
        if (item == "row") {
            lineStart = true;
            continue;
        }
        if (folded && foldsIntoView(item, calm2027())) { // one View button where the first of them was
            if (flashHere && item == shelfFlash_.item) flashHow = 2, flashFold = true;
            if (foldShown) continue;
            foldShown = true;
            prevShown = i;
            if (railRow && !rects.empty() && rects.back().Max.x + 2.0f * s + railCellW_ <= r.x + r.w - pad.x + 1.0f) ImGui::SameLine(0.0f, 2.0f * s);
            drawShelfItem(shelf, i, "widget.view_fold", vertical);
            rects.push_back(ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
            indices.push_back(i);
            viewFoldRect = rects.back();
            continue;
        }
        if (item == "sep" && calm2027() && (prevShown < 0 || list[size_t(prevShown)] == "sep")) continue; // (what the dock has left a separator hanging)
        if (!shelfItemShown(shelf, item)) {
            if (flashHere && item == shelfFlash_.item) flashHow = 3;
            continue;
        }
        if (i >= foldFrom) {
            moreItems.push_back(i);
            continue;
        }
        if (railRow && item == "sep") continue;
        if (railRow) {
            if (!rects.empty() && rects.back().Max.x + 2.0f * s + railCellW_ <= r.x + r.w - pad.x + 1.0f) ImGui::SameLine(0.0f, 2.0f * s);
        } else if (!vertical && !lineStart && prevShown >= 0) {
            const std::string& prev = list[size_t(prevShown)];
            ImGui::SameLine(0.0f, prev == "sep" || item == "sep" ? 0.0f : segmentPair(prev, item) ? 1.0f * s : 4.0f * s);
        }
        if (!vertical && item == "widget.points") { // right-aligned readout
            const float w = pointsReadoutW(doc_) * s;
            ImGui::SameLine(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowContentRegionMax().x - w));
        }
        lineStart = false;
        prevShown = i;
        drawShelfItem(shelf, i, item, vertical);
        rects.push_back(ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
        indices.push_back(i);
        if (flashHere && item == shelfFlash_.item) {
            flashHow = 1;
            flashRect = rects.back();
            // (a side column taller than its window, or a row wider: past the edge it is out of sight)
            const ImRect win = ImGui::GetCurrentWindow()->Rect();
            if (!win.Contains(flashRect.GetCenter())) flashHow = 3;
        }
    }
    if (flashFold) flashRect = viewFoldRect;
    if (std::all_of(moreItems.begin(), moreItems.end(), [&](int i) { return list[size_t(i)] == "sep"; })) moreItems.clear(); // (a lone separator behind More is nothing to open)
    ImRect moreRect(ImVec2(0, 0), ImVec2(0, 0));
    if (!moreItems.empty()) { // the folded items' button: the shelf's last, labeled, a pop-over with them in a row
        ImGui::SameLine(0.0f, 4.0f * s);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f * s, (26.0f * s - ImGui::GetFontSize()) * 0.5f));
        const std::string moreLabel = std::string(ICON_LC_ELLIPSIS " ") + tr(calm2027() ? "Options" : "More") + "##shelf.more"; // (2027: the bar has "More")
        const float wide = ImGui::CalcTextSize(moreLabel.c_str(), nullptr, true).x + 2.0f * ImGui::GetStyle().FramePadding.x;
        const float room = r.x + r.w - pad.x - ImGui::GetCursorScreenPos().x;
        if (calm2027() && room < wide) { // a narrow header (a mini on its side): the icon over its name, never cut at the edge
            const ImVec2 size(std::clamp(room, 36.0f * s, 56.0f * s), touchLayout() ? 44.0f * s : 26.0f * s);
            if (ImGui::InvisibleButton((std::string(tr("Options")) + "##shelf.more").c_str(), size)) ImGui::OpenPopup("##shelfmore");
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(a, b, theme::u32(ImGui::IsItemHovered() ? theme::buttonHover : theme::frame), theme::rounding(4.0f * s));
            const float capH = touchLayout() && fontTiny_ ? fontTiny_->FontSize + 2.0f * s : 0.0f;
            centredText(dl, fontIcons_, a, ImVec2(b.x, b.y - capH), theme::u32(theme::text), ICON_LC_ELLIPSIS);
            if (capH > 0.0f && !captionFit(dl, fontTiny_, ImVec2(a.x + 1.0f * s, b.y - capH), ImVec2(b.x - 1.0f * s, b.y - 1.0f * s), theme::u32(theme::text), tr("Options")))
                ++p27_.captionsCut;
        } else if (ImGui::Button(moreLabel.c_str(), ImVec2(0.0f, 26.0f * s)))
            ImGui::OpenPopup("##shelfmore");
        ImGui::PopStyleVar();
        moreRect = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        if (flashHere)
            for (int i : moreItems)
                if (list[size_t(i)] == shelfFlash_.item) flashHow = 2, flashRect = moreRect;
        ui::HelpText("More", nullptr, "The rest of the tool row: it did not fit this window's width.", "Shell");
        { // right edge under the button, but never past either side of the screen: its width is last frame's (0 on the first)
            const ImGuiViewport* vp = ImGui::GetMainViewport();
            const float lo = vp->Pos.x + 8.0f * s, hi = vp->Pos.x + vp->Size.x - 8.0f * s;
            ImGui::SetNextWindowPos(ImVec2(std::min(std::max(moreRect.Max.x, lo + topShelfMoreW_), hi), moreRect.Max.y + 2.0f * s),
                                    ImGuiCond_Always, ImVec2(1.0f, 0.0f));
        }
        if (ImGui::BeginPopup("##shelfmore")) {
            const float tail = topShelfTailW_;
            topShelfTailW_ = 0.0f;
            topShelfInMore_ = true;
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f * s, 4.0f * s));
            bool first = true; // a row per group (a separator starts the next one): a phone's popover is as narrow as its window
            for (int i : moreItems) {
                if (list[size_t(i)] == "sep" || list[size_t(i)] == "widget.draw_size" || list[size_t(i)] == "widget.strength") {
                    first = true; // (a slider has its own row)
                    if (list[size_t(i)] == "sep") continue;
                }
                if (!first) ImGui::SameLine(0.0f, 4.0f * s);
                first = false;
                drawShelfItem(shelf, i, list[size_t(i)], vertical);
            }
            ImGui::PopStyleVar();
            topShelfInMore_ = false;
            topShelfTailW_ = tail;
            if (std::abs(ImGui::GetWindowWidth() - topShelfMoreW_) > 0.5f) {
                topShelfMoreW_ = ImGui::GetWindowWidth();
                redrawIn(0.0); // (the position above follows the width)
            }
            ImGui::EndPopup();
        }
    }
    ImGui::PopStyleVar();
    if (flashHere) settleShelfFlash(shelf, flashHow, flashRect);
    // Controls their palette hides now: looked for again twice a second, after the layout, so nothing on the shelf moves for it.
    for (int i = 0; i < int(list.size()); ++i) {
        const std::string& item = list[size_t(i)];
        if (item.rfind("control:", 0) != 0 || shelfItemShown(shelf, item)) continue;
        const auto it = pinnedControls_.find(pinnedPlaceKey(shelf, item));
        if (it == pinnedControls_.end() || ImGui::GetTime() - it->second.measured < 0.5) continue;
        const MyPanelEntry e = myPanelEntry(item);
        if (!e.valid()) continue;
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImRect rc;
        bool rm = false;
        ImGui::PushID(i);
        drawPinnedControl(item, e, shelf, vertical ? ImGui::GetWindowWidth() - 2.0f * pad.x : 180.0f * s, !vertical, 0.0f, rc, rm);
        ImGui::PopID();
        ImGui::SetCursorScreenPos(at);
    }
    if (shelf == kShelfTop && !rects.empty()) {
        // What follows the Intensity slider on its line, and whether the row fits (with the sliders at their least).
        float tail = 0.0f, right = rects[0].Max.x;
        for (size_t k = 0; k < rects.size(); ++k) {
            right = std::max(right, rects[k].Max.x);
            if (list[size_t(indices[k])] == (topShelfPaired_ ? "widget.strength" : "widget.draw_size")) {
                tail = 0.0f;
                for (size_t j = k + 1; j < rects.size() && std::abs(rects[j].Min.y - rects[k].Min.y) < 1.0f; ++j)
                    tail = rects[j].Max.x - rects[k].Max.x;
                if (moreRect.Max.x > 0.0f) tail = std::max(tail, moreRect.Max.x - rects[k].Max.x);
            }
        }
        if (moreRect.Max.x > 0.0f) right = std::max(right, moreRect.Max.x);
        topShelfTailW_ = tail;
        const float needed = right - r.x + pad.x;
        const bool compactBefore = topShelfCompact_, tightBefore = topShelfTight_;
        const int foldBefore = topShelfFold_;
        if (!topShelfCompact_ && needed > r.w + 1.0f) {
            topShelfCompact_ = true;
            topShelfFullW_ = needed / s; // logical px: the UI scale may change before the shelf widens
        } else if (topShelfCompact_ && r.w / s >= topShelfFullW_) {
            topShelfCompact_ = false;
        }
        if (foldable) { // still too wide with icons alone: one more item behind More; back out when the width it took is there again
            const int fold = std::min(topShelfFold_, shownCount - keepCount);
            if (needed > r.w + 1.0f) topShelfFoldNeed_[std::min(fold, kTopFoldMax - 1)] = needed / s;
            if (!topShelfCompact_) {
                topShelfFold_ = 0;
                topShelfTight_ = false;
            } else if (needed > r.w + 1.0f && fold < std::min(shownCount - keepCount, kTopFoldMax - 1)) {
                topShelfFold_ = fold + 1;
            } else if (needed > r.w + 1.0f && !topShelfTight_) { // all of it folded and still too wide: the sliders at their least
                topShelfTight_ = true;
                topShelfTightNeed_ = needed / s;
                topShelfFold_ = fold;
            } else if (topShelfTight_ && r.w / s >= topShelfTightNeed_) {
                topShelfTight_ = false;
                topShelfFold_ = fold;
            } else if (fold > 0 && !topShelfTight_ && r.w / s >= topShelfFoldNeed_[fold - 1]) {
                topShelfFold_ = fold - 1;
            } else {
                topShelfFold_ = fold;
            }
        }
        // (the real app draws only when something changed: each step of the fit is a frame of its own, so ask for the next)
        if (topShelfCompact_ != compactBefore || topShelfTight_ != tightBefore || topShelfFold_ != foldBefore) redrawIn(0.0);
    }

    // A side shelf taller than its column (the brush tiles and the colour picker at 150 % on a 1080p screen): its
    // tiles, the picker and the left shelf's action tiles shrink until everything fits, down to 0.6 of their size; past that the wheel scrolls it.
    // Their height is about proportional to the size (the captions aren't), so the next frame's fit is solved from
    // this one's and settles in a frame or two.
    if (vertical && !rects.empty()) {
        float scalable = 0.0f;
        for (size_t k = 0; k < rects.size(); ++k) {
            const std::string& id = list[size_t(indices[k])];
            // What shrinks: the tiles, the picker, and on the left shelf its action tiles (Stroke popup).
            // On the right shelf, every button (its tiles drop their captions when short; the view toggles fold first).
            if (id.rfind("widget.tile.", 0) == 0 || id == "widget.color" || (shelf == kShelfLeft && id != "sep" && actions_.find(id)) ||
                (shelf == kShelfRight && id != "sep"))
                scalable += rects[k].GetHeight();
        }
        const float needed = rects.back().Max.y + ImGui::GetScrollY() - r.y + pad.y;
        shelfClipped_[shelf] = int(std::count_if(rects.begin(), rects.end(), [&](const ImRect& rc) { return rc.Max.y > r.y + r.h + 0.5f; }));
        const bool foldedBefore = rightShelfFolded_;
        const float fitBefore = shelfFit_[shelf];
        // While the shelf eases open or shut (animateShell squeezes its width toward nothing) its content is laid out in a column that is not
        // the real one: the fit and the fold keep what they had and settle on the first frame at the final size (GitHub #278: the tiles and the
        // picker came back smaller after a fold, and smaller again each time, the "grow back" waiting for a taller shelf that never came).
        const bool settling = shellAnimating_;
        if (settling) {
            // (the next frame, until it has arrived)
        } else if (shelf == kShelfRight && !layout_.customize) { // fold the view toggles when the shelf is too tall
            const int folds = int(std::count_if(list.begin(), list.end(), [this](const std::string& id) { return foldsIntoView(id, calm2027()); }));
            if (!rightShelfFolded_ && folds > 0 && needed > r.h + 0.5f) {
                rightShelfFolded_ = true;
                rightShelfFoldH_ = r.h;
            } else if (rightShelfFolded_ && r.h > rightShelfFoldH_ + 6.0f * s) { // (only for a taller shelf than the one that folded)
                // Unfolded at full size: the buttons at fit 1, and the View button's place taken by all of them.
                const float full = needed - scalable + scalable / std::max(shelfFit_[shelf], 0.1f) + float(folds - 1) * 44.0f * s;
                if (full <= r.h - 4.0f * s) rightShelfFolded_ = false; // (a small margin: no flicker at the edge)
            }
        }
        float& fit = shelfFit_[shelf];
        if (settling) {
            // (kept)
        } else if (scalable > 0.0f) {
            const float fixed = needed - scalable;
            const float want = std::clamp(fit * (r.h - 1.0f * s - fixed) / scalable, shelf == kShelfRight ? 0.5f : 0.6f, 1.0f); // (the right shelf: icons alone)
            // Shrinking follows the overflow; growing back waits for a clear margin and for a taller shelf than the one it last
            // shrank for, or the quantised button heights could make it grow and shrink every other frame.
            if (want < fit - 0.002f) {
                fit = want;
                shelfShrinkH_[shelf] = r.h;
            } else if (want > fit + 0.02f && std::abs(r.h - shelfShrinkH_[shelf]) > 0.5f) {
                fit = want;
            }
        } else {
            fit = 1.0f;
        }
        if (shelf == kShelfRight && (rightShelfFolded_ != foldedBefore || fit != fitBefore)) ++rightShelfChanges_;
    }

    ImGuiWindow* window = ImGui::GetCurrentWindow();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    // Bottom shelf: the wheel scrolls it sideways when it doesn't fit; a side shelf, up and down.
    if ((shelf == kShelfBottom || vertical) && ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel != 0.0f) {
        if (vertical) ImGui::SetScrollY(ImGui::GetScrollY() - ImGui::GetIO().MouseWheel * 60.0f * s);
        else ImGui::SetScrollX(ImGui::GetScrollX() - ImGui::GetIO().MouseWheel * 60.0f * s);
    }
    if (shelf == kShelfBottom && window->ScrollMax.x > 1.0f) {
        // More tiles than fit: a short fade at each edge that has more behind it says the row scrolls (a tile cut at the edge is
        // not a bug; on a finger there is no wheel to hint at it).
        const float fade = 22.0f * s, x = window->Scroll.x;
        const ImU32 solid = theme::u32(theme::shellBg), clear = theme::u32(theme::shellBg, 0.0f);
        const ImVec2 lo = window->InnerRect.Min, hi = window->InnerRect.Max;
        if (x < window->ScrollMax.x - 1.0f) dl->AddRectFilledMultiColor(ImVec2(hi.x - fade, lo.y), hi, clear, solid, solid, clear);
        if (x > 1.0f) dl->AddRectFilledMultiColor(lo, ImVec2(lo.x + fade, hi.y), solid, clear, clear, solid);
    }
    if (layout_.customize)
        dashedRect(dl, ImVec2(r.x + 2.0f, r.y + 2.0f), ImVec2(r.x + r.w - 2.0f, r.y + r.h - 2.0f), theme::u32(theme::accent, 0.6f),
                   4.0f * s);
    // Customize: drop items between the shelf's items (an accent line shows where). And at any time, Alt+drag (the My Panel
    // payload): a button or a control from any palette, or an entry out of My Panel, lands on the shelf the same way.
    const ImGuiPayload* payload = ImGui::GetDragDropPayload();
    std::string altItem; // the shelf item an Alt-dragged entry becomes (empty: not one a shelf takes)
    if (payload && payload->IsDataType(ui::kMyPanelPayload)) {
        ui::MyPanelPayload entry;
        std::memcpy(&entry, payload->Data, std::min(size_t(payload->DataSize), sizeof entry));
        entry.entry[sizeof entry.entry - 1] = 0;
        altItem = shelfItemForEntry(entry.entry);
    }
    if (payload && (payload->IsDataType(ui::kUiItemPayload) || !altItem.empty()) && window->Rect().Contains(ImGui::GetIO().MousePos)) {
        const ImVec2 m = ImGui::GetIO().MousePos;
        int insert = int(list.size());
        ImVec2 a, b;
        for (size_t k = 0; k < rects.size(); ++k) {
            const ImRect& rc = rects[k];
            const bool before = vertical ? m.y < rc.GetCenter().y : (m.y < rc.Max.y + 2.0f * s && m.x < rc.GetCenter().x);
            if (before) {
                insert = indices[k];
                a = vertical ? ImVec2(rc.Min.x, rc.Min.y - 2.0f * s) : ImVec2(rc.Min.x - 2.0f * s, rc.Min.y);
                b = vertical ? ImVec2(rc.Max.x, rc.Min.y - 2.0f * s) : ImVec2(rc.Min.x - 2.0f * s, rc.Max.y);
                break;
            }
        }
        if (insert == int(list.size()) && !rects.empty()) {
            const ImRect& rc = rects.back();
            a = vertical ? ImVec2(rc.Min.x, rc.Max.y + 2.0f * s) : ImVec2(rc.Max.x + 2.0f * s, rc.Min.y);
            b = vertical ? ImVec2(rc.Max.x, rc.Max.y + 2.0f * s) : ImVec2(rc.Max.x + 2.0f * s, rc.Max.y);
        }
        if (ImGui::BeginDragDropTargetCustom(window->Rect(), ImGui::GetID("##shelfdrop"))) {
            ImGui::GetForegroundDrawList()->AddLine(a, b, theme::u32(theme::accent), 2.0f * s);
            if (const ImGuiPayload* p = altItem.empty() ? nullptr : ImGui::AcceptDragDropPayload(ui::kMyPanelPayload, ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
                // (an entry dragged out of My Panel is not accepted there: finishMyPanelDrag removes it from the panel, so this is a move)
                (void)p;
                addToShelf(shelf, altItem, insert >= foldFrom && foldFrom < int(list.size()) ? -1 : insert); // (dropped on More: where it shows)
            } else if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload(ui::kUiItemPayload, ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
                ui::UiItemPayload item;
                std::memcpy(&item, p->Data, std::min(size_t(p->DataSize), sizeof item));
                item.id[sizeof item.id - 1] = 0;
                std::vector<std::string>* from = item.fromShelf == kShelfTop      ? &layout_.topShelf
                                                 : item.fromShelf == kShelfLeft   ? &layout_.leftShelf
                                                 : item.fromShelf == kShelfRight  ? &layout_.rightShelf
                                                 : item.fromShelf == kShelfBottom ? &layout_.bottomShelf
                                                                                  : nullptr;
                if (from && item.fromIndex >= 0 && item.fromIndex < int(from->size()) && (*from)[size_t(item.fromIndex)] == item.id) {
                    from->erase(from->begin() + item.fromIndex);
                    if (from == &items && item.fromIndex < insert) --insert;
                }
                items.insert(items.begin() + std::clamp(insert, 0, int(items.size())), std::string(item.id));
                shelfDrag_.accepted = true;
                noteLayoutChanged();
            }
            ImGui::EndDragDropTarget();
        }
    }
    // The frame last, over the shelf's buttons: drawn first, the right shelf's tall buttons covered its sides and
    // the accent outline showed in pieces (#98).
    tileFrame(dl, r, sameRect(r, g_focus));
    ImGui::End();
}

// Contextual shelf items (docs/ui-design.md, "Contextual controls"): shown only when they apply, and always in
// Customize mode so they can still be moved or removed.
bool App::shelfItemShown(int shelf, const std::string& item) const {
    if (layout_.customize) return true;
    // The calm 2027 layout: the Stroke Dock is the one home of Add / Sub, Size, Intensity and symmetry (owner 12-19: the same settings twice).
    if (shelf == kShelfTop && calm2027() &&
        (item == "draw.raise" || item == "draw.lower" || item == "widget.draw_size" || item == "widget.strength" || item == "transform.symmetry_x" ||
         item == "transform.symmetry_y" || item == "transform.symmetry_z"))
        return false;
    // The calm 2027 layout keeps the Benches in the menu row, and a Bench sets the mode: the Sculpt / Paint pair here would be a second home (P still paints).
    if (shelf == kShelfTop && bench2027Base() && (item == "draw.sculpt" || item == "draw.paint")) return false;
    // Radial symmetry: the lone "R" behind a More button; it moves into the Stroke Dock beside X Y Z.
    if (shelf == kShelfTop && calm2027() && item == "transform.symmetry_radial") return false;
    if (item.rfind("control:", 0) == 0) { // a palette's control: not while its palette hides it (measured by drawPinnedControl;
        const auto it = pinnedControls_.find(pinnedPlaceKey(shelf, item)); // drawShelf looks for it again after its layout)
        return it == pinnedControls_.end() || !it->second.missing;
    }
    if (item == "view.splats") return !doc_.splats.empty(); // only when there's a capture
    if (item == "view.micro") return doc_.mesh.micro != nullptr; // only on a Part with a micro level
    if (item == "draw.paint_vertex" || item == "draw.paint_texture") return hasTexture(doc_.mesh); // paint target
    if (item == "draw.new_texture") return !hasTexture(doc_.mesh) && (paintMode_ || paintRgb_ || autoUv_); // start one
    if (item == "widget.dyntopo_detail") return doc_.sculptor.dyntopo.enabled; // with Dynamic on
    return true;
}

void App::drawShelfItem(int shelf, int index, const std::string& item, bool vertical) {
    const ui::HostedMenus hosted; // (a slider here is reset from the item's own right-click menu below)
    const float s = uiScale_;
    const float winW = ImGui::GetWindowWidth();
    const float padX = ImGui::GetStyle().WindowPadding.x;
    ImGui::PushID(index);
    // Ctrl+Alt in Customize Shelves grabs a widget (sliders, tiles, the colour picker): it is drawn inert and a button over
    // it takes the press, so the field can't swallow it (Voxel Resolution and the Draw slider wouldn't move).
    const bool grab = layout_.customize && ui::CtrlHeld() && ui::AltHeld() &&
                      (item.rfind("widget.", 0) == 0 || item.rfind("control:", 0) == 0) && !actions_.find(item);
    if (grab) {
        ImGui::BeginGroup();
        ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
    }
    auto centre = [&](float w) {
        if (vertical) ImGui::SetCursorPosX(std::max(padX, (winW - w) * 0.5f));
    };
    // A side column's items never run past its padding: wider than that, the column would scroll sideways (dm4nd on
    // Discord: at some UI scales the 76 / 44 px tiles were a few pixels wider than the column's inside).
    auto fitW = [&](float w) {
        if (shelf == kShelfRight && railCellW_ > 0.0f) return railCellW_;
        return vertical ? std::min(w, std::floor(winW - 2.0f * padX)) : w;
    };
    const float rowH = shelf == kShelfTop && shell_.topInHeader && touchLayout() ? 44.0f * s : 26.0f * s;
    if (item == "sep") {
        if (vertical) {
            ImGui::Dummy(ImVec2(winW - 2.0f * padX, 4.0f * s));
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            ImGui::GetWindowDrawList()->AddLine(ImVec2(a.x + 6.0f * s, (a.y + b.y) * 0.5f), ImVec2(b.x - 6.0f * s, (a.y + b.y) * 0.5f),
                                                theme::u32(theme::header));
        } else {
            ImGui::Dummy(ImVec2(13.0f * s, rowH));
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            const float x = std::floor((a.x + b.x) * 0.5f);
            ImGui::GetWindowDrawList()->AddLine(ImVec2(x, a.y + 4.0f * s), ImVec2(x, b.y - 4.0f * s), theme::u32(theme::header));
        }
    } else if (item == "widget.draw_size" || item == "widget.strength") {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f * s, (rowH - ImGui::GetFontSize()) * 0.5f));
        // 180 px each, narrower when the row is full (e.g. with the contextual Vertex / Texture buttons at 1600 px).
        // Never narrower than the longest readout they show ("Size 800 px  1355 m", "Intensity 100"): a label cut mid-word loses
        // its unit, and a width that follows the readout would make the row jump as the pointer moves over the mesh.
        const float avail = ImGui::GetContentRegionAvail().x - (item == "widget.draw_size" ? 4.0f * s : 0.0f) - topShelfTailW_;
        const char* longest = item == "widget.draw_size" ? (topShelfTight_ || !showBrushMm() ? "Size 800 px" : "Size 800 px, 8888 mm") : "Intensity 100";
        const float least = std::max(topShelfTight_ ? 90.0f * s : 120.0f * s, ImGui::CalcTextSize(longest).x + 2.0f * 8.0f * s + 4.0f * s);
        ImGui::SetNextItemWidth(vertical ? 180.0f * s
                                         : topShelfInMore_ ? std::min(std::max(170.0f * s, least), ImGui::GetMainViewport()->Size.x - 32.0f * s)
                                         : std::clamp(item == "widget.draw_size" && topShelfPaired_ ? avail * 0.5f : avail, least, std::max(180.0f * s, least)));
        if (item == "widget.draw_size") {
            drawSizeSlider("##drawsize", "Draw",
                           "Brush radius in screen pixels (0.5 to 800). [ and ] "
                           "change it by 10%, Shift+[ and Shift+] by 1 px, Ctrl+Shift+right-drag scrubs it finely; "
                           "Ctrl+click to type. Right-click: Show brush size in mm.",
                           !topShelfTight_);
        } else {
            drawZIntensitySlider("##strength");
        }
        ImGui::PopStyleVar();
    } else if (item == "widget.dyntopo_detail") {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f * s, (rowH - ImGui::GetFontSize()) * 0.5f));
        ImGui::SetNextItemWidth((vertical ? 180.0f : 120.0f) * s);
        drawDetailSlider("##dyntopo_detail");
        ImGui::PopStyleVar();
    } else if (item == "widget.voxel_resolution") { // the Remesh palette's Voxel Resolution slider, on a shelf (Customize Shelves)
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f * s, (rowH - ImGui::GetFontSize()) * 0.5f));
        ImGui::SetNextItemWidth((vertical ? 180.0f : 150.0f) * s);
        drawVoxelResolution(true);
        ImGui::PopStyleVar();
    } else if (item == "widget.guide_strength" || item == "widget.target_quads" || item == "widget.level") {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f * s, (rowH - ImGui::GetFontSize()) * 0.5f));
        ImGui::SetNextItemWidth((vertical ? 180.0f : 150.0f) * s);
        if (item == "widget.guide_strength") drawGuideStrength(true);
        else if (item == "widget.target_quads") drawTargetQuads(true);
        else drawLevelSlider(true);
        ImGui::PopStyleVar();
    } else if (item == "widget.points") {
        size_t total = 0;
        uint64_t key = doc_.undo.revision() * 0x9E3779B97F4A7C15ull ^ uint64_t(doc_.activePart) ^
                       (uint64_t(reinterpret_cast<uintptr_t>(doc_.mesh.hidden.data())) << 1);
        for (int i = 0; i < doc_.partCount(); ++i) {
            total += doc_.partMesh(i).triangleCount();
            key = key * 31 + doc_.partMesh(i).triangleCount() * 2 + (doc_.parts[size_t(i)].visible ? 1 : 0);
        }
        if (key != activeTrisKey_) { // hidden triangles only change through commands and undo
            activeTrisKey_ = key;
            activeTris_ = 0;
            for (int i = 0; i < doc_.partCount(); ++i) {
                if (!doc_.parts[size_t(i)].visible) continue;
                const Mesh& m = doc_.partMesh(i);
                const size_t hidden = size_t(std::count_if(m.hidden.begin(), m.hidden.end(), [](uint8_t h) { return h != 0; }));
                activeTris_ += m.triangleCount() - std::min(hidden, m.triangleCount());
            }
        }
        const size_t active = activeTris_, micro = visibleMicroTriangles(doc_);
        // One line on the row's centre line, right-aligned to the shelf edge: "ActiveTris 20.5k   TotalTris 20.5k",
        // after "Micro 300.00M" while a visible Part has a micro level.
        ImGui::BeginGroup();
        if (fontSmall_) ImGui::PushFont(fontSmall_);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float readoutW = pointsReadoutW(doc_) * s;
        ImGui::Dummy(ImVec2(readoutW, rowH));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const std::string a = shortCount(active), t = shortCount(total), mc = micro ? shortCount(micro) : std::string();
        const float gap = 5.0f * s, groupGap = 14.0f * s;
        float w = ImGui::CalcTextSize("ActiveTris").x + ImGui::CalcTextSize(a.c_str()).x + ImGui::CalcTextSize("TotalTris").x +
                  ImGui::CalcTextSize(t.c_str()).x + 2.0f * gap + groupGap;
        if (micro) w += ImGui::CalcTextSize("Micro").x + ImGui::CalcTextSize(mc.c_str()).x + gap + groupGap;
        float x = std::floor(p.x + readoutW - w);
        const float y = std::floor(p.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f);
        auto put = [&](const char* text, const ImVec4& col, float after) {
            dl->AddText(ImVec2(x, y), theme::u32(col), text);
            x += ImGui::CalcTextSize(text).x + after;
        };
        if (micro) {
            put("Micro", theme::textDim, gap);
            put(mc.c_str(), theme::text, groupGap);
            ImGui::LogText("Micro %s ", mc.c_str());
        }
        put("ActiveTris", theme::textDim, gap);
        put(a.c_str(), theme::text, groupGap);
        put("TotalTris", theme::textDim, gap);
        put(t.c_str(), theme::text, 0.0f);
        ImGui::LogText("ActiveTris %s TotalTris %s", a.c_str(), t.c_str());
        if (fontSmall_) ImGui::PopFont();
        ImGui::EndGroup();
        ui::HelpText("ActiveTris / TotalTris", nullptr,
                     "Triangles you can see and sculpt (visible Parts, hidden parts left out) and in the whole scene. "
                     "Micro: the micro triangles of the visible Parts' micro levels (Geometry > Micro).",
                     "Draw");
    } else if (item.rfind("widget.tile.", 0) == 0) {
        const float w = fitW(std::floor((shell_.narrow ? 60.0f : 76.0f) * s * shelfFit_[shelf]));
        const ImVec2 size(w, w + (fontSmall_ ? fontSmall_->FontSize : 12.0f) + 4.0f * s);
        shelfTileW_[shelf] = w;
        centre(w);
        if (item == "widget.tile.brush") drawBrushTile("##tile.brush", size);
        else if (item == "widget.tile.stroke") drawStrokeTile("##tile.stroke", size);
        else if (item == "widget.tile.alpha") drawAlphaTile("##tile.alpha", size);
        else if (item == "widget.tile.material") drawMaterialTile("##tile.material", size);
        else ImGui::Dummy(size);
    } else if (item == "widget.color") {
        // The column's whole inside (76 px by default, 60 narrow): it follows a dragged column width (drawLeftShelfGrip).
        // `fit` shrinks the SV square and the swatch heights only (drawColorWidget): the cells keep their width.
        const float w = vertical ? std::floor(std::max(1.0f, winW - 2.0f * padX))
                                 : fitW(std::floor((shell_.narrow ? 60.0f : 76.0f) * s * shelfFit_[shelf]));
        centre(w);
        drawColorWidget(w, vertical ? shelfFit_[shelf] : 1.0f);
    } else if (item == "widget.nav.move" || item == "widget.nav.zoom" || item == "widget.nav.rotate") {
        const float navW = fitW(44.0f * s);
        centre(navW);
        const int mode = item == "widget.nav.move" ? 0 : item == "widget.nav.zoom" ? 1 : 2;
        canvasNavButton(mode == 0 ? "nav.move" : mode == 1 ? "nav.zoom" : "nav.rotate",
                        mode == 0 ? ICON_LC_HAND : mode == 1 ? ICON_LC_ZOOM_IN : ICON_LC_ROTATE_3D,
                        mode == 0 ? "Move" : mode == 1 ? "Zoom" : "Rotate", mode, navW,
                        shelf == kShelfRight ? std::floor(40.0f * s * shelfFit_[shelf]) : 0.0f);
    } else if (item == "widget.view_fold") {
        // The folded view toggles (rightShelfFolded_): one button, lit while any of them is on, opening their list.
        std::vector<const char*> ids = {"view.turntable", "view.ortho", "view.floor_grid", "view.flat_shading", "view.unlit"};
        if (calm2027()) // (Solo lives in Tool > Parts, the mask tool on the Tool Shelf: one home each; the View menu and F3 keep the toggles)
            for (const char* more : {"view.wire", "view.facegroups", "view.vertexpaint"}) ids.push_back(more);
        bool anyOn = false;
        for (const char* id : ids)
            if (const Action* a = actions_.find(id); a && a->checked && a->checked()) anyOn = true;
        Action fold;
        fold.id = "widget.view_fold";
        fold.label = "View";
        fold.icon = ICON_LC_EYE;
        fold.checked = [anyOn] { return anyOn; };
        const ImVec2 size(fitW(44.0f * s), std::floor(40.0f * s * shelfFit_[shelf]));
        centre(size.x);
        if (drawShelfTile(*this, fold, size)) ImGui::OpenPopup("##viewfold");
        ui::HelpText("View", nullptr, "Turntable, Orthographic, Floor grid, Flat shading and Unlit: the window is too short "
                     "to show them as buttons here, so they wait in this list.", "Right shelf");
        const ImVec2 at = ImGui::GetItemRectMin();
        ImGui::SetNextWindowPos(ImVec2(at.x - 4.0f * s, at.y), ImGuiCond_Appearing, ImVec2(1.0f, 0.0f));
        if (ImGui::BeginPopup("##viewfold")) {
            for (const char* id : ids) {
                const Action* a = actions_.find(id);
                if (!a) continue;
                const std::string key = actions_.shortcutText(id);
                const bool on = a->checked && a->checked();
                const std::string label = std::string(trAction(a->id, a->label)) + "##fold." + id;
                if (ImGui::MenuItem(label.c_str(), key.empty() ? nullptr : key.c_str(), on) && a->run) {
                    actions_.touch(a->id);
                    a->run();
                }
                ui::HelpAction(*this, id);
            }
            ImGui::EndPopup();
        }
    } else if (item == "widget.add_brush") {
        const ImVec2 size(48.0f * s, shell::bottomShelfSize(layout_.shelfTiles).tileH * s);
        if (ImGui::InvisibleButton("##addbrush", size)) // the brush picker in "add to shelf" mode (Pickers.cpp)
            openBrushPickerForShelf(ImVec2(ImGui::GetItemRectMin().x, ImGui::GetItemRectMin().y - 8.0f * s));
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float r = 15.0f * s;
        const CircledPlus p = circledPlus((a.x + b.x) * 0.5f, a.y + 4.0f * s + r, r, s); // lines, not a glyph (#150)
        dl->AddCircle(ImVec2(p.cx, p.cy), p.r, theme::u32(hovered ? theme::accent : theme::textDim, hovered ? 1.0f : 0.6f), 48,
                      p.stroke);
        const ImU32 fg = theme::u32(hovered ? theme::accent : theme::textDim);
        dl->AddRectFilled(ImVec2(p.barX0, p.barY0), ImVec2(p.barX1, p.barY1), fg);
        dl->AddRectFilled(ImVec2(p.colX0, p.colY0), ImVec2(p.colX1, p.barY0), fg); // no overlap: a dimmed + stays even
        dl->AddRectFilled(ImVec2(p.colX0, p.barY1), ImVec2(p.colX1, p.colY1), fg);
        ui::HelpText("Add a brush", nullptr, "Put another brush (built-in or one of yours) on this shelf.", "Bottom shelf");
    } else if (item.rfind("brush.recipe.", 0) == 0 || item.rfind("recipe:", 0) == 0) {
        const std::string name = item.substr(item[0] == 'r' ? 7 : 13); // custom brush, by name
        // The slot's brush: by the stable id it learned (a renamed brush, a file moved to another folder), else by name.
        const auto slotId = layout_.brushIds.find(name);
        const std::string wantId = slotId != layout_.brushIds.end() ? slotId->second : std::string();
        int found = findBrushForSlot(doc_, name, wantId);
        if (found < 0) { // a slot whose brush isn't loaded: look for its file now and then (a restored, moved or copied file returns it)
            double& tried = shelfBrushTried_[name];
            if (ImGui::GetTime() - tried > 3.0) {
                const bool first = tried == 0.0;
                tried = ImGui::GetTime();
                std::string note;
                found = relinkBrush(doc_, name, wantId, note);
                if (found >= 0) status_ = note;
                else if (first) SDL_Log("%s", describeMissingSlot(doc_, name, wantId).c_str());
            }
        } else {
            shelfBrushTried_.erase(name);
        }
        if (found >= 0) {
            const BrushRecipe& have = doc_.brushes[size_t(found)];
            if (have.name != name) { // renamed or case-changed: the slot follows its brush (never cleared for a name it can't find)
                for (auto* list : {&layout_.topShelf, &layout_.leftShelf, &layout_.rightShelf, &layout_.bottomShelf})
                    for (std::string& other : *list)
                        if (other == item) other = item.substr(0, item.size() - name.size()) + have.name;
                layout_.brushIds.erase(name);
                shelfBrushTried_.erase(name);
            }
            if (!have.id.empty()) layout_.brushIds[have.name] = have.id; // learn it (a slot from an older version gets its id here)
        }
        const ImVec2 size(bottomTileW_, shell::bottomShelfSize(layout_.shelfTiles).tileH * s);
        const bool clicked = ImGui::InvisibleButton((name + "##" + item).c_str(), size);
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const bool on = found >= 0 && doc_.activeBrush == found && !paintMode_;
        if (ImGui::IsItemHovered()) dl->AddRectFilled(a, b, theme::u32(theme::buttonHover, 0.55f), theme::rounding(4.0f * s));
        const float capH = (fontSmall_ ? fontSmall_->FontSize : 12.0f) + 2.0f * s;
        const float pic = size.y - capH;
        ImTextureID tex = found >= 0 ? recipeThumbnail(doc_.brushes[size_t(found)]) : ImTextureID(0);
        const ImVec2 c((a.x + b.x) * 0.5f, a.y + pic * 0.5f);
        if (tex) dl->AddImageRounded(tex, ImVec2(c.x - pic * 0.5f, a.y), ImVec2(c.x + pic * 0.5f, a.y + pic), ImVec2(0, 0), ImVec2(1, 1),
                                     IM_COL32_WHITE, theme::rounding(4.0f * s));
        else if (found < 0) // missing: a plain "not here" mark, not a brush that looks usable
            centredText(dl, fontSmall_, ImVec2(a.x, a.y), ImVec2(b.x, a.y + pic), theme::u32(theme::textDim), ICON_LC_CIRCLE_ALERT);
        else drawBrushIcon(dl, c, pic * 0.36f, int(BrushType::Standard));
        if (found >= 0)
            dl->AddText(fontSmall_, fontSmall_ ? fontSmall_->FontSize : 12.0f, ImVec2(a.x + 2.0f * s, a.y), theme::u32(theme::accent),
                        ICON_LC_SPARKLE);
        // Its key (a brush set gives it one, #143) in the other corner, as the built-in tiles show theirs.
        const std::string chord = actions_.shortcutText(item);
        if (chord.size() == 1 && fontSmall_) {
            const float kw = fontSmall_->CalcTextSizeA(fontSmall_->FontSize, FLT_MAX, 0.0f, chord.c_str()).x;
            dl->AddText(fontSmall_, fontSmall_->FontSize, ImVec2(b.x - kw - 3.0f * s, a.y + 1.0f * s), theme::u32(theme::textDim), chord.c_str());
        }
        if (on) dl->AddRect(a, b, theme::u32(theme::accent), theme::rounding(4.0f * s), 0, 2.0f * s);
        centredText(dl, fontSmall_, ImVec2(a.x, b.y - capH), b, theme::u32(found < 0 ? theme::textDim : on ? theme::accent : theme::text),
                    elide(fontSmall_ ? fontSmall_ : ImGui::GetFont(), name, size.x).c_str());
        if (clicked && ui::CtrlHeld() && ui::AltHeld()) {
            if (!layout_.customize) beginShortcutCapture(item); // Ctrl+Alt+click: a key for it, as the other tiles
        } else if (clicked && found >= 0) {
            doc_.activeBrush = found;
            paintMode_ = false;
        } else if (clicked) {
            status_ = "The brush '" + name + "' isn't in your library (right-click the slot > Remove from shelf)";
        }
        ui::HelpText(name.c_str(), chord.empty() ? nullptr : chord.c_str(),
                     found < 0 ? "This brush isn't in your library (its file is missing). It comes back by itself if the file returns. "
                                 "Right-click > Remove from shelf to clear the slot."
                     : !doc_.brushes[size_t(found)].description.empty() ? doc_.brushes[size_t(found)].description.c_str()
                                                                       : "One of your custom brushes.",
                     "Bottom shelf");
    } else if (item.rfind("control:", 0) == 0) { // one control of a palette (Alt-dragged here; PanelMyPanel.cpp drawPinnedControl)
        const MyPanelEntry e = myPanelEntry(item);
        ImRect rect;
        bool remove = false;
        // A horizontal shelf: laid out at a slider's shelf width, the item only as wide as the control, the row's height at least;
        // a side shelf: the column's inside width. The palette's frame padding, so the control looks as it does in its palette.
        const float layoutW = vertical ? winW - 2.0f * padX : 180.0f * s;
        const float least = shelf == kShelfBottom ? shell::bottomShelfSize(layout_.shelfTiles).tileH * s : shelf == kShelfTop ? rowH : 0.0f;
        static const char* const kShelfScopes[kShelfCount] = {"Top shelf", "Left shelf", "Right shelf", "Bottom shelf"};
        Demo::pushScope(kShelfScopes[shelf]); // (UI tests tell the shelf's copy from the palette's: "Top shelf/Backface culling##display")
        if (!e.valid() || !drawPinnedControl(item, e, shelf, layoutW, !vertical, least, rect, remove))
            ImGui::Dummy(ImVec2(0, 0)); // a palette this version doesn't have: keep its place in the list
        Demo::popScope();
        if (remove) {
            auto& list = shelf == kShelfTop    ? layout_.topShelf
                         : shelf == kShelfLeft  ? layout_.leftShelf
                         : shelf == kShelfRight ? layout_.rightShelf
                                                : layout_.bottomShelf;
            if (index < int(list.size()) && list[size_t(index)] == item) list.erase(list.begin() + index);
            noteLayoutChanged();
        }
    } else if (const Action* a = actions_.find(item == "brush.paint" ? std::string("draw.paint") : item)) {
        const ui::Look look = shelf != kShelfTop ? ui::Look::Tile
                              : a->icon          ? (topShelfCompact_ && !topShelfInMore_ ? ui::Look::Icon : ui::Look::IconLabel)
                                                 : ui::Look::Label;
        const ImVec2 size = shelf == kShelfTop      ? ImVec2(look == ui::Look::Icon ? rowH : 0.0f, rowH)
                            : shelf == kShelfRight  ? ImVec2(fitW(44.0f * s), std::floor(40.0f * s * shelfFit_[shelf]))
                            : shelf == kShelfBottom ? ImVec2(bottomTileW_, shell::bottomShelfSize(layout_.shelfTiles).tileH * s)
                                                    : ImVec2(winW - 2.0f * padX, std::floor(60.0f * s * shelfFit_[shelf]));
        centre(size.x);
        // Top shelf hierarchy, by meaning (docs/ui-design.md §10). Every item is the full row height in the same
        // font, so both rows share one baseline. Mode groups (Draw | Move | Scale | Rotate, Sculpt | Paint) and
        // choices (Raise | Lower) are segments a step above the shelf: the current mode in the accent, the chosen
        // side of a choice a raised grey. Options (X, Rgb, Pressure...) are separate dark chips with a readable
        // label, raised with an accent underline when on. The rest (Library, AI Brush) are plain buttons.
        const bool segment = ui::IsModeAction(a->id) || ui::IsChoiceAction(a->id);
        const bool option = !segment && a->checked && a->id.rfind("ui.", 0) != 0;
        int colors = 0;
        if (shelf == kShelfTop) {
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2((option ? 8.0f : 10.0f) * s, (rowH - ImGui::GetFontSize()) * 0.5f));
            if (option) {
                ImGui::PushStyleColor(ImGuiCol_Button, theme::toggleOff);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::toggleOffHover);
                ImGui::PushStyleColor(ImGuiCol_Text, theme::textOff);
                colors = 3;
            } else if (segment) {
                ImGui::PushStyleColor(ImGuiCol_Button, theme::trough);
                colors = 1;
            }
        }
        ui::SetNextItemOrigin(shelf, index); // ActionButton is the Ctrl+Alt drag source, from this shelf slot
        ui::ActionButton(*this, a->id.c_str(), size, look);
        if (shelf == kShelfTop) {
            ImGui::PopStyleColor(colors);
            ImGui::PopStyleVar();
        }
    } else {
        ImGui::Dummy(ImVec2(0, 0)); // an id this version doesn't know: keep its place in the list
    }
    const ImGuiID itemId = ImGui::GetItemID();
    if (item != "sep" && ImGui::BeginPopupContextItem("##shelfitem")) {
        ui::ResetMenuItem(itemId); // (a slider: Reset to default, ValueReset.h)
        if (item == "widget.draw_size") ui::MenuToggleItem("Show brush size in mm", &uiPrefs_.showBrushMm);
        if (ImGui::MenuItem(tr("Remove from shelf"))) {
            auto& list = shelf == kShelfTop    ? layout_.topShelf
                         : shelf == kShelfLeft  ? layout_.leftShelf
                         : shelf == kShelfRight ? layout_.rightShelf
                                                : layout_.bottomShelf;
            if (index < int(list.size()) && list[size_t(index)] == item) list.erase(list.begin() + index);
            noteLayoutChanged();
        }
        // The brush's thumbnail shows its alpha and stroke (#208): made again from the alpha file as it is now.
        const int typeSlot = brushTypeOfAction(item);
        const bool recipeSlot = item.rfind("brush.recipe.", 0) == 0;
        const int recipeFound = recipeSlot ? findBrushForSlot(doc_, item.substr(13), std::string()) : -1;
        if ((typeSlot >= 0 || recipeFound >= 0) && ImGui::MenuItem(tr("Regenerate thumbnail"))) {
            if (typeSlot >= 0) regenerateBrushThumbnail(typeSlot);
            else regenerateRecipeThumbnail(doc_.brushes[size_t(recipeFound)]);
        }
        if (shelf == kShelfBottom && ImGui::BeginMenu(tr("Brush set"))) { // also the Brush palette's (#143)
            drawBrushSetMenu();
            ImGui::EndMenu();
        }
        if (shelf == kShelfBottom && ImGui::BeginMenu(tr("Tile size"))) { // also in Preferences > Interface
            static const char* kTiles[] = {"Small", "Medium", "Large"};
            for (int i = 0; i < 3; ++i)
                if (ImGui::MenuItem(tr(kTiles[i]), nullptr, layout_.shelfTiles == i)) layout_.shelfTiles = i;
            ImGui::EndMenu();
        }
        ImGui::EndPopup();
    }
    if (grab) {
        ImGui::PopItemFlag();
        ImGui::EndGroup();
        const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
        ImGui::SetCursorScreenPos(lo);
        ImGui::InvisibleButton(("##grab." + item).c_str(), ImVec2(std::max(hi.x - lo.x, 1.0f), std::max(hi.y - lo.y, 1.0f)));
        // The press is taken by hand: the pointer over a field the shelf draws inert would otherwise fall through to moving the
        // shelf's window, and the drag source (which needs an active item) never began.
        ImGuiContext& g = *ImGui::GetCurrentContext();
        if (ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(lo, hi) && g.ActiveId == 0) {
            ImGui::SetActiveID(ImGui::GetItemID(), ImGui::GetCurrentWindow());
            g.ActiveIdMouseButton = 0;
        }
    }
    // Customize mode: widgets (sliders, tiles, readouts) are Ctrl+Alt drag sources too.
    if (item != "sep" && (!actions_.find(item) || item.rfind("brush.recipe.", 0) == 0)) { // (custom brushes have actions, #143)
        ui::SetNextItemOrigin(shelf, index);
        ui::UiItemDragSource(*this, item.c_str(), item.c_str());
    }
    ImGui::PopID();
}

void App::setDynamic(bool on) {
    if (on) {
        const std::string why = dyntopoBlocker(doc_.mesh);
        if (!why.empty()) {
            status_ = why;
            // Levels: offer to freeze them right there (a review hit a dead end here on the default sphere).
            if (doc_.mesh.multires) openDynamicOffer_ = true;
            return;
        }
    }
    doc_.sculptor.dyntopo.enabled = on;
    status_ = dyntopoSummary(doc_.sculptor.dyntopo);
}

void App::freezeLevelsAndDynamic() {
    if (!doc_.mesh.multires) {
        setDynamic(true);
        return;
    }
    runCommand("dyntopo", {{"enabled", true}, {"freeze_levels", true}});
}

void App::setMaskDarkness(float k) { uiPrefs_.maskDarkness = renderSettings_.maskDarkness = std::clamp(k, 0.0f, 1.0f); }

void App::setMaskColor(bool custom, const glm::vec3& srgb) {
    uiPrefs_.maskColorCustom = custom;
    uiPrefs_.maskColor = glm::clamp(srgb, 0.0f, 1.0f);
    renderSettings_.maskColorCustom = custom;
    renderSettings_.maskColor = srgbToLinear(uiPrefs_.maskColor); // (the shader blends in linear light)
}

void App::confirmLevelDelete(const std::string& command) {
    pendingLevelDelete_ = command;
    openLevelDelete_ = true;
}

void App::drawDynamicOffer() {
    // Remove Below / Remove Above: say which levels go before they do.
    static constexpr const char* kDelete = "##level_delete";
    if (openLevelDelete_) {
        openLevelDelete_ = false;
        ImGui::OpenPopup(kDelete);
    }
    if (ImGui::BeginPopup(kDelete)) {
        Demo::pushScope("Delete Levels");
        const int levels = subdivLevelCount(doc_.mesh), current = subdivCurrentLevel(doc_.mesh);
        const bool lower = pendingLevelDelete_ == "subdiv_delete_lower";
        const int gone = lower ? current : levels - 1 - current;
        if (gone <= 0 || pendingLevelDelete_.empty()) {
            ImGui::CloseCurrentPopup();
        } else {
            if (lower)
                ImGui::Text(tr("Remove levels 1 to %d? Level %d becomes the base mesh."), current, current + 1);
            else
                ImGui::Text(tr("Remove levels %d to %d and the detail sculpted on them?"), current + 2, levels);
            ImGui::TextDisabled("%s", tr("Ctrl+Z brings them back."));
            ImGui::Spacing();
            if (ImGui::Button(tr(tr(lower ? "Remove Levels Below" : "Remove Levels Above")))) {
                ImGui::CloseCurrentPopup();
                runCommand(pendingLevelDelete_);
                pendingLevelDelete_.clear();
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Cancel##level_delete")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                ImGui::CloseCurrentPopup();
                pendingLevelDelete_.clear();
            }
        }
        Demo::popScope();
        ImGui::EndPopup();
    }

    // Subdivide on a Part with levels removes them: ask (Don't ask again turns it off; Preferences keep it).
    static constexpr const char* kSubdivide = "##subdivide_confirm";
    if (openSubdivideConfirm_) {
        openSubdivideConfirm_ = false;
        ImGui::OpenPopup(kSubdivide);
    }
    if (ImGui::BeginPopup(kSubdivide)) {
        Demo::pushScope("Subdivide");
        if (!doc_.mesh.multires) {
            ImGui::CloseCurrentPopup();
        } else {
            ImGui::Text(tr("This removes your %d subdivision levels. Undo brings them back."), subdivLevelCount(doc_.mesh));
            ImGui::TextDisabled(tr("Level %d becomes one plain mesh, then it is subdivided. Add Level adds a "
                                   "level instead."),
                                subdivCurrentLevel(doc_.mesh) + 1);
            bool ask = !uiPrefs_.confirmSubdivide;
            if (ImGui::Checkbox(tr("Don't ask again##subdivide"), &ask)) uiPrefs_.confirmSubdivide = !ask;
            ImGui::Spacing();
            if (ImGui::Button(tr("Subdivide and Remove Levels"))) {
                ImGui::CloseCurrentPopup();
                runCommand("subdivide");
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Cancel##subdivide")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                uiPrefs_.confirmSubdivide = true; // (Cancel doesn't stop the asking)
                ImGui::CloseCurrentPopup();
            }
        }
        Demo::popScope();
        ImGui::EndPopup();
    }

    // #163 (@TheLycanFenrir): an operation on the whole Part while some of it is hidden: unhide first, or cancel.
    static constexpr const char* kUnhide = "##unhide_confirm";
    if (openUnhideConfirm_) {
        openUnhideConfirm_ = false;
        ImGui::OpenPopup(kUnhide);
    }
    // In the middle of the window, not at the button (a tray button near the edge pushed it into a corner).
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopup(kUnhide)) {
        Demo::pushScope("Hidden");
        ImGui::Text(tr("Some of this Part is hidden. %s works on all of it."), tr(unhideOperation_.c_str()));
        ImGui::TextDisabled("%s", tr("Unhide everything first, so you see what changes. Undo brings it back."));
        ImGui::Spacing();
        if (ImGui::Button(tr("Unhide and continue"))) {
            ImGui::CloseCurrentPopup();
            runCommand("show_all");
            if (std::function<void()> proceed = std::exchange(unhideProceed_, nullptr)) proceed();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel##unhide")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            unhideProceed_ = nullptr;
            ImGui::CloseCurrentPopup();
        }
        Demo::popScope();
        ImGui::EndPopup();
    }

    // #173 (@TheLycanFenrir): the remesh operations drop the subdivision levels: say so before they do.
    static constexpr const char* kLevels = "##levels_confirm";
    if (openLevelsConfirm_) {
        openLevelsConfirm_ = false;
        ImGui::OpenPopup(kLevels);
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopup(kLevels)) {
        Demo::pushScope("Levels");
        if (!doc_.mesh.multires) {
            levelsProceed_ = nullptr;
            levelsCancelled_ = nullptr;
            ImGui::CloseCurrentPopup();
        } else {
            const int n = subdivLevelCount(doc_.mesh);
            const char* op = tr(levelsOperation_.c_str());
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 34.0f);
            ImGui::Text(n == 1 ? tr("This Part has %d subdivision level, and %s works on one plain mesh.")
                               : tr("This Part has %d subdivision levels, and %s works on one plain mesh."),
                        n, op);
            // What each button does (areas/mesh.md 11-30: the old single button dropped the levels under a Freeze label).
            ImGui::TextDisabled("%s", tr("With Freeze Levels and Proceed, the detail is kept: Unfreeze Levels puts it back on new levels afterwards."));
            ImGui::TextDisabled(tr("With Proceed, %s works on the level shown and the levels go (Undo brings them back)."), op);
            ImGui::PopTextWrapPos();
            bool ask = !uiPrefs_.confirmRemeshLevels;
            if (ImGui::Checkbox(tr("Don't ask again##remesh_levels"), &ask)) uiPrefs_.confirmRemeshLevels = !ask;
            ImGui::Spacing();
            const auto go = [this](bool freeze) {
                ImGui::CloseCurrentPopup();
                levelsCancelled_ = nullptr;
                std::function<void()> proceed = std::exchange(levelsProceed_, nullptr);
                if (freeze) {
                    runCommand("subdiv_freeze_detail");
                    if (!lastCommandOk_) return;
                }
                levelsConfirmed_ = true;
                if (proceed) proceed();
                levelsConfirmed_ = false;
            };
            if (ImGui::Button(tr("Freeze Levels and Proceed"))) go(true);
            ImGui::SameLine();
            if (ImGui::Button(tr("Proceed##remesh_levels"))) go(false);
            ImGui::SameLine();
            if (ImGui::Button(tr("Cancel##remesh_levels")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                levelsProceed_ = nullptr;
                if (std::function<void()> cancelled = std::exchange(levelsCancelled_, nullptr)) cancelled();
                ImGui::CloseCurrentPopup();
            }
        }
        Demo::popScope();
        ImGui::EndPopup();
    }

    static constexpr const char* kPopup = "##dynamic_offer";
    if (openDynamicOffer_) {
        openDynamicOffer_ = false;
        ImGui::OpenPopup(kPopup);
    }
    // A plain pop-up (not modal): a click anywhere else closes it.
    if (!ImGui::BeginPopup(kPopup)) return;
    Demo::pushScope("Dynamic");
    if (!doc_.mesh.multires) {
        ImGui::CloseCurrentPopup();
    } else {
        ImGui::Text(tr("This Part has %d subdivision levels (%s)."), subdivLevelCount(doc_.mesh),
                    subdivLevelText(doc_.mesh).c_str());
        ImGui::TextDisabled("%s", tr("Dynamic needs one plain mesh: Freeze keeps the level shown and removes the "
                                     "others (Ctrl+Z brings them back)."));
        ImGui::Spacing();
        if (ImGui::Button(tr("Freeze Levels and Turn On Dynamic"))) {
            ImGui::CloseCurrentPopup();
            freezeLevelsAndDynamic();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
    }
    Demo::popScope();
    ImGui::EndPopup();
}

void App::drawDetailSlider(const char* id) {
    float detail = doc_.sculptor.dyntopo.detail * 100.0f;
    if (ui::SliderInside(id, &detail, 0.0f, 100.0f, "Detail %.0f")) doc_.sculptor.dyntopo.detail = detail / 100.0f;
    ui::HelpText("Detail", nullptr,
                 doc_.sculptor.dyntopo.constantDetail
                     ? "Dynamic topology: how small the triangles get, one size for the whole mesh (0 coarse, 100 fine; "
                       "Constant detail is on in the Draw palette). Ctrl+click to type."
                     : "Dynamic topology: how small the triangles get, relative to the brush (0 coarse, 100 fine). Zoom "
                       "in or shrink the brush for finer triangles, as in Dynamic Topology. Ctrl+click to type.",
                 "Draw");
}

// Where an added item shows at once (chet9999, 0.16.19: Add to the top shelf put Dynamic at the end of the calm 2027 header's row,
// behind its Options button, and said "Added to the shelf"). The top row folds its LAST items behind that button and always keeps
// its mode and tools (drawShelf, keepCount): an addition goes right after those. The brush row keeps its [+] tile last.
int App::shelfVisibleInsert(int shelf) const {
    const std::vector<std::string>& list = shelf == kShelfTop    ? layout_.topShelf
                                           : shelf == kShelfLeft  ? layout_.leftShelf
                                           : shelf == kShelfRight ? layout_.rightShelf
                                                                  : layout_.bottomShelf;
    const int end = int(list.size());
    if (shelf == kShelfBottom) return int(std::find(list.begin(), list.end(), "widget.add_brush") - list.begin());
    if (shelf != kShelfTop || std::find(list.begin(), list.end(), "row") != list.end()) return end; // (two rows: the end of the second shows)
    int shown = 0, toolsEnd = -1, groupEnd = -1, firstTwo = -1;
    for (int i = 0; i < end; ++i) {
        const std::string& item = list[size_t(i)];
        if (!shelfItemShown(shelf, item)) continue;
        ++shown;
        if (toolsEnd < 0 && item == "tool.gizmo_all") toolsEnd = i + 1;
        if (groupEnd < 0 && shown > 1 && item == "sep") groupEnd = i;
        if (firstTwo < 0 && shown == 2) firstTwo = i + 1;
    }
    return std::clamp(toolsEnd >= 0 ? toolsEnd : groupEnd >= 0 ? groupEnd : firstTwo >= 0 ? firstTwo : end, 0, end);
}

void App::addToShelf(int shelf, const std::string& item, int at) {
    if (shelf < 0 || shelf >= kShelfCount || item.empty()) return;
    std::vector<std::string>& list = shelf == kShelfTop    ? layout_.topShelf
                                     : shelf == kShelfLeft  ? layout_.leftShelf
                                     : shelf == kShelfRight ? layout_.rightShelf
                                                            : layout_.bottomShelf;
    if (item != "sep" && item != "row") // already there: it moves to the new place, never a second copy
        if (const auto old = std::find(list.begin(), list.end(), item); old != list.end()) {
            const int was = int(old - list.begin());
            list.erase(old);
            if (at > was) --at;
        }
    if (at < 0) at = shelfVisibleInsert(shelf);
    list.insert(list.begin() + std::clamp(at, 0, int(list.size())), item);
    // A folded or hidden shelf opens: what was just added is in sight (the calm 2027 layout folds the left shelf and the brush row).
    if (layout_.focusMode) setFocusMode(false);
    layout_.shelvesVisible = true;
    if (layout_.shelvesHidden & (1 << shelf)) setShelfHidden(shelf, false);
    static const char* const kAdded[kShelfCount] = {"Added to the top shelf", "Added to the left shelf", "Added to the right shelf",
                                                    "Added to the bottom shelf"};
    status_ = kAdded[shelf];
    shelfFlash_ = {shelf, item, ImGui::GetTime(), 0};
    noteLayoutChanged();
    redrawIn(0.0);
}

// drawShelf's report on the item addToShelf just put there: it flashes where it is, and the status line names a place out of sight.
void App::settleShelfFlash(int shelf, int how, const ImRect& rect) {
    ShelfFlash& f = shelfFlash_;
    if (f.shelf != shelf || f.item.empty()) return;
    const double age = ImGui::GetTime() - f.since;
    // The verdict waits for the row to settle (a palette's control is measured on its first frames, the top row folds over a few):
    // till then it flashes where it is now and the status keeps "Added to the ... shelf".
    const bool settled = age >= 0.3;
    if (how > 0 && f.seen != how && settled) {
        f.seen = how;
        if (how == 1) // (in sight after all: a control is measured on its first frames)
            status_ = shelf == kShelfTop ? "Added to the top shelf" : shelf == kShelfLeft ? "Added to the left shelf"
                      : shelf == kShelfRight ? "Added to the right shelf" : "Added to the bottom shelf";
        else if (how == 2)
            status_ = shelf == kShelfRight ? "Added to the right shelf, under its View button"
                      : calm2027()         ? "Added to the top shelf, under its Options button"
                                           : "Added to the top shelf, under its More button";
        else if (how == 3) {
            const bool dock = calm2027() && shelf == kShelfTop &&
                              (f.item == "draw.raise" || f.item == "draw.lower" || f.item == "widget.draw_size" || f.item == "widget.strength" ||
                               f.item.rfind("transform.symmetry_", 0) == 0);
            status_ = dock ? "In this layout it is on the Stroke Dock: More has a star that puts it on the bar"
                           : "Added to the shelf: it shows when it applies";
        }
        if (how >= 2) toastInViewport(tr(status_.c_str()), 3.0); // (out of sight: said where it can be read, not only in the narrow status strip)
    }
    if (age > 1.6) { // the flash is over: later folds or layout changes say nothing more (seen stays for the UI tests)
        f.item.clear();
        return;
    }
    if (how == 1 || how == 2) {
        const float s = uiScale_, pulse = 0.55f + 0.45f * std::sin(float(age) * 9.0f);
        ImGui::GetForegroundDrawList()->AddRect(ImVec2(rect.Min.x - 2.0f * s, rect.Min.y - 2.0f * s), ImVec2(rect.Max.x + 2.0f * s, rect.Max.y + 2.0f * s),
                                                theme::u32(theme::accent, pulse), theme::rounding(4.0f * s), 0, 2.5f * s);
    }
    redrawIn(0.03);
}

void App::finishShelfDrag() {
    // An item added to a shelf this layout does not draw (a phone's 2027 layout has none): the status line says so, never a quiet "Added".
    if (!shelfFlash_.item.empty() && shelfFlash_.seen == 0 && ImGui::GetTime() - shelfFlash_.since > 0.6) {
        shelfFlash_.seen = 3;
        status_ = shelfFlash_.shelf == kShelfBottom && shell_.sheet ? "Added to the bottom shelf: it shows when the Tool panel is folded"
                                                                    : "Added to the shelf, which this layout does not show";
        toastInViewport(tr(status_.c_str()), 3.0);
    }
    if (!shelfFlash_.item.empty()) {
        if (ImGui::GetTime() - shelfFlash_.since > 1.6) shelfFlash_.item.clear(); // (drawn or not, the flash is over)
        else if (shelfFlash_.seen == 0) redrawIn(0.1); // (an idle window still reaches the verdict above)
    }
    const ImGuiPayload* payload = ImGui::GetDragDropPayload();
    if (payload && payload->IsDataType(ui::kUiItemPayload)) {
        ui::UiItemPayload item;
        std::memcpy(&item, payload->Data, std::min(size_t(payload->DataSize), sizeof item));
        shelfDrag_.active = true;
        shelfDrag_.shelf = item.fromShelf;
        shelfDrag_.index = item.fromIndex;
        return;
    }
    if (!shelfDrag_.active) return;
    // The drag ended: dropped outside every shelf, an item that came from a shelf is removed.
    if (!shelfDrag_.accepted && shelfDrag_.shelf >= 0 && shelfDrag_.shelf < kShelfCount) {
        auto& list = shelfDrag_.shelf == kShelfTop    ? layout_.topShelf
                     : shelfDrag_.shelf == kShelfLeft  ? layout_.leftShelf
                     : shelfDrag_.shelf == kShelfRight ? layout_.rightShelf
                                                       : layout_.bottomShelf;
        if (shelfDrag_.index >= 0 && shelfDrag_.index < int(list.size())) {
            const std::string& gone = list[size_t(shelfDrag_.index)];
            const MyPanelEntry e = myPanelEntry(gone); // a control: by its name
            status_ = "Removed " + (e.control ? e.key() : gone) + " from the shelf" +
                      (gone.rfind("widget.", 0) == 0 ? " - Preferences > Saving & Layouts puts it back" : "");
            list.erase(list.begin() + shelfDrag_.index);
            noteLayoutChanged();
        }
    }
    shelfDrag_ = {};
}

// Right-shelf Move / Zoom / Rotate: drag on the button to navigate.
bool App::canvasNavButton(const char* id, const char* icon, const char* englishLabel, int mode, float width, float height) {
    const char* label = tr(englishLabel);
    const float s = uiScale_;
    const ImVec2 size(width > 0.0f ? width : 44.0f * s, height > 0.0f ? height : 40.0f * s);
    ImGui::InvisibleButton((std::string(label) + "##" + id).c_str(), size);
    const bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
    if (active) {
        // The cursor's own steps (the pen's, or the mouse's), not ImGui's MouseDelta: the press itself could carry a
        // jump from wherever ImGui last saw the cursor, which threw the model off the canvas with a pen (#13).
        const ImVec2 now(mouseX_, mouseY_);
        const ImVec2 d = ImGui::IsItemActivated() ? ImVec2(0, 0) : ImVec2(now.x - navLast_.x, now.y - navLast_.y);
        navLast_ = now;
        const CanvasRect c = shell_.canvas;
        if (d.x != 0.0f || d.y != 0.0f) {
            if (mode == 0) camera_.pan(d.x, d.y, c.h);
            else if (mode == 1) camera_.zoom(-d.y * 0.05f);
            else camera_.orbit(d.x, d.y);
        }
        ImGui::SetMouseCursor(mode == 0 ? ImGuiMouseCursor_ResizeAll : mode == 1 ? ImGuiMouseCursor_ResizeNS : ImGuiMouseCursor_Hand);
        navDrag_ = mode;
    } else if (navDrag_ == mode) {
        navDrag_ = -1;
    }
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, theme::u32(active ? theme::accent : hovered ? theme::buttonHover : theme::frame), theme::rounding(4.0f * s));
    const float capH = (fontTiny_ ? fontTiny_->FontSize : 10.0f) + 2.0f * s;
    const ImU32 fg = theme::u32(active ? theme::textOnAccent : theme::text);
    if (size.y < kCaptionTileH * s) { // a right shelf shrunk to fit: the icon alone, the name in the tooltip
        centredText(dl, fontIcons_, a, b, fg, icon);
        if (hovered) ui::ShortcutTooltip(label, actions().shortcutText(id), true);
    } else {
        centredText(dl, fontIcons_, a, ImVec2(b.x, b.y - capH + 2.0f * s), fg, icon);
        if (!captionFit(dl, fontTiny_, ImVec2(a.x + 1.0f * s, b.y - capH), ImVec2(b.x - 1.0f * s, b.y - 1.0f * s), fg, label)) ++p27_.captionsCut;
    }
    ui::HelpAction(*this, id);
    return active;
}

// ---------------------------------------------------------------------------
// Left shelf tiles
// ---------------------------------------------------------------------------

namespace {

// The largest square centred in a tile's picture area, inset by `pad`: thumbnails are square renders, never stretched.
void squareIn(ImVec2& a, ImVec2& b, float pad) {
    const float side = std::max(1.0f, std::min(b.x - a.x, b.y - a.y) - 2.0f * pad);
    const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    a = ImVec2(std::floor(c.x - side * 0.5f), std::floor(c.y - side * 0.5f));
    b = ImVec2(a.x + side, a.y + side);
}

// Tile frame: the picture square and the caption under it. Returns true when clicked.
// A left-shelf tile; it lifts on hover (`lift` ends when the caller has drawn the picture).
bool tileFrame(const char* id, ImVec2 size, ui::TileLift& lift, ImFont* font, const std::string& caption, float s, ImVec2& pic0,
               ImVec2& pic1) {
    const bool clicked = ImGui::InvisibleButton(id, size);
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float capH = (font ? font->FontSize : 12.0f) + 4.0f * s;
    pic0 = a;
    pic1 = ImVec2(b.x, b.y - capH);
    dl->AddRectFilled(pic0, pic1, theme::u32(theme::tile), theme::rounding(4.0f * s));
    if (hovered) dl->AddRectFilled(pic0, pic1, theme::u32(theme::buttonHover, 0.45f), theme::rounding(4.0f * s)); // (a faint fill, no border)
    if (!fitCaption(dl, font, ImVec2(a.x, b.y - capH), b, theme::u32(hovered ? theme::text : theme::textDim), caption) && hovered)
        ui::DelayedTooltip(caption.c_str()); // too narrow for its name (the column shrunk to fit): the name on hover
    lift = ui::BeginTileLift(pic0, pic1); // the picture lifts, the caption stays
    dl->AddRectFilled(pic0, pic1, theme::u32(theme::tile), theme::rounding(4.0f * s));
    if (hovered) dl->AddRectFilled(pic0, pic1, theme::u32(theme::buttonHover, 0.45f), theme::rounding(4.0f * s)); // (a faint fill)
    ImGui::LogText("%s", caption.c_str());
    return clicked;
}

} // namespace

void App::drawHeldBrushIcon(ImDrawList* dl, ImVec2 a, ImVec2 b, const char* icon, bool select) {
    const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    dl->AddCircleFilled(c, (b.x - a.x) * 0.36f, select ? IM_COL32(40, 90, 70, 255) : IM_COL32(90, 40, 40, 255), 32);
    centredText(dl, fontIcons_, a, b, IM_COL32(255, 255, 255, 230), icon);
}

void App::drawBrushTile(const char* id, ImVec2 size) {
    const float s = uiScale_;
    // A Ctrl brush (Ctrl+click on a shelf brush, ModifierBrush.cpp) shows while Ctrl is held; a click opens the mask
    // brushes, and picking one makes Ctrl mask again.
    if (heldBrush() == HeldBrush::Mask && heldSlot() == ModifierSlot::Ctrl) {
        const int ctrlBrush = uiPrefs_.modifierBrushes.ctrl;
        ImVec2 a, b;
        ui::TileLiftScope lift;
        const bool clicked = tileFrame(id, size, lift.lift, fontSmall_, brushLabel(BrushType(ctrlBrush)), s, a, b);
        if (ImTextureID tex = brushThumbnail(ctrlBrush)) {
            squareIn(a, b, 2.0f * s);
            ImGui::GetWindowDrawList()->AddImageRounded(tex, a, b, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, theme::rounding(4.0f * s));
        }
        if (clicked) openPicker(Picker::Brush, ImVec2(ImGui::GetItemRectMax().x + 4.0f * s, ImGui::GetItemRectMin().y));
        ui::HelpTextKey(*this, "Brush", "ui.picker.brush", "Ctrl held: the Ctrl brush (Ctrl+click a brush on the bottom shelf sets it). Click to pick "
                     "a mask brush instead, and Ctrl masks again.", "Left shelf");
        return;
    }
    // Ctrl held shows the mask brush, Ctrl+Shift the selection brush; a click picks among those.
    if (const HeldBrushItem* held = heldBrushCurrent(heldBrush())) {
        ImVec2 a, b;
        ui::TileLiftScope lift;
        const bool clicked = tileFrame(id, size, lift.lift, fontSmall_, held->brush, s, a, b);
        drawHeldBrushIcon(ImGui::GetWindowDrawList(), a, b, held->icon, heldBrush() == HeldBrush::Select);
        if (clicked) openPicker(Picker::Brush, ImVec2(ImGui::GetItemRectMax().x + 4.0f * s, ImGui::GetItemRectMin().y));
        ui::HelpTextKey(*this, "Brush", "ui.picker.brush", "Ctrl held: the mask brush (Ctrl+Shift: the selection brush). Click, or press B with Ctrl "
                     "held, to pick Mask Pen, Lasso Mask, Rectangle Mask or Circle Mask (Select Rectangle, Lasso or Circle).", "Left shelf");
        return;
    }
    const BrushRecipe* recipe = activeRecipe();
    const std::string name = guidesMode_ ? guidesFold_ ? "Fold Guides" : "Quad Remesh Guides" : faceGroupMode_ ? "Face Group" : paintMode_ ? "Paint" : recipe ? recipe->name : brushLabel(brush_);
    ImVec2 a, b;
    ui::TileLiftScope lift;
    const bool clicked = tileFrame(id, size, lift.lift, fontSmall_, name, s, a, b);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImTextureID tex = paintMode_ || guidesMode_ || faceGroupMode_ ? ImTextureID(0) : recipe ? recipeThumbnail(*recipe) : brushThumbnail(int(brush_));
    const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    const float r = (b.x - a.x) * 0.36f;
    if (tex) {
        ImVec2 p0 = a, p1 = b;
        squareIn(p0, p1, 2.0f * s);
        dl->AddImageRounded(tex, p0, p1, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, theme::rounding(4.0f * s));
    } else if (guidesMode_) { // QRemesh Guides (PanelRetopo.cpp)
        dl->AddCircleFilled(c, r, theme::u32(theme::tile), 32);
        centredText(dl, fontIcons_, a, b, theme::ink(IM_COL32(255, 196, 64, 255)), ICON_LC_SPLINE);
    } else if (faceGroupMode_) { // the Face group brush: the group's colour (PanelFaceGroupBrush.cpp)
        const glm::vec3 gc = linearToSrgb(facegroupColor(faceGroupShown()));
        dl->AddCircleFilled(c, r, theme::u32(ImVec4(gc.x, gc.y, gc.z, 1.0f)), 32);
        centredText(dl, fontIcons_, a, b, IM_COL32(40, 40, 40, 230), ICON_LC_SHAPES);
    } else if (paintMode_) {
        const glm::vec3 pc = linearToSrgb(doc_.paintColor);
        dl->AddCircleFilled(c, r, theme::u32(ImVec4(pc.x, pc.y, pc.z, 1.0f)), 32);
        centredText(dl, fontIcons_, a, b, IM_COL32(255, 255, 255, 220), ICON_LC_PAINTBRUSH);
    } else {
        drawBrushIcon(dl, c, r, recipe ? int(BrushType::Standard) : int(brush_));
        if (recipe) dl->AddText(fontSmall_, fontSmall_ ? fontSmall_->FontSize : 12.0f, ImVec2(a.x + 4 * s, a.y + 3 * s),
                                theme::u32(theme::accent), ICON_LC_SPARKLE);
    }
    if (clicked) openPicker(Picker::Brush, ImVec2(ImGui::GetItemRectMax().x + 4.0f * s, ImGui::GetItemRectMin().y));
    ui::HelpTextKey(*this, "Brush", "ui.picker.brush", "The active brush. Click for the brush picker; the bottom shelf holds favourites.", "Left shelf");
}

void App::drawStrokeIcon(ImDrawList* dl, ImVec2 a, ImVec2 b, StrokeType type) {
    const float s = uiScale_;
    const ImU32 col = IM_COL32(235, 235, 235, 230);
    const float w = b.x - a.x, h = b.y - a.y;
    auto at = [&](float u, float v) { return ImVec2(a.x + w * u, a.y + h * v); };
    switch (type) {
    case StrokeType::Dots: // the classic dotted arc
        for (int i = 0; i < 7; ++i) {
            const float u = float(i) / 6.0f;
            dl->AddCircleFilled(at(0.18f + 0.64f * u, 0.30f + 0.42f * std::sin(u * 2.4f) * (1.0f - u * 0.35f)), 3.2f * s, col);
        }
        break;
    case StrokeType::DragRect:
        dl->AddRect(at(0.22f, 0.26f), at(0.78f, 0.74f), col, theme::rounding(2.0f * s), 0, 1.5f * s);
        dl->AddLine(at(0.3f, 0.66f), at(0.7f, 0.34f), col, 1.5f * s);
        dl->AddTriangleFilled(at(0.7f, 0.34f), at(0.6f, 0.36f), at(0.67f, 0.44f), col);
        break;
    case StrokeType::DragDot: // one dot slid along a path
        dl->AddCircleFilled(at(0.66f, 0.38f), 6.0f * s, col);
        dl->AddLine(at(0.24f, 0.70f), at(0.58f, 0.44f), IM_COL32(235, 235, 235, 120), 1.2f * s);
        dl->AddCircle(at(0.24f, 0.70f), 4.0f * s, IM_COL32(235, 235, 235, 120), 0, 1.2f * s);
        break;
    case StrokeType::Spray: {
        uint32_t seed = 7;
        for (int i = 0; i < 26; ++i) {
            seed = seed * 1664525u + 1013904223u;
            const float u = float((seed >> 8) & 0xffff) / 65535.0f;
            seed = seed * 1664525u + 1013904223u;
            const float v = float((seed >> 8) & 0xffff) / 65535.0f;
            seed = seed * 1664525u + 1013904223u;
            const float r = (1.0f + 2.5f * float((seed >> 8) & 0xff) / 255.0f) * s;
            dl->AddCircleFilled(at(0.2f + 0.6f * u, 0.22f + 0.56f * v), r, col);
        }
        break;
    }
    case StrokeType::LazyMouse: {
        ImVec2 pts[16];
        for (int i = 0; i < 16; ++i) {
            const float u = float(i) / 15.0f;
            pts[i] = at(0.16f + 0.62f * u, 0.62f - 0.3f * std::sin(u * 3.0f));
        }
        dl->AddPolyline(pts, 16, col, 0, 2.0f * s);
        dl->AddLine(pts[15], at(0.86f, 0.24f), theme::ink(IM_COL32(240, 136, 46, 220)), 1.0f * s); // (Monochrome: white)
        dl->AddCircleFilled(at(0.86f, 0.24f), 3.0f * s, theme::ink(IM_COL32(240, 136, 46, 255)));
        break;
    }
    default: break;
    }
}

void App::drawStrokeTile(const char* id, ImVec2 size) {
    const float s = uiScale_;
    if (const HeldBrushItem* held = heldBrushCurrent(heldBrush())) { // Ctrl / Ctrl+Shift: the mask's stroke
        ImVec2 a, b;
        ui::TileLiftScope lift;
        const bool clicked = tileFrame(id, size, lift.lift, fontSmall_, held->stroke, s, a, b);
        drawHeldBrushIcon(ImGui::GetWindowDrawList(), a, b, held->icon, heldBrush() == HeldBrush::Select);
        if (clicked) openPicker(Picker::Stroke, ImVec2(ImGui::GetItemRectMax().x + 4.0f * s, ImGui::GetItemRectMin().y));
        ui::HelpText("Stroke", nullptr, "Ctrl held: the mask's stroke, Dots (Mask Pen), Lasso or Rect (Ctrl+Shift: the "
                     "selection's). Click with Ctrl held to choose.", "Left shelf");
        return;
    }
    ImVec2 a, b;
    ui::TileLiftScope lift;
    const bool clicked = tileFrame(id, size, lift.lift, fontSmall_, strokeTypeName(strokeType_), s, a, b);
    drawStrokeIcon(ImGui::GetWindowDrawList(), a, b, strokeType_);
    if (clicked) openPicker(Picker::Stroke, ImVec2(ImGui::GetItemRectMax().x + 4.0f * s, ImGui::GetItemRectMin().y));
    ui::HelpText("Stroke", nullptr, "How dabs follow the cursor: Dots, Drag Stamp, Slide Stamp, Spray or Lazy Stroke. Click to choose. In Slide Stamp, hold Shift "
                 "while dragging to turn the alpha toward the cursor (Preferences > Input).",
                 "Left shelf");
}

// Dynamic topology as a tile (the 2027 bar's More drawer and its bar slot): lit while on, a click turns it on or off. A tile, not a
// wide button, so the drawer keeps its rows (an iPad mini on its side has room for two).
void App::drawDynamicTile(const char* id, ImVec2 size) {
    const float s = uiScale_;
    const Action* a = actions_.find("draw.dynamic");
    if (!a) return;
    const bool on = a->checked && a->checked();
    ImVec2 p0, p1;
    ui::TileLiftScope lift;
    const bool clicked = tileFrame(id, size, lift.lift, fontSmall_, trAction(a->id, a->label), s, p0, p1);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (on) dl->AddRectFilled(p0, p1, theme::u32(theme::toggleOn), theme::rounding(4.0f * s));
    centredText(dl, fontIcons_, p0, p1, theme::u32(on ? theme::textBright : theme::text), ICON_LC_TRIANGLE);
    ui::HelpAction(*this, "draw.dynamic");
    if (clicked && a->run) a->run();
}

void App::drawAlphaTile(const char* id, ImVec2 size) {
    const float s = uiScale_;
    ImVec2 a, b;
    if (vdmBrushActive() && doc_.brushVdm) { // the VDM brush's 3D alpha (shows VDMs in the alpha slot)
        ui::TileLiftScope lift;
        const bool clicked = tileFrame(id, size, lift.lift, fontSmall_, doc_.brushVdm->name, s, a, b);
        if (ImTextureID tex = thumbs_.vdm(doc_.brushVdm)) {
            ImVec2 p0 = a, p1 = b;
            squareIn(p0, p1, 2.0f * s);
            ImGui::GetWindowDrawList()->AddImageRounded(tex, p0, p1, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE,
                                                        theme::rounding(4.0f * s));
        }
        if (clicked) openPicker(Picker::Alpha, ImVec2(ImGui::GetItemRectMax().x + 4.0f * s, ImGui::GetItemRectMin().y));
        ui::HelpText("VDM", nullptr, "The VDM brush's vector displacement map. Click to pick another.", "Left shelf");
        return;
    }
    ui::TileLiftScope lift;
    const bool clicked = tileFrame(id, size, lift.lift, fontSmall_, doc_.brushAlpha.name, s, a, b);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImTextureID tex = thumbs_.alpha(doc_.brushAlpha);
    if (tex) {
        ImVec2 p0 = a, p1 = b;
        squareIn(p0, p1, 2.0f * s);
        dl->AddImageRounded(tex, p0, p1, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, theme::rounding(4.0f * s));
    } else {
        constexpr int kCells = 26;
        squareIn(a, b, 0.0f);
        const float inset = 6.0f * s, cell = (b.x - a.x - 2.0f * inset) / kCells;
        dl->AddRectFilled(ImVec2(a.x + inset, a.y + inset), ImVec2(b.x - inset, b.y - inset), IM_COL32(0, 0, 0, 255), theme::rounding(3.0f * s));
        for (int y = 0; y < kCells; ++y)
            for (int x = 0; x < kCells; ++x) {
                const float u = (float(x) + 0.5f) / kCells * 2.0f - 1.0f, v = 1.0f - (float(y) + 0.5f) / kCells * 2.0f;
                const int g = int(std::clamp(doc_.brushAlpha.sample(u, v), 0.0f, 1.0f) * 255.0f);
                if (g < 4) continue;
                const ImVec2 p(a.x + inset + float(x) * cell, a.y + inset + float(y) * cell);
                dl->AddRectFilled(p, ImVec2(p.x + cell + 0.5f, p.y + cell + 0.5f), IM_COL32(g, g, g, 255));
            }
    }
    if (clicked) openPicker(Picker::Alpha, ImVec2(ImGui::GetItemRectMax().x + 4.0f * s, ImGui::GetItemRectMin().y));
    ui::HelpText("Alpha", nullptr, "The brush's stamp shape (white = full effect). Click for the alpha picker.", "Left shelf");
}

void App::drawMaterialTile(const char* id, ImVec2 size) {
    const float s = uiScale_;
    const int m = renderSettings_.litsphere;
    ImVec2 a, b;
    ui::TileLiftScope lift;
    const bool clicked = tileFrame(id, size, lift.lift, fontSmall_, m < 0 ? std::string("Studio") : std::string(litsphereName(m)), s, a, b);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    const float r = (b.x - a.x) * 0.4f;
    if (ImTextureID thumb = thumbs_.material(m)) { // a rendered sphere on a transparent background
        ImVec2 p0 = a, p1 = b;
        squareIn(p0, p1, 2.0f * s);
        dl->AddImage(thumb, p0, p1);
    } else if (const GLuint t = m >= 0 ? renderer_.litsphereTexture(m) : 0) {
        // Until then the raw lit sphere (a sphere picture already; stored bottom-up).
        dl->AddImageRounded(ImTextureID(uintptr_t(t)), ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), ImVec2(0, 1),
                            ImVec2(1, 0), IM_COL32_WHITE, r);
    } else {
        const glm::vec3 base = linearToSrgb(renderSettings_.baseColor);
        constexpr int kLayers = 16;
        for (int k = 0; k < kLayers; ++k) {
            const float t = float(k) / float(kLayers - 1);
            const float shade = 0.3f + 0.85f * std::pow(t, 0.7f);
            dl->AddCircleFilled(ImVec2(c.x - r * 0.3f * t, c.y - r * 0.32f * t), r * (1.0f - t * 0.85f),
                                theme::u32(ImVec4(std::min(1.0f, base.x * shade), std::min(1.0f, base.y * shade),
                                                  std::min(1.0f, base.z * shade), 1.0f)),
                                32);
        }
    }
    if (clicked) openPicker(Picker::Material, ImVec2(ImGui::GetItemRectMax().x + 4.0f * s, ImGui::GetItemRectMin().y));
    ui::HelpTextKey(*this, "Material", "ui.picker.material", "How the model is shaded in the view. Click for the material picker.", "Left shelf");
}

// drawColorWidget (the left tray's colour field) is in Pickers.cpp.

bool App::unhideAllows(const char* operation, std::function<void()> proceed, bool skip) {
    const Mesh& m = doc_.mesh;
    if (skip || !m.hasHidden()) return true;
    size_t hidden = 0;
    for (uint8_t h : m.hidden) hidden += h != 0;
    if (hidden == 0 || hidden == m.hidden.size()) return true; // nothing hidden, or all of it (nothing to see either way)
    unhideOperation_ = operation;
    unhideProceed_ = std::move(proceed);
    openUnhideConfirm_ = true;
    return false;
}

bool App::levelsAllow(const char* operation, std::function<void()> proceed, bool skip, std::function<void()> cancelled) {
    if (levelsConfirmed_) return true;
    if (skip || !doc_.mesh.multires || subdivLevelCount(doc_.mesh) == 0 || !uiPrefs_.confirmRemeshLevels) return true;
    levelsOperation_ = operation;
    levelsProceed_ = std::move(proceed);
    levelsCancelled_ = std::move(cancelled);
    openLevelsConfirm_ = true;
    return false;
}

} // namespace sf
