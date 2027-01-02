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
#include <cstdio>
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
     "Press F3 and type what you are after in your own words. Every shelf, tray and the Library has a thin line on its "
     "edge toward the model: click it to open or close the panel, drag it to resize. On a tablet or phone a tray opens "
     "as a sheet along the bottom.",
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
     "B opens the brush picker; type the first letters of a name to pick one. Its Insert group (or typing \"kitbash\") "
     "drops shapes and kitbash sets on the model: drag on the surface. The Alpha tile picks the stamp shape. "
     "The Library (comma) holds starter meshes, brushes, alphas, Lit Spheres and snapshots. Brush along curve (Tool > "
     "Tube) sculpts with any brush along a curve drawn on the model. A pack (.sfpack) brings brushes, alphas and Lit "
     "Spheres in one file; File > Install Pack shows what is inside before anything is installed.",
     nullptr, "file.new_starter"}, // (the Library on the starter meshes: its first tab is empty for a new user)
    {"parts", "Build with Parts", "images/quick-tour/10-parts.jpg",
     "Tool > Parts > Append adds primitives (gears, stairs, coils and more). The Boolean row combines Parts live, with "
     "ready-made cutters (Add cutter...) and a Blend slider that rounds the seam. Insert on the model drags a shape or a "
     "piece of a kitbash set (eyes, ears, bones, bolts) onto the surface, mirrored by Symmetry. Array repeats a Part as live copies "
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
     "materials, lights, the background and HDRIs of your own. File > Render with... makes a hero still or a turntable "
     "with Eevee when Blender is installed. Export writes OBJ, FBX, glTF, USD and more, bridges send "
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
// (the iPad, Google Play) closes on a stop of its own with no price and no way to buy from here: the free trial when the
// store's snapshot carries one (a trial is once per person and the store decides who gets it, so never assumed), else a
// plain membership stop. A store build without billing ends before that slide.
constexpr int kCommonSlides = int(std::size(kSlides)) - 1; // (all but the membership slide)
bool storeCloses() { return !kSiteMembershipShown && storebilling::enabled(); }
int slideCount() { return kCommonSlides + (kSiteMembershipShown || storeCloses() ? 1 : 0); }
std::string formatted(const char* format, int days, const char* store) {
    char out[768];
    std::snprintf(out, sizeof out, format, days, store);
    return out;
}
// Slide k. A store build's last stop is made here: `trialDays` is the offer the store reports (0: none for this person), and
// the two strings hold its text for as long as the caller uses the slide.
TourSlide slideAt(int k, int trialDays, std::string& title, std::string& text) {
    k = std::clamp(k, 0, slideCount() - 1);
    if (k != kCommonSlides || !storeCloses()) return kSlides[k];
    // SCULPTFORGE_STORE_OWN: `trialDays` is what is left of the app's free trial (0: owned or included).
    if (storebilling::ownOffered()) {
        if (trialDays > 0) {
            char out[768];
            title = tr("Your free trial");
            std::snprintf(out, sizeof out,
                          tr("Free trial, days left: %d. To keep SculptForge after it, own it with one payment: "
                             "Help > Purchase and restore."),
                          trialDays);
            text = out;
        } else {
            title = tr("Your SculptForge");
            text = tr("Your purchase, and Restore purchases for another device, are in Help > Purchase and restore.");
        }
        return {"trial", title.c_str(), "", text.c_str(), nullptr, nullptr};
    }
#ifdef __ANDROID__
    const char* store = "Google Play";
#else
    const char* store = "App Store";
#endif
    if (trialDays > 0) {
        title = formatted(tr("Your first %d days are free"), trialDays, store);
        text = formatted(tr("Try everything free for %d days. After that, continue with a SculptForge membership. Members "
                            "also get a vote on what we build next. You can manage or cancel it any time in your %s account "
                            "settings."),
                         trialDays, store);
    } else {
        title = tr("SculptForge membership");
        char out[768];
        std::snprintf(out, sizeof out,
                      tr("Continue with a SculptForge membership through %s. Members also get a vote on what we build next. "
                         "You can manage or cancel it any time in your account settings there."),
                      store);
        text = out;
    }
    return {"trial", title.c_str(), "", text.c_str(), nullptr, nullptr};
}

// ---- Look (owner 12-08, designer pass): one accent, a ring on the panel the slide is about, dots, a short fade. ----
// The accent is the pop-up role of the tour (teal Learn; Role::New would make it the SculptForge orange): one line.
constexpr theme::Role kTourRole = theme::Role::Learn;
constexpr double kFadeSeconds = 0.16; // calm motion: a cross-fade of picture, ring and text; instant with Reduce motion

// The part of each picture the slide explains, in pixels of the 1100 x 634 shot (the ring and the dimming outside it).
// Look data only: a slide's words and picture belong to the content (tools/guide/make_images.py QUICK_TOUR).
struct TourRing {
    const char* image; // the slide's picture
    float x, y, w, h;
};
constexpr float kShotW = 1100.0f, kShotH = 634.0f;
constexpr TourRing kRings[] = {
    {"images/quick-tour/01-where.jpg", 334, 86, 572, 234},   // the search box
    {"images/quick-tour/02-voxel.jpg", 806, 456, 288, 72},   // Voxel Remesh and Resolution
    {"images/quick-tour/03-dynamic.jpg", 180, 252, 330, 140}, // Dynamic topology and Detail
    {"images/quick-tour/05-levels.jpg", 806, 28, 288, 180},  // the Levels block
    {"images/quick-tour/06-masking.jpg", 808, 58, 284, 128}, // the Shapes row
    {"images/quick-tour/07-cut.jpg", 804, 148, 288, 148},    // the Cut shapes
    {"images/quick-tour/08-library.jpg", 10, 40, 1044, 182}, // the Library's row of starter meshes
    {"images/quick-tour/09-bake.jpg", 806, 334, 288, 292},   // the Bake panel
    {"images/quick-tour/10-parts.jpg", 806, 296, 288, 150},  // Boolean, Cutter and Array
    {"images/quick-tour/11-pose.jpg", 676, 196, 176, 436},   // the skeleton
    {"images/quick-tour/12-render.jpg", 856, 436, 244, 190}, // Shading, This Part and Glass
};

const TourRing* ringFor(const char* image) {
    for (const TourRing& r : kRings)
        if (std::string(r.image) == image) return &r;
    return nullptr;
}

ImVec4 withAlpha(ImVec4 c, float a) {
    c.w *= a;
    return c;
}

// The slide changed: when (ImGui time), for the fade.
int g_fadeSlide = -1;
double g_fadeStart = 0.0;

// A dot per slide: done ones soft, the current one a longer pill, the rest faint. Centered in `w` at the cursor.
void drawDots(int current, int count, float w, float s, const ImVec4& accent) {
    const float d = 6.0f * s, gap = 6.0f * s, longW = 20.0f * s;
    const float total = d * (count - 1) + longW + gap * (count - 1);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 at = ImGui::GetCursorScreenPos();
    float x = std::floor(at.x + std::max(0.0f, (w - total) * 0.5f));
    const float y = at.y + ImGui::GetFrameHeight() * 0.5f;
    for (int k = 0; k < count; ++k) {
        const float dw = k == current ? longW : d;
        const ImVec4 col = k == current ? accent : k < current ? withAlpha(accent, 0.4f) : ImVec4(1, 1, 1, 0.18f);
        dl->AddRectFilled(ImVec2(x, y - d * 0.5f), ImVec2(x + dw, y + d * 0.5f), ImGui::GetColorU32(col), d);
        x += dw + gap;
    }
    ImGui::Dummy(ImVec2(w, ImGui::GetFrameHeight()));
}

// The ring on the picture: `a`..`b` is where the picture is drawn, (x0, y0) the shot pixel at its top left and `k` screen
// pixels per shot pixel (the picture is zoomed in on the ring). `fade` 0..1 is the cross-fade.
void drawRing(ImDrawList* dl, const TourRing& r, ImVec2 a, ImVec2 b, float x0, float y0, float k, float s, const ImVec4& ink,
              float fade, float rounding) {
    const float pad = 4.0f * s;
    const ImVec2 r0(std::floor(a.x + (r.x - x0) * k - pad), std::floor(a.y + (r.y - y0) * k - pad));
    const ImVec2 r1(std::floor(a.x + (r.x + r.w - x0) * k + pad), std::floor(a.y + (r.y + r.h - y0) * k + pad));
    const ImVec2 c0(std::clamp(r0.x, a.x, b.x), std::clamp(r0.y, a.y, b.y)), c1(std::clamp(r1.x, a.x, b.x), std::clamp(r1.y, a.y, b.y));
    const ImU32 dim = IM_COL32(7, 10, 10, int(82.0f * fade)); // only outside the ring, 32 %
    dl->AddRectFilled(a, ImVec2(b.x, c0.y), dim, rounding, ImDrawFlags_RoundCornersTop);
    dl->AddRectFilled(ImVec2(a.x, c1.y), b, dim, rounding, ImDrawFlags_RoundCornersBottom);
    dl->AddRectFilled(ImVec2(a.x, c0.y), ImVec2(c0.x, c1.y), dim);
    dl->AddRectFilled(ImVec2(c1.x, c0.y), ImVec2(b.x, c1.y), dim);
    const float rr = 6.0f * s;
    dl->PushClipRect(a, b, true);
    for (int j = 3; j >= 1; --j) // a soft glow: three wider, fainter outlines
        dl->AddRect(ImVec2(r0.x - j * 2.0f * s, r0.y - j * 2.0f * s), ImVec2(r1.x + j * 2.0f * s, r1.y + j * 2.0f * s),
                    ImGui::GetColorU32(withAlpha(ink, 0.10f * fade)), rr + j * 2.0f * s, 0, 2.0f * s);
    dl->AddRect(r0, r1, ImGui::GetColorU32(withAlpha(ink, fade)), rr, 0, std::max(2.0f, 2.0f * s));
    dl->PopClipRect();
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
    std::string t1, t2;
    const TourSlide s = slideAt(slide, 0, t1, t2);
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
            ImGui::TextDisabled("%s", tr("Lost? Right-click and search.")); // (Search help, HelpSearch.h)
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
    int trialDays = std::max(store::trialDays(storeSnap_.trialMonthly), store::trialDays(storeSnap_.trialYearly));
    if (storebilling::ownOffered()) // (the app's own trial, not the membership's)
        trialDays = storeAppIncluded() ? 0 : store::trialDaysLeft(storeCache_, storeSnap_, memberClock());
    std::string trialTitle, trialText;
    const TourSlide slide = slideAt(i, trialDays, trialTitle, trialText);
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
    // A phone (the window takes the screen's width, see `sc`): buttons a finger tall, one full-width row.
    const bool narrow = sc.w < 560.0f * s;
    const bool compact = narrow && sc.h < 560.0f * s; // a phone at a big UI scale: little room, so smaller titles and no spare rows
    const float w = narrow ? sc.w - 16.0f * s : std::min(760.0f * s, sc.w - 32.0f * s);
    // The top stays put and every slide is as tall (a fixed picture band and text box), so Next doesn't move.
    ImGui::SetNextWindowPos(ImVec2(sc.x + sc.w * 0.5f, sc.y + (compact ? 6.0f * s : std::max(16.0f * s, sc.h * 0.08f))), narrow ? ImGuiCond_Always : ImGuiCond_Appearing,
                            ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f), ImGuiCond_Always);
    bool open = true;
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoResize;
    const float pad = (narrow ? 12.0f : 16.0f) * s;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, theme::rounding(12.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, 10.0f * s));
    ui::PushRole(kTourRole);
    const bool began = ImGui::Begin(tr("New to SculptForge? A quick tour##quicktour"), &open, flags);
    ui::PopRole();
    ImGui::PopStyleVar(2);
    if (began) {
        ui::RoleStrip(kTourRole);
        ui::TitleCloseHit(&open);
        // One accent: the tour's role colour (the Plain pop-up look keeps the app's own).
        const ImVec4 accent = theme::rolePopups ? theme::edge(kTourRole) : ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive);
        const ImVec4 ink = theme::rolePopups ? theme::ink(kTourRole) : accent;
        // The fade: a new slide eases in over 160 ms (no frames at rest; instant with Reduce motion).
        if (g_fadeSlide != i) {
            if (g_fadeSlide >= 0) g_fadeStart = ImGui::GetTime();
            g_fadeSlide = i;
        }
        float fade = 1.0f;
        if (!ui::ReduceMotion() && !uiConfigDeterministic_ && ImGui::GetTime() - g_fadeStart < kFadeSeconds) { // (UI tests shoot the settled slide)
            fade = float((ImGui::GetTime() - g_fadeStart) / kFadeSeconds);
            redrawIn(0.016);
        }
        // The picture: a screenshot of the part of SculptForge the slide is about, in a band of one height.
        const float iw = ImGui::GetContentRegionAvail().x;
        // The longest slide's text at this width: every slide is as tall, so Next doesn't move, and a short screen (a phone
        // held sideways) gives the picture only what is left of the height.
        const float line = ImGui::GetTextLineHeightWithSpacing();
        float box = 0.0f;
        std::string boxTitle, boxText;
        for (int k = 0; k < kSlideCount; ++k)
            box = std::max(box, ImGui::CalcTextSize(slideAt(k, trialDays, boxTitle, boxText).text, nullptr, false, iw).y +
                                    (k == kSlideCount - 1 && kSiteMembershipShown ? line : 0.0f));
        // What is left of the height after the buttons and titles: the picture takes what it can, and on a very short
        // screen the text scrolls in its own box instead of pushing Show me and Next off the bottom.
        // (the height around them is measured from the frame before: a wrapped title or an extra button row takes more)
        static float chrome = 0.0f;
        const float avail = sc.h * 0.96f - (compact ? 6.0f * s : std::max(16.0f * s, sc.h * 0.08f)) - (chrome > 0.0f ? chrome : (narrow ? 16.0f : 11.0f) * line);
        const float bandWant = std::min(iw * 0.577f, 400.0f * s);
        // (a phone: the picture keeps at least 70 % of its height and the text scrolls, instead of a strip over a wall of words)
        float band = std::floor(std::max(std::min(bandWant, std::max(avail - box, narrow ? bandWant * 0.7f : 0.0f)), 0.0f));
        band = std::min(band, std::max(avail - 3.0f * line, 0.0f));
        if (band < 48.0f * s) band = 0.0f;
        const float textH = std::max(std::min(box, avail - band), (compact ? 2.0f : 3.0f) * line);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImVec2 size;
        if (const ImTextureID tex = guide_.image(slide.image, &size); tex && size.x > 0.0f && size.y > 0.0f) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float round = theme::rounding(8.0f * s);
            // A tight crop: zoomed in on the ring (the panel the slide explains) as far as the picture's sharpness allows, the
            // ring fully inside; without a ring, the whole picture filling the band.
            const TourRing* ring = ringFor(slide.image);
            const float cover = std::max(iw / size.x, band / size.y);
            float k = cover;
            if (ring) k = std::max(cover, std::min({1.15f * s, iw / (ring->w * 1.25f), band / (ring->h * 1.25f)}));
            const float vw = std::min(iw / k, size.x), vh = std::min(band / k, size.y); // the part of the shot shown
            const float cx = ring ? (ring->x + ring->w * 0.5f) * size.x / kShotW : size.x * 0.5f;
            const float cy = ring ? (ring->y + ring->h * 0.5f) * size.y / kShotH : size.y * 0.5f;
            const float x0 = std::clamp(cx - vw * 0.5f, 0.0f, size.x - vw), y0 = std::clamp(cy - vh * 0.5f, 0.0f, size.y - vh);
            const ImVec2 a(std::floor(at.x), std::floor(at.y)), b(a.x + std::floor(vw * k), a.y + std::floor(vh * k));
            dl->AddImageRounded(tex, a, b, ImVec2(x0 / size.x, y0 / size.y), ImVec2((x0 + vw) / size.x, (y0 + vh) / size.y),
                                ImGui::GetColorU32(ImVec4(1, 1, 1, 0.55f + 0.45f * fade)), round);
            if (ring) drawRing(dl, *ring, a, b, x0 * kShotW / size.x, y0 * kShotH / size.y, k * size.x / kShotW, s, ink, fade, round);
        } else if (band > 0.0f) {
            // No picture for this stop (the closing one): a calm teal panel with a heart, the same height as the others.
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 a(std::floor(at.x), std::floor(at.y)), b(a.x + iw, a.y + band);
            const float round = theme::rounding(8.0f * s);
            dl->AddRectFilled(a, b, ImGui::GetColorU32(withAlpha(accent, 0.10f)), round);
            const ImVec2 mid((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
            for (int g = 3; g >= 1; --g) dl->AddCircleFilled(mid, band * (0.10f + 0.07f * g), ImGui::GetColorU32(withAlpha(accent, 0.05f)), 48);
            const char* heart = ICON_LC_HEART;
            const float fs = std::min(band * 0.34f, 72.0f * s);
            const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fs, FLT_MAX, 0.0f, heart);
            dl->AddText(ImGui::GetFont(), fs, ImVec2(mid.x - ts.x * 0.5f, mid.y - ts.y * 0.5f), ImGui::GetColorU32(withAlpha(ink, 0.55f + 0.45f * fade)), heart);
            dl->AddRect(a, b, ImGui::GetColorU32(withAlpha(accent, 0.45f)), round, 0, std::max(1.0f, s));
        }
        ImGui::Dummy(ImVec2(iw, band));
        ImGui::Dummy(ImVec2(0.0f, 4.0f * s));
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.35f + 0.65f * fade); // the words fade in with the picture
        ImGui::PushStyleColor(ImGuiCol_Text, ink);
        if (fontSmall_) ImGui::PushFont(fontSmall_);
        ImGui::Text("%d / %d", i + 1, kSlideCount);
        if (fontSmall_) ImGui::PopFont();
        ImGui::PopStyleColor();
        if (fontBold_) ImGui::PushFont(fontBold_);
        ImGui::SetWindowFontScale(compact ? 1.1f : narrow ? 1.4f : 1.7f);
        // The longest title sets the room (a phone wraps the long ones), so Next stays where it is on every slide.
        float titleH = 0.0f;
        for (int k = 0; k < kSlideCount && !compact; ++k)
            titleH = std::max(titleH, ImGui::CalcTextSize(slideAt(k, trialDays, boxTitle, boxText).title, nullptr, false, iw).y);
        const float titleTop = ImGui::GetCursorPosY();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(slide.title);
        ImGui::PopTextWrapPos();
        if (ImGui::GetCursorPosY() < titleTop + titleH) ImGui::Dummy(ImVec2(0.0f, titleTop + titleH - ImGui::GetCursorPosY()));
        ImGui::SetWindowFontScale(1.0f);
        if (fontBold_) ImGui::PopFont();
        ImGui::Dummy(ImVec2(0.0f, 2.0f * s));
        ImGui::PushStyleColor(ImGuiCol_Text, withAlpha(ImGui::GetStyleColorVec4(ImGuiCol_Text), 0.86f)); // softer than the titles
        ImGui::BeginChild("##quicktour.text", ImVec2(0.0f, textH), false, ImGuiWindowFlags_NoNav);
        ImGui::TextWrapped("%s", slide.text);
        if (last && kSiteMembershipShown) { // (the membership slide)
            ImGui::Spacing();
            ImGui::TextDisabled("%s", kSupportUrl + 8); // "sculptforge.app/support.html"
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        ImGui::Dummy(ImVec2(0.0f, 4.0f * s));
        // The footer: pills. Show me is the one filled button (dark ink on the accent), Back is quiet, Next outlined.
        const ImGuiStyle& st = ImGui::GetStyle();
        const float btnH = narrow ? (compact ? ui::kMinTouchTarget : std::max(ui::kMinTouchTarget, 30.0f * s)) : ui::TouchHit(0.0f) > 0.0f ? ui::TouchHit(0.0f) : 0.0f;
        const float padY = std::max(st.FramePadding.y + 2.0f * s, (btnH - ImGui::GetFontSize()) * 0.5f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 99.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(compact ? 4.0f * s : std::max(st.FramePadding.x, 14.0f * s), padY));
        auto pill = [&](const char* label, bool primary, bool ghost, float width) {
            int colors = 0;
            if (primary) {
                const ImVec4 hov(std::min(accent.x + 0.08f, 1.0f), std::min(accent.y + 0.08f, 1.0f), std::min(accent.z + 0.08f, 1.0f), 1.0f);
                ImGui::PushStyleColor(ImGuiCol_Button, accent);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hov);
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, hov);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.03f, 0.10f, 0.09f, 1.0f));
                colors = 4;
            } else if (ghost) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
                colors = 1;
            }
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, primary || ghost ? 0.0f : std::max(1.0f, s));
            ImGui::PushStyleColor(ImGuiCol_Border, withAlpha(ink, 0.55f));
            const bool hit = ImGui::Button(label, ImVec2(width, 0.0f));
            ImGui::PopStyleColor(colors + 1);
            ImGui::PopStyleVar();
            return hit;
        };
        const bool membership = last && kSiteMembershipShown;
        const bool showMe = !membership && slide.action;
        const char* nextLabel = last ? "Done##quicktour" : "Next##quicktour";
        if (narrow) {
            // A phone: the dots, then a full-width row for the main button, then Back and Next side by side.
            if (!compact) drawDots(i, kSlideCount, iw, s, ink); // (the "n / N" above says it, when the room is short)
            if (membership) {
                if (pill(tr(ICON_LC_HEART "  See memberships##quicktour"), true, false, iw)) openSupportPage("quick-tour");
            } else if (showMe) {
                if (pill(tr(ICON_LC_EYE "  Show me##quicktour"), true, false, iw)) quickTourShowMe(i);
            }
            const float half = std::floor((iw - st.ItemSpacing.x) * 0.5f);
            ImGui::BeginDisabled(i == 0);
            if (pill(tr("Back##quicktour"), false, false, half)) quickTourSlide_ = i - 1;
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (pill(nextLabel, false, false, half)) {
                if (last) closeQuickTour();
                else quickTourSlide_ = i + 1;
            }
            if (membership && pill(tr("Maybe later##quicktour"), false, true, iw)) closeQuickTour(); // and it never comes back by itself
        } else {
            if (membership && kSiteMembershipShown) { // (never in a store build: tests/store_build/check_site_membership.py)
                if (pill(tr(ICON_LC_HEART "  See memberships##quicktour"), true, false, 0.0f)) openSupportPage("quick-tour");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Opens sculptforge.app/support.html in your browser."));
                ImGui::SameLine();
                if (pill(tr("Maybe later##quicktour"), false, true, 0.0f)) closeQuickTour(); // and it never comes back by itself
            } else if (showMe) {
                if (pill(tr(ICON_LC_EYE "  Show me##quicktour"), true, false, 0.0f)) quickTourShowMe(i);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Opens it in SculptForge; the tour waits at the bottom."));
            }
            // The dots in the middle (when they fit), Back and Next at the right.
            const float navW = ImGui::CalcTextSize("Back").x + ImGui::CalcTextSize(last ? "Done" : "Next").x + 4.0f * st.FramePadding.x +
                               2.0f * st.ItemSpacing.x + 4.0f * s;
            const float right = ImGui::GetWindowContentRegionMax().x;
            if (membership || showMe) ImGui::SameLine();
            const float x0 = ImGui::GetCursorPosX(), x1 = right - navW - st.ItemSpacing.x;
            if (x1 - x0 >= (13.0f * 6.0f + 20.0f + 6.0f) * s + 2.0f * st.ItemSpacing.x) {
                drawDots(i, kSlideCount, x1 - x0, s, ink);
                ImGui::SameLine();
            }
            ImGui::SameLine(std::max(ImGui::GetCursorPosX(), right - navW));
            ImGui::BeginDisabled(i == 0);
            if (pill(tr("Back##quicktour"), false, true, 0.0f)) quickTourSlide_ = i - 1;
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (pill(nextLabel, false, false, 0.0f)) {
                if (last) closeQuickTour();
                else quickTourSlide_ = i + 1;
            }
        }
        ImGui::PopStyleVar(2);
        chrome = ImGui::GetCursorPosY() + 10.0f * s - band - textH; // what the picture and the text box don't take
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, false) && ImGui::IsWindowFocused() && !last) quickTourSlide_ = i + 1;
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) && ImGui::IsWindowFocused() && i > 0) quickTourSlide_ = i - 1;
    }
    ImGui::End();
    if (!open) closeQuickTour();
}

} // namespace sf
