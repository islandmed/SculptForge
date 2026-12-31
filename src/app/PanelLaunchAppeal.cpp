// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The launch appeal (Support.h kLaunchAppeal): a large panel at every start for anyone who isn't a member, after the
// first-run boxes and on a calm frame. Its rules, links and words are in Support.h (unit tested); its look is AppealLayout
// (LaunchAppeal.h: the split layout, the picture left and the words right) and the one draw function here. One click closes it (the x, Maybe later or Esc), at once; every button
// only opens one of Support.h's fixed links in the browser, except "I'm already a member" (the member builds' sign-in) and
// Copy share link (the clipboard, on the click only). Nothing is counted or sent.
#include "app/App.h"
#include "app/BrandMark.h"
#include "app/CardPaint.h"
#include "app/HwProfileUi.h"
#include "app/LaunchAppeal.h"
#include "app/Support.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "core/Image.h"
#include "render/GL.h"

#include <IconsLucide.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

namespace sf {
namespace assets {
extern const unsigned char splashWordmark[];
extern const unsigned long long splashWordmark_size;
extern const unsigned char appealHero[];
extern const unsigned long long appealHero_size;
extern const unsigned char appealHeroCyclops[];
extern const unsigned long long appealHeroCyclops_size;
} // namespace assets

using namespace card;

bool App::launchAppealOn() const { return kLaunchAppeal && !launchAppealOff_; }

LaunchAppealGate App::launchAppealGate() const {
    LaunchAppealGate g;
    g.blocked = pleaBlocked();
    g.shownThisLaunch = launchAppealShown_;
    g.crashRecent = launchAppealCrashRecent_;
    g.repairUpdate = repairUpdateStart_;
    g.memberClaimed = launchAppealClaimed(supportCardPrefs_.appealHiddenUntil, memberClock());
    if (launchAppealTestMode_) return g; // (UI tests: as a start on a screen)
    g.testMode = supportCardTestMode();
    const char* driver = SDL_GetCurrentVideoDriver();
    g.noScreen = driver && (std::strcmp(driver, "offscreen") == 0 || std::strcmp(driver, "dummy") == 0);
    return g;
}

void App::queueLaunchAppeal() {
    if (!launchAppealOn() || launchAppealQueued_ || launchAppealOpen_ || !launchAppealDue(launchAppealGate())) return;
    launchAppealQueued_ = true;
    launchAppealVariant_ = launchAppealVariant(supportCardPrefs_.starts); // (counted on this computer, never sent)
    redrawIn(0.0);
}

// The queued appeal opens once the first-run boxes are away and nothing is running: never over a stroke, a job, a dialog or
// a pop-up. A stroke before it opened ends it for this launch (it is a startup ask, never an interruption).
void App::tickLaunchAppeal() {
    if (!launchAppealQueued_) return;
    if (pleaBlocked() || launchAppealShown_ || !launchAppealOn() || doc_.sculptor.strokeActive()) {
        launchAppealQueued_ = false;
        return;
    }
    const bool firstRunBox = showWelcome_ || whatsNewOpen() || showWhatsNew_ || quickTourOpen_ || firstLoadNotesPending() || hardwareCalibrating() ||
                             (hwProfile_ && hwProfile_->tierCard) || supportCard_ || memberVerifying_ || offerRestore_;
    if (firstRunBox || ImGui::GetFrameCount() < 2 || // (never in the first frame)
        !memberCardMayOpen(false, backgroundBusy(), ImGui::GetTopMostPopupModal() != nullptr))
        return; // (it waits)
    launchAppealQueued_ = false;
    launchAppealShown_ = launchAppealOpen_ = true;
    launchAppealOpenedAt_ = ImGui::GetTime();
    // The pictures take turns per launch it opens in; recorded as it opens (a crash still counts it as shown).
    launchAppealHero_ = nextAppealHero(supportCardPrefs_.appealHero);
    supportCardPrefs_.appealHero = launchAppealHero_;
    saveProjectPrefs();
    shareCopiedAt_ = -1.0;
    redrawIn(0.0);
}

void App::launchAppealClick(LaunchAppealAction a) {
    const LaunchAppealEffect e = launchAppealEffect(a, launchAppealVariant_);
    if (e.url) openSupportLink(e.url);
    if (!e.tagged.empty()) openSupportLink(e.tagged.c_str());
    if (e.copy) {
        if (SDL_SetClipboardText(kShareLinkUrl)) shareCopiedAt_ = ImGui::GetTime();
        else status_ = std::string("Couldn't copy the link: ") + SDL_GetError();
    }
    if (e.close) launchAppealOpen_ = false;
    if (e.verify) verifyMember(); // (the small card shows the sign-in's steps)
    redrawIn(0.0);
}

namespace {

// The display fonts are Latin only (App::buildUiFonts): other scripts use the interface fonts, which have them.
bool latinOnly(const char* s) {
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(s); *p;) {
        unsigned cp = *p;
        int len = 1;
        if (cp >= 0xF0) cp &= 0x07, len = 4;
        else if (cp >= 0xE0) cp &= 0x0F, len = 3;
        else if (cp >= 0xC0) cp &= 0x1F, len = 2;
        for (int i = 1; i < len && p[i]; ++i) cp = (cp << 6) | (p[i] & 0x3F);
        if (!(cp <= 0xFF || cp == 0x2014 || cp == 0x2019 || cp == 0x2026)) return false;
        for (int i = 0; i < len && *p; ++i) ++p;
    }
    return true;
}

// The pictures: the hero (embedded PNG, uploaded once; 0: none or not decodable) and the wordmark lockup.
struct Picture {
    unsigned tex = 0;
    int w = 0, h = 0;
    bool tried = false;
};
unsigned upload(const Image& image) {
    unsigned tex = 0;
    gl::GenTextures(1, &tex);
    gl::BindTexture(GL_TEXTURE_2D, tex);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR_MIPMAP_LINEAR));
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
    gl::GenerateMipmap(GL_TEXTURE_2D);
    gl::BindTexture(GL_TEXTURE_2D, 0);
    return tex;
}
Picture& picture(Picture& t, const unsigned char* bytes, size_t size) {
    if (t.tried) return t;
    t.tried = true;
    Image image;
    std::string err;
    if (!bytes || !size || !Image::decode(bytes, size, image, err) || image.width <= 0 || image.height <= 0) return t;
    t.tex = upload(image);
    t.w = image.width, t.h = image.height;
    return t;
}
Picture& heroPicture(const AppealLayout& l, int hero) {
    static Picture t[2];
    const AppealLayout::Hero& h = l.heroes[hero == 1 ? 1 : 0];
    return picture(t[hero == 1 ? 1 : 0], appealHeroUsable(h.bytes, h.size) ? h.bytes : nullptr, h.size);
}
Picture& wordmarkPicture() {
    static Picture t;
    return picture(t, assets::splashWordmark, size_t(assets::splashWordmark_size));
}

// The part of the picture that covers a `w` x `h` rect (like CSS object-fit: cover), keeping the focus point in view.
void coverUv(const Picture& t, float w, float h, ImVec2 focus, ImVec2& uv0, ImVec2& uv1) {
    const float ia = float(std::max(t.w, 1)) / float(std::max(t.h, 1)), ra = w / std::max(h, 1.0f);
    float cw = 1.0f, ch = 1.0f;
    if (ia > ra) cw = ra / ia;
    else ch = ia / ra;
    const float x0 = std::clamp(focus.x - cw * focus.x, 0.0f, 1.0f - cw), y0 = std::clamp(focus.y - ch * focus.y, 0.0f, 1.0f - ch);
    uv0 = ImVec2(x0, y0);
    uv1 = ImVec2(x0 + cw, y0 + ch);
}

float luma(const ImVec4& c) { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; }

// The app's layout with the embedded picture (LaunchAppeal.h's default has none, so the tests see the words alone).
const AppealLayout& appLayout() {
    static const AppealLayout l = [] {
        AppealLayout x = appealLayout();
        x.heroes[0].bytes = assets::appealHero; // the silver lion (our render)
        x.heroes[0].size = size_t(assets::appealHero_size);
        x.heroes[1].bytes = assets::appealHeroCyclops; // fxrtst's Cyclops, with their credit (their consent: this panel only)
        x.heroes[1].size = size_t(assets::appealHeroCyclops_size);
        x.heroes[1].caption = kCyclopsCaption;
        return x;
    }();
    return l;
}

} // namespace

// The one draw function: the split layout (LaunchAppeal.h), the picture left, the words right, every click through
// launchAppealClick. Fitted to the window; the words column scales with it.
void App::drawLaunchAppeal() {
    constexpr const char* kPopup = "##launch_appeal";
    if (!launchAppealOpen_) {
        if (ImGui::IsPopupOpen(kPopup)) { // (closed from outside the panel: its pop-up goes too)
            ImGui::SetNextWindowSize(ImVec2(1, 1));
            if (ImGui::BeginPopupModal(kPopup, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground)) {
                ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
        }
        return;
    }
    const AppealLayout& L = appLayout();
    const LaunchAppealCopy& copy = launchAppealCopy(launchAppealVariant_);
    const ImGuiIO& io = ImGui::GetIO();
    const double now = ImGui::GetTime();
    const float A = easeOut(float(now - launchAppealOpenedAt_) / std::max(L.fadeSeconds, 0.01f));
    if (A < 1.0f) redrawIn(0.0);

    // The current look's colours (Theme.h); the orange is the New role's (the look's accent with Pop-up colours off), and
    // the button is that one colour, lighter at its top (never accentHover: another hue in some looks).
    const ImVec4 panel = theme::panelBg, ink = theme::textBright, body = theme::text, dim = theme::textDim, line = theme::text;
    const ImVec4 accent = theme::rolePopups ? theme::edge(theme::Role::New) : theme::accent;
    const bool light = luma(panel) > 0.5f;

    ImFont* uiFont = ImGui::GetFont();
    ImFont* uiBold = boldFont() ? boldFont() : uiFont;
    ImFont* icons = fontIcons_ ? fontIcons_ : uiFont;
    auto font = [&](ImFont* display, ImFont* fallback, const char* s) { return display && latinOnly(s) ? display : fallback; };

    const char* title = tr(copy.title);
    const char* sentence = tr(copy.sentence);
    const char* chips[3] = {tr(copy.chips[0]), tr(copy.chips[1]), tr(copy.chips[2])};
    static constexpr const char* kChipIcons[3] = {ICON_LC_ROCKET, ICON_LC_VOTE, ICON_LC_LIST_ORDERED};
    const char* price = tr(copy.price);
    const char* become = tr("Become a member##launch_appeal.become");
    const char* shop = tr("Visit the shop##launch_appeal.shop");
    const char* later = tr("Maybe later##launch_appeal.later");
    const bool copied = shareCopiedAt_ >= 0.0 && now - shareCopiedAt_ < kShareCopiedSeconds;
    if (copied) redrawIn(kShareCopiedSeconds - (now - shareCopiedAt_)); // (the caption goes back)
    const char* copyLabel = copied ? tr("Link copied##launch_appeal.copy") : tr("Copy share link##launch_appeal.copy");
    const char* shareX = tr("Share on X##launch_appeal.x");
    const char* shareBsky = tr("Share on Bluesky##launch_appeal.bluesky");
    const char* shareLine = tr(kLaunchAppealShareLine);
    const char* already = tr("I'm already a member##launch_appeal.member");
    const char* terms = tr("Terms & refunds##launch_appeal.terms");
    auto shown = [](const char* label) { return std::string(label, ImGui::FindRenderedTextEnd(label)); };

    if (sheetCards()) { // a phone's window: the sheet (PhoneSheet.h), every click through launchAppealClick as below
        LaunchAppealAction act = LaunchAppealAction::None;
        PhoneSheet sheet;
        sheet.popup = kPopup;
        sheet.eyebrow = "SCULPTFORGE";
        sheet.title = title;
        sheet.body = [&] {
            const float rowH = ui::TouchHit(0.0f);
            ImGui::TextWrapped("%s", sentence);
            ImGui::Spacing();
            for (const char* chip : chips) {
                ImGui::Bullet();
                ImGui::TextWrapped("%s", chip);
            }
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, theme::textDim);
            ImGui::TextWrapped("%s", price);
            ImGui::PopStyleColor();
            ImGui::Spacing();
            auto link = [&](const char* label, LaunchAppealAction what) {
                if (ImGui::Button(label, ImVec2(0.0f, rowH))) act = what;
            };
            link(shop, LaunchAppealAction::Shop);
            link(copyLabel, LaunchAppealAction::CopyLink);
            link(shareX, LaunchAppealAction::ShareX);
            link(shareBsky, LaunchAppealAction::ShareBluesky);
            link(already, LaunchAppealAction::AlreadyMember);
            link(terms, LaunchAppealAction::Terms);
        };
        sheet.buttons = {{become, true}, {later, false}};
        const int r = drawPhoneSheet(sheet);
        if (r == 0) act = LaunchAppealAction::Become;
        else if (r == 1 || r == kPhoneSheetClose) act = LaunchAppealAction::Close;
        if (act != LaunchAppealAction::None) launchAppealClick(act);
        return;
    }

    // Fitted to the window (20 px margins), never larger than designed.
    const float s = uiScale_;
    const ImVec2 view = io.DisplaySize;
    static const Picture kNoHero;
    const int heroIndex = launchAppealHero_ == 1 ? 1 : 0;
    const AppealLayout::Hero& heroInfo = L.heroes[heroIndex];
    const Picture& hero = appealShows(L, AppealBlock::Hero, heroIndex) ? heroPicture(L, heroIndex) : kNoHero;
    // The words column's height at scale `k` (a longer language wraps the headline, the sentence or the caption): the panel
    // is never shorter than designed, and grows to fit them, so the links never run into the share row.
    auto wordsHeight = [&](float k) {
        const float colW = L.width * k - (hero.tex ? L.heroWidth * k + L.columnGap * k : L.padRight * k) - L.padRight * k;
        auto h = [&](ImFont* display, ImFont* fallback, float px, const char* str, float wrap) {
            ImFont* f = display && latinOnly(str) ? display : fallback;
            return f->CalcTextSizeA(px * k, FLT_MAX, wrap, str).y;
        };
        const float d = L.shareButton * k;
        float y = L.padTop * k + L.eyebrowHeight * k + 18.0f * k;
        if (appealShows(L, AppealBlock::Title)) y += h(fontCardTitle_, uiBold, L.titleSize, title, colW) + 10.0f * k;
        if (appealShows(L, AppealBlock::Body)) y += h(fontCardBody_, uiFont, L.bodySize, sentence, colW) + 18.0f * k;
        if (appealShows(L, AppealBlock::Facts)) y += 3.0f * L.chipRow * k + 14.0f * k;
        if (appealShows(L, AppealBlock::Buttons))
            y += L.buttonHeight * k + 8.0f * k + h(fontCardBody_, uiFont, L.priceSize, price, 0.0f) + 12.0f * k + L.secondaryHeight * k + 16.0f * k;
        if (appealShows(L, AppealBlock::Share))
            y += 14.0f * k + std::max(d, h(fontCardBody_, uiFont, L.captionSize, shareLine, colW - 3.0f * d - 16.0f * k - 16.0f * k));
        if (appealShows(L, AppealBlock::Links)) y += 12.0f * k + h(fontCardBody_, uiFont, L.linkSize, "x", 0.0f);
        return y + L.padBottom * k;
    };
    const float fit = std::min({1.0f, (view.x - 40.0f * s) / (L.width * s), (view.y - 40.0f * s) / (L.height * s)});
    float k = s * std::max(fit, 0.45f);
    float panelH = std::max(L.height * k, wordsHeight(k));
    if (panelH > view.y - 40.0f * s && k > 0.45f * s) { // too tall for the window: smaller
        k = std::max(0.45f * s, k * (view.y - 40.0f * s) / panelH);
        panelH = std::max(L.height * k, wordsHeight(k));
    }
    const ImVec2 size(std::floor(L.width * k), std::floor(panelH));
    const ImVec2 a(std::floor((view.x - size.x) * 0.5f), std::floor((view.y - size.y) * 0.5f)), b(a.x + size.x, a.y + size.y);
    const float radius = L.radius * k, hair = std::max(1.0f, k);

    if (!ImGui::IsPopupOpen(kPopup)) ImGui::OpenPopup(kPopup);
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(view);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4(0, 0, 0, 0)); // (dimmed below, with the fade)
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse;
    const bool began = ImGui::BeginPopupModal(kPopup, nullptr, flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    if (!began) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const Painter paint{dl, k};
    LaunchAppealAction clicked = LaunchAppealAction::None;

    // The app dimmed, a soft shadow, the panel.
    dl->AddRectFilled(ImVec2(0, 0), view, col(0x050506, L.backdrop * A));
    glow(dl, ImVec2(a.x, a.y + 24.0f * k), ImVec2(b.x, b.y + 24.0f * k), radius, 56.0f * k, ImVec4(0, 0, 0, 1), 0.9f * A, 12);
    dl->AddRectFilled(a, b, tc(panel, A), radius);

    // The picture column, its right edge fading into the panel.
    const bool withHero = hero.tex != 0;
    const float heroW = withHero ? L.heroWidth * k : 0.0f;
    dl->PushClipRect(a, b, true);
    if (withHero) {
        ImVec2 uv0, uv1;
        coverUv(hero, heroW, size.y, ImVec2(heroInfo.focusX, heroInfo.focusY), uv0, uv1);
        dl->AddImageRounded(ImTextureID(uintptr_t(hero.tex)), a, ImVec2(a.x + heroW, b.y), uv0, uv1, tc(ImVec4(1, 1, 1, 1), A), radius,
                            ImDrawFlags_RoundCornersLeft);
        dl->AddRectFilledMultiColor(ImVec2(a.x + heroW - L.heroFade * k, a.y), ImVec2(a.x + heroW, b.y), tc(panel, 0.0f), tc(panel, A),
                                    tc(panel, A), tc(panel, 0.0f));
        if (heroInfo.caption) { // the artist's credit on the picture's bottom-left, over a soft shade so it reads on any skin
            const char* caption = tr(heroInfo.caption);
            ImFont* f = latinOnly(caption) && fontCardBody_ ? fontCardBody_ : uiFont;
            const float px = L.heroCreditSize;
            const ImVec2 cs = f->CalcTextSizeA(px * k, FLT_MAX, 0.0f, caption);
            dl->AddRectFilledMultiColor(ImVec2(a.x, b.y - L.heroCreditShade * k), ImVec2(a.x + heroW - L.heroFade * k, b.y), col(0x000000, 0.0f),
                                        col(0x000000, 0.0f), col(0x000000, 0.45f * A), col(0x000000, 0.45f * A));
            const ImVec2 at(std::floor(a.x + 16.0f * k), std::floor(b.y - 14.0f * k - cs.y));
            dl->AddText(f, px * k, ImVec2(at.x, at.y + 1.0f), col(0x000000, 0.6f * A), caption);
            paint.text(f, px, at, col(0xffffff, 0.85f * A), caption);
        }
    }
    dl->AddRect(a, b, tc(line, (light ? 0.18f : 0.10f) * A), radius, 0, hair);

    // The words column.
    const float x = withHero ? a.x + heroW + L.columnGap * k : a.x + L.padRight * k;
    const float colW = b.x - L.padRight * k - x;
    float y = a.y + L.padTop * k;
    // A wrapped block breaks evenly: the narrowest width that keeps its line count, so no language ends a headline or the
    // sentence with one word on its own ("going"). The height is the natural wrap's, so wordsHeight stays right.
    auto balanced = [&](ImFont* f, float px, const char* str, float wrap) {
        if (wrap <= 0.0f) return wrap;
        const float lineH = paint.measure(f, px, "x").y, natural = paint.measure(f, px, str, wrap).y;
        const int lines = int(natural / std::max(lineH, 1.0f) + 0.5f);
        if (lines < 2) return wrap;
        float lo = wrap * 0.3f, hi = wrap;
        for (int i = 0; i < 14; ++i) {
            const float mid = (lo + hi) * 0.5f;
            if (int(paint.measure(f, px, str, mid).y / std::max(lineH, 1.0f) + 0.5f) > lines) lo = mid;
            else hi = mid;
        }
        return std::ceil(hi) + 1.0f;
    };
    auto text = [&](ImFont* f, float px, float at, const char* str, const ImVec4& c, float wrap = 0.0f, bool bold = false) {
        wrap = balanced(f, px, str, wrap);
        paint.text(f, px, ImVec2(std::floor(at), std::floor(y)), tc(c, A), str, wrap);
        if (bold) paint.text(f, px, ImVec2(std::floor(at) + std::max(0.6f * k, 0.6f), std::floor(y)), tc(c, A), str, wrap); // (a bolder weight than SemiBold)
        return paint.measure(f, px, str, wrap).y;
    };
    // The one accent button: a pill, lighter at the top, with a soft glow.
    auto primary = [&](const char* label, ImVec2 c0, ImVec2 c1, LaunchAppealAction act) {
        ImGui::SetCursorScreenPos(c0);
        ImGui::InvisibleButton(label, ImVec2(c1.x - c0.x, c1.y - c0.y));
        const bool hot = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
        if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (ImGui::IsItemClicked()) clicked = act;
        const float r = (c1.y - c0.y) * 0.5f;
        glow(dl, c0, c1, r, 14.0f * k, accent, (hot ? 0.9f : 0.55f) * A, 6);
        const ImVec4 top = held ? accent : mix(accent, ImVec4(1, 1, 1, 1), hot ? 0.26f : 0.18f);
        const int v0 = dl->VtxBuffer.Size;
        dl->AddRectFilled(c0, c1, col(0xffffff, A), r);
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v0, dl->VtxBuffer.Size, c0, ImVec2(c0.x, c1.y), tc(top, 1.0f),
                                                      tc(held ? mix(accent, ImVec4(0, 0, 0, 1), 0.15f) : accent, 1.0f));
        const std::string t = shown(label);
        ImFont* f = font(fontCardHead_, uiBold, t.c_str());
        const ImVec2 ts = paint.measure(f, L.buttonSize, t.c_str());
        const ImVec2 tp(std::floor((c0.x + c1.x - ts.x) * 0.5f), std::floor((c0.y + c1.y - ts.y) * 0.5f));
        paint.text(f, L.buttonSize, ImVec2(tp.x, tp.y + std::max(k, 1.0f)), tc(mix(accent, ImVec4(0, 0, 0, 1), 0.35f), 0.55f * A), t.c_str()); // (a shade under)
        paint.text(f, L.buttonSize, tp, tc(theme::textOnAccent, A), t.c_str());
        paint.text(f, L.buttonSize, ImVec2(tp.x + std::max(0.5f * k, 0.5f), tp.y), tc(theme::textOnAccent, A), t.c_str()); // (bolder)
    };
    // A quiet pill (the secondaries); returns its width.
    auto ghost = [&](const char* label, ImVec2 c0, LaunchAppealAction act) {
        const std::string t = shown(label);
        ImFont* f = font(fontCardHead_, uiBold, t.c_str());
        const float h = L.secondaryHeight * k;
        const ImVec2 ts = paint.measure(f, L.secondarySize, t.c_str());
        const ImVec2 c1(std::floor(c0.x + ts.x + 40.0f * k), c0.y + h);
        if (act == LaunchAppealAction::Close) ui::DismissHit(label, ImVec2((c0.x + c1.x) * 0.5f, (c0.y + c1.y) * 0.5f), ImVec2(c1.x - c0.x, c1.y - c0.y));
        else {
            ImGui::SetCursorScreenPos(c0);
            ImGui::InvisibleButton(label, ImVec2(c1.x - c0.x, c1.y - c0.y));
        }
        const bool hot = ImGui::IsItemHovered();
        if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (hot && act == LaunchAppealAction::Close) ImGui::SetTooltip("%s", tr(kLaunchAppealCloseTip));
        if (ImGui::IsItemClicked()) clicked = act;
        dl->AddRectFilled(c0, c1, tc(hot ? theme::buttonHover : theme::button, A), h * 0.5f);
        dl->AddRect(c0, c1, tc(line, (hot ? 0.45f : 0.24f) * A), h * 0.5f, 0, hair);
        paint.text(f, L.secondarySize, ImVec2(std::floor(c0.x + 20.0f * k), std::floor(c0.y + (h - ts.y) * 0.5f)), tc(ink, A), t.c_str());
        return c1.x - c0.x;
    };
    // A round icon button (the share row): the label is its tooltip.
    auto roundButton = [&](const char* label, ImVec2 c0, int social, const char* glyph, LaunchAppealAction act) {
        const float d = L.shareButton * k;
        ImGui::SetCursorScreenPos(c0);
        ImGui::InvisibleButton(label, ImVec2(d, d));
        const bool hot = ImGui::IsItemHovered();
        if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (hot) ImGui::SetTooltip("%s", shown(label).c_str());
        if (ImGui::IsItemClicked()) clicked = act;
        const ImVec2 c(c0.x + d * 0.5f, c0.y + d * 0.5f);
        dl->AddCircleFilled(c, d * 0.5f, tc(hot ? theme::buttonHover : theme::button, A));
        dl->AddCircle(c, d * 0.5f, tc(line, (hot ? 0.35f : 0.14f) * A), 0, hair);
        const ImU32 ic = tc(hot ? ink : body, A);
        if (social >= 0) {
            const float g = d * 0.5f;
            brand::socialIcon(dl, social, ImVec2(c.x - g * 0.5f, c.y - g * 0.5f), g, ic);
        } else {
            const float px = d * 0.5f;
            const ImVec2 is = icons->CalcTextSizeA(px, FLT_MAX, 0.0f, glyph);
            dl->AddText(icons, px, ImVec2(std::floor(c.x - is.x * 0.5f), std::floor(c.y - is.y * 0.5f)), ic, glyph);
        }
    };
    auto link = [&](const char* label, float at, LaunchAppealAction act) { // a tiny link; returns its width
        const std::string t = shown(label);
        ImFont* f = font(fontCardBody_, uiFont, t.c_str());
        const ImVec2 ts = paint.measure(f, L.linkSize, t.c_str());
        ImGui::SetCursorScreenPos(ImVec2(at - 4.0f * k, y - 6.0f * k));
        ImGui::InvisibleButton(label, ImVec2(ts.x + 8.0f * k, ts.y + 12.0f * k));
        const bool hot = ImGui::IsItemHovered();
        if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (ImGui::IsItemClicked()) clicked = act;
        paint.text(f, L.linkSize, ImVec2(std::floor(at), std::floor(y)), tc(hot ? ink : dim, A), t.c_str());
        if (hot) dl->AddLine(ImVec2(at, y + ts.y), ImVec2(at + ts.x, y + ts.y), tc(ink, 0.5f * A), hair);
        return ts.x;
    };

    { // The eyebrow: the wordmark lockup (white; a light look tints it with its bright text colour).
        const Picture& wm = wordmarkPicture();
        if (wm.tex) {
            const float wh = L.eyebrowHeight * k, ww = wh * float(wm.w) / float(std::max(wm.h, 1));
            dl->AddImage(ImTextureID(uintptr_t(wm.tex)), ImVec2(x, y), ImVec2(x + ww, y + wh), ImVec2(0, 0), ImVec2(1, 1),
                         light ? tc(ink, A) : col(0xffffff, 0.94f * A));
        }
        y += L.eyebrowHeight * k + 18.0f * k;
    }
    if (appealShows(L, AppealBlock::Title)) y += text(font(fontCardTitle_, uiBold, title), L.titleSize, x, title, ink, colW, true) + 10.0f * k;
    if (appealShows(L, AppealBlock::Body)) y += text(font(fontCardBody_, uiFont, sentence), L.bodySize, x, sentence, mix(body, ink, 0.6f), colW) + 18.0f * k;
    if (appealShows(L, AppealBlock::Facts)) { // the perks: an icon in the accent and a label, one per row
        for (int i = 0; i < 3; ++i) {
            const float rowH = L.chipRow * k;
            const ImVec2 is = icons->CalcTextSizeA(L.chipIcon * k, FLT_MAX, 0.0f, kChipIcons[i]);
            dl->AddText(icons, L.chipIcon * k, ImVec2(std::floor(x), std::floor(y + (rowH - is.y) * 0.5f)), tc(accent, A), kChipIcons[i]);
            ImFont* f = font(fontCardBody_, uiFont, chips[i]);
            const ImVec2 ts = paint.measure(f, L.chipSize, chips[i]);
            paint.text(f, L.chipSize, ImVec2(std::floor(x + is.x + 12.0f * k), std::floor(y + (rowH - ts.y) * 0.5f)), tc(mix(body, ink, 0.6f), A), chips[i]);
            y += rowH;
        }
        y += 14.0f * k;
    }
    if (appealShows(L, AppealBlock::Buttons)) {
        primary(become, ImVec2(x, y), ImVec2(x + colW, y + L.buttonHeight * k), LaunchAppealAction::Become);
        y += L.buttonHeight * k + 8.0f * k;
        ImFont* pf = font(fontCardBody_, uiFont, price);
        const ImVec2 ps = paint.measure(pf, L.priceSize, price);
        paint.text(pf, L.priceSize, ImVec2(std::floor(x + (colW - ps.x) * 0.5f), std::floor(y)), tc(body, A), price);
        y += ps.y + 12.0f * k;
        float gx = x;
        gx += ghost(shop, ImVec2(gx, y), LaunchAppealAction::Shop) + 10.0f * k;
        ghost(later, ImVec2(gx, y), LaunchAppealAction::Close);
        y += L.secondaryHeight * k + 16.0f * k;
    }
    if (appealShows(L, AppealBlock::Share)) { // a hairline, the caption (or "Link copied") and three round buttons
        dl->AddLine(ImVec2(x, y), ImVec2(x + colW, y), tc(line, 0.10f * A), hair);
        y += 14.0f * k;
        const float d = L.shareButton * k;
        float sx = x + colW;
        sx -= d;
        roundButton(shareBsky, ImVec2(sx, y), 3, nullptr, LaunchAppealAction::ShareBluesky);
        sx -= d + 8.0f * k;
        roundButton(shareX, ImVec2(sx, y), 2, nullptr, LaunchAppealAction::ShareX);
        sx -= d + 8.0f * k;
        roundButton(copyLabel, ImVec2(sx, y), -1, ICON_LC_LINK, LaunchAppealAction::CopyLink);
        const std::string caption = copied ? shown(copyLabel) : std::string(shareLine);
        ImFont* cf = font(fontCardBody_, uiFont, caption.c_str());
        const ImVec2 cs = paint.measure(cf, L.captionSize, caption.c_str(), sx - 16.0f * k - x);
        paint.text(cf, L.captionSize, ImVec2(std::floor(x), std::floor(y + (d - cs.y) * 0.5f)), tc(copied ? accent : dim, A),
                   caption.c_str(), sx - 16.0f * k - x);
        y += d;
    }
    if (appealShows(L, AppealBlock::Links)) { // the tiny links on the panel's last line
        y = b.y - L.padBottom * k - paint.measure(font(fontCardBody_, uiFont, "x"), L.linkSize, "x").y;
        const float w = link(already, x, LaunchAppealAction::AlreadyMember);
        link(terms, x + w + 22.0f * k, LaunchAppealAction::Terms);
    }
    { // The x, top right: a quiet circle.
        const float d = ui::TouchHit(L.closeSize * k); // (a finger: the circle is the tap area)
        const ImVec2 c0(b.x - 16.0f * k - d, a.y + 16.0f * k);
        const ImVec2 c = ui::OnScreen(ImVec2(c0.x + d * 0.5f, c0.y + d * 0.5f), d); // (a card wider than a phone: its X stays on screen)
        ui::DismissHit("Close##launch_appeal.close", c, ImVec2(d, d)); // (a finger's 44 px)
        const bool hot = ImGui::IsItemHovered();
        if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (hot) ImGui::SetTooltip("%s", tr(kLaunchAppealCloseTip));
        if (ImGui::IsItemClicked()) clicked = LaunchAppealAction::Close;
        dl->AddCircleFilled(c, d * 0.5f, tc(hot ? theme::buttonHover : panel, 0.9f * A));
        dl->AddCircle(c, d * 0.5f, tc(line, (hot ? 0.4f : 0.18f) * A), 0, hair);
        ui::DrawCloseGlyph(dl, c, ui::CloseGlyphHalf(5.5f * k, uiScale_), tc(ink, (hot ? 1.0f : 0.8f) * A), 1.6f * k);
    }
    dl->PopClipRect();

    if (clicked == LaunchAppealAction::None && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) clicked = LaunchAppealAction::Close;
    if (clicked != LaunchAppealAction::None) {
        launchAppealClick(clicked);
        if (!launchAppealOpen_) ImGui::CloseCurrentPopup(); // (closed in this frame)
    }
    ImGui::EndPopup();
}

} // namespace sf
