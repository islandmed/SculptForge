// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The "Welcome back" card: what the start after a crash shows. It says in plain words what happened (not blaming the person,
// no jargon), what was saved (the project, when, and a small picture of it), a big "Restore my work" and a quiet "Start fresh"
// (the autosave stays until the next save or a normal quit), the log (folder, copy) and, behind "Details", what the last log
// says: the version, the graphics card, the memory and the last thing SculptForge did. Nothing is sent anywhere: the card only
// opens the log's folder, copies text on the person's own click, or opens the issue tracker / Discord in the browser.
// The look is the Quick tour's (one teal accent, pill buttons, a short fade that Reduce motion turns off); a phone or a tablet held
// upright gets the full width of the screen inside its safe area and buttons a finger tall.
#include "app/App.h"
#include "app/CrashLog.h"
#include "app/I18n.h"
#include "app/NativeDialog.h"
#include "app/RecoveryFiles.h"
#include "app/Support.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "core/Project.h"
#include "render/GL.h"

#include <IconsLucide.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace sf {

namespace {

constexpr const char* kRecoveryPopup = "Welcome back##recovery";
constexpr theme::Role kRecoveryRole = theme::Role::Learn; // the Quick tour's teal: one accent for the app's friendly cards
constexpr double kFadeSeconds = 0.16;                     // calm motion; instant with Reduce motion
constexpr const char* kIssuesUrl = "https://github.com/islandmed/SculptForge/issues";

std::filesystem::path fsPathOf(const std::string& utf8) {
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

ImVec4 withAlpha(ImVec4 c, float a) {
    c.w *= a;
    return c;
}

// `text` cut with "..." to fit `maxW` (never inside a UTF-8 character).
std::string fitText(const std::string& text, float maxW) {
    if (ImGui::CalcTextSize(text.c_str()).x <= maxW) return text;
    std::string t = text;
    while (!t.empty()) {
        while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80) t.pop_back(); // the character's tail bytes,
        if (!t.empty()) t.pop_back();                                                            // then its first one
        if (ImGui::CalcTextSize((t + "...").c_str()).x <= maxW) break;
    }
    return t + "...";
}

unsigned uploadThumbnail(const Image& image) {
    if (image.empty()) return 0;
    GLuint tex = 0;
    gl::GenTextures(1, &tex);
    gl::BindTexture(GL_TEXTURE_2D, tex);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
    gl::BindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

} // namespace

// The autosave to offer: the current one, else the one before a skipped prompt (as restoreAutosave opens).
void App::openRecoveryCard(const std::string& autosave) {
    closeRecoveryCard();
    recovery_ = RecoveryCard{};
    std::error_code ec;
    const auto written = std::filesystem::last_write_time(fsPathOf(autosave), ec);
    const int64_t nowSec =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    if (!ec)
        recovery_.savedAt = nowSec - int64_t(std::chrono::duration_cast<std::chrono::seconds>(
                                                 std::filesystem::file_time_type::clock::now() - written).count());
    std::string info;
    {
        std::ifstream in(fsPathOf(recovery::infoPath(autosave)), std::ios::binary);
        info.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    recovery_.name = recovery::infoName(info);
    recovery_.previous = crashlog::previousSession();
    Image thumb;
    std::string err;
    if (loadProjectThumbnail(autosave, thumb, err)) recovery_.thumb = uploadThumbnail(thumb);
    recovery_.openedAt = ImGui::GetTime();
    recoveryOpenRequested_ = true;
}

void App::closeRecoveryCard() {
    if (recovery_.thumb) {
        GLuint tex = recovery_.thumb;
        gl::DeleteTextures(1, &tex);
        recovery_.thumb = 0;
    }
}

// UI tests (recovery_card): a made-up card, with a picture of the current view, so its look can be shot without a crash.
void App::showRecoveryCardForTest() {
    closeRecoveryCard();
    recovery_ = RecoveryCard{};
    recovery_.test = true;
    recovery_.name = "Dragon head";
    recovery_.savedAt = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count() - 12 * 60;
    crashlog::PreviousSession& p = recovery_.previous;
    p.crashed = p.leftNote = true;
    p.what = "segmentation fault (SIGSEGV)";
    p.lastThing = "voxel_remesh resolution=512";
    p.version = SCULPTFORGE_VERSION;
    p.platform = "Linux";
    p.graphics = "Example GPU, OpenGL 4.6";
    p.memory = "3120 MB in use of 16000 MB";
    Image thumb;
    if (renderViewThumbnail(thumb)) recovery_.thumb = uploadThumbnail(thumb);
    recovery_.openedAt = ImGui::GetTime();
    recoveryOpenRequested_ = true;
}

bool App::recoveryCardShowing() const {
    return recoveryOpenRequested_ || (recoveryCardUp_ && ImGui::IsPopupOpen(ImGuiID(recoveryPopupId_), 0));
}

void App::drawRecoveryCard(const ImVec2& /*center*/) {
    if (recoveryOpenRequested_) {
        recoveryOpenRequested_ = false;
        recoveryCardUp_ = true;
        ImGui::OpenPopup(kRecoveryPopup);
        recoveryPopupId_ = ImGui::GetID(kRecoveryPopup); // (the gate asks from another place in the frame)
    } else if (recoveryCardUp_ && !ImGui::IsPopupOpen(kRecoveryPopup)) {
        // Another pop-up took the card's place, or every pop-up was closed, before a button was pressed: not an answer.
        recoveryCardUp_ = false;
        recoveryLater_ = storeGateBlocking(); // (a closed gate comes back with its button to the card)
        closeRecoveryCard();
    }
    const float s = uiScale_;
    // A finger screen: the screen inside its safe area (an upright phone has a narrow 3D view between its shelves).
    const CanvasRect sc = touchLayout() ? safeRect() : wholeCanvasRect();
    const bool narrow = sc.w < 560.0f * s;
    const bool compact = sc.h < 560.0f * s; // a short screen (a phone held sideways): smaller title, no spare rows, buttons side by side
    const float w = narrow ? sc.w - 16.0f * s : std::min(520.0f * s, sc.w - 32.0f * s);
    ImGui::SetNextWindowPos(ImVec2(sc.x + sc.w * 0.5f, sc.y + sc.h * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0.0f), ImVec2(w, std::max(160.0f * s, sc.h - 16.0f * s)));
    // The fade: the card eases in over 160 ms (instant with Reduce motion; UI tests shoot the settled card).
    float fade = 1.0f;
    if (!ui::ReduceMotion() && !uiConfigDeterministic_ && ImGui::GetTime() - recovery_.openedAt < kFadeSeconds) {
        fade = float((ImGui::GetTime() - recovery_.openedAt) / kFadeSeconds);
        redrawIn(0.016);
    }
    const float pad = (narrow ? 12.0f : 18.0f) * s;
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.35f + 0.65f * fade);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, theme::rounding(12.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, compact ? 4.0f * s : pad));
    ui::PushRole(kRecoveryRole);
    const bool open = ImGui::BeginPopupModal(kRecoveryPopup, nullptr,
                                             ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove |
                                                 ImGuiWindowFlags_NoResize);
    ui::PopRole();
    ImGui::PopStyleVar(2); // (the alpha stays until the card is drawn)
    if (!open) {
        ImGui::PopStyleVar();
        return;
    }
    enum { None, Restore, Fresh, Later } choice = None;
    {
        ui::RoleStrip(kRecoveryRole);
        const ImVec4 accent = theme::rolePopups ? theme::edge(kRecoveryRole) : ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive);
        const ImVec4 ink = theme::rolePopups ? theme::ink(kRecoveryRole) : accent;
        const ImGuiStyle& st = ImGui::GetStyle();
        const float iw = ImGui::GetContentRegionAvail().x;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float rr = theme::rounding(10.0f * s);

        // Title row: a round badge and "Welcome back".
        {
            const float badge = (compact ? 22.0f : narrow ? 34.0f : 40.0f) * s;
            const ImVec2 at = ImGui::GetCursorScreenPos();
            const ImVec2 mid(at.x + badge * 0.5f, at.y + badge * 0.5f);
            dl->AddCircleFilled(mid, badge * 0.5f, ImGui::GetColorU32(withAlpha(accent, 0.16f)), 32);
            dl->AddCircle(mid, badge * 0.5f, ImGui::GetColorU32(withAlpha(accent, 0.55f)), 32, std::max(1.0f, s));
            const float fs = badge * 0.5f;
            const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fs, FLT_MAX, 0.0f, ICON_LC_HISTORY);
            dl->AddText(ImGui::GetFont(), fs, ImVec2(mid.x - ts.x * 0.5f, mid.y - ts.y * 0.5f), ImGui::GetColorU32(ink), ICON_LC_HISTORY);
            ImGui::Dummy(ImVec2(badge, badge));
            ImGui::SameLine(0.0f, 12.0f * s);
            const float scale = compact ? 1.2f : narrow ? 1.45f : 1.75f;
            if (fontBold_) ImGui::PushFont(fontBold_);
            ImGui::SetWindowFontScale(scale);
            const float th = ImGui::GetTextLineHeight();
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + std::max(0.0f, (badge - th) * 0.5f));
            ImGui::TextUnformatted(tr("Welcome back"));
            ImGui::SetWindowFontScale(1.0f);
            if (fontBold_) ImGui::PopFont();
        }
        ImGui::Dummy(ImVec2(0.0f, (compact ? 2.0f : 6.0f) * s));
        ImGui::PushStyleColor(ImGuiCol_Text, withAlpha(ImGui::GetStyleColorVec4(ImGuiCol_Text), 0.88f));
        ImGui::TextWrapped("%s", tr("SculptForge stopped unexpectedly last time. It was not something you did, and your work was saved as you went."));
        ImGui::PopStyleColor();
        ImGui::Dummy(ImVec2(0.0f, (compact ? 4.0f : 10.0f) * s));

        // What was saved: a small picture, the project's name, when.
        {
            // The picture is as tall as the three text lines (a phone's time takes two); the box grows with it.
            const float th = std::max((compact ? 40.0f : narrow ? 72.0f : 88.0f) * s, narrow ? 3.0f * ImGui::GetTextLineHeightWithSpacing() : 0.0f);
            const float ip = (compact ? 6.0f : 10.0f) * s;
            const ImVec2 at = ImGui::GetCursorScreenPos();
            const ImVec2 b(at.x + iw, at.y + th + 2.0f * ip);
            dl->AddRectFilled(at, b, ImGui::GetColorU32(withAlpha(accent, 0.09f)), rr);
            dl->AddRect(at, b, ImGui::GetColorU32(withAlpha(accent, 0.38f)), rr, 0, std::max(1.0f, s));
            const ImVec2 t0(at.x + ip, at.y + ip), t1(t0.x + th, t0.y + th);
            if (recovery_.thumb) {
                dl->AddImageRounded(ImTextureID(uintptr_t(recovery_.thumb)), t0, t1, ImVec2(0, 0), ImVec2(1, 1),
                                    IM_COL32_WHITE, theme::rounding(6.0f * s));
                dl->AddRect(t0, t1, ImGui::GetColorU32(ImVec4(1, 1, 1, 0.14f)), theme::rounding(6.0f * s), 0, std::max(1.0f, s));
            } else {
                dl->AddRectFilled(t0, t1, ImGui::GetColorU32(withAlpha(accent, 0.12f)), theme::rounding(6.0f * s));
                const float fs = th * 0.4f;
                const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fs, FLT_MAX, 0.0f, ICON_LC_BOX);
                dl->AddText(ImGui::GetFont(), fs, ImVec2((t0.x + t1.x - ts.x) * 0.5f, (t0.y + t1.y - ts.y) * 0.5f),
                            ImGui::GetColorU32(withAlpha(ink, 0.7f)), ICON_LC_BOX);
            }
            const float tx = t1.x + 12.0f * s, tw = std::max(40.0f * s, b.x - ip - tx);
            const int64_t nowSec = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
            const int64_t age = std::max<int64_t>(0, nowSec - recovery_.savedAt);
            const recovery::Ago ago = recovery::agoOf(age);
            char agoText[64];
            switch (ago.kind) {
            case recovery::Ago::Kind::Moment: std::snprintf(agoText, sizeof agoText, "%s", tr("just now")); break;
            case recovery::Ago::Kind::Minutes: std::snprintf(agoText, sizeof agoText, tr("%d min ago"), ago.n); break;
            case recovery::Ago::Kind::Hours: std::snprintf(agoText, sizeof agoText, tr("%d h %d min ago"), ago.n, ago.m); break;
            case recovery::Ago::Kind::Days: std::snprintf(agoText, sizeof agoText, tr("%d days ago"), ago.n); break;
            }
            const std::string at1 = std::string(tr("Saved at")) + " " + recovery::clockText(recovery_.savedAt, nowSec);
            const std::string when = at1 + "  |  " + agoText;
            const bool twoLines = ImGui::CalcTextSize(when.c_str()).x > tw; // a phone: the time, then how long ago, on their own lines
            const std::string name = recovery_.name.empty() ? std::string(tr("Untitled sculpt")) : recovery_.name;
            const float line = ImGui::GetTextLineHeightWithSpacing();
            const bool header = !compact && !(narrow && twoLines); // (a phone's two-line time leaves no room for the small header)
            const float blockH = line * (twoLines ? 3.0f : 2.0f) + (header ? line * 0.9f : 0.0f);
            float y = t0.y + std::max(0.0f, (th - blockH) * 0.5f);
            if (header) {
                if (fontSmall_) ImGui::PushFont(fontSmall_);
                dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(tx, y), ImGui::GetColorU32(withAlpha(ink, 0.9f)),
                            tr("Your last autosave"));
                if (fontSmall_) ImGui::PopFont();
                y += line * 0.9f;
            }
            if (fontBold_) ImGui::PushFont(fontBold_);
            dl->AddText(ImVec2(tx, y), ImGui::GetColorU32(ImGuiCol_Text), fitText(name, tw).c_str());
            if (fontBold_) ImGui::PopFont();
            y += line;
            const ImU32 soft = ImGui::GetColorU32(withAlpha(ImGui::GetStyleColorVec4(ImGuiCol_Text), 0.72f));
            if (twoLines) {
                dl->AddText(ImVec2(tx, y), soft, fitText(at1, tw).c_str());
                dl->AddText(ImVec2(tx, y + line), soft, fitText(agoText, tw).c_str());
            } else {
                dl->AddText(ImVec2(tx, y), soft, fitText(when, tw).c_str());
            }
            ImGui::Dummy(ImVec2(iw, b.y - at.y));
        }
        ImGui::Dummy(ImVec2(0.0f, (compact ? 4.0f : 12.0f) * s));

        // The two buttons: Restore my work (the one filled button), Start fresh (outlined).
        const float btnH = std::max(ui::kMinTouchTarget, (compact ? 36.0f : 42.0f) * s);
        const float padY = std::max(st.FramePadding.y + 2.0f * s, (btnH - ImGui::GetFontSize()) * 0.5f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 99.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(std::max(st.FramePadding.x, 14.0f * s), padY));
        auto pill = [&](const char* label, bool primary, bool ghost, float width) {
            int colors = 0;
            if (primary) {
                const ImVec4 hov(std::min(accent.x + 0.08f, 1.0f), std::min(accent.y + 0.08f, 1.0f), std::min(accent.z + 0.08f, 1.0f), 1.0f);
                ImGui::PushStyleColor(ImGuiCol_Button, accent);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hov);
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, hov);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.03f, 0.10f, 0.09f, 1.0f)); // dark ink on the accent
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
        const bool sideBySide = compact && sc.w > sc.h; // (a phone held sideways; upright the buttons stack, however short the view)
        const float restoreW = sideBySide ? std::floor((iw - st.ItemSpacing.x) * 0.6f) : iw;
        if (pill(tr(ICON_LC_HISTORY "  Restore my work##recovery"), true, false, restoreW)) choice = Restore;
        recovery_.buttonH = ImGui::GetItemRectSize().y;
        if (sideBySide) ImGui::SameLine();
        // A closed store gate: nothing of the autosave is let go, so "Later" stands where "Start fresh" is.
        const bool locked = storeGateBlocking();
        if (pill(locked ? tr("Later##recovery") : tr("Start fresh##recovery"), false, false,
                 sideBySide ? iw - restoreW - st.ItemSpacing.x : iw))
            choice = locked ? Later : Fresh;
        ImGui::PopStyleVar(2);
        if (!compact && !(narrow && recovery_.details)) {
            ImGui::PushStyleColor(ImGuiCol_Text, withAlpha(ImGui::GetStyleColorVec4(ImGuiCol_Text), 0.6f));
            if (locked) {
                ImGui::TextWrapped("%s", tr("Later keeps your autosave as it is, and asks again next time."));
            } else {
                ImGui::TextWrapped("%s", tr("Start fresh keeps the autosave until you next save or quit, so nothing is lost."));
                if (!touchLayout()) ImGui::TextWrapped("%s", tr("Enter restores. Esc starts fresh."));
            }
            ImGui::PopStyleColor();
        }
        ImGui::Dummy(ImVec2(0.0f, (compact ? 2.0f : 6.0f) * s));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0.0f, 2.0f * s));

        // Quiet links, wrapping onto a second row when they do not fit: Details, the log folder, Copy log, then where to tell us.
        // A phone (narrow or short) keeps only Details in view; the rest of the links come with it, below the details.
        const bool fold = narrow || compact;
        const float linkH = std::max(touchLayout() ? ui::kMinTouchTarget : 0.0f, ImGui::GetFrameHeight());
        bool firstLink = true;
        auto linkStyle = [&](bool on) {
            if (on) {
                ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 99.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(std::max(st.FramePadding.x, 10.0f * s), std::max(st.FramePadding.y, (linkH - ImGui::GetFontSize()) * 0.5f)));
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
                ImGui::PushStyleColor(ImGuiCol_Text, ink);
                firstLink = true;
            } else {
                ImGui::PopStyleColor(2);
                ImGui::PopStyleVar(2);
            }
        };
        auto link = [&](const std::string& label) {
            const float rightEdge = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
            const float bw = ImGui::CalcTextSize(label.c_str(), nullptr, true).x + 2.0f * ImGui::GetStyle().FramePadding.x;
            if (!firstLink && ImGui::GetItemRectMax().x + st.ItemSpacing.x + bw <= rightEdge) ImGui::SameLine();
            firstLink = false;
            return ImGui::Button(label.c_str(), ImVec2(bw, 0.0f));
        };
        const bool hasDetails = recovery_.previous.crashed || recovery_.previous.leftNote;
        auto logLinks = [&]() {
            if (link(std::string(ICON_LC_FOLDER_OPEN "  ") + tr("Show log folder") + "##recovery")) {
                const std::string url = crashlog::folderUrl();
                if (url.empty()) status_ = "There is no log file (the user data folder couldn't be written).";
                else if (!sf::dialogs::openUrl(url.c_str())) status_ = "The log is " + crashlog::path() + " (couldn't open its folder: " + SDL_GetError() + ")";
            }
            const bool copied = ImGui::GetTime() - recovery_.copiedAt < 2.0;
            if (link(std::string(ICON_LC_COPY "  ") + (copied ? tr("Copied") : tr("Copy log")) + "##recovery")) {
                const std::string text = crashlog::previousTail(60);
                if (text.empty()) status_ = "There is no log file to copy.";
                else {
                    SDL_SetClipboardText(text.c_str());
                    recovery_.copiedAt = ImGui::GetTime();
                    redrawIn(2.05);
                }
            }
            if (link(std::string(ICON_LC_CIRCLE_ALERT "  ") + tr("Report it") + "##recovery")) sf::dialogs::openUrl(kIssuesUrl);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Opens the issue tracker on GitHub in your browser."));
            if (link(std::string(ICON_LC_MESSAGE_CIRCLE "  ") + tr("Ask on Discord") + "##recovery")) openDiscordPage();
        };
        linkStyle(true);
        if (link(std::string(recovery_.details ? ICON_LC_CHEVRON_UP : ICON_LC_CHEVRON_DOWN) + "  " + tr("Details") + "##recovery"))
            recovery_.details = !recovery_.details;
        if (!fold) logLinks();
        linkStyle(false);
        // A short, wide screen (a phone held sideways): the privacy line shares the Details row, so it stays in view.
        const bool privacyBeside = compact && sc.w > sc.h && !recovery_.details;
        if (privacyBeside) {
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Text, withAlpha(ImGui::GetStyleColorVec4(ImGuiCol_Text), 0.58f));
            ImGui::TextWrapped(ICON_LC_LOCK "  %s", tr("Nothing is sent anywhere. The log stays on this computer unless you copy or attach it yourself."));
            ImGui::PopStyleColor();
        }

        if (recovery_.details) {
            const crashlog::PreviousSession& p = recovery_.previous;
            ImGui::PushStyleColor(ImGuiCol_ChildBg, withAlpha(accent, 0.07f));
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, rr);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f * s, 8.0f * s));
            if (ImGui::BeginChild("##recovery.details", ImVec2(0.0f, 0.0f), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding,
                                  ImGuiWindowFlags_NoNav)) {
                auto row = [&](const char* label, const std::string& value) {
                    if (value.empty()) return;
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextDisabled("%s", label);
                    ImGui::PopTextWrapPos();
                    if (!narrow) ImGui::SameLine(0.0f, 6.0f * s); // (a phone: the label on top, so a long one cannot squeeze the value)
                    ImGui::TextWrapped("%s", value.c_str());
                };
                if (!hasDetails) {
                    ImGui::TextWrapped("%s", tr("The last log shows nothing out of the ordinary. The work was saved by the autosave."));
                } else {
                    if (!p.what.empty()) row(tr("What stopped it:"), p.what);
                    else row(tr("What stopped it:"), tr("Something ended it from outside (Force Quit, the system running out of memory, or a power cut)."));
                    row(tr("Last thing it did:"), p.lastThing);
                    if (p.lastThing.empty()) row(tr("Last line of its log:"), p.lastLine);
                    row(tr("Version:"), p.version.empty() ? std::string() : p.version + (p.platform.empty() ? "" : " on " + p.platform));
                    row(tr("Graphics:"), p.graphics);
                    row(tr("Memory:"), p.memory);
                }
            }
            ImGui::EndChild();
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor();
        }
        if (fold && recovery_.details) {
            linkStyle(true);
            logLinks();
            linkStyle(false);
        }

        if (!privacyBeside) {
            ImGui::Dummy(ImVec2(0.0f, 4.0f * s));
            ImGui::PushStyleColor(ImGuiCol_Text, withAlpha(ImGui::GetStyleColorVec4(ImGuiCol_Text), 0.58f));
            ImGui::TextWrapped(ICON_LC_LOCK "  %s", tr("Nothing is sent anywhere. The log stays on this computer unless you copy or attach it yourself."));
            ImGui::PopStyleColor();
        }

        // Keys: Enter restores (it is the focused button), Escape is the other button: Start fresh, or Later under a closed gate.
        if (choice == None && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
            if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) choice = Restore;
            else if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) choice = locked ? Later : Fresh;
        }
        if (choice != None) ImGui::CloseCurrentPopup();
    }
    ImGui::PopStyleVar();
    ImGui::EndPopup();

    if (choice == None) return;
    recoveryCardUp_ = false;
    closeRecoveryCard();
    if (recovery_.test) {
        status_ = choice == Restore ? "Recovery card test: restore" : choice == Later ? "Recovery card test: later" : "Recovery card test: start fresh";
        return;
    }
    if (choice == Restore) restoreAutosave();
    else if (choice == Later) recoveryLater_ = true; // (still unanswered)
    else { // the autosave stays until the next save or a normal quit (dropKeptAutosave), and is not offered again
        recoveryKept_ = true;
        recoveryUnanswered_ = false;
        recovery::markCleanExit(prefDir_);
    }
}

} // namespace sf
