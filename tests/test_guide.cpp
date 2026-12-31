// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The user guide's Markdown subset, table of contents and search (src/core/Guide.cpp).
#include "TestHarness.h"

#include "core/Guide.h"
#include "core/WhatsNew.h"

#include <map>

using namespace sf;
using namespace sf::guide;

TEST(guide_inline_formatting) {
    const Spans s = parseInline("Press <kbd>Ctrl</kbd>+<kbd>D</kbd> to **subdivide** the *whole* `mesh`.");
    CHECK(plainText(s) == "Press Ctrl+D to subdivide the whole mesh.");
    CHECK(s.size() == 11);
    CHECK(s[1].kbd && s[1].text == "Ctrl");
    CHECK(s[3].kbd && s[3].text == "D");
    CHECK(s[5].bold && s[5].text == "subdivide");
    CHECK(s[7].italic && s[7].text == "whole");
    CHECK(s.size() == 11 && s[9].code && s[9].text == "mesh" && s[10].text == ".");
    const Spans code = parseInline("run `remesh resolution=200` now");
    CHECK(code.size() == 3 && code[1].code && code[1].text == "remesh resolution=200");
    // A lone asterisk with spaces around it is not emphasis; escapes and entities are literal.
    CHECK(plainText(parseInline("5 * 3 \\*not\\* &lt;b&gt; &amp;")) == "5 * 3 *not* <b> &");
    CHECK(!parseInline("5 * 3")[0].italic);
    // Underscores never format (environment variables, commands).
    CHECK(plainText(parseInline("SCULPTFORGE_BRUSH_PATH and mask_by_cavity")) == "SCULPTFORGE_BRUSH_PATH and mask_by_cavity");
}

TEST(guide_links) {
    const Spans s = parseInline("See [the **Masking** chapter](masking.md#mask-by-cavity) or <https://example.org>.");
    std::vector<std::string> links;
    for (const auto& sp : s)
        if (!sp.link.empty()) links.push_back(sp.link);
    CHECK(links.size() == 4); // "the ", "Masking" (bold), " chapter" share one target; then the autolink
    CHECK(links.size() == 4 && links[3] == "https://example.org");
    CHECK(links[0] == "masking.md#mask-by-cavity" && links[2] == "masking.md#mask-by-cavity");
    CHECK(plainText(s) == "See the Masking chapter or https://example.org.");
    bool boldLink = false;
    for (const auto& sp : s) boldLink |= sp.bold && sp.link == "masking.md#mask-by-cavity";
    CHECK(boldLink);
    // Brackets that aren't links stay as text; code inside link text works.
    CHECK(plainText(parseInline("an [x] box")) == "an [x] box");
    const Spans c = parseInline("[`brush_save`](scripting.md)");
    CHECK(c.size() == 1 && c[0].code && c[0].link == "scripting.md");

    const Target t = splitTarget("masking.md#mask-by-cavity");
    CHECK(t.file == "masking.md" && t.anchor == "mask-by-cavity" && !t.external);
    CHECK(splitTarget("#top").file.empty() && splitTarget("#top").anchor == "top");
    CHECK(splitTarget("https://github.com/x#y").external);
}

TEST(guide_slugs) {
    CHECK(slugify("Mask by cavity") == "mask-by-cavity");
    CHECK(slugify("Subdivide, remesh & decimate") == "subdivide-remesh--decimate"); // GitHub keeps both dashes
    CHECK(slugify("Send to Unreal (Ctrl+U)") == "send-to-unreal-ctrlu");
    CHECK(slugify("Bridge / Classic") == "bridge--classic");
    CHECK(slugify("Image & text to 3D") == "image--text-to-3d");
}

TEST(guide_blocks) {
    const char* md = "# Masking\n"
                     "\n"
                     "Masks protect parts of the model.\n"
                     "They work with every brush.\n"
                     "\n"
                     "## Paint a mask\n"
                     "\n"
                     "1. Hold <kbd>Ctrl</kbd>.\n"
                     "2. Stroke over the model,\n"
                     "   as with any brush.\n"
                     "   - Nested detail\n"
                     "3. Release.\n"
                     "\n"
                     "> **Tip:** Ctrl+click the background\n"
                     "> inverts the mask.\n"
                     "\n"
                     "<!-- BEGIN GENERATED: x -->\n"
                     "| Command | Does |\n"
                     "|---|:--|\n"
                     "| `mask_clear` | Clears it |\n"
                     "| `mask_all` | Masks `a|b` everything |\n"
                     "| <kbd>`</kbd> | Console |\n"
                     "<!-- END GENERATED: x -->\n"
                     "\n"
                     "![The mask on a lion](images/masking.jpg)\n"
                     "\n"
                     "```sh\n"
                     "sculptforge-cli -c 'mask_all'\n"
                     "  indented\n"
                     "```\n"
                     "\n"
                     "---\n"
                     "## Paint a mask\n"
                     "- one\n"
                     "- two\n";
    const guide::Document d = parse(md);
    CHECK(d.title == "Masking");
    std::map<BlockKind, int> count;
    for (const auto& b : d.blocks) count[b.kind]++;
    CHECK(count[BlockKind::Heading] == 3);
    CHECK(count[BlockKind::Paragraph] == 1);
    CHECK(count[BlockKind::Numbered] == 3);
    CHECK(count[BlockKind::Bullet] == 3);
    CHECK(count[BlockKind::Callout] == 1);
    CHECK(count[BlockKind::Table] == 1);
    CHECK(count[BlockKind::Image] == 1);
    CHECK(count[BlockKind::Code] == 1);
    CHECK(count[BlockKind::Rule] == 1);
    CHECK(d.blocks.size() > 2 && plainText(d.blocks[1].spans) == "Masks protect parts of the model. They work with every brush.");
    // Wrapped list items join; nesting is one level.
    const Block* second = nullptr;
    const Block* nested = nullptr;
    const Block* table = nullptr;
    const Block* code = nullptr;
    std::vector<std::string> anchors;
    for (const auto& b : d.blocks) {
        if (b.kind == BlockKind::Numbered && b.number == 2) second = &b;
        if (b.kind == BlockKind::Bullet && !nested) nested = &b;
        if (b.kind == BlockKind::Table) table = &b;
        if (b.kind == BlockKind::Code) code = &b;
        if (b.kind == BlockKind::Heading) anchors.push_back(b.anchor);
    }
    CHECK(second && plainText(second->spans) == "Stroke over the model, as with any brush.");
    CHECK(nested && nested->level == 1 && plainText(nested->spans) == "Nested detail");
    CHECK(table && table->rows.size() == 4 && table->rows[0].size() == 2);
    CHECK(table && table->rows[3][0].size() == 1 && table->rows[3][0][0].kbd && table->rows[3][0][0].text == "`");
    CHECK(table && table->rows[2][1].size() == 3 && table->rows[2][1][1].code && table->rows[2][1][1].text == "a|b");
    CHECK(code && code->lang == "sh" && code->text == "sculptforge-cli -c 'mask_all'\n  indented");
    CHECK((anchors == std::vector<std::string>{"masking", "paint-a-mask", "paint-a-mask-1"})); // duplicates numbered
    for (const auto& b : d.blocks)
        if (b.kind == BlockKind::Callout) {
            CHECK(b.spans.size() >= 2 && b.spans[0].bold && b.spans[0].text == "Tip:");
            CHECK(plainText(b.spans) == "Tip: Ctrl+click the background inverts the mask.");
        }
    const auto refs = references(d);
    CHECK(refs.size() == 1 && refs[0].image && refs[0].target == "images/masking.jpg");
}

namespace {
const std::map<std::string, std::string>& sampleBook() {
    static const std::map<std::string, std::string> files = {
        {"index.md", "# Guide\n\nIntro with a [link](https://example.org).\n\n## Start\n\n1. [Welcome](welcome.md)\n"
                     "2. [Masking](masking.md)\n\n## Reference\n\n- [Glossary](glossary.md)\n- [Masking again](masking.md#x)\n"},
        {"welcome.md", "# Welcome to SculptForge\n\nSculpt things. Masking is covered later.\n"},
        {"masking.md", "# Masking\n\nProtect areas from brushes.\n\n## Mask by cavity\n\nMasks the crevices of the "
                       "model, so you can paint dirt into them. Cavity masking needs detail.\n"},
        {"glossary.md", "# Glossary\n\n| Word | SculptForge |\n|---|---|\n| Blockout | Voxel remesh |\n"},
    };
    return files;
}
bool loadSample(const std::string& file, std::string& text, void*) {
    const auto it = sampleBook().find(file);
    if (it == sampleBook().end()) return false;
    text = it->second;
    return true;
}
bool loadBroken(const std::string& file, std::string& text, void* user) {
    return file != "glossary.md" && loadSample(file, text, user);
}
} // namespace

TEST(guide_book_and_search) {
    Book book;
    std::string err;
    CHECK(book.load(loadSample, nullptr, err));
    CHECK(book.chapters().size() == 3); // masking.md listed twice counts once
    CHECK(book.find("masking.md") == 1 && book.find("index.md") == -1);
    CHECK(book.chapters()[0].title == "Welcome to SculptForge" && book.chapters()[0].group == "Start");
    CHECK(book.chapters()[2].group == "Reference");

    auto hits = book.search("CAVITY");
    CHECK(hits.size() == 1); // the heading and the paragraph are one section: one result
    CHECK(!hits.empty() && book.chapters()[size_t(hits[0].chapter)].file == "masking.md");
    CHECK(!hits.empty() && hits[0].section == "Mask by cavity" && hits[0].anchor == "mask-by-cavity");
    // The snippet comes from the text (not the heading) and marks the match; the heading adds to the score.
    CHECK(!hits.empty() && book.chapters()[1].doc.blocks[size_t(hits[0].block)].kind == BlockKind::Paragraph);
    CHECK(!hits.empty() && hits[0].snippet.substr(hits[0].matchStart, hits[0].matchLength) == "Cavity");
    CHECK(!hits.empty() && hits[0].score > book.search("crevices")[0].score);
    // Every word must appear; tables are searchable.
    CHECK(book.search("dirt crevices").size() == 1);
    CHECK(book.search("dirt glossary").empty());
    CHECK(book.search("blockout").size() == 1);
    CHECK(book.search("   ").empty());
    CHECK(book.search("masking").size() >= 3); // titles and text in two chapters

    Book broken;
    CHECK(!broken.load(loadBroken, nullptr, err) && err.find("glossary.md") != std::string::npos);
}

// A build without a page (the iPad has no membership page) shows a guide nothing in links to it.
TEST(guide_without_links_to_a_page) {
    const std::string index = "# Guide\n\n## Start\n\n1. [Welcome](welcome.md)\n2. [Support and membership](support.md)\n";
    const std::string welcome = "# Welcome\n\nSculptForge is free.\nMembers get early builds, see\n[Support](support.md#x).\n\n"
                                "- [The interface](interface.md)\n- [Support and membership](support.md)\n\nLast words.\n";
    const std::string news = "```features\ntitle: A\naction: guide:interface.md\ntitle: Member key\naction: guide:support.md\n```\n";
    CHECK(withoutLinksTo(index, "support.md") == "# Guide\n\n## Start\n\n1. [Welcome](welcome.md)\n");
    CHECK(withoutLinksTo(welcome, "support.md") ==
          "# Welcome\n\n\n- [The interface](interface.md)\n\nLast words.\n");
    CHECK(withoutLinksTo(news, "support.md") == "```features\ntitle: A\naction: guide:interface.md\ntitle: Member key\n```\n");
    CHECK(withoutLinksTo("no links here\n", "support.md") == "no links here\n");
    // The table of contents then loads with the page missing (what Help > User Guide did on the iPad: "Chapter ... not found").
    static const std::string kIndex = index, kWelcome = welcome;
    auto load = [](const std::string& file, std::string& text, void* filtered) {
        const bool f = *static_cast<bool*>(filtered);
        if (file == "index.md") text = f ? withoutLinksTo(kIndex, "support.md") : kIndex;
        else if (file == "welcome.md") text = f ? withoutLinksTo(kWelcome, "support.md") : kWelcome;
        else if (file == "interface.md") text = "# The interface\n\nPanels.\n";
        else return false; // (no support.md)
        return true;
    };
    bool filtered = true;
    Book book;
    std::string err;
    CHECK(book.load(load, &filtered, err) && book.chapters().size() == 1);
    filtered = false;
    Book unfiltered;
    CHECK(!unfiltered.load(load, &filtered, err) && err.find("support.md") != std::string::npos);
}

// What's New as data (core/WhatsNew.h): the ```features block, and the newest three versions in full with the older
// ones folded into groups, so each release slides the window.
TEST(guide_whats_new_features) {
    whatsnew::Version v;
    std::string err;
    CHECK(whatsnew::parseFeatures("date: 2026-11-01\ntagline: Short.\nhighlight: Look: a new one\n# a comment\n"
                                  "title: A new look\nline: One line.\nimage: images/a.jpg\naction: look:new\n"
                                  "title: Benchmark\nline: Another.\naction: help.benchmark\nlink: performance.md\n",
                                  v, err));
    CHECK(v.date == "2026-11-01" && v.tagline == "Short." && v.highlights.size() == 1);
    CHECK(v.cards.size() == 2 && v.cards[0].title == "A new look" && v.cards[0].image == "images/a.jpg");
    CHECK(v.cards.size() == 2 && v.cards[1].action == "help.benchmark" && v.cards[1].link == "performance.md");
    whatsnew::Version bad;
    CHECK(!whatsnew::parseFeatures("line: before any title\n", bad, err) && err.find("title") != std::string::npos);
    CHECK(!whatsnew::parseFeatures("colour: red\n", bad, err) && err.find("unknown key") != std::string::npos);
    CHECK(!whatsnew::parseFeatures("title: No action\nline: x\n", bad, err));
    // A clip: the website's video and the app's frame sheet (COLSxROWS frames at FPS).
    whatsnew::Version clip;
    CHECK(whatsnew::parseFeatures("title: Faster\nline: x\nimage: images/a.jpg\naction: help.benchmark\n"
                                  "clip: images/a.mp4\nframes: images/a-frames.jpg 8x6 5\n",
                                  clip, err));
    CHECK(clip.cards.size() == 1 && clip.cards[0].clip == "images/a.mp4" && clip.cards[0].frames == "images/a-frames.jpg");
    CHECK(clip.cards.size() == 1 && clip.cards[0].frameCols == 8 && clip.cards[0].frameRows == 6 && clip.cards[0].frameFps == 5);
    for (const char* f : {"frames: a.jpg\n", "frames: a.jpg 8x6\n", "frames: a.jpg 1x1 5\n", "frames: a.jpg 8x6 0\n",
                          "frames: a.jpg 8by6 5\n", "frames: a.jpg 8x6 5 extra\n"}) {
        whatsnew::Version w;
        CHECK(!whatsnew::parseFeatures(std::string("title: T\nline: x\naction: a\n") + f, w, err));
    }
    CHECK(!whatsnew::parseFeatures("clip: before.mp4\n", bad, err) && err.find("title") != std::string::npos);
    CHECK(whatsnew::splitHighlight("Micro levels: a billion triangles") == std::make_pair(std::string("Micro levels"), std::string("a billion triangles")));
    CHECK(whatsnew::compareVersions("0.9.7", "0.10.0") < 0 && whatsnew::compareVersions("0.8", "0.8.0") == 0);
}

TEST(guide_whats_new_groups) {
    std::string md = "# What's new\n\nIntro.\n\n";
    const char* versions[] = {"0.10.8", "0.10.7", "0.10.6", "0.10.5", "0.10.4", "0.10.1", "0.9.7", "0.9.0", "0.8", "0.5", "0.1"};
    for (const char* ver : versions) {
        md += std::string("## Version ") + ver + "\n\n```features\ndate: 2026-10-01\nhighlight: H" + ver + ": line\n";
        if (std::string(ver) == "0.10.1") md += "highlight: Second: line\n";
        if (std::string(ver) == "0.10.7") md += "title: Card\nline: One.\naction: look:new\n";
        md += "```\n\n- A change in " + std::string(ver) + ".\n\n### Fixes\n\n- A fix.\n\n";
    }
    const guide::Document doc = parse(md);
    // Built as 0.10.7: 0.10.8 is not released yet.
    const whatsnew::Page p = whatsnew::build(doc, "0.10.7");
    CHECK(p.problems.empty());
    CHECK(p.versions.size() == 10 && p.versions[0].version == "0.10.7" && p.detailed == 3);
    CHECK(p.versions[0].cards.size() == 1 && p.versions[0].anchor == "version-0107");
    // The detail blocks leave the features block out and stop at the next version.
    const auto& v0 = p.versions[0];
    CHECK(doc.blocks[size_t(v0.first)].kind == BlockKind::Bullet && doc.blocks[size_t(v0.end)].kind == BlockKind::Heading);
    CHECK(p.groups.size() == 3);
    if (p.groups.size() == 3) {
        CHECK(p.groups[0].label == "0.10.1 to 0.10.4" && p.groups[0].anchor == "versions-0101-to-0104");
        CHECK(p.groups[1].label == "0.9.x" && p.groups[2].label == "0.8 and earlier");
        CHECK(p.groups[2].versions.size() == 3);
        // Bigger releases pick first, shown newest first: 0.10.4's one, then both of 0.10.1's.
        CHECK(p.groups[0].highlights.size() == 3 && p.groups[0].highlights[0] == "H0.10.4: line");
        CHECK(p.groups[0].summary == "H0.10.4, H0.10.1, Second");
    }
    // A release later the window slides: 0.10.5 folds into the 0.10 group.
    const whatsnew::Page next = whatsnew::build(doc, "0.10.8");
    CHECK(next.versions[0].version == "0.10.8" && !next.groups.empty() && next.groups[0].label == "0.10.1 to 0.10.5");
}

TEST(guide_open_marker) {
    // A What's New bullet may end in <!--open:ID-->: the parser takes it out of the text into Block::open (the app adds "Open it").
    const guide::Document doc = parse(
        "# T\n\n## Version 0.1.0\n\n"
        "- **Plain**: nothing to open.\n"
        "- **Silhouette**: a small window with the model as an outline,\n  from the view you work in. <!--open:view.silhouette-->\n"
        "- **Own line**: wrapped so the marker starts a line\n  <!--open:tool.cloth.drape-->\n"
        "- **Spaced**: <!-- open: view.wireframe -->\n"
        "- **Bad id**: <!--open:no/slash-->\n"
        "- **Other comment**: left alone. <!-- note -->\n"
        "- **Last**: marker mid-text <!--open:view.x--> and more.\n\nAfter.\n");
    std::vector<const guide::Block*> items;
    for (const auto& b : doc.blocks)
        if (b.kind == BlockKind::Bullet) items.push_back(&b);
    CHECK(items.size() == 7);
    if (items.size() != 7) return;
    CHECK(items[0]->open.empty());
    CHECK(items[1]->open == "view.silhouette");
    CHECK(guide::plainText(*items[1]) == "Silhouette: a small window with the model as an outline, from the view you work in.");
    CHECK(items[2]->open == "tool.cloth.drape" && guide::plainText(*items[2]).find("<!--") == std::string::npos);
    CHECK(items[3]->open == "view.wireframe" && guide::plainText(*items[3]) == "Spaced:");
    CHECK(items[4]->open.empty() && guide::plainText(*items[4]) == "Bad id:"); // dropped with the comment, never shown
    CHECK(items[5]->open.empty());
    CHECK(items[6]->open.empty()); // only a trailing marker counts
    CHECK(doc.blocks.back().kind == BlockKind::Paragraph);
}

TEST(guide_whats_new_since) {
    // After an update: the cards of every version newer than the last one seen, newest version first, capped at 8.
    std::string md = "# What's new\n\nIntro.\n\n";
    const struct { const char* ver; int cards; } versions[] = {{"0.13.8", 3}, {"0.13.7", 0}, {"0.13.6", 4}, {"0.13.5", 2}, {"0.13.4", 1}};
    for (const auto& v : versions) {
        md += std::string("## Version ") + v.ver + "\n\n```features\ndate: 2026-11-01\nhighlight: H" + v.ver + ": line\n";
        for (int i = 0; i < v.cards; ++i)
            md += std::string("title: ") + v.ver + " card " + std::to_string(i) + "\nline: One.\naction: look:new\n";
        md += "```\n\n- A change.\n\n";
    }
    const guide::Document doc = parse(md);
    const whatsnew::Page page = whatsnew::build(doc, "0.13.8");
    // Last seen 0.13.5: 0.13.6, 0.13.7 and 0.13.8, the newest first, each version's lead card first.
    const whatsnew::Since s = whatsnew::cardsSince(page, "0.13.5");
    CHECK(s.versions == std::vector<std::string>({"0.13.8", "0.13.7", "0.13.6"}));
    CHECK(s.cards.size() == 7 && s.cardVersions.size() == 7 && s.more == 1); // 0.13.7 has no cards: its highlight is "more"
    CHECK(s.cards.size() == 7 && s.cards[0].title == "0.13.8 card 0" && s.cardVersions[2] == "0.13.8" && s.cardVersions[3] == "0.13.6");
    // The cap: 2 cards of 7 shown, the other 5 and the cardless version's highlight are "more".
    const whatsnew::Since capped = whatsnew::cardsSince(page, "0.13.5", 2);
    CHECK(capped.cards.size() == 2 && capped.more == 6);
    // A fresh install (nothing seen), the same version or a newer one (a downgrade): the newest version alone.
    for (const char* seen : {"", "0.13.8", "0.14.0"}) {
        const whatsnew::Since one = whatsnew::cardsSince(page, seen);
        CHECK(one.versions == std::vector<std::string>({"0.13.8"}) && one.cards.size() == 3 && one.more == 0);
    }
    // Built as 0.13.7 (no cards of its own): since 0.13.5 the cards of 0.13.6 still show.
    const whatsnew::Since mid = whatsnew::cardsSince(whatsnew::build(doc, "0.13.7"), "0.13.5");
    CHECK(mid.versions.size() == 2 && mid.cards.size() == 4 && mid.cards[0].title == "0.13.6 card 0");
}

TEST(guide_whats_new_only_when_newer) {
    // The start after an update opens What's New only for a chapter newer than the last version seen.
    const guide::Document doc = parse("# What's new\n\n## Version 0.16.27\n\n```features\ndate: 2026-12-28\nhighlight: A: fix\n```\n\n- Fixed.\n\n"
                                      "## Version 0.16.26\n\n```features\ndate: 2026-12-20\nhighlight: B: fix\n```\n\n- Fixed.\n");
    const whatsnew::Page page = whatsnew::build(doc, "0.16.28"); // a point release without a chapter of its own
    CHECK(!whatsnew::newerThan(page, "0.16.27"));                // seen already: no card a second time
    CHECK(!whatsnew::newerThan(page, "0.16.28"));
    CHECK(!whatsnew::newerThan(page, "0.17.0")); // back to an older version
    CHECK(whatsnew::newerThan(page, "0.16.26")); // skipped 0.16.27: its chapter is new to them
    CHECK(whatsnew::newerThan(page, ""));        // settings from before the version was kept
    CHECK(!whatsnew::newerThan(whatsnew::Page{}, ""));
}

TEST(guide_whats_new_in_a_beta) {
    // A beta (0.11.0 Beta 1) is built as 0.11.0 (SCULPTFORGE_VERSION; the prerelease is a separate define) while its
    // section still says "date: unreleased": Help > What's New shows that section, and the stable app doesn't.
    const guide::Document doc = parse("# What's new\n\n## Version 0.11.0\n\n```features\ndate: unreleased\n"
                                      "highlight: Beta: something new\n```\n\n- New.\n\n## Version 0.10.11\n\n"
                                      "```features\ndate: 2026-11-04\nhighlight: Stable: a fix\n```\n\n- Fixed.\n");
    const whatsnew::Page beta = whatsnew::build(doc, "0.11.0");
    CHECK(beta.problems.empty() && !beta.versions.empty() && beta.versions[0].version == "0.11.0");
    CHECK(!beta.versions.empty() && beta.versions[0].highlights.size() == 1);
    const whatsnew::Page stable = whatsnew::build(doc, "0.10.11");
    CHECK(!stable.versions.empty() && stable.versions[0].version == "0.10.11");
}

TEST(guide_visual_blocks) {
    // The chapter's hero (the first image before any "##"), an "In short" callout with bullets, menu paths as chips,
    // a card grid and a folded <details> section.
    const guide::Document doc = parse("# Masking\n\nIntro.\n\n![A mask](images/masking.jpg)\n\n> **In short:**\n> - Hold <kbd>Ctrl</kbd>\n"
                               ">   and drag.\n> - See [Parts](parts.md).\n\nOpen **Edit > Preferences > Input** or **Bold**.\n\n"
                               "```cards\n[First sculpt](first-sculpt.md) | images/library.jpg | Ten minutes.\n"
                               "[Install](installing.md) | images/export.jpg | Every platform.\n```\n\n"
                               "## More\n\n![Later](images/later.jpg)\n\n<details>\n<summary>When the card comes</summary>\n\n"
                               "Once a week.\n\n- Never mid-stroke.\n\n</details>\n\nAfter.\n");
    std::vector<const Block*> by;
    for (const auto& b : doc.blocks) by.push_back(&b);
    const Block* hero = nullptr;
    const Block* later = nullptr;
    const Block* callout = nullptr;
    const Block* cards = nullptr;
    const Block* path = nullptr;
    int details = -1;
    for (size_t i = 0; i < doc.blocks.size(); ++i) {
        const Block& b = doc.blocks[i];
        if (b.kind == BlockKind::Image) (hero ? later : hero) = &b;
        if (b.kind == BlockKind::Callout) callout = &b;
        if (b.kind == BlockKind::Cards) cards = &b;
        if (b.kind == BlockKind::Paragraph && plainText(b).find("Edit") != std::string::npos) path = &b;
        if (b.kind == BlockKind::Details) details = int(i);
    }
    CHECK(hero && hero->hero && later && !later->hero);
    CHECK(callout && plainText(callout->spans) == "In short:" && callout->items.size() == 2);
    CHECK(callout && callout->items.size() == 2 && plainText(callout->items[0]) == "Hold Ctrl and drag.");
    CHECK(path && path->spans.size() == 5 && path->spans[1].path && path->spans[1].text == "Edit > Preferences > Input");
    CHECK(path && path->spans.size() == 5 && path->spans[3].bold && !path->spans[3].path);
    CHECK(cards && cards->cards.size() == 2 && cards->cards[0].title == "First sculpt" &&
          cards->cards[0].target == "first-sculpt.md" && cards->cards[1].image == "images/export.jpg" &&
          plainText(cards->cards[1].blurb) == "Every platform.");
    CHECK(details >= 0 && plainText(doc.blocks[size_t(details)].spans) == "When the card comes");
    const int end = details >= 0 ? doc.blocks[size_t(details)].end : -1;
    CHECK(end == details + 3 && doc.blocks[size_t(end)].kind == BlockKind::DetailsEnd);
    CHECK(end > 0 && plainText(doc.blocks.back()) == "After.");
    int images = 0, parts = 0, cardLinks = 0;
    for (const auto& r : references(doc)) {
        images += r.image;
        parts += r.target == "parts.md";
        cardLinks += r.target == "installing.md";
    }
    CHECK(images == 4 && parts == 1 && cardLinks == 1);
}
