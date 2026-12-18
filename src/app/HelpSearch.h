// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Help search for a first-time sculptor: one box at the top of the right-click QuickMenu and of the Help menu, the same
// component and the same results in both. They type what they want in their own words ("make it smoother", "lost my
// model") and get the control or the answer in one step: Show me (opens the panel and flashes the control), Do it
// (a harmless one-shot command) and Open guide (the exact section).
//
// What it searches is bundled and offline: the action registry (menu items, commands, brushes, tools, preferences, their
// keys in the active key style), the guide's sections, and the plain-word phrases of docs/help-search/synonyms.<language>.tsv.
// The engine with no interface is core/HelpSearch.h.
//
// Results come from providers (HelpSearchProvider), the bundled index first. Another provider can add rows after it, and a
// footer hook draws one more row under an empty or weak result, without this file changing shape.
#pragma once

#include "core/HelpSearch.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace sf {

class App;

// One answer: what a result row shows and does.
struct HelpRow {
    std::string title;      // plain words ("Smooth")
    std::string line;       // one short line of what it does
    std::string path;       // where it lives ("Tool > Geometry"); "" = nowhere to point to
    std::string key;        // its key in the active key style, "" = none
    std::string actionId;   // the action Show me and Do it use; "" = a guide-only row
    std::string guide;      // "masking.md#mask-by-cavity"; "" = no section
    bool doIt = false;      // a harmless one-shot command: Do it runs it from here
    bool showMe = false;    // there is a panel to open and a control to flash
    int score = 0;
    std::string source;     // the provider's name, for tests
};

// The search so far: the words as typed and the same without the words that carry no meaning.
struct HelpQuery {
    std::string text;                  // as typed (trimmed)
    std::string content;               // words kept, joined by spaces
    std::vector<std::string> language; // the stop words of the UI language
};

class HelpSearchProvider {
public:
    virtual ~HelpSearchProvider() = default;
    virtual const char* name() const = 0;
    // Appends this provider's rows for QUERY to OUT (best first). Must be quick: it runs on every keystroke.
    virtual void search(App& app, const HelpQuery& query, std::vector<HelpRow>& out) = 0;
};

class HelpSearch {
public:
    HelpSearch();
    ~HelpSearch();

    // Providers run in the order they were added; the bundled one is first. Rows are merged by score, one row per target.
    size_t providerCount() const { return providers_.size(); }
    void addProvider(std::unique_ptr<HelpSearchProvider> provider);
    // Drawn under the rows when the result is empty or weak (fewer than kWeakRows rows): the place for one more row, e.g.
    // a "Search with AI" button. Nothing is drawn while it is empty. It gets the query and the row count and returns
    // true once it did something that closes the menu.
    using Footer = std::function<bool(App& app, const HelpQuery& query, const std::vector<HelpRow>& rows)>;
    void setFooter(Footer footer) { footer_ = std::move(footer); }
    static constexpr size_t kWeakRows = 2;
    static constexpr size_t kMaxRows = 8;

    // The rows for TEXT (at most kMaxRows). Loads the index on first use.
    std::vector<HelpRow> search(App& app, const std::string& text);
    // The five starting points shown when nothing matches.
    std::vector<HelpRow> startingPoints(App& app);
    // The rows as plain text, one block per row (the help_search command, scripts, the AI assistant).
    static std::string text(const std::vector<HelpRow>& rows);

    // The box and its results. ID names this copy ("quickmenu", "help"); each keeps its own text. WIDTH is the room in
    // pixels. Returns what the host does next: `active` while the box holds text (the host draws no list of its own: the
    // results replace it; clearing the text brings it back), `done` once Show me or Do it was used (close the menu).
    struct Drawn {
        bool active = false;
        bool done = false;
        bool focused = false; // the field has the keyboard (a touch screen's keyboard is up)
    };
    Drawn draw(App& app, const char* id, float width, bool autoFocus);
    void requestFocus(const std::string& id);
    void reset(const std::string& id); // empties the box (a menu opening)
    bool showingResults(const std::string& id) const { return !queryOf(id).empty(); }
    bool fieldHasKeyboard(const std::string& id) const; // the field was active last frame (a touch screen's keyboard is up)
    std::string queryOf(const std::string& id) const;
    size_t rowCount(const std::string& id) const; // the rows showing in that box (UI tests)
    void setQuery(const std::string& id, const std::string& text); // UI tests, "Search help" opened from a script

    // The synonym rows of a language ("en", "es"...), from the embedded files; nullptr if there are none. UI tests.
    const helpsearch::Synonyms* synonyms(const std::string& code);
    // Targets of every embedded synonym file that no longer exist: "es: action:edit.undo". Empty = all good.
    std::vector<std::string> brokenTargets(App& app);
    static std::vector<std::string> languageCodes();
    // What's New's "Open it" (WhatsNewPopup.cpp): Show me for the action ACTIONID without a search row. CAN is false when the
    // action is gone or has no palette to open, and the bullet then stays plain text; SHOW does what Show me does.
    static bool canShowMe(App& app, const std::string& actionId);
    bool showMe(App& app, const std::string& actionId);

private:
    struct Box {
        char text[160] = "";
        int selected = 0;
        bool focus = false;
        bool focused = false;
        bool focusDone = false;
        float contentH = 0.0f; // the rows' height last frame
        int scrolledTo = -1;   // the selected row the box last scrolled to
        std::string lastText; // the text the rows below were made for
        unsigned lastRevision = ~0u;
        std::vector<HelpRow> rows;
    };
    friend class BundledProvider;
    bool runRow(App& app, const HelpRow& row, int what); // what: 0 Do it, 1 Show me, 2 Open guide
    std::vector<std::unique_ptr<HelpSearchProvider>> providers_;
    Footer footer_;
    std::map<std::string, Box> boxes_;
    std::map<std::string, helpsearch::Synonyms> synonyms_;
    bool loaded_ = false;
};

} // namespace sf
