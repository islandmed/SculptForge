// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Help > Quick tour: short slides for sculptors who already know another app, each with a screenshot of
// SculptForge (docs/guide/images/quick-tour, made by tests/ui/quick_tour.sfui) and a "Show me" that opens the
// panel and flashes it. The same text is the guide chapter quick-tour.md. Offered in the welcome, in the Help menu
// and once when the Classic sculpting keys are picked; the last slide is about memberships and never comes back
// by itself.
#include "app/App.h"
#include "app/StoreBilling.h"
#include "app/Support.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include <IconsLucide.h>
#include <imgui.h>
#include <imgui_internal.h> // (ClosePopupsExceptModals, BringWindowToDisplayFront)

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>

namespace sf {

namespace {

struct TourSlide {
    const char* id;      // what a changes note's "tour:" line names (tools/release/tour_slides.txt, checked by check_tour.py)
    const char* title;
    const char* image;   // a guide image (UserGuide::image)
    const char* text;
    const char* section; // a Tool sub-palette to open and flash, or nullptr
    const char* action;  // the action "Show me" runs (opens the palette, the search, the Library or a Bench); "@Label": the
                         // action with that label in the palette of the same name
};

// Keep in step with docs/guide/quick-tour.md and tools/release/tour_slides.txt (ctest tour_check).
constexpr TourSlide kSlides[] = {
    {"where", "Where things are", "images/quick-tour/01-where.jpg",
     "The menus along the top are sorted by task: Sculpt, Paint, Mesh, View and Render. The right tray holds the Tool "
     "palette: Parts, Geometry, Remesh, Masking, Cut, Bake and more. Benches, the tabs under the menu bar (Ctrl+1 to "
     "Ctrl+5), switch the trays and shelves to a stage of your work, and a right-click opens the Quick Menu. Lost? "
     "Press F3 and type what you are after in your own words. On a tablet or phone a tray opens as a sheet along the "
     "bottom.",
     nullptr, "ui.command_palette"},
    {"remesh", "Voxel and Quad Remesh", "images/quick-tour/02-voxel.jpg",
     "Voxel Remesh is the fast one for blocking out: pull shapes far out or merge pieces, then rebuild one even surface "
     "(Tool > Remesh: set Resolution, click Voxel Remesh). The mask and vertex paint carry over. Quad Remesh rebuilds a "
     "sculpt as clean quads whose edge loops follow the forms, and keeps its UV map: set Target Quads, add levels, then "
     "Project Detail (Tool > Parts) brings the detail back. Draw Quad Remesh Guides to steer the loops.",
     "tool.remesh", "ui.palette.tool"},
    {"dynamic", "Dynamic topology", "images/quick-tour/03-dynamic.jpg",
     "Dynamic topology adds detail where you sculpt. Turn on Dynamic on the top shelf and the brush adds triangles "
     "where it needs them and removes them where it doesn't; Detail sets how small they get, and a painted texture "
     "stays. Pull horns, ears or fingers out of a ball without remeshing. Wire (Shift+F) shows the new triangles.",
     nullptr, "ui.palette.draw"},
    {"levels", "Levels, Parts and Face Groups", "images/quick-tour/05-levels.jpg",
     "Ctrl+D divides and keeps the lower levels: Shift+D steps down, D steps up, and you can sculpt at any level "
     "(Tool > Geometry); Freeze Levels lets you remesh the base and keep the detail. A scene holds several Parts (Tool "
     "> Parts): Alt+click one in the view to work on it, drag its row to reorder. Face Groups split a Part into "
     "coloured regions to hide, isolate or mask, and the Face Group brush paints them onto the model.",
     "tool.geometry", "ui.palette.tool"},
    {"masking", "Masking", "images/quick-tour/06-masking.jpg",
     "Hold Ctrl and paint to mask, Ctrl+Alt to unmask. Tool > Masking inverts, blurs and grows the mask, and builds "
     "one By cavity, By face group or along the border; Polyline Mask takes Ctrl+clicks round a polygon. Press G for "
     "the stroke popup: its Shapes row picks Mask Pen, Lasso, Rectangle or Circle Mask for the next Ctrl stroke. "
     "Auto-masking (Sculpt > Brush) keeps a brush to the surface you want.",
     "tool.masking", "ui.palette.tool"},
    {"cut", "Cut, Clip and Fill Holes", "images/quick-tour/07-cut.jpg",
     "Pick a shape in Tool > Cut and draw it with Ctrl+Shift: a line, lasso, rectangle, circle or polyline goes straight "
     "through the whole Part, and a closed Part stays closed. Cut it away, cut in, add, split along it, or Clip: press "
     "everything outside the shape flat onto its outline. Fill Holes (Tool > Geometry) caps every open boundary.",
     "tool.cut", "ui.palette.tool"},
    {"brushes", "Brushes, alphas and the Library", "images/quick-tour/08-library.jpg",
     "B opens the brush picker; type the first letters of a name to pick one. The Alpha tile picks the stamp shape. "
     "The Library (comma) holds starter meshes, brushes, alphas, Lit Spheres and snapshots. Brush along curve (Tool > "
     "Tube) sculpts with any brush along a curve drawn on the model. A pack (.sfpack) brings brushes, alphas and Lit "
     "Spheres in one file; File > Install Pack shows what is inside before anything is installed.",
     nullptr, "@Library"},
    {"parts", "Build with Parts", "images/quick-tour/10-parts.jpg",
     "Tool > Parts > Append adds primitives (gears, stairs, coils and more). The Boolean row combines Parts live, with "
     "ready-made cutters (Add cutter...) and a Blend slider that rounds the seam. Array repeats a Part as live copies "
     "in a ring, row, grid or spiral. Tool > Tube draws a curve with a profile and bakes it to a mesh, and the Library "
     "has Mannequins to start a figure from.",
     "tool.part", "ui.palette.tool"},
    {"pose", "Pose and reshape", "images/quick-tour/11-pose.jpg",
     "A rigged USD character opens with its skeleton: tick Pose joints under the Parts list, click a joint and turn it "
     "with the gizmo's rings; X symmetry turns the other side too. Mannequins are posable figures with no rig to set "
     "up. Tool > Morph stores a shape and blends back to it with a slider. The Pose Bench puts the gizmo, masks, "
     "Reshape and Morph in one place.",
     nullptr, "ui.bench.pose"},
    {"texturing", "Baking and texturing", "images/quick-tour/09-bake.jpg",
     "Tool > Bake makes normal, displacement, ambient occlusion, cavity and colour maps from your sculpt onto a "
     "low-poly Part with UVs, in the background. P picks the Paint brush for vertex paint, with blend modes like "
     "Multiply and Overlay; New Texture on the top shelf paints into a texture instead (Auto UV runs first), with "
     "paint layers and material channels. Textures go up to 16K where your graphics card carries it, and Apply "
     "Displacement Map (Tool > Reshape) pushes a Part out by a height map read through its UVs.",
     "tool.bake", "ui.palette.tool"},
    {"render", "Render and share", "images/quick-tour/12-render.jpg",
     "Render > Materials > This Part makes a Part glass, water or diamond that bends the scene behind it, and Still "
     "Render builds a clean still with soft environment shadows and depth of field. The Render Bench gathers "
     "materials, lights, the background and HDRIs of your own. Export writes OBJ, FBX, glTF, USD and more, bridges send "
     "a model to Blender, 3ds Max, Maya or Unreal and back, and File > Export Forge Notes writes one page a client "
     "marks up in any browser.",
     nullptr, "ui.bench.render"},
    {"membership", "SculptForge stays free", "images/wn-first-sculpt.jpg",
     "Everything in this tour is free, and stays free. If SculptForge helps your work, a membership keeps it moving: "
     "members get early builds (from SculptForge 2027, each release about two weeks early), vote on what we build next "
     "and ask for the brushes and alphas they want.",
     nullptr, nullptr},
};
// A store build never names the website's membership (Support.h kSiteMembershipShown). One that sells through the store
// (the iPad, Google Play) closes on its free trial instead: the same words the store's own screen says, no price and no way
// to buy from here. A store build without billing ends before that slide.
constexpr int kCommonSlides = int(std::size(kSlides)) - 1; // (all but the membership slide)
bool closesOnTrial() { return !kSiteMembershipShown && storebilling::enabled(); }
int slideCount() { return kCommonSlides + (kSiteMembershipShown || closesOnTrial() ? 1 : 0); }
TourSlide slideAt(int k) {
    k = std::clamp(k, 0, slideCount() - 1);
    if (k == kCommonSlides && closesOnTrial()) {
        TourSlide t{"trial", tr("Your first 7 days are free"), "", nullptr, nullptr, nullptr};
#ifdef __ANDROID__
        t.text = tr("Try everything free for 7 days. After that, continue with a SculptForge membership. Members also get a "
                    "vote on what we build next. You can manage or cancel it any time in your Google Play account settings.");
#else
        t.text = tr("Try everything free for 7 days. After that, continue with a SculptForge membership. Members also get a "
                    "vote on what we build next. You can manage or cancel it any time in your App Store account settings.");
#endif
        return t;
    }
    return kSlides[k];
}

} // namespace

int App::quickTourSlides() { return slideCount(); }

void App::showQuickTour(int slide) {
    quickTourOpen_ = true;
    quickTourAside_ = false;
    quickTourOffer_ = false;
    quickTourSlide_ = std::clamp(slide, 0, slideCount() - 1);
    showWelcome_ = false;
    if (!quickTourDone_) {
        quickTourDone_ = true; // offered once: from now on only the welcome and the Help menu open it
        saveProjectPrefs();
    }
}

void App::offerQuickTour() {
    if (uiConfigDeterministic_ && !quickTourOffersInTests_) return; // (UiTest.cpp: quick_tour_offers)
    if (!quickTourDone_ && !quickTourOpen_) quickTourOffer_ = true;
}

void App::closeQuickTour() {
    quickTourOpen_ = quickTourAside_ = false;
}

void App::quickTourShowMe(int slide) {
    const TourSlide s = slideAt(slide);
    if (!s.action) return;
    quickTourAside_ = true; // out of the way: a small "Back to the tour" bar instead
    if (s.section) {
        auto& open = layout_.openSubpalettes;
        if (uiPrefs_.oneSubpalette) // as a click on its header would: the other Tool sub-palettes close
            open.erase(std::remove_if(open.begin(), open.end(), [](const std::string& o) { return o.rfind("tool.", 0) == 0; }),
                       open.end());
        auto& shown = layout_.toolSections; // a Bench that left the section out (Hide on this Bench) shows it again
        if (!shown.empty() && std::find(shown.begin(), shown.end(), s.section) == shown.end()) shown.push_back(s.section);
        if (std::find(open.begin(), open.end(), s.section) == open.end()) open.push_back(s.section);
        flashSubpalette_ = s.section;
        flashSubpaletteStart_ = ImGui::GetTime();
    }
    const Action* a = actions_.find(s.action);
    if (s.action[0] == '@')
        for (const Action& other : actions_.all())
            if (other.label == s.action + 1 && other.palette == s.action + 1) a = &other;
    if (a && a->run) a->run();
    status_ = std::string("Quick tour: ") + s.title;
}

// The next button on this line, or on the next one when it doesn't fit (a phone held upright).
static void sameLineFit(const char* label) {
    ImGui::SameLine();
    const float w = ImGui::CalcTextSize(label, nullptr, true).x + 2.0f * ImGui::GetStyle().FramePadding.x;
    if (ImGui::GetContentRegionAvail().x < w + 44.0f) ImGui::NewLine();
}

void App::drawQuickTour() {
    const float s = uiScale_;
    const CanvasRect c = wholeCanvasRect();
    if (quickTourOffer_ && !quickTourOpen_ && noteTurn(FirstLoadNote::TourOffer)) {
        // Once, when the Classic sculpting keys are picked: a quiet note along the bottom, no focus taken.
        ui::PushRole(theme::Role::Learn);
        const bool began = beginNote("##quicktour_offer", FirstLoadNote::TourOffer, 460.0f, ImGuiWindowFlags_NoTitleBar, nullptr, 0.94f);
        ui::PopRole();
        if (began) {
            ui::RoleStrip(theme::Role::Learn);
            ImGui::TextWrapped("%s", tr("New to SculptForge? A two-minute tour shows where everything is."));
            if (ImGui::Button(tr("Take the tour##quicktour.offer"), ImVec2(0.0f, ui::TouchHit(0.0f)))) showQuickTour(0);
            sameLineFit(tr("No thanks##quicktour.offer"));
            if (ui::DismissButton(tr("No thanks##quicktour.offer"))) {
                quickTourOffer_ = false;
                quickTourDone_ = true;
                saveProjectPrefs();
            }
        }
        endNote();
    }
    if (!flashSubpalette_.empty() && ImGui::GetTime() - flashSubpaletteStart_ < 1.6) redrawIn(0.03); // the flash fades
    if (!quickTourOpen_) return;
    const int kSlideCount = slideCount(); // (at run time: a store build's last slide depends on its billing)
    const int i = std::clamp(quickTourSlide_, 0, kSlideCount - 1);
    const TourSlide slide = slideAt(i);
    const bool last = i == kSlideCount - 1;
    // On a finger screen the 3D view can be a narrow column between the shelves (an upright phone): the slide uses the screen
    // inside its safe area instead (the waiting bar below is first-load-popups' App::beginNote).
    const CanvasRect sc = touchLayout() ? safeRect() : c;
    if (quickTourAside_) {
        // "Show me" opened a panel: the tour waits as a small bar along the bottom of the view.
        ui::PushRole(theme::Role::Learn);
        const bool began = beginNote("##quicktour_aside", FirstLoadNote::TourOffer, 460.0f, ImGuiWindowFlags_NoTitleBar, nullptr, 0.94f);
        ui::PopRole();
        if (began) {
            // Always above what Show me opened: a palette that appears after the bar (the bar's Next, then Show me on the next
            // slide) took the front and hid the way back to the tour.
            ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
            ui::RoleStrip(theme::Role::Learn);
            ImGui::TextWrapped(tr("Quick tour %d / %d: %s"), i + 1, kSlideCount, slide.title);
            const ImVec2 btn(0.0f, ui::TouchHit(0.0f));
            // Show me can leave the palette's dropdown open (a phone: no tray to show it in); ImGui lets no other window's button
            // take a press while a popup is open and closes the popup instead, so the first tap on these buttons would only close
            // the palette. Taking the press by the button's rectangle makes that one tap do both.
            const bool popupOpen = !dropdown_.empty();
            auto tapped = [&](bool clicked) {
                const bool pressedBlocked = !clicked && popupOpen && ImGui::IsMouseClicked(0) &&
                                            ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
                if ((clicked || pressedBlocked) && popupOpen) {
                    dropdown_.clear();
                    ImGui::ClosePopupsExceptModals();
                }
                return clicked || pressedBlocked;
            };
            if (tapped(ImGui::Button(tr("Back to the tour##quicktour"), btn))) {
                quickTourAside_ = false;
                if (shell_.narrow) setTrayOpen(true, false); // (an upright phone: the palette covers the screen)
            }
            sameLineFit(tr("Next##quicktour.aside"));
            if (tapped(ImGui::Button(tr("Next##quicktour.aside"), btn))) {
                quickTourSlide_ = std::min(i + 1, kSlideCount - 1);
                quickTourAside_ = false;
                if (shell_.narrow) setTrayOpen(true, false); // (as Back to the tour: no palette left open behind the slide)
            }
            sameLineFit(tr("Close##quicktour.aside"));
            if (tapped(ui::DismissButton(tr("Close##quicktour.aside")))) closeQuickTour();
        }
        endNote();
        return;
    }
    const float w = std::min(680.0f * s, sc.w - std::min(32.0f * s, sc.w * 0.08f)); // (a phone keeps 92 % of its width)
    // The top stays put and every slide is as tall (a fixed picture band and text box), so Next doesn't move.
    ImGui::SetNextWindowPos(ImVec2(sc.x + sc.w * 0.5f, sc.y + std::max(16.0f * s, sc.h * 0.08f)), ImGuiCond_Appearing,
                            ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f), ImGuiCond_Always);
    bool open = true;
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoResize;
    ui::PushRole(theme::Role::Learn);
    const bool began = ImGui::Begin(tr("New to SculptForge? A quick tour##quicktour"), &open, flags);
    ui::PopRole();
    if (began) {
        ui::RoleStrip(theme::Role::Learn);
        ui::TitleCloseHit(&open);
        // The picture: a screenshot of the part of SculptForge the slide is about, in a band of one height.
        const float iw = ImGui::GetContentRegionAvail().x;
        // The longest slide's text at this width: every slide is as tall, so Next doesn't move, and a short screen (a phone
        // held sideways) gives the picture only what is left of the height.
        const float line = ImGui::GetTextLineHeightWithSpacing();
        float box = 0.0f;
        for (int k = 0; k < kSlideCount; ++k)
            box = std::max(box, ImGui::CalcTextSize(slideAt(k).text, nullptr, false, iw).y +
                                    (k == kSlideCount - 1 && kSiteMembershipShown ? line : 0.0f));
        // What is left of the height after the buttons and titles: the picture takes what it can, and on a very short
        // screen the text scrolls in its own box instead of pushing Show me and Next off the bottom.
        // (the height around them is measured from the frame before: a wrapped title or an extra button row takes more)
        static float chrome = 0.0f;
        const float avail = sc.h * 0.96f - std::max(16.0f * s, sc.h * 0.08f) - (chrome > 0.0f ? chrome : 9.0f * line);
        float band = std::floor(std::max(std::min({iw * 0.577f, 360.0f * s, avail - box}), 0.0f));
        if (band < 48.0f * s) band = 0.0f;
        const float textH = std::max(std::min(box, avail - band), 3.0f * line);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImVec2 size;
        if (const ImTextureID tex = guide_.image(slide.image, &size); tex && size.x > 0.0f && size.y > 0.0f) {
            const float k = std::min(iw / size.x, band / size.y);
            const ImVec2 shown(std::floor(size.x * k), std::floor(size.y * k));
            const ImVec2 a(std::floor(at.x + (iw - shown.x) * 0.5f), std::floor(at.y + (band - shown.y) * 0.5f));
            ImGui::GetWindowDrawList()->AddImageRounded(tex, a, ImVec2(a.x + shown.x, a.y + shown.y), ImVec2(0, 0), ImVec2(1, 1),
                                                        IM_COL32_WHITE, theme::rounding(4.0f * s));
        }
        ImGui::Dummy(ImVec2(iw, band));
        ImGui::Spacing();
        ImGui::TextDisabled("%d / %d", i + 1, kSlideCount);
        ImGui::SameLine();
        if (fontBold_) ImGui::PushFont(fontBold_);
        ImGui::TextWrapped("%s", slide.title);
        if (fontBold_) ImGui::PopFont();
        ImGui::Spacing();
        ImGui::BeginChild("##quicktour.text", ImVec2(0.0f, textH), false, ImGuiWindowFlags_NoNav);
        ImGui::TextWrapped("%s", slide.text);
        if (last && kSiteMembershipShown) { // (the membership slide)
            ImGui::Spacing();
            ImGui::TextDisabled("%s", kSupportUrl + 8); // "sculptforge.app/support.html"
        }
        ImGui::EndChild();
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        const ImVec4 accent = ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive);
        const ImGuiStyle& st = ImGui::GetStyle();
        // The next button goes beside the last item when it fits the window (w: its width), else on a new row.
        auto beside = [&](float w) {
            return ImGui::GetItemRectMax().x + st.ItemSpacing.x + w <= ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
        };
        if (last && kSiteMembershipShown) {
            ImGui::PushStyleColor(ImGuiCol_Button, accent);
            const char* see = tr(ICON_LC_HEART "  See memberships##quicktour");
            if (ImGui::Button(see, ImVec2(std::min(ImGui::CalcTextSize(see, nullptr, true).x + 2.0f * st.FramePadding.x,
                                                   ImGui::GetContentRegionAvail().x), 0.0f)))
                openSupportPage("quick-tour");
            ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Opens sculptforge.app/support.html in your browser."));
            if (beside(ImGui::CalcTextSize("Maybe later").x + 2.0f * st.FramePadding.x + 24.0f * s)) ImGui::SameLine();
            if (ui::DismissButton(tr("Maybe later##quicktour"))) closeQuickTour(); // and it never comes back by itself
        } else if (slide.action) {
            ImGui::PushStyleColor(ImGuiCol_Button, accent);
            if (ImGui::Button(tr(ICON_LC_EYE "  Show me##quicktour"))) quickTourShowMe(i);
            ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Opens it in SculptForge; the tour waits at the bottom."));
        }
        // Back and Next at the right.
        const char* next = last ? "Done##quicktour" : "Next##quicktour";
        const float bw = ImGui::CalcTextSize("Back").x + ImGui::CalcTextSize(last ? "Done" : "Next").x + 4.0f * st.FramePadding.x +
                         st.ItemSpacing.x;
        const float contentRight = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
        if (ImGui::GetItemRectMax().x + st.ItemSpacing.x + bw > contentRight) // (a narrow screen: Back and Next take their own row)
            ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowContentRegionMax().x - bw));
        else
            ImGui::SameLine(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowContentRegionMax().x - bw));
        ImGui::BeginDisabled(i == 0);
        if (ImGui::Button(tr("Back##quicktour"))) quickTourSlide_ = i - 1;
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button(next)) {
            if (last) closeQuickTour();
            else quickTourSlide_ = i + 1;
        }
        chrome = ImGui::GetCursorPosY() + st.WindowPadding.y - band - textH; // what the picture and the text box don't take
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, false) && ImGui::IsWindowFocused() && !last) quickTourSlide_ = i + 1;
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) && ImGui::IsWindowFocused() && i > 0) quickTourSlide_ = i - 1;
    }
    ImGui::End();
    if (!open) closeQuickTour();
}

} // namespace sf
