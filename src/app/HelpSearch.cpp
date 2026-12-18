// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/HelpSearch.h"

#include "app/App.h"
#include "app/CommandPalette.h"
#include "app/I18n.h"
#include "app/Theme.h"
#include "app/Palettes.h"
#include "app/Shell.h"
#include "app/Ui.h"
#include "core/Guide.h"

#include <IconsLucide.h>
#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <set>

namespace sf {

// The embedded synonym files (CMakeLists.txt, from docs/help-search).
namespace assets {
#define SF_HELP_SYN(sym) extern const unsigned char sym[]; extern const unsigned long long sym##_size;
SF_HELP_SYN(helpSynEn) SF_HELP_SYN(helpSynEs) SF_HELP_SYN(helpSynZhTW) SF_HELP_SYN(helpSynZhCN) SF_HELP_SYN(helpSynJa)
SF_HELP_SYN(helpSynIt) SF_HELP_SYN(helpSynPtBR) SF_HELP_SYN(helpSynFr) SF_HELP_SYN(helpSynDe) SF_HELP_SYN(helpSynRu)
SF_HELP_SYN(helpSynKo)
#undef SF_HELP_SYN
} // namespace assets

namespace {

// One-shot commands that are harmless: Do it may run them from the result row. Nothing here deletes, replaces or sends
// anything, and each is one undo step, a toggle or a view change.
constexpr const char* kDoIt[] = {
    "edit.undo",       "edit.redo",           "view.frame",       "view.frame_scene",  "view.reset",
    "view.wireframe",  "view.xray",           "transform.symmetry_x", "view.front",    "view.top",
    "view.right",      "view.left",           "view.back",        "view.three_quarter", "view.silhouette", "file.save",
};

bool isDoIt(const std::string& id) {
    for (const char* s : kDoIt)
        if (id == s) return true;
    return false;
}

std::string trimmed(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    return s.substr(a);
}

// The first sentence of a description, short enough for one line of a result.
std::string firstSentence(const std::string& text, size_t maxChars = 110) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        out += text[i];
        if ((text[i] == '.' || text[i] == '!' || text[i] == '?') && (i + 1 == text.size() || text[i + 1] == ' ')) break;
    }
    out = trimmed(out);
    if (out.size() > maxChars) { // cut at a word, never in the middle of a UTF-8 letter
        size_t cut = out.rfind(' ', maxChars);
        if (cut == std::string::npos || cut < maxChars / 2) {
            cut = maxChars;
            while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;
        }
        out = out.substr(0, cut) + "...";
    }
    return out;
}

std::string firstKey(const std::string& shortcut) {
    const size_t slash = shortcut.find(" / ");
    return slash == std::string::npos ? shortcut : shortcut.substr(0, slash);
}

bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
    return true;
}

std::vector<std::string> splitPath(const std::string& path) {
    std::vector<std::string> out;
    for (size_t at = 0; at <= path.size();) {
        size_t end = path.find(" > ", at);
        if (end == std::string::npos) end = path.size();
        out.push_back(path.substr(at, end - at));
        at = end + 3;
    }
    return out;
}

// The palette a path such as "Tool > Geometry" starts in.
const PaletteDef* paletteByName(const std::string& path) {
    if (path.empty()) return nullptr;
    const std::vector<std::string> parts = splitPath(path);
    int count = 0;
    const PaletteDef* list = palettes(count);
    for (int i = 0; i < count; ++i)
        if (iequals(list[i].name, parts[0])) return &list[i];
    return nullptr;
}

// The embedded synonym file of a language code ("en", "pt-BR"), or nullptr.
const char* fileText(const std::string& code, size_t& size) {
#define SF_HELP_FILE(c, sym) if (code == c) { size = size_t(assets::sym##_size); return reinterpret_cast<const char*>(assets::sym); }
    SF_HELP_FILE("en", helpSynEn) SF_HELP_FILE("es", helpSynEs) SF_HELP_FILE("zh-TW", helpSynZhTW) SF_HELP_FILE("zh-CN", helpSynZhCN)
    SF_HELP_FILE("ja", helpSynJa) SF_HELP_FILE("it", helpSynIt) SF_HELP_FILE("pt-BR", helpSynPtBR) SF_HELP_FILE("fr", helpSynFr)
    SF_HELP_FILE("de", helpSynDe) SF_HELP_FILE("ru", helpSynRu) SF_HELP_FILE("ko", helpSynKo)
#undef SF_HELP_FILE
    return nullptr;
}

} // namespace

// The bundled index: the plain-word phrases first, then the action registry, then the guide's own text.
class BundledProvider : public HelpSearchProvider {
public:
    explicit BundledProvider(HelpSearch& owner) : owner_(owner) {}
    const char* name() const override { return "bundled"; }

    void search(App& app, const HelpQuery& q, std::vector<HelpRow>& out) override {
        const std::string code = languageCode(language());
        const helpsearch::Synonyms* mine = owner_.synonyms(code);
        const helpsearch::Synonyms* english = owner_.synonyms("en");
        if (mine) {
            for (const helpsearch::Hit& h : helpsearch::lookup(q.text, *mine, english == mine ? nullptr : english, 12)) {
                HelpRow r;
                if (h.target.kind == helpsearch::Target::Kind::Action) {
                    if (!actionRow(app, h.target.id, r)) continue;
                } else if (!guideRow(app, h.target.id, h.target.anchor, r)) {
                    continue;
                }
                r.score = 2000 + h.score;
                r.source = "words";
                out.push_back(std::move(r));
            }
        }
        // The action registry, by the words that carry meaning: labels (this language and English), menu paths and ids first;
        // a word that is only inside a description makes a weak answer, kept to two and only when nothing else answers.
        refreshIndex(app);
        const std::vector<std::string> ws = helpsearch::words(q.content);
        std::vector<std::pair<int, size_t>> strong, weakHits;
        for (size_t e = 0; e < index_.size(); ++e) {
            const Entry& en = index_[e];
            int total = 0, inName = 0, inDesc = 0;
            for (const std::string& w : ws) {
                if (w.size() < 2) continue;
                const size_t at = en.name.find(w);
                if (at != std::string::npos) {
                    ++inName;
                    total += (at == 0 || en.name[at - 1] == ' ' ? 40 : 15) + (en.title.find(w) != std::string::npos ? 30 : 0);
                } else if (en.desc.find(w) != std::string::npos) {
                    ++inDesc;
                    total += 5;
                } else {
                    total = -1;
                    break;
                }
            }
            if (total < 0 || inName + inDesc == 0) continue;
            if (inName > 0 && inDesc == 0) strong.emplace_back(total - int(en.title.size() / 4) + (en.title == q.content ? 100 : 0), e);
            else if (out.empty()) weakHits.emplace_back(total, e);
        }
        auto byScore = [](const auto& x, const auto& y) { return x.first > y.first; };
        std::stable_sort(strong.begin(), strong.end(), byScore);
        std::stable_sort(weakHits.begin(), weakHits.end(), byScore);
        if (strong.empty() && out.empty() && ws.size() > 1) { // a long phrase that matched nothing whole: its longest words alone
            std::vector<std::string> longest = ws;
            std::sort(longest.begin(), longest.end(), [](const std::string& x, const std::string& y) { return x.size() > y.size(); });
            for (size_t i = 0; i < longest.size() && i < 2 && longest[i].size() >= 4; ++i)
                for (size_t e = 0; e < index_.size(); ++e)
                    if (index_[e].name.find(longest[i]) != std::string::npos) strong.emplace_back(10 - int(i), e);
        }
        int rank = 0;
        for (const auto& [score, e] : strong) {
            if (rank >= 8) break;
            HelpRow r;
            if (!actionRow(app, index_[e].id, r)) continue;
            r.score = 1000 - 10 * rank++;
            r.source = "actions";
            out.push_back(std::move(r));
        }
        int weak = 0;
        for (const auto& [score, e] : weakHits) {
            if (weak >= 2) break;
            HelpRow r;
            if (!actionRow(app, index_[e].id, r)) continue;
            r.score = 300 - 10 * weak++;
            r.source = "actions-weak";
            out.push_back(std::move(r));
        }
        int g = 0;
        const size_t answers = out.size(); // the guide's own text adds to a thin answer; a section's title always counts
        for (const UserGuide::Section& s : app.guide_.searchSections(q.content, 6)) {
            if (g >= 3 || (!s.heading && answers >= 4)) continue;
            HelpRow r;
            if (!guideRow(app, s.file, s.anchor, r)) continue;
            if (!s.snippet.empty()) r.line = firstSentence(s.snippet);
            r.score = 500 - 10 * g++;
            r.source = "guide";
            out.push_back(std::move(r));
        }
    }

    static bool actionRow(App& app, const std::string& id, HelpRow& r) {
        const Action* a = app.actions_.find(id);
        if (!a || !a->run || a->label.empty()) return false;
        r.actionId = a->id;
        r.title = trAction(a->id, a->label);
        std::string desc = a->description;
        if (desc.empty() && !a->command.empty())
            if (const Command* c = app.commands_.find(a->command)) desc = c->description;
        r.line = firstSentence(tr(desc));
        r.path = trPath(a->palette);
        r.key = firstKey(app.actions_.shortcutText(a->id));
        r.doIt = isDoIt(a->id) && (!a->enabled || a->enabled());
        r.showMe = paletteByName(a->palette) != nullptr;
        r.guide = UserGuide::chapterFor(a->palette, a->id);
        return true;
    }

    static bool guideRow(App& app, const std::string& file, const std::string& anchor, HelpRow& r) {
        std::string title, line, chapter;
        if (!app.guide_.describe(file, anchor, title, line, &chapter)) return false;
        r.title = title;
        r.line = firstSentence(line);
        r.path = std::string(tr("User Guide")) + " > " + chapter;
        r.guide = anchor.empty() ? file : file + "#" + anchor;
        return true;
    }

private:
    // One entry per listed action, lower case, made again when the actions or the language change.
    struct Entry {
        std::string id, title, name, desc; // name: title + English label + paths + id
    };
    void refreshIndex(App& app) {
        const unsigned rev = app.actions_.revision();
        const Language lang = language();
        if (rev == indexRevision_ && lang == indexLanguage_ && !index_.empty()) return;
        indexRevision_ = rev;
        indexLanguage_ = lang;
        index_.clear();
        std::set<std::string> covered; // a command another action already runs is listed once, under that action
        for (const Action& a : app.actions_.all())
            if (!a.command.empty() && a.id != "cmd." + a.command) covered.insert(a.command);
        for (const Action& a : app.actions_.all()) {
            if (!a.run || a.label.empty() || (a.id.rfind("cmd.", 0) == 0 && covered.count(a.command))) continue;
            Entry e;
            e.id = a.id;
            e.title = helpsearch::lowerUtf8(trAction(a.id, a.label));
            e.name = e.title + " " + helpsearch::lowerUtf8(a.label) + " " + helpsearch::lowerUtf8(trPath(a.palette)) + " " +
                     helpsearch::lowerUtf8(a.palette) + " " + helpsearch::lowerUtf8(a.id);
            std::string desc = a.description;
            if (desc.empty() && !a.command.empty())
                if (const Command* c = app.commands_.find(a.command)) desc = c->description;
            e.desc = helpsearch::lowerUtf8(tr(desc));
            index_.push_back(std::move(e));
        }
    }
    HelpSearch& owner_;
    std::vector<Entry> index_;
    unsigned indexRevision_ = ~0u;
    Language indexLanguage_ = Language::English;
};

HelpSearch::HelpSearch() { providers_.push_back(std::make_unique<BundledProvider>(*this)); }
HelpSearch::~HelpSearch() = default;

void HelpSearch::addProvider(std::unique_ptr<HelpSearchProvider> provider) {
    if (provider) providers_.push_back(std::move(provider));
}

std::vector<std::string> HelpSearch::languageCodes() {
    std::vector<std::string> codes;
    for (int i = 0; i < kLanguageCount; ++i) codes.push_back(languageCode(Language(i)));
    return codes;
}

const helpsearch::Synonyms* HelpSearch::synonyms(const std::string& code) {
    auto it = synonyms_.find(code);
    if (it == synonyms_.end()) { // read once, on first use: no cost until someone searches
        size_t size = 0;
        const char* data = fileText(code, size);
        helpsearch::Synonyms syn;
        if (data) syn = helpsearch::parseSynonyms(std::string_view(data, size));
        syn.language = code;
        it = synonyms_.emplace(code, std::move(syn)).first;
        if (!data) it->second.language.clear();
    }
    return it->second.language.empty() ? nullptr : &it->second;
}

std::vector<HelpRow> HelpSearch::search(App& app, const std::string& text) {
    HelpQuery q;
    q.text = trimmed(text);
    if (q.text.empty()) return {};
    const helpsearch::Synonyms* mine = synonyms(languageCode(language()));
    const helpsearch::Synonyms* english = synonyms("en");
    if (mine) q.language = mine->stop;
    if (english) q.language.insert(q.language.end(), english->stop.begin(), english->stop.end());
    for (const std::string& w : helpsearch::words(q.text, q.language)) q.content += (q.content.empty() ? "" : " ") + w;
    if (q.content.empty()) q.content = q.text;
    std::vector<HelpRow> all;
    for (auto& p : providers_) p->search(app, q, all);
    std::stable_sort(all.begin(), all.end(), [](const HelpRow& a, const HelpRow& b) { return a.score > b.score; });
    std::vector<HelpRow> out;
    std::set<std::string> seen;
    int guideRows = 0;
    for (HelpRow& r : all) {
        const std::string key = r.actionId.empty() ? "g:" + r.guide : "a:" + r.actionId;
        if (!seen.insert(key).second) continue;
        if (r.actionId.empty()) ++guideRows;
        out.push_back(std::move(r));
    }
    if (out.size() > kMaxRows) { // keep room for the guide: its best row replaces the last action row
        if (guideRows > 0 && std::none_of(out.begin(), out.begin() + long(kMaxRows), [](const HelpRow& r) { return r.actionId.empty(); })) {
            auto g = std::find_if(out.begin(), out.end(), [](const HelpRow& r) { return r.actionId.empty(); });
            std::swap(out[kMaxRows - 1], *g);
        }
        out.resize(kMaxRows);
    }
    return out;
}

std::vector<HelpRow> HelpSearch::startingPoints(App& app) {
    std::vector<HelpRow> out;
    for (const char* id : {"brush.move", "brush.smooth", "edit.undo", "file.save"}) {
        HelpRow r;
        if (BundledProvider::actionRow(app, id, r)) {
            r.source = "start";
            out.push_back(std::move(r));
        }
    }
    HelpRow r; // Orbit and zoom: the guide
    if (BundledProvider::guideRow(app, "navigation.md", "", r)) {
        r.source = "start";
        out.push_back(std::move(r));
    }
    return out;
}

std::string HelpSearch::text(const std::vector<HelpRow>& rows) {
    if (rows.empty()) return "No match. Try shorter words, or a menu name like Mask or Save.";
    std::string out;
    int n = 0;
    for (const HelpRow& r : rows) {
        out += std::to_string(++n) + ". " + r.title;
        if (!r.line.empty()) out += ": " + r.line;
        if (!r.path.empty()) out += "\n   where: " + r.path;
        if (!r.key.empty()) out += "\n   key: " + r.key;
        if (!r.actionId.empty()) out += "\n   action: " + r.actionId + (r.doIt ? " (Do it)" : "");
        if (!r.guide.empty()) out += "\n   guide: " + r.guide;
        out += "\n";
    }
    return out;
}

std::vector<std::string> HelpSearch::brokenTargets(App& app) {
    std::vector<std::string> bad;
    for (const std::string& code : languageCodes()) {
        const helpsearch::Synonyms* syn = synonyms(code);
        if (!syn) {
            bad.push_back(code + ": no synonym file");
            continue;
        }
        for (const helpsearch::Row& row : syn->rows)
            for (const std::string& t : row.targets) {
                const helpsearch::Target target = helpsearch::parseTarget(t);
                bool ok = false;
                if (target.kind == helpsearch::Target::Kind::Action) ok = app.actions_.find(target.id) != nullptr;
                else if (target.kind == helpsearch::Target::Kind::Guide) {
                    std::string title, line;
                    ok = app.guide_.describe(target.id, target.anchor, title, line);
                }
                if (!ok) bad.push_back(code + ": " + t);
            }
    }
    for (const char* id : kDoIt)
        if (!app.actions_.find(id)) bad.push_back(std::string("Do it: ") + id);
    return bad;
}

void HelpSearch::requestFocus(const std::string& id) {
    Box& b = boxes_[id];
    b.focus = true;
    b.focusDone = false;
}

void HelpSearch::reset(const std::string& id) {
    Box& b = boxes_[id];
    b.text[0] = 0;
    b.selected = 0;
    b.lastText.clear();
    b.rows.clear();
    b.focusDone = false;
}

bool HelpSearch::fieldHasKeyboard(const std::string& id) const {
    const auto it = boxes_.find(id);
    return it != boxes_.end() && it->second.focused;
}

size_t HelpSearch::rowCount(const std::string& id) const {
    const auto it = boxes_.find(id);
    return it == boxes_.end() ? 0 : it->second.rows.size();
}

std::string HelpSearch::queryOf(const std::string& id) const {
    const auto it = boxes_.find(id);
    return it == boxes_.end() ? std::string() : trimmed(it->second.text);
}

void HelpSearch::setQuery(const std::string& id, const std::string& text) {
    Box& b = boxes_[id];
    std::snprintf(b.text, sizeof(b.text), "%s", text.c_str());
    b.selected = 0;
}

// Actions that open a window or move the camera, and nothing else (View > Silhouette view, the Library): What's New's Open it
// opens them itself when they have no palette to show (the View menu of the SculptForge layout is not one).
static bool opensItself(const Action& a) { return a.id.rfind("ui.", 0) == 0 || a.id.rfind("view.", 0) == 0; }

bool HelpSearch::canShowMe(App& app, const std::string& actionId) {
    const Action* a = app.actions_.find(actionId);
    return a && a->run && !a->label.empty() && (paletteByName(a->palette) != nullptr || opensItself(*a));
}

bool HelpSearch::showMe(App& app, const std::string& actionId) {
    if (!canShowMe(app, actionId)) return false;
    const Action* a = app.actions_.find(actionId);
    HelpRow row;
    row.actionId = a->id;
    row.title = trAction(a->id, a->label);
    row.path = trPath(a->palette);
    row.showMe = true;
    if (!paletteByName(a->palette)) { // opens itself (a toggle already on is left on)
        if ((!a->checked || !a->checked()) && (!a->enabled || a->enabled())) {
            const std::function<void()> run = a->run;
            app.actions_.touch(a->id);
            run();
        }
    }
    return runRow(app, row, 1);
}

// what: 0 Do it, 1 Show me, 2 Open guide. True when the menu should close.
bool HelpSearch::runRow(App& app, const HelpRow& row, int what) {
    const Action* a = row.actionId.empty() ? nullptr : app.actions_.find(row.actionId);
    if (what == 2) {
        if (row.guide.empty()) return false;
        app.guide_.open(row.guide);
        return true;
    }
    if (!a) return false;
    if (what == 0) {
        if (a->enabled && !a->enabled()) {
            app.toastInViewport(tr("Not available right now"));
            return false;
        }
        const std::function<void()> run = a->run; // (running may add or replace actions)
        const std::string id = a->id, title = row.title;
        app.actions_.touch(id);
        if (run) run();
        app.toastInViewport(std::string(tr("Done")) + ": " + title);
        return true;
    }
    // Show me: the palette that holds it opens, the section scrolls into view and the control flashes for a moment.
    const std::vector<std::string> parts = splitPath(a->palette);
    const PaletteDef* def = paletteByName(a->palette);
    if (def) {
        if (const Action* open = app.actions_.find(std::string("ui.palette.") + def->id); open && open->run) open->run();
        app.showMeSection_ = parts.size() > 1 ? parts[1] : std::string();
    }
    ui::FlashAction(a->id, 2.5);
    app.toastInViewport(std::string(row.title) + (row.path.empty() ? "" : ": " + row.path));
    app.redrawIn(0.03);
    return true;
}

HelpSearch::Drawn HelpSearch::draw(App& app, const char* idText, float width, bool autoFocus) {
    Drawn result;
    const std::string id = idText;
    Box& b = boxes_[id];
    const float s = app.uiScale_;
    const bool touch = ui::TouchLayout();
    ImGui::PushID(idText);
    // "Search help", with an example in grey inside the field.
    ImGui::PushStyleColor(ImGuiCol_Text, theme::textBright);
    ImGui::TextUnformatted(tr(ICON_LC_SEARCH "  Search help"));
    ImGui::PopStyleColor();
    const bool hasText = !trimmed(b.text).empty();
    const float backW = hasText ? ImGui::CalcTextSize(tr("Back to menu")).x + 2.0f * ImGui::GetStyle().FramePadding.x + 4.0f * s : 0.0f;
    ImGui::SetNextItemWidth(std::max(80.0f * s, width - backW - (hasText ? ImGui::GetStyle().ItemSpacing.x : 0.0f)));
    // The cursor is in it when the menu opens (a click or a key; fingers tap it: no keyboard popping up unasked).
    if ((autoFocus || b.focus) && !b.focusDone && !(touch && !b.focus)) {
        ImGui::SetKeyboardFocusHere();
        b.focusDone = true;
        b.focus = false;
    }
    const std::string hint = tr("try: make it smoother");
    const bool entered = ImGui::InputTextWithHint((std::string("##helpsearch.") + id).c_str(), hint.c_str(), b.text, sizeof(b.text), ImGuiInputTextFlags_EnterReturnsTrue);
    b.focused = ImGui::IsItemActive();
    result.focused = b.focused;
    if (hasText) {
        ImGui::SameLine();
        if (ImGui::Button((std::string(tr("Back to menu")) + "##helpback").c_str(), ImVec2(0.0f, ui::TouchHit(0.0f)))) {
            reset(id);
            requestFocus(id); // the cursor goes back into the field: the next words are typed there, not run as keys on the model
            ImGui::PopID();
            return result;
        }
    }
    const std::string query = trimmed(b.text);
    result.active = !query.empty();
    if (!result.active) {
        ImGui::PopID();
        return result;
    }
    if (query != b.lastText || b.lastRevision != app.actions_.revision()) {
        b.rows = search(app, query);
        b.lastText = query;
        b.lastRevision = app.actions_.revision();
        b.selected = 0;
        b.scrolledTo = -1;
    }
    std::vector<HelpRow> rows = b.rows;
    const bool empty = rows.empty();
    if (empty) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme::textDim);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
        ImGui::TextUnformatted(tr("Nothing found. Try shorter words, or a menu name like Mask or Save."));
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::TextUnformatted(tr("Where most people start:"));
        rows = startingPoints(app);
    }
    // Arrow keys walk the rows, Enter does the selected one (Do it, else Show me, else Open guide).
    if (b.focused || entered) {
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) b.selected = std::min(b.selected + 1, int(rows.size()) - 1);
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) b.selected = std::max(b.selected - 1, 0);
    }
    b.selected = std::clamp(b.selected, 0, std::max(0, int(rows.size()) - 1));
    if (entered && !rows.empty()) {
        const HelpRow& r = rows[size_t(b.selected)];
        const int what = r.doIt ? 0 : r.showMe ? 1 : 2;
        if (runRow(app, r, what)) result.done = true;
        else b.focus = true; // (nothing to do: the cursor stays)
    }
    ImGui::Dummy(ImVec2(0.0f, 2.0f * s));
    // The rows scroll in a box of their own when they are taller than half the window (the menu never runs off the screen).
    const float maxH = std::max(160.0f * s, ImGui::GetMainViewport()->Size.y * 0.5f);
    const bool scrolls = b.contentH > maxH;
    ImGui::BeginChild("##helprows", ImVec2(width, scrolls ? maxH : std::max(b.contentH, 24.0f * s)), false,
                      ImGuiWindowFlags_NoScrollbar * !scrolls | ImGuiWindowFlags_NoBackground);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float hit = ui::TouchHit(0.0f);
    const float rowW = width - (scrolls ? ImGui::GetStyle().ScrollbarSize : 0.0f);
    const ImGuiStyle& st = ImGui::GetStyle();
    for (size_t i = 0; i < rows.size() && !result.done; ++i) {
        const HelpRow& r = rows[i];
        ImGui::PushID(int(i));
        const ImVec2 top = ImGui::GetCursorScreenPos();
        ImGui::BeginGroup();
        // Title on the left, the buttons on the right of the same line.
        const char* labels[3] = {tr("Do it"), tr("Show me"), tr("Open guide")};
        const bool has[3] = {r.doIt, r.showMe, !r.guide.empty()};
        float buttonsW = 0.0f;
        for (int k = 0; k < 3; ++k)
            if (has[k]) buttonsW += ImGui::CalcTextSize(labels[k]).x + 2.0f * st.FramePadding.x + st.ItemSpacing.x;
        const float x0 = ImGui::GetCursorPosX();
        ImGui::PushStyleColor(ImGuiCol_Text, theme::textBright);
        ImGui::PushTextWrapPos(x0 + std::max(60.0f * s, rowW - buttonsW - 10.0f * s));
        ImGui::TextUnformatted(r.title.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        int pressed = -1;
        ImGui::SameLine();
        ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), x0 + rowW - buttonsW - 4.0f * s));
        for (int k = 0; k < 3; ++k) {
            if (!has[k]) continue;
            // (A label of its own per row and button: "Show me##helpsearch.quickmenu.row1.show"; tests and tools can tell the rows apart.)
            const std::string label = std::string(labels[k]) + "##helpsearch." + id + ".row" + std::to_string(i) + (k == 0 ? ".do" : k == 1 ? ".show" : ".guide");
            if (ImGui::Button(label.c_str(), ImVec2(0.0f, hit))) pressed = k == 0 ? 0 : k == 1 ? 1 : 2;
            ImGui::SameLine();
        }
        ImGui::NewLine();
        ImGui::PushStyleColor(ImGuiCol_Text, theme::textDim);
        ImGui::PushTextWrapPos(x0 + rowW - 8.0f * s);
        if (!r.line.empty()) ImGui::TextUnformatted(r.line.c_str());
        std::string where = r.path;
        if (!r.key.empty()) where += (where.empty() ? "" : "   ") + std::string(tr("Key")) + ": " + r.key;
        if (!where.empty()) ImGui::TextUnformatted(where.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::EndGroup();
        const ImVec2 a = ImVec2(top.x - 3.0f * s, top.y - 2.0f * s), c = ImVec2(top.x + rowW - 2.0f * s, ImGui::GetItemRectMax().y + 3.0f * s);
        if (int(i) == b.selected) {
            dl->AddRect(a, c, theme::u32(theme::accent, 0.8f), theme::rounding(3.0f * s));
            if (b.selected != b.scrolledTo) { // an arrow key moved it: keep it in view
                ImGui::SetScrollFromPosY(ImGui::GetCursorScreenPos().y - ImGui::GetWindowPos().y + ImGui::GetScrollY() - 40.0f * s, 0.5f);
                b.scrolledTo = b.selected;
            }
        }
        ImGui::Dummy(ImVec2(0.0f, 4.0f * s));
        ImGui::PopID();
        if (pressed >= 0) {
            b.selected = int(i);
            if (runRow(app, r, pressed)) result.done = true;
        }
    }
    b.contentH = ImGui::GetCursorPosY() + 2.0f * s;
    ImGui::EndChild();
    if (footer_ && (empty || rows.size() < kWeakRows) && !result.done) {
        HelpQuery q;
        q.text = query;
        q.content = query;
        if (footer_(app, q, rows)) result.done = true;
    }
    ImGui::PopID();
    return result;
}

static std::string trimmedQuery(const std::string& q) { return trimmed(q); }

// The `help_search` command: the same rows as text, for scripts and the AI assistant.
void App::registerHelpSearchCommand() {
    commands_.add({"help_search",
                   "Search the help the way the Search help box does, in plain words (\"make it smoother\", \"lost my model\"): "
                   "the controls, keys and guide sections that answer it, best first (at most 8), each with where it lives.",
                   {{"query", ParamSpec::Type::String, "What you want to do, in your own words.", false},
                    {"check", ParamSpec::Type::Bool, "Instead of searching: list the synonym targets (all languages) that no longer exist.", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       if (argBool(a, "check", false)) {
                           const std::vector<std::string> bad = helpSearch_.brokenTargets(*this);
                           std::string out = std::to_string(bad.size()) + " broken target(s)";
                           for (const std::string& b : bad) out += "\n" + b;
                           return {bad.empty(), out};
                       }
                       const std::string query = argString(a, "query", "");
                       if (trimmedQuery(query).empty()) return {false, "help_search needs a query, e.g. query=\"make it smoother\""};
                       std::vector<HelpRow> rows = helpSearch_.search(*this, query);
                       return {true, HelpSearch::text(rows)};
                   }});
}

} // namespace sf
