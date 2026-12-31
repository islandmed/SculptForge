// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What's New: a centred card over the app, shown once after an update and from Help > What's New. The cube mark, "What's
// new in X" and the version's tagline, then its feature cards (the first one large, the others in a row below), each
// with a picture, a title, one line and a Try it button that opens the feature; the footer has the full release notes
// (the guide chapter), the Discord and Close. The data is the version's ```features block in docs/guide/whats-new.md
// (core/WhatsNew.h); the colours are the current look's (Theme.h). It fades and scales in, follows the UI scale, and
// works from the keyboard: Esc closes, Tab and the arrow keys move between the cards, Enter tries the focused one.
#include "app/App.h"
#include "app/CardPaint.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "core/WhatsNew.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_sdl3.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string_view>

namespace sf {

using namespace card;

struct App::WhatsNewPopup {
    whatsnew::Version version; // the newest version; its cards are the ones shown (all versions since SINCE when it is set)
    std::string since;         // "0.13.5": the last version this user saw (empty: the newest version alone)
    std::string title;
    std::vector<std::string> cardVersions; // per card, with SINCE
    int more = 0;                          // improvements left out of the cards
    float scroll = 0.0f;                   // the cards' scroll (logical px) when they are more than a screen
    bool ensureFocus = false;
    double openedAt = 0.0;
    bool closing = false;
    double closingAt = 0.0;
    std::vector<float> hover; // per card, eased
    int focus = -1;           // the card the keyboard is on
    bool memberNote = false;  // the footer's one membership line (Support.h kWhatsNewMemberNote): this version's ask
    // What the last frame drew (UI tests, App::whatsNew*): the lowest contrast of a button label on its fill, how far
    // anything ran past the window's edge or the footer's left links ran into Close (logical px), and the pictures.
    float minContrast = 21.0f;
    float overflow = 0.0f;
    int pictures = 0, missing = 0;
    int lastDrawnFrame = -1, lostFrames = 0, hiddenFrames = 0; // (frames the window drew nothing a person saw; pop-up hidden by ImGui)
    const ImDrawList* lastList = nullptr; // (where the last frame drew: its draw data must hold it)
};

void App::WhatsNewDelete::operator()(WhatsNewPopup* p) const { delete p; }

namespace {

double nowSeconds() { return ImGui::GetTime(); }

bool isGuideAction(const std::string& a) { return a.rfind("guide:", 0) == 0; }

// The picture's part that covers a box of aspect BOX (centred), as UVs.
void coverUv(float image, float box, ImVec2& uv0, ImVec2& uv1) {
    uv0 = ImVec2(0, 0), uv1 = ImVec2(1, 1);
    if (image > box) {
        const float u = box / image;
        uv0.x = 0.5f - u * 0.5f, uv1.x = 0.5f + u * 0.5f;
    } else if (image < box) {
        const float v = image / box;
        uv0.y = 0.5f - v * 0.5f, uv1.y = 0.5f + v * 0.5f;
    }
}

} // namespace

bool App::whatsNewOpen() const { return whatsNew_ && !whatsNew_->closing; }

const whatsnew::Version* App::whatsNewVersion() const { return whatsNew_ ? &whatsNew_->version : nullptr; }

bool App::whatsNewNote() const { return whatsNewOpen() && whatsNew_->memberNote; }

int App::whatsNewMore() const { return whatsNew_ ? whatsNew_->more : 0; }

bool App::whatsNewScrolled() const { return whatsNew_ && whatsNew_->scroll > 0.0f; }

float App::whatsNewButtonContrast() const { return whatsNew_ ? whatsNew_->minContrast : 0.0f; }

float App::whatsNewOverflow() const { return whatsNew_ ? whatsNew_->overflow : 0.0f; }

int App::whatsNewPictures() const { return whatsNew_ ? whatsNew_->pictures : 0; }

// After ImGui::Render: the frame's draw data must hold what drawWhatsNew drew into (a pop-up ImGui hid is not in it).
void App::whatsNewAfterRender() {
    if (!whatsNew_ || whatsNew_->lastDrawnFrame != ImGui::GetFrameCount()) return;
    const ImDrawData* data = ImGui::GetDrawData();
    bool seen = false;
    if (data)
        for (const ImDrawList* l : data->CmdLists) seen = seen || (l == whatsNew_->lastList && l->VtxBuffer.Size > 0);
    whatsNew_->lostFrames += seen ? 0 : 1;
}

int App::whatsNewLostFrames() const { return whatsNew_ ? whatsNew_->lostFrames : 0; }

int App::whatsNewHiddenFrames() const { return whatsNew_ ? whatsNew_->hiddenFrames : 0; }

int App::whatsNewPicturesMissing() const { return whatsNew_ ? whatsNew_->missing : 0; }

whatsnew::Page App::whatsNewPage() {
    const guide::Document* doc = guide_.document("whats-new.md");
    // SF_WHATS_NEW_VERSION shows the window as of another version; "current" is this build's own (UI tests start at 0.12.0: main.cpp).
    const char* as = std::getenv("SF_WHATS_NEW_VERSION");
    return doc ? whatsnew::build(*doc, as && *as && std::string_view(as) != "current" ? as : SCULPTFORGE_VERSION) : whatsnew::Page{};
}

void App::showWhatsNew(const std::string& sinceVersion) {
    const whatsnew::Page page = whatsNewPage();
    // After an update: every version since the last one seen (SF_WHATS_NEW_SINCE does the same for UI tests).
    const char* sinceEnv = std::getenv("SF_WHATS_NEW_SINCE");
    const std::string since = !sinceVersion.empty() ? sinceVersion : sinceEnv ? sinceEnv : "";
    const whatsnew::Since gathered = whatsnew::cardsSince(page, since);
    if (page.versions.empty() || gathered.cards.empty()) { // nothing to show as cards: the chapter
        guide_.open("whats-new.md");
        return;
    }
    whatsNew_.reset(new WhatsNewPopup);
    whatsNew_->version = page.versions[0];
    whatsNew_->version.cards = gathered.cards;
    whatsNew_->title = "What's new in " + page.versions[0].version;
    if (gathered.versions.size() > 1) {
        whatsNew_->since = since;
        whatsNew_->title = "New since " + since + ": " + std::to_string(int(gathered.cards.size()) + gathered.more) + " new things";
        whatsNew_->version.tagline = "Everything from " + gathered.versions.back() + " to " + gathered.versions.front() + ", newest first.";
        whatsNew_->cardVersions = gathered.cardVersions;
        whatsNew_->more = gathered.more;
    }
    whatsNew_->memberNote = takeWhatsNewNote();
    whatsNew_->openedAt = nowSeconds();
    whatsNew_->hover.assign(whatsNew_->version.cards.size(), 0.0f);
    redrawIn(0.0);
}

void App::closeWhatsNew() {
    if (!whatsNew_ || whatsNew_->closing) return;
    whatsNew_->closing = true;
    whatsNew_->closingAt = nowSeconds();
    redrawIn(0.0);
}

bool App::runWhatsNewAction(const std::string& action) {
    ++whatsNewTries_;
    whatsNewLastAction_ = action;
    auto after = [&](const char* prefix) { return action.substr(std::string_view(prefix).size()); };
    if (action == "look:new") {
        chooseNewLook(true);
    } else if (action == "card:membership") {
        showSupportCard(SupportCardReason::Manual);
    } else if (action.rfind("brush:", 0) == 0) {
        const std::string name = after("brush:");
        for (int i = 0; i < int(doc_.brushes.size()); ++i)
            if (doc_.brushes[size_t(i)].name == name) {
                doc_.activeBrush = i;
                paintMode_ = false;
                status_ = "Brush: " + name;
                return true;
            }
        status_ = "No brush named " + name;
        return false;
    } else if (isGuideAction(action)) {
        guide_.open(after("guide:"));
    } else if (const Action* a = actions_.find(action); a && a->run && (!a->enabled || a->enabled())) {
        actions_.touch(action);
        a->run();
    } else {
        status_ = "What's New: nothing to open for " + action;
        return false;
    }
    return true;
}

bool App::whatsNewEvent(const SDL_Event& event) {
    if (!whatsNew_ || supportCard_ || storeGateBlocking()) return false; // (under a closed store gate it waits, unseen) // (a membership card opened from it takes the input first)
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_WHEEL:
    case SDL_EVENT_PEN_DOWN:
    case SDL_EVENT_PEN_BUTTON_DOWN:
    case SDL_EVENT_FINGER_DOWN: {
        SDL_Event e = event;
        ImGui_ImplSDL3_ProcessEvent(&e); // the card's buttons only: no stroke, shortcut or camera move underneath
        return true;
    }
    default:
        return false;
    }
}

// What's New was open and is not any more: ImGui closes every pop-up for a focus change to a window that is not
// part of it, a press that closes pop-ups, a focus-loss event. The windows that appeared this frame and the window
// holding focus go in the log, so a closing seen on a real computer can be named (the card re-opens at once).
static void logReopen() {
    const ImGuiContext& g = *ImGui::GetCurrentContext();
    std::string fresh;
    for (const ImGuiWindow* w : g.Windows)
        if (w->Active && !w->WasActive && !(w->Flags & ImGuiWindowFlags_ChildWindow)) fresh += std::string(" ") + w->Name;
    SDL_Log("What's New was closed by ImGui and opens again (frame %d): new windows:%s; focus in %s; app focus lost %d; pop-ups open %d",
            g.FrameCount, fresh.empty() ? " none" : fresh.c_str(), g.NavWindow ? g.NavWindow->Name : "nothing", g.IO.AppFocusLost ? 1 : 0,
            int(g.OpenPopupStack.Size));
}

void App::drawWhatsNew() {
    if (!whatsNew_ || storeGateBlocking()) return; // (a members-only store build: it waits for the gate to open)
    WhatsNewPopup& pop = *whatsNew_;
    const double now = nowSeconds();
    // SF_WHATS_NEW_AT=SECONDS holds the opening animation at that time (UI tests look at its first frames, which a real
    // run passes in a blink).
    const char* holdAt = std::getenv("SF_WHATS_NEW_AT");
    const float t = holdAt && *holdAt ? float(std::atof(holdAt)) : float(now - pop.openedAt);
    const ImGuiIO& io = ImGui::GetIO();
    const float dt = std::clamp(io.DeltaTime, 0.0f, 0.1f);

    constexpr const char* kPopup = "##whats_new";
    float shown = easeOut(t / 0.18f);
    if (pop.closing) {
        const float c = float(now - pop.closingAt) / 0.15f;
        if (c >= 1.0f) {
            if (ImGui::IsPopupOpen(kPopup)) {
                ImGui::SetNextWindowSize(ImVec2(1, 1));
                if (ImGui::BeginPopupModal(kPopup, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground)) {
                    ImGui::CloseCurrentPopup();
                    ImGui::EndPopup();
                }
            }
            whatsNew_.reset();
            redrawIn(0.0);
            return;
        }
        shown *= 1.0f - easeInOut(c);
    }
    // The membership card (Try it) or the Welcome back card is on top; this one waits behind it, closing (opening it
    // here would close the Welcome back card, unanswered).
    if (supportCard_ || recoveryCardShowing()) {
        pop.lastDrawnFrame = -1;
        return;
    }
    if (!ImGui::IsPopupOpen(kPopup)) {
        if (pop.lastDrawnFrame >= 0) logReopen(); // (something closed it: the log names the likeliest cause)
        ImGui::OpenPopup(kPopup);
    }
    if (t < 1.0f || pop.closing) redrawIn(0.0); // animated while it opens and closes (then while a card's hover eases)

    if (sheetCards()) { // a phone's window: the sheet (PhoneSheet.h), the same actions through the same handlers
        const whatsnew::Version& v = pop.version;
        bool notes = false, discord = false, membership = false;
        int tried = -1;
        PhoneSheet sheet;
        sheet.popup = kPopup;
        sheet.eyebrow = "SCULPTFORGE " + v.version + (!v.date.empty() && v.date != "unreleased" ? "  " + v.date : "");
        sheet.title = pop.title;
        sheet.body = [&] {
            const float rowH = ui::TouchHit(0.0f);
            if (!v.tagline.empty()) {
                ImGui::PushStyleColor(ImGuiCol_Text, theme::textDim);
                ImGui::TextWrapped("%s", v.tagline.c_str());
                ImGui::PopStyleColor();
            }
            for (size_t i = 0; i < v.cards.size(); ++i) {
                const whatsnew::Card& c = v.cards[i];
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();
                ImGui::PushFont(boldFont() ? boldFont() : ImGui::GetFont());
                ImGui::TextWrapped("%s", c.title.c_str());
                ImGui::PopFont();
                ImGui::TextWrapped("%s", c.line.c_str());
                if (c.action.empty()) continue;
                const std::string id = std::string(isGuideAction(c.action) ? "Read more" : "Try it") + "##whats_new.try." + std::to_string(i);
                if (ImGui::Button(id.c_str(), ImVec2(0.0f, rowH))) tried = int(i);
            }
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
            if (kSiteMembershipShown && pop.memberNote) {
                ImGui::PushStyleColor(ImGuiCol_Text, theme::textDim);
                ImGui::TextWrapped("%s", tr(kWhatsNewMemberNote));
                ImGui::PopStyleColor();
                membership = ImGui::Button((std::string(tr(kWhatsNewMemberLink)) + "##whats_new.membership").c_str(), ImVec2(0.0f, rowH));
            }
            notes = ImGui::Button(std::string("Full release notes##whats_new").c_str(), ImVec2(0.0f, rowH));
            discord = ImGui::Button((std::string(tr("Join the Discord")) + "##whats_new").c_str(), ImVec2(0.0f, rowH));
            if (pop.more > 0) {
                const std::string label = "and " + std::to_string(pop.more) + " more improvement" + (pop.more == 1 ? "" : "s") + "##whats_new.more";
                notes |= ImGui::Button(label.c_str(), ImVec2(0.0f, rowH));
            }
        };
        sheet.buttons = {{"Close##whats_new", false}};
        const int r = drawPhoneSheet(sheet);
        pop.lastDrawnFrame = -1; // (the painted card's lost-frame check doesn't apply to the sheet)
        pop.minContrast = 21.0f;
        pop.overflow = 0.0f;
        if (!pop.closing) {
            if (tried >= 0) {
                const std::string action = v.cards[size_t(tried)].action;
                closeWhatsNew();
                runWhatsNewAction(action);
            } else if (notes) {
                guide_.open("whats-new.md");
                closeWhatsNew();
            } else if (membership) {
                openSupportPage("whats-new");
            } else if (discord) {
                openDiscordPage();
            } else if (r == 0 || r == kPhoneSheetClose) {
                closeWhatsNew();
            }
        }
        return;
    }

    // What's New is the New role (Theme.h): the SculptForge orange in every look (the look's accent with Pop-up colours off).
    const ImVec4 bg = theme::shellBg, cardBg = theme::panelBg, raised = theme::header,
                 accent = theme::rolePopups ? theme::edge(theme::Role::New) : theme::accent;
    const ImVec4 ink = theme::textBright, body = theme::text, dim = theme::textDim, line = theme::text;

    // The pictures: a card's `image:` or `frames:` that loads (the guide's files are compiled into the app). Cards with
    // none (the releases since the art was put on hold) draw as words alone, not as a row of empty picture tiles.
    const whatsnew::Version& cardsOf = pop.version;
    const int n = int(cardsOf.cards.size());
    pop.pictures = pop.missing = 0;
    for (const whatsnew::Card& c : cardsOf.cards) {
        ImVec2 size;
        const bool declared = !c.frames.empty() || !c.image.empty();
        const bool loads = (!c.frames.empty() && guide_.image(c.frames, &size)) || (!c.image.empty() && guide_.image(c.image, &size));
        pop.pictures += loads ? 1 : 0;
        pop.missing += declared && !loads ? 1 : 0;
    }
    const bool textOnly = pop.pictures == 0;
    ImFont* titleFont = fontCardTitle_ ? fontCardTitle_ : ImGui::GetFont();
    ImFont* headFont = fontCardHead_ ? fontCardHead_ : boldFont();
    ImFont* bodyFont = fontCardBody_ ? fontCardBody_ : ImGui::GetFont();
    ImFont* boldUi = boldFont() ? boldFont() : ImGui::GetFont();
    ImFont* lineFont = pop.since.empty() ? bodyFont : boldUi; // (a card's line: bold after an update, where it is the news)

    // The cards' sizes at a scale K (logical px x K; the window is 920 wide): the small cards' row and, with no
    // pictures, the large card's height (its words and the Try it button).
    struct CardSizes {
        int rest = 0, cols = 1, rows = 0;
        float smallW = 0.0f, smallPic = 0.0f, smallH = 0.0f, heroFit = 0.0f;
    };
    auto cardSizes = [&](float kk) {
        const Painter pp{nullptr, kk};
        CardSizes z;
        const float innerW = (920.0f - 72.0f) * kk, gap = 16.0f * kk;
        z.rest = n - 1;
        z.cols = std::clamp(z.rest, 1, 4); // the small cards: up to 4 a row
        z.rows = z.rest > 0 ? (z.rest + z.cols - 1) / z.cols : 0;
        z.smallW = z.rest > 0 ? (innerW - gap * float(z.cols - 1)) / float(z.cols) : 0.0f;
        z.smallPic = z.rest > 0 && !textOnly ? std::min(z.smallW * 0.5f, 132.0f * kk) : 0.0f;
        float text = 0.0f; // the small cards' height: their tallest text
        for (int i = 1; i < n; ++i) {
            const auto& c = cardsOf.cards[size_t(i)];
            const float tw = z.smallW - 32.0f * kk;
            text = std::max(text, pp.measure(headFont, 16.0f, c.title.c_str(), tw).y + 6.0f * kk +
                                      pp.measure(lineFont, 13.5f, c.line.c_str(), tw).y);
        }
        // (words alone: a version tag above the title after an update, in the picture's place)
        const float tag = textOnly && !pop.since.empty() ? pp.measure(boldUi, 11.0f, "NEW").y + 8.0f * kk : 0.0f;
        const float top = textOnly ? 18.0f * kk + tag : z.smallPic + 16.0f * kk;
        z.smallH = z.rest > 0 ? top + text + 14.0f * kk + 30.0f * kk + 16.0f * kk : 0.0f;
        const auto& hero = cardsOf.cards[0];
        const float w = std::min(innerW - 56.0f * kk, 640.0f * kk);
        z.heroFit = pp.measure(boldUi, 11.0f, "NEW").y + 12.0f * kk + pp.measure(headFont, 24.0f, hero.title.c_str(), w).y + 10.0f * kk +
                    pp.measure(lineFont, 16.0f, hero.line.c_str(), w).y + 22.0f * kk + 32.0f * kk + 48.0f * kk;
        return z;
    };

    // Logical 920 x 660 (704 with the membership line), fitted to the window and the UI scale; scaled from 96 % while opening.
    // Words alone are shorter: the card is as tall as its cards (one more row scrolls, as with pictures).
    const float s = uiScale_;
    const ImVec2 view = io.DisplaySize;
    // (the membership line adds its own row under the cards: the card grows by it, so the cards keep their height)
    const float noteRow = pop.memberNote ? 44.0f : 0.0f;
    float logicalH = 660.0f + noteRow;
    if (textOnly) {
        const CardSizes z = cardSizes(1.0f);
        const float cards = z.heroFit + float(z.rows) * (z.smallH + 16.0f) + 10.0f; // (10: the measuring at another scale rounds)
        logicalH = std::clamp(124.0f + cards + 72.0f + noteRow, 380.0f + noteRow, logicalH);
    }
    const float fit = std::min({1.0f, (view.x - 32.0f * s) / (920.0f * s), (view.y - 32.0f * s) / (logicalH * s)});
    const float k = s * std::max(fit, 0.4f) * lerp(0.96f, 1.0f, shown);
    const ImVec2 size(920.0f * k, logicalH * k);
    const ImVec2 a(std::floor((view.x - size.x) * 0.5f), std::floor((view.y - size.y) * 0.5f));
    const ImVec2 b(a.x + size.x, a.y + size.y);
    const float radius = 18.0f * k, hair = std::max(1.0f, k);

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(view);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4(0, 0, 0, 0)); // (dimmed below, with the fade)
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav;
    const bool began = ImGui::BeginPopupModal(kPopup, nullptr, flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    if (!began) return;
    // ImGui hides a pop-up for the frame after it opens again (anything that closed it: a focus change, a press that
    // closes pop-ups; Begin hid it "while it measures"): its draw list is not drawn, so the card and its dim vanished for
    // one frame and the viewport showed alone (owner video 11-30, Windows). That frame goes to the foreground list.
    ImGuiWindow* self = ImGui::GetCurrentWindow();
    const bool hiddenByImGui = self->Hidden;
    ImDrawList* dl = hiddenByImGui ? ImGui::GetForegroundDrawList() : ImGui::GetWindowDrawList();
    const int frame = ImGui::GetFrameCount();
    if (pop.lastDrawnFrame >= 0) pop.lostFrames += std::max(0, frame - pop.lastDrawnFrame - 1); // (frames it drew nothing)
    pop.lastDrawnFrame = frame;
    pop.lastList = dl;
    pop.hiddenFrames += self->Hidden ? 1 : 0;
    Painter paint{dl, k};
    const float A = shown;
    float minContrast = 21.0f, rightMost = b.x, leftMost = a.x; // (what the frame drew: see WhatsNewPopup)

    // The app dimmed behind it; the card with a soft shadow, a hairline edge and an accent line across the top.
    dl->AddRectFilled(ImVec2(0, 0), view, col(0x060608, 0.72f * A));
    glow(dl, ImVec2(a.x, a.y + 16.0f * k), ImVec2(b.x, b.y + 16.0f * k), radius, 40.0f * k, ImVec4(0, 0, 0, 1), 0.9f * A, 10);
    glow(dl, a, b, radius, 90.0f * k, accent, 0.035f * A, 14);
    {
        const int v0 = dl->VtxBuffer.Size;
        // Opaque from the first frame to the last (owner video 11-30: the fade left the body see-through for a frame and the
        // sphere's circle showed through the hero and the cards): the dim behind it, its shadow and its contents fade in, and it fades out with them.
        dl->AddRectFilled(a, b, col(0xffffff, pop.closing ? A : 1.0f), radius);
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v0, dl->VtxBuffer.Size, a, ImVec2(a.x, a.y + size.y * 0.45f),
                                                      tc(mix(bg, accent, 0.06f), 1.0f), tc(bg, 1.0f));
    }
    dl->AddRect(a, b, tc(line, 0.10f * A), radius, 0, hair);
    {
        const float w = size.x * 0.32f, cx = a.x + size.x * 0.5f;
        dl->AddRectFilledMultiColor(ImVec2(cx - w, a.y), ImVec2(cx, a.y + 2.0f * k), tc(accent, 0.0f), tc(accent, 0.9f * A),
                                    tc(accent, 0.9f * A), tc(accent, 0.0f));
        dl->AddRectFilledMultiColor(ImVec2(cx, a.y), ImVec2(cx + w, a.y + 2.0f * k), tc(accent, 0.9f * A), tc(accent, 0.0f),
                                    tc(accent, 0.0f), tc(accent, 0.9f * A));
    }

    const whatsnew::Version& v = pop.version;
    const float pad = 36.0f * k;
    // Header: the bust, the eyebrow (version and date), the title and the tagline.
    {
        // The mark as tall as the text beside it (eyebrow to tagline), above the cards (they start at 124).
        const float m = 88.0f * k, y = a.y + 32.0f * k;
        markTile(dl, ImVec2(a.x + pad, a.y + 26.0f * k), m, A);
        const float x = a.x + pad + m + 20.0f * k;
        const std::string eyebrow = "SCULPTFORGE " + v.version;
        const float ew = paint.spaced(boldUi, 11.5f, ImVec2(x, y - 1.0f * k), tc(accent, A), eyebrow.c_str(), 1.8f);
        if (!v.date.empty() && v.date != "unreleased")
            paint.text(boldUi, 11.5f, ImVec2(x + ew + 12.0f * k, y - 1.0f * k), tc(dim, A), v.date.c_str());
        paint.text(titleFont, 30.0f, ImVec2(x, y + 15.0f * k), tc(ink, A), pop.title.c_str());
        if (!v.tagline.empty())
            paint.text(bodyFont, 15.5f, ImVec2(x, y + 55.0f * k), tc(dim, A), v.tagline.c_str(), b.x - pad - x - 40.0f * k);
    }

    // Close (top right).
    bool close = false;
    {
        const float d = ui::TouchHit(32.0f * k); // (a finger: the circle is the tap area)
        const ImVec2 c0(b.x - 20.0f * k - d, a.y + 20.0f * k);
        const ImVec2 c = ui::OnScreen(ImVec2(c0.x + d * 0.5f, c0.y + d * 0.5f), d); // (a card wider than a phone: its X stays on screen)
        ui::DismissHit("Close##whats_new.x", c, ImVec2(d, d)); // (a finger's 44 px, round the same circle)
        const bool hot = ImGui::IsItemHovered();
        close |= ImGui::IsItemClicked();
        dl->AddCircleFilled(c, d * 0.5f, tc(hot ? raised : bg, 0.9f * A));
        dl->AddCircle(c, d * 0.5f, tc(line, (hot ? 0.40f : 0.18f) * A), 0, hair);
        ui::DrawCloseGlyph(dl, c, ui::CloseGlyphHalf(5.5f * k, uiScale_), tc(ink, (hot ? 1.0f : 0.75f) * A), 1.6f * k);
    }

    // Keyboard: Tab / arrows move between the cards, Enter or Space tries the focused one, Esc closes.
    if (!pop.closing && n) {
        const bool back = ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_UpArrow) ||
                          (ImGui::IsKeyPressed(ImGuiKey_Tab) && io.KeyShift);
        const bool next = ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_DownArrow) ||
                          (ImGui::IsKeyPressed(ImGuiKey_Tab) && !io.KeyShift);
        if (next) pop.focus = pop.focus < 0 ? 0 : (pop.focus + 1) % n;
        if (back) pop.focus = pop.focus < 0 ? n - 1 : (pop.focus + n - 1) % n;
        pop.ensureFocus |= next || back;
    }
    int tried = -1;
    if (!pop.closing && pop.focus >= 0 &&
        (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) ||
         ImGui::IsKeyPressed(ImGuiKey_Space, false)))
        tried = pop.focus;

    // The cards: the first one large (picture left, words right), the others in a row below.
    const float barH = 72.0f * k;
    const float noteH = noteRow * k; // the membership line sits above the footer bar
    const float footerH = barH + noteH;
    const float top = a.y + 124.0f * k, bottom = b.y - footerH, innerW = size.x - pad * 2.0f, gap = 16.0f * k;
    const CardSizes z = cardSizes(k);
    const int rest = z.rest, cols = z.cols, rows = z.rows;
    const float smallW = z.smallW, smallPic = z.smallPic, smallH = z.smallH;
    // One row of small cards fits under the large one; more rows scroll (the large card keeps its own height). Words alone:
    // the large card is as tall as its words.
    const float heroH = textOnly ? z.heroFit
                                 : rows > 1 ? 230.0f * k : std::max(120.0f * k, (bottom - top) - (rest > 0 ? smallH + gap : 0.0f));
    const float contentH = heroH + float(rows) * (smallH + gap);
    const float maxScroll = std::max(0.0f, contentH - (bottom - top));
    const bool scrolls = maxScroll > 0.0f;
    const bool overCards = ImGui::IsMouseHoveringRect(ImVec2(a.x, top), ImVec2(b.x, bottom));
    auto cardRect = [&](int i, float rise, ImVec2& p0, ImVec2& p1) {
        const float y0 = top - pop.scroll * k;
        if (i == 0) {
            p0 = ImVec2(a.x + pad, y0 + rise);
            p1 = ImVec2(b.x - pad, y0 + heroH + rise);
        } else {
            const int col = (i - 1) % cols, row = (i - 1) / cols;
            p0 = ImVec2(a.x + pad + float(col) * (smallW + gap), y0 + heroH + gap + float(row) * (smallH + gap) + rise);
            p1 = ImVec2(p0.x + smallW, p0.y + smallH);
        }
    };
    if (scrolls && !pop.closing) {
        if (overCards && io.MouseWheel != 0.0f) pop.scroll -= io.MouseWheel * 70.0f;
        if (pop.ensureFocus && pop.focus >= 0) { // the keyboard's card scrolls into view
            ImVec2 p0, p1;
            pop.scroll = std::min(pop.scroll, maxScroll / k); // (positions below use the clamped value)
            cardRect(pop.focus, 0.0f, p0, p1);
            if (p1.y > bottom) pop.scroll += (p1.y - bottom + gap) / k;
            else if (p0.y < top) pop.scroll -= (top - p0.y + gap) / k;
        }
        redrawIn(0.0);
    }
    pop.ensureFocus = false;
    pop.scroll = scrolls ? std::clamp(pop.scroll, 0.0f, maxScroll / k) : 0.0f;
    if (scrolls) {
        ImGui::PushClipRect(ImVec2(a.x, top - 4.0f * k), ImVec2(b.x, bottom), true);
        if (hiddenByImGui) dl->PushClipRect(ImVec2(a.x, top - 4.0f * k), ImVec2(b.x, bottom), true); // (ImGui's clips its own list)
    }

    auto tryButton = [&](const whatsnew::Card& c, int i, ImVec2 at, bool primary, float appear) {
        const bool guideLink = isGuideAction(c.action);
        const char* label = guideLink ? "Read more" : "Try it";
        const std::string id = std::string(label) + "##whats_new.try." + std::to_string(i);
        const ImVec2 ls = paint.measure(boldUi, 14.0f, label);
        const float arrow = 14.0f * k;
        const ImVec2 c1(at.x + ls.x + arrow + 34.0f * k, at.y + 32.0f * k);
        rightMost = std::max(rightMost, c1.x);
        // (a button scrolled out of the cards' area is only drawn: a clipped one would still take the click meant for the footer)
        const bool usable = !scrolls || (at.y >= top && c1.y <= bottom);
        bool hot = false, held = false;
        if (usable) {
            ImGui::SetCursorScreenPos(at);
            ImGui::InvisibleButton(id.c_str(), ImVec2(c1.x - at.x, c1.y - at.y));
            hot = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
            if (ImGui::IsItemClicked()) tried = i;
        }
        if (primary) {
            glow(dl, at, c1, 16.0f * k, 10.0f * k, accent, (hot ? 0.8f : 0.45f) * appear, 6);
            dl->AddRectFilled(at, c1, tc(held ? accent : hot ? theme::accentHover : accent, appear), 16.0f * k);
        } else {
            dl->AddRectFilled(at, c1, tc(held ? theme::buttonPressed : hot ? theme::buttonHover : theme::button, appear), 16.0f * k);
            dl->AddRect(at, c1, tc(hot ? accent : line, (hot ? 0.8f : 0.16f) * appear), 16.0f * k, 0, hair);
        }
        // The label on the orange: near-black or white, whichever reads on it and on its hover (white was 2:1 on the orange).
        const ImVec4 onAccent = theme::textOnFills(accent, theme::accentHover);
        if (primary) minContrast = std::min({minContrast, theme::contrastRatio(onAccent, accent), theme::contrastRatio(onAccent, theme::accentHover)});
        const ImU32 fg = tc(primary ? onAccent : ink, appear);
        const float ty = std::floor((at.y + c1.y - ls.y) * 0.5f);
        paint.text(boldUi, 14.0f, ImVec2(at.x + 15.0f * k, ty), fg, label);
        const float ax = at.x + 15.0f * k + ls.x + 8.0f * k + (hot ? 2.0f * k : 0.0f), ay = (at.y + c1.y) * 0.5f;
        dl->AddLine(ImVec2(ax, ay), ImVec2(ax + arrow * 0.7f, ay), fg, 1.6f * k);
        dl->AddLine(ImVec2(ax + arrow * 0.7f - 4.0f * k, ay - 4.0f * k), ImVec2(ax + arrow * 0.7f, ay), fg, 1.6f * k);
        dl->AddLine(ImVec2(ax + arrow * 0.7f - 4.0f * k, ay + 4.0f * k), ImVec2(ax + arrow * 0.7f, ay), fg, 1.6f * k);
    };
    auto picture = [&](const whatsnew::Card& c, ImVec2 p0, ImVec2 p1, ImDrawFlags corners, float appear) {
        ImVec2 texSize;
        // A clip (frames:): one picture of COLS x ROWS frames, played in a loop while the window is open.
        ImTextureID tex = c.frames.empty() ? ImTextureID(0) : guide_.image(c.frames, &texSize);
        if (tex) {
            const int count = c.frameCols * c.frameRows;
            const int frame = int((nowSeconds() - pop.openedAt) * c.frameFps) % count;
            const ImVec2 cell(1.0f / float(c.frameCols), 1.0f / float(c.frameRows));
            const ImVec2 f0(float(frame % c.frameCols) * cell.x, float(frame / c.frameCols) * cell.y);
            const ImVec2 f1(f0.x + cell.x, f0.y + cell.y);
            // Fitted, not cropped (a clip's labels sit at its edges): letterboxed on the clips' own dark grey.
            const float aspect = texSize.x * cell.x / std::max(1.0f, texSize.y * cell.y);
            const float bw = p1.x - p0.x, bh = p1.y - p0.y;
            const float w = std::min(bw, bh * aspect), h = w / aspect;
            const ImVec2 q0(std::floor(p0.x + (bw - w) * 0.5f), std::floor(p0.y + (bh - h) * 0.5f));
            dl->AddRectFilled(p0, p1, col(0x2e2e2e, appear), 12.0f * k, corners);
            if (w >= bw - 1.0f && h >= bh - 1.0f)
                dl->AddImageRounded(tex, p0, p1, f0, f1, col(0xffffff, appear), 12.0f * k, corners);
            else
                dl->AddImage(tex, q0, ImVec2(q0.x + w, q0.y + h), f0, f1, col(0xffffff, appear));
            redrawIn(1.0 / double(c.frameFps));
            return;
        }
        tex = c.image.empty() ? ImTextureID(0) : guide_.image(c.image, &texSize);
        if (!tex) { // no picture: a quiet tile with the bust
            dl->AddRectFilled(p0, p1, tc(raised, appear), 12.0f * k, corners);
            const float m = std::min(p1.x - p0.x, p1.y - p0.y) * 0.3f;
            brand::bust(dl, ImVec2((p0.x + p1.x - m) * 0.5f, (p0.y + p1.y - m) * 0.5f), m, 0.6f * appear);
            return;
        }
        ImVec2 uv0, uv1;
        coverUv(texSize.x / std::max(1.0f, texSize.y), (p1.x - p0.x) / std::max(1.0f, p1.y - p0.y), uv0, uv1);
        dl->AddImageRounded(tex, p0, p1, uv0, uv1, col(0xffffff, appear), 12.0f * k, corners);
    };

    for (int i = 0; i < n; ++i) {
        const whatsnew::Card& c = v.cards[size_t(i)];
        const float appear = easeOut((t - 0.05f - 0.05f * float(i)) / 0.22f) * A;
        const float rise = (1.0f - appear) * 14.0f * k - pop.hover[size_t(i)] * 3.0f * k;
        ImVec2 p0, p1;
        cardRect(i, rise, p0, p1);
        rightMost = std::max(rightMost, p1.x), leftMost = std::min(leftMost, p0.x);
        const float r = 14.0f * k;
        const bool focused = pop.focus == i;
        const bool cardHot = ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(p0, p1);
        if (cardHot && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) pop.focus = i;
        const float target = cardHot || focused ? 1.0f : 0.0f;
        pop.hover[size_t(i)] = lerp(pop.hover[size_t(i)], target, 1.0f - std::exp(-dt * 12.0f));
        if (std::abs(pop.hover[size_t(i)] - target) > 0.01f) redrawIn(0.0);
        const float h = pop.hover[size_t(i)];
        glow(dl, ImVec2(p0.x, p0.y + 6.0f * k), ImVec2(p1.x, p1.y + 6.0f * k), r, 16.0f * k, ImVec4(0, 0, 0, 1),
             (0.45f + 0.2f * h) * appear, 6);
        {
            const int v0 = dl->VtxBuffer.Size;
            dl->AddRectFilled(p0, p1, col(0xffffff, appear), r);
            ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v0, dl->VtxBuffer.Size, p0, ImVec2(p0.x, p1.y),
                                                          tc(mix(raised, accent, i == 0 ? 0.07f : 0.0f), 1.0f), tc(cardBg, 1.0f));
        }
        if (i == 0) { // picture left, the words on the right
            const float picH = p1.y - p0.y, picW = textOnly ? 0.0f : std::min(picH * 600.0f / 340.0f, (p1.x - p0.x) * 0.58f);
            if (!textOnly) picture(c, p0, ImVec2(p0.x + picW, p1.y), ImDrawFlags_RoundCornersLeft, appear);
            const float x = p0.x + picW + 28.0f * k, w = textOnly ? std::min(p1.x - x - 28.0f * k, 640.0f * k) : p1.x - x - 28.0f * k;
            const float textH = paint.measure(boldUi, 11.0f, "NEW").y + 12.0f * k + paint.measure(headFont, 24.0f, c.title.c_str(), w).y +
                                10.0f * k + paint.measure(lineFont, 16.0f, c.line.c_str(), w).y + 22.0f * k + 32.0f * k;
            float y = std::floor(p0.y + std::max(20.0f * k, (picH - textH) * 0.5f));
            const std::string tag = pop.since.empty() ? "NEW" : "NEW IN " + pop.cardVersions[size_t(i)];
            paint.spaced(boldUi, 11.0f, ImVec2(x, y), tc(accent, appear), tag.c_str(), 1.8f);
            y += paint.measure(boldUi, 11.0f, "NEW").y + 12.0f * k;
            y += paint.text(headFont, 24.0f, ImVec2(x, y), tc(ink, appear), c.title.c_str(), w).y + 10.0f * k;
            y += paint.text(lineFont, 16.0f, ImVec2(x, y), tc(pop.since.empty() ? body : ink, appear), c.line.c_str(), w).y + 22.0f * k;
            tryButton(c, i, ImVec2(x, y), true, appear);
        } else { // picture on top
            if (!textOnly) picture(c, p0, ImVec2(p1.x, p0.y + smallPic), ImDrawFlags_RoundCornersTop, appear);
            const float x = p0.x + 16.0f * k, w = smallW - 32.0f * k;
            float y = p0.y + (textOnly ? 18.0f * k : smallPic + 16.0f * k);
            if (textOnly && !pop.since.empty()) { // which version it came with, where a picture's badge would be
                paint.spaced(boldUi, 11.0f, ImVec2(x, y), tc(accent, appear), pop.cardVersions[size_t(i)].c_str(), 1.8f);
                y += paint.measure(boldUi, 11.0f, "NEW").y + 8.0f * k;
            }
            y += paint.text(headFont, 16.0f, ImVec2(x, y), tc(ink, appear), c.title.c_str(), w).y + 6.0f * k;
            paint.text(lineFont, 13.5f, ImVec2(x, y), tc(pop.since.empty() ? dim : body, appear), c.line.c_str(), w);
            tryButton(c, i, ImVec2(x, p1.y - 16.0f * k - 30.0f * k), !pop.since.empty(), appear);
            if (!pop.since.empty() && !textOnly) { // which version it came with
                const std::string& ver = pop.cardVersions[size_t(i)];
                const ImVec2 ts = paint.measure(boldUi, 11.0f, ver.c_str());
                const ImVec2 q0(p0.x + 10.0f * k, p0.y + 10.0f * k), q1(q0.x + ts.x + 16.0f * k, q0.y + ts.y + 8.0f * k);
                dl->AddRectFilled(q0, q1, col(0x060608, 0.72f * appear), 10.0f * k);
                paint.text(boldUi, 11.0f, ImVec2(q0.x + 8.0f * k, q0.y + 4.0f * k), tc(accent, appear), ver.c_str());
            }
        }
        dl->AddRect(p0, p1, focused ? tc(accent, appear) : tc(cardHot ? accent : line, (cardHot ? 0.45f : 0.10f) * appear), r, 0,
                    (focused ? 2.0f : 1.0f) * k);
    }

    if (scrolls) { // a thin bar on the right shows there is more below
        ImGui::PopClipRect();
        if (hiddenByImGui) dl->PopClipRect();
        const float trackH = bottom - top, barH = std::max(30.0f * k, trackH * trackH / contentH);
        const float y = top + (trackH - barH) * (pop.scroll * k / maxScroll);
        dl->AddRectFilled(ImVec2(b.x - 16.0f * k, y), ImVec2(b.x - 12.0f * k, y + barH), tc(line, 0.28f * A), 2.0f * k);
    }

    // Footer: the full release notes and the Discord on the left, Close on the right.
    const float fy = b.y - barH * 0.5f;
    const float fa = easeOut((t - 0.12f) / 0.2f) * A;
    dl->AddLine(ImVec2(a.x + pad, b.y - footerH), ImVec2(b.x - pad, b.y - footerH), tc(line, 0.08f * fa), hair);
    auto pill = [&](const char* label, const char* id, float x, bool primary, float cy = -1.0f, bool dismiss = false) {
        const float py = cy < 0.0f ? fy : cy;
        const ImVec2 ls = paint.measure(boldUi, 14.0f, label);
        const ImVec2 c0(x, py - 17.0f * k), c1(x + ls.x + 36.0f * k, py + 17.0f * k);
        rightMost = std::max(rightMost, c1.x), leftMost = std::min(leftMost, c0.x);
        if (dismiss) ui::DismissHit(id, ImVec2((c0.x + c1.x) * 0.5f, (c0.y + c1.y) * 0.5f), ImVec2(c1.x - c0.x, c1.y - c0.y));
        else {
            ImGui::SetCursorScreenPos(c0);
            ImGui::InvisibleButton(id, ImVec2(c1.x - c0.x, c1.y - c0.y));
        }
        const bool hot = ImGui::IsItemHovered();
        if (primary) {
            dl->AddRectFilled(c0, c1, tc(hot ? theme::buttonHover : theme::button, fa), 17.0f * k);
            dl->AddRect(c0, c1, tc(hot ? accent : line, (hot ? 0.7f : 0.22f) * fa), 17.0f * k, 0, hair);
        } else if (hot) {
            dl->AddRectFilled(c0, c1, tc(theme::button, 0.6f * fa), 17.0f * k);
        }
        paint.text(boldUi, 14.0f, ImVec2(std::floor(c0.x + 18.0f * k), std::floor(py - ls.y * 0.5f)), tc(primary || hot ? ink : body, fa),
                   label);
        return std::pair<float, bool>(c1.x - c0.x, ImGui::IsItemClicked());
    };
    bool notes = false, discord = false, membership = false;
    if (kSiteMembershipShown && pop.memberNote) { // one quiet line and a link to the membership page (never a checkout); Close ends it
        const float cy = b.y - barH - noteH * 0.5f;
        const char* link = tr(kWhatsNewMemberLink);
        const float lw = paint.measure(boldUi, 14.0f, link).x + 36.0f * k, tw = size.x - pad * 2.0f - lw - 24.0f * k;
        // (the UI font, not the card's Latin-only body font: the line is translated, so it needs the CJK glyphs)
        ImFont* noteFont = ImGui::GetFont();
        const ImVec2 ts = paint.measure(noteFont, 14.0f, tr(kWhatsNewMemberNote), tw);
        paint.text(noteFont, 14.0f, ImVec2(a.x + pad, std::floor(cy - ts.y * 0.5f)), tc(dim, fa), tr(kWhatsNewMemberNote), tw);
        membership = pill(link, "Membership##whats_new.membership", b.x - pad - lw, false, cy).second;
    }
    float leftEnd = 0.0f, footerOverlap = 0.0f;
    {
        float x = a.x + pad - 18.0f * k;
        const auto [w0, n0] = pill("Full release notes", "Full release notes##whats_new", x, false);
        notes = n0;
        x += w0 + 4.0f * k;
        const auto [w1, d1] = pill("Join the Discord", "Join the Discord##whats_new", x, false);
        discord = d1;
        if (pop.more > 0) { // the rest of the improvements since SINCE: the chapter
            const std::string label = "and " + std::to_string(pop.more) + " more improvement" + (pop.more == 1 ? "" : "s");
            const std::string id = label + "##whats_new.more";
            notes |= pill(label.c_str(), id.c_str(), x + w1 + 4.0f * k, false).second;
        }
        const ImVec2 cs = paint.measure(boldUi, 14.0f, "Close");
        const float closeX = b.x - pad - cs.x - 36.0f * k;
        close |= pill("Close", "Close##whats_new", closeX, true, -1.0f, true).second;
        leftEnd = x + w1; // (the "and N more" link, when shown, is the last of the left links)
        if (pop.more > 0) {
            const std::string label = "and " + std::to_string(pop.more) + " more improvement" + (pop.more == 1 ? "" : "s");
            leftEnd += 4.0f * k + paint.measure(boldUi, 14.0f, label.c_str()).x + 36.0f * k;
        }
        footerOverlap = std::max(0.0f, leftEnd - closeX);
    }
    pop.minContrast = minContrast;
    pop.overflow = std::max({0.0f, rightMost - view.x, -leftMost, footerOverlap}) / k;

    if (!pop.closing) {
        if (tried >= 0) {
            const std::string action = v.cards[size_t(tried)].action;
            closeWhatsNew();
            runWhatsNewAction(action);
        } else if (notes) {
            guide_.open("whats-new.md");
            closeWhatsNew();
        } else if (membership) {
            openSupportPage("whats-new"); // the membership page; stays open (Close ends the ask)
        } else if (discord) {
            openDiscordPage(); // stays open
        } else if (close || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            closeWhatsNew();
        } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImRect(a, b).Contains(io.MousePos) && t > 0.3f) {
            closeWhatsNew(); // a click outside the card
        }
    }
    ImGui::EndPopup();
}

} // namespace sf
