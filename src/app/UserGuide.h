// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Help > User Guide (Shift+F1): the guide in docs/guide, embedded in the app
// and shown in a floating window with the contents on the left, the chapter
// on the right, full-text search, back / forward and links between chapters.
// The Markdown parsing, contents and search live in core/Guide.
#pragma once

#include "core/Guide.h"
#include "core/WhatsNew.h"

#include <imgui.h>

#include <map>
#include <set>
#include <string>
#include <vector>

namespace sf {

class App;

class UserGuide {
public:
    // Heading fonts (Inter SemiBold), added while the font atlas is built.
    void addFonts(float scale);
    // The reading fonts (Inter 17 px, regular and SemiBold), also used by the update banner; null before addFonts.
    static constexpr float kReadingSize = 17.0f;
    ImFont* bodyFont() const { return body_; }
    ImFont* bodyBoldFont() const { return bodyBold_; }
    // Opens the window at TARGET ("masking.md#mask-by-cavity", "masking.md", "" = where it was).
    void open(const std::string& target = "");
    void toggle();
    bool isOpen() const { return open_; }
    bool roleShown() const { return roleShown_; } // drew its Learn edge, strip and surface last frame (UI tests)
    void draw(App& app);

    // The chapter that explains a palette path from the Ctrl-help footer ("Tool > Masking" -> "masking.md"),
    // or "" when there is none.
    static std::string chapterFor(const std::string& palette, const std::string& actionId);
    // Title of a chapter file ("masking.md" -> "Masking"), "" if unknown. Loads the guide on first use.
    std::string chapterTitle(const std::string& file);

    // A chapter's parsed text (nullptr if there is none), and a guide image as a texture (null if missing; SIZE gets
    // its pixels): What's New reads its cards with them. Both load the guide on first use.
    const guide::Document* document(const std::string& file);
    ImTextureID image(const std::string& path, ImVec2* size = nullptr);

    // Help search (HelpSearch.cpp): the guide's sections that hold every word of QUERY, best first, and what a section is
    // called and says. DESCRIBE is false when the chapter or the section's anchor does not exist (a stale search target).
    struct Section {
        std::string file, anchor, snippet;
        bool heading = false; // the words are in the section's title
    };
    std::vector<Section> searchSections(const std::string& query, size_t limit);
    bool describe(const std::string& file, const std::string& anchor, std::string& title, std::string& line,
                  std::string* chapter = nullptr);

    // UI tests.
    std::string currentFile() const; // "index.md" or the chapter's file
    // What's New in the guide: the contents entries (versions in full, then the groups) and the sections open now.
    std::vector<std::string> whatsNewContents() const;
    int whatsNewExpanded() const;
    size_t searchHits() const { return hits_.size(); }
    size_t chapterCount() const { return book_.chapters().size(); } // 0 until the guide has loaded (UI tests)
    bool loadFailed() const { return loaded_ && !loadError_.empty(); }

private:
    struct Place {
        int chapter = -1; // -1: the contents page (index.md)
        float scroll = 0.0f;
    };
    struct Texture {
        unsigned tex = 0;
        int width = 0, height = 0;
        bool failed = false;
    };

    bool ensureLoaded();
    void navigate(const std::string& target, bool record = true);
    void go(Place place, const std::string& anchor, bool record);
    const guide::Document& page() const;
    void drawToolbar(App& app);
    void drawContents(App& app);
    void drawSearchResults(App& app);
    void drawPage(App& app);
    float drawBlock(App& app, const guide::Block& block, int index, ImVec2 origin, float width, bool draw);
    const Texture* texture(const std::string& path);
    // What's New (whats-new.md, core/WhatsNew.h): the version bands, their cards and "All changes", then the groups.
    float layoutBlocks(App& app, int first, int end, ImVec2 origin, float width, float y);
    float drawWhatsNew(App& app, ImVec2 origin, float width);
    float drawWhatsNewBand(App& app, ImVec2 at, float width, const std::string& title, const std::string& right,
                           const std::string& line, bool draw);
    float drawWhatsNewCards(App& app, const whatsnew::Version& v, ImVec2 at, float width);
    bool drawWhatsNewToggle(App& app, ImVec2 at, float width, const std::string& id, bool open, float& h);
    void prepareWhatsNew();
    std::string websiteUrl() const;

    bool open_ = false, loaded_ = false, focusSearch_ = false, roleShown_ = false;
    std::string loadError_;
    guide::Book book_;
    Place place_;
    std::vector<Place> back_, forward_;
    std::string pendingAnchor_; // scrolled to once the page is laid out
    int pendingBlock_ = -1;     // a search hit's block, likewise
    bool pendingTop_ = false;
    float pendingScroll_ = -1.0f;
    float scroll_ = 0.0f;       // the page's scroll position last frame (for history)
    char query_[128] = "";
    std::string lastQuery_;
    std::vector<guide::SearchHit> hits_;
    std::vector<std::string> highlight_; // query words marked on the page opened from a search
    std::map<std::string, float> anchorY_; // this page's heading positions
    std::vector<float> blockY_, blockH_;   // block positions / heights for the current page and width
    float layoutWidth_ = 0.0f;
    int layoutPage_ = -2;
    std::map<std::string, Texture> textures_;
    ImFont* h1_ = nullptr, *h2_ = nullptr, *h3_ = nullptr;
    ImFont* body_ = nullptr, *bodyBold_ = nullptr;
    int linkCounter_ = 0;
    std::set<int> openDetails_;             // this page's <details> blocks that are open
    whatsnew::Page whatsNew_;               // whats-new.md as versions and groups (built when the guide loads)
    std::map<std::string, bool> expanded_;  // What's New sections open (by anchor): the newest version at first
    bool demoteHeadings_ = false;           // "###" drawn in the reading font (What's New's folded versions)
};

} // namespace sf
