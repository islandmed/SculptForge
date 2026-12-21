// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The first start's interface choice: two cards, each with a real capture of the interface it gives, "Classic" and the "2027 preview".
// A click or a tap picks; nothing is modal and a stroke works with it up. The 2027 preview is highlighted and marked Suggested
// (what Esc, the close and a long wait keep); the look behind the card changes when a card is picked, so the Tool Shelf and Stroke Dock never
// crowd it. Classic is one click away. A line under the cards says where to change it later
// (Preferences > Interface). It sits where the "Where are you starting from?" bar does, and that bar comes after it.
// The captures are assets/start/pick-*.png, made from the live interface by tools/start-pick/capture.sh (so they follow the layout).
#include "app/App.h"
#include "app/StartPick.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "core/Image.h"
#include "render/GL.h"

#include <IconsLucide.h>
#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cstdlib>
#include <string>

namespace sf {
namespace assets {
extern const unsigned char startPickClassic[];
extern const unsigned long long startPickClassic_size;
extern const unsigned char startPick2027[];
extern const unsigned long long startPick2027_size;
} // namespace assets

namespace {

constexpr double kStartPickFoldSeconds = 180.0; // unanswered this long (drawn): the highlighted look stays, and it is not asked again

struct PickTexture {
    unsigned tex = 0;
    bool tried = false;
};

unsigned pickTexture(PickTexture& t, const unsigned char* bytes, unsigned long long size) {
    if (t.tried) return t.tex;
    t.tried = true;
    Image image;
    std::string err;
    if (!Image::decode(bytes, size_t(size), image, err)) return 0;
    gl::GenTextures(1, &t.tex);
    gl::BindTexture(GL_TEXTURE_2D, t.tex);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR_MIPMAP_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
    gl::GenerateMipmap(GL_TEXTURE_2D);
    gl::BindTexture(GL_TEXTURE_2D, 0);
    return t.tex;
}

} // namespace

// A real person's first start, or a test that asks for the choice too (`env SF_FIRST_MOVES 1` and `env SF_START_PICK 1`: the other first
// start tests keep their own layout and do not see it).
bool App::startPickAllowed() const {
    if (!calmStart()) return false;
    return options_.uiTest.empty() || std::getenv("SF_START_PICK") != nullptr;
}

bool App::startPickWanted() const {
    if (cleanView_ || previewLod_ >= 0) return false;
    if (storeGateBlocking()) return false; // (a store build's first screen comes first: the card would fold unseen behind it)
    return sf::startPickWanted(startPickAllowed(), uiPrefs_.startLook, firstLoadState().blocked || firstLoadNotesPending());
}

// Asked, or answered and still being drawn this frame's end: the bar and the first-moves hint wait for it.
bool App::startPickPending() const { return startPickAllowed() && uiPrefs_.startLook < 0; }

// The interface a person chose (the first start's card, Preferences > Interface): kept, and applied now.
void App::setStartLook(int look) {
    look = std::clamp(look, kStartLookClassic, kStartLookPreview);
    uiPrefs_.startLook = look;
    setPreview2027(look == kStartLookPreview);
    if (quietStart()) { // the first start: nothing else to ask; the hint line teaches the first moves
        if (uiPrefs_.startExperience < 0) setStartExperience(0, false);
        if (look == kStartLookPreview) applyTouchStartState();
    }
    status_ = look == kStartLookPreview ? "Interface: 2027 preview (Preferences > Interface changes it)"
                                        : "Interface: Classic (Preferences > Interface changes it)";
    redrawIn(0.0);
}

// Esc, the close and a long wait keep what is highlighted (the suggested look: the 2027 preview).
void App::answerStartPick() { setStartLook(startPickDefault(phoneSizedWindow())); }

void App::drawStartPick() {
    startPickShown_ = false;
    if (!startPickWanted()) {
        startPickFrames_ = startPickAsked_ = 0;
        return;
    }
    // A long wait answers it, but never under a pen: not while a button or a finger is down or a drag runs. Somebody who has sculpted past
    // the card keeps the interface they are working in; only an untouched start takes the suggested one.
    double fold = kStartPickFoldSeconds;
    if (const char* test = options_.uiTest.empty() ? nullptr : std::getenv("SF_START_PICK_SECONDS")) fold = std::atof(test);
    if (startPickShownAt_ >= 0.0 && ImGui::GetTime() - startPickShownAt_ > fold && drag_ == Drag::None && touch_.fingers() == 0 && !ImGui::IsAnyMouseDown()) {
        if (doc_.undo.undoCount() > 0) setStartLook(uiPrefs_.preview2027 ? kStartLookPreview : kStartLookClassic);
        else answerStartPick();
        return;
    }
    const float s = uiScale_;
    const bool touch = touchLayout();
    const CanvasRect c = wholeCanvasRect();
    // (The how-to hint line steps aside while this card is up, so it sits at the foot of the 3D view itself; a phone on its side has
    // little height there: the pictures shrink below.)
    const CanvasRect view = canvasRect();
    const float hintTop = view.y + view.h - 6.0f * s;
    const float pad = 10.0f * s;
    // The picture gets the height the card has left above the hint (a phone on its side has little).
    const float room = c.w - 32.0f * s - 2.0f * pad;
    const float labelHeight = ui::TouchHit(ImGui::GetFrameHeight());
    const float captionH = ImGui::CalcTextSize(tr("Change it any time in Preferences > Interface."), nullptr, false, 0.8f * room).y;
    const float fixedH = 2.0f * 8.0f * s + ui::TouchHit(ImGui::GetFrameHeight()) + labelHeight + captionH + 3.0f * ImGui::GetStyle().ItemSpacing.y;
    const float availH = (hintTop - 8.0f * s) - (view.y + 6.0f * s);
    StartPickLayout lay = startPickLayout(room, s, availH - fixedH); // (negative: no room for a picture)
    // A picture narrower than its own label (a small phone on its side) goes: two labelled buttons instead, never words over words.
    if (lay.imgH > 0.0f && (c.h < 420.0f * s || lay.imgW < std::max(ImGui::CalcTextSize(tr("2027 preview")).x, ImGui::CalcTextSize(tr("Classic")).x) + 20.0f * s)) {
        lay.imgW = std::max((room - lay.gap) * 0.5f, 60.0f);
        lay.imgH = 0.0f;
    }
    ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, hintTop - 8.0f * s), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
    ImGui::SetNextWindowBgAlpha(1.0f); // (opaque: the Dock's words showed through the card on phones)
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, 8.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, theme::rounding(6.0f * s));
    ImGui::PushStyleColor(ImGuiCol_Border, theme::accent);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
    const bool open = ImGui::Begin("##startpick", nullptr, flags);
    // Its first frame is hidden while it sizes itself. With nothing else moving (after a quiet machine check) an idle app never drew
    // the next one: the card stayed unseen and the first tap answered it. So it asks for its frames, and it takes no press before one
    // of them has been on screen: that one was aimed at the model.
    if (startPickFrames_ == 0 && ImGui::IsAnyMouseDown()) startPickStale_ = true;
    startPickShown_ = startPickFrames_ > 0; // (Esc too: only a card somebody has seen)
    if (open && !ImGui::GetCurrentWindow()->Hidden) {
        if (startPickShownAt_ < 0.0) startPickShownAt_ = ImGui::GetTime();
        startPickFrames_ = std::min(startPickFrames_ + 1, 8);
    }
    if (startPickFrames_ < 4) redrawIn(0.0), ++startPickAsked_;
    if (open) {
        static PickTexture classicTex, previewTex;
        const float close = ui::TouchHit(ImGui::GetFrameHeight());
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("Pick your interface"));
        ImGui::SameLine(std::max(ImGui::GetCursorPosX(), 2.0f * lay.imgW + lay.gap + pad - close));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        const bool closed = ui::GlyphButton("##startpick.close", ICON_LC_X, ImVec2(close, close));
        ImGui::PopStyleColor();
        ui::HelpText("Close", "Esc", "Keep the highlighted interface. Preferences > Interface changes it any time.");
        struct Card {
            const char* label;
            const char* id;
            const char* help;
            int look;
            PickTexture* tex;
            const unsigned char* bytes;
            unsigned long long size;
        };
        const Card cards[2] = {
            {"Classic", "##startpick.classic", "The menu bar and shelves you may know: the palettes along the sides, nothing floating over the model.",
             kStartLookClassic, &classicTex, assets::startPickClassic, assets::startPickClassic_size},
            {"2027", "##startpick.2027", "The new interface: a floating Tool Shelf with the brushes in seven families and a Stroke Dock, over the 3D view.",
             kStartLookPreview, &previewTex, assets::startPick2027, assets::startPick2027_size},
        };
        const float labelH = ui::TouchHit(ImGui::GetFrameHeight());
        int picked = -1;
        const int suggested = startPickDefault(phoneSizedWindow());
        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (int i = 0; i < 2; ++i) {
            const Card& cd = cards[i];
            if (i) ImGui::SameLine(0.0f, lay.gap);
            const bool current = cd.look == suggested;
            const ImVec2 a = ImGui::GetCursorScreenPos();
            const ImVec2 b(a.x + lay.imgW, a.y + lay.imgH + labelH);
            if (ImGui::InvisibleButton(cd.id, ImVec2(lay.imgW, lay.imgH + labelH))) picked = cd.look;
            const bool hovered = ImGui::IsItemHovered();
            if (lay.imgH > 0.0f) {
                if (const unsigned t = pickTexture(*cd.tex, cd.bytes, cd.size))
                    dl->AddImage(ImTextureID(uintptr_t(t)), a, ImVec2(a.x + lay.imgW, a.y + lay.imgH));
                else
                    dl->AddRectFilled(a, ImVec2(a.x + lay.imgW, a.y + lay.imgH), theme::u32(theme::textHover, 0.12f));
            }
            dl->AddRectFilled(ImVec2(a.x, a.y + lay.imgH), b, theme::u32(current ? theme::accent : theme::textHover, current ? 0.30f : 0.10f));
            // (without a picture the tag has no corner to sit on: it follows the name)
            const std::string text = std::string(tr(cd.label)) + (lay.imgH <= 0.0f && cd.look == suggested ? "  \xc2\xb7  " + std::string(tr("Suggested")) : std::string());
            const ImVec2 ts = ImGui::CalcTextSize(text.c_str());
            dl->AddText(ImVec2(a.x + (lay.imgW - ts.x) * 0.5f, a.y + lay.imgH + (labelH - ts.y) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), text.c_str());
            if (lay.imgH > 0.0f && cd.look == suggested) { // the "Suggested" tag: a small solid pill on the picture's top left corner
                const std::string tag = tr("Suggested");
                const ImVec2 tsz = ImGui::CalcTextSize(tag.c_str());
                const float px = 6.0f * s, py = 2.0f * s;
                const ImVec2 t0(a.x + 6.0f * s, a.y + 6.0f * s), t1(t0.x + tsz.x + 2.0f * px, t0.y + tsz.y + 2.0f * py);
                dl->AddRectFilled(t0, t1, theme::u32(theme::accent), theme::rounding(4.0f * s));
                dl->AddText(ImVec2(t0.x + px, t0.y + py), IM_COL32(20, 20, 20, 255), tag.c_str());
                ImGui::LogText("%s", tag.c_str());
            }
            if (hovered && !current) dl->AddRectFilled(a, b, theme::u32(theme::textHover, 0.06f));
            dl->AddRect(a, b, theme::u32(theme::accent, current ? 1.0f : 0.35f), 0.0f, 0, (current ? 2.0f : 1.0f) * s);
            ImGui::LogText("%s", cd.label);
            if (hovered) ImGui::SetTooltip("%s", tr(cd.help));
        }
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 2.0f * lay.imgW + lay.gap);
        ImGui::TextUnformatted(tr("Change it any time in Preferences > Interface."));
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        if (startPickStale_) picked = -1;
        else if (closed) answerStartPick();
        if (picked >= 0) setStartLook(picked);
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
    if (!ImGui::IsAnyMouseDown()) startPickStale_ = false;
}

} // namespace sf
