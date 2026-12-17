// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Help search, the engine with no interface (core/HelpSearch.h) and its data (docs/help-search/synonyms.<language>.tsv):
// a beginner's plain words find the right target, every language file reads without error and answers with the same
// targets as the English one, every guide target exists. (Action targets need the running app: tests/ui/help_search.sfui
// checks them against the registry with help_search_broken.)
#include "TestHarness.h"

#include "core/Guide.h"
#include "core/HelpSearch.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace sf;

namespace {

std::string readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

const char* const kCodes[] = {"en", "es", "zh-TW", "zh-CN", "ja", "it", "pt-BR", "fr", "de", "ru", "ko"};

std::string synonymPath(const std::string& code) {
    return std::string(SF_TEST_DATA_DIR) + "/../../docs/help-search/synonyms." + code + ".tsv";
}

helpsearch::Synonyms load(const std::string& code, std::vector<std::string>* errors = nullptr) {
    helpsearch::Synonyms s = helpsearch::parseSynonyms(readFile(synonymPath(code)), errors);
    s.language = code;
    return s;
}

std::string first(const helpsearch::Synonyms& en, const char* query) {
    const auto hits = helpsearch::lookup(query, en, nullptr, 4);
    return hits.empty() ? std::string() : hits[0].text;
}

bool answers(const helpsearch::Synonyms& en, const char* query, const char* target) {
    for (const auto& h : helpsearch::lookup(query, en, nullptr, 8))
        if (h.text == target) return true;
    return false;
}

} // namespace

TEST(help_search_parse) {
    std::vector<std::string> errors;
    const auto syn = helpsearch::parseSynonyms(
        "# comment\n@stop\tthe a my\nundo | go back\taction:edit.undo guide:masking.md#how-masks-work\nbad line\nno target\t\n"
        "unreadable\tnothing:here\n",
        &errors);
    CHECK(syn.rows.size() == 1);
    CHECK(syn.rows[0].phrases.size() == 2 && syn.rows[0].targets.size() == 2);
    CHECK(syn.stop.size() == 3);
    CHECK(errors.size() == 4); // bad line, no target, and the unreadable one twice (its target, then the empty row)
    const auto t = helpsearch::parseTarget("guide:masking.md#mask-by-cavity");
    CHECK(t.kind == helpsearch::Target::Kind::Guide && t.id == "masking.md" && t.anchor == "mask-by-cavity");
    CHECK(helpsearch::parseTarget("action:edit.undo").kind == helpsearch::Target::Kind::Action);
    CHECK(helpsearch::parseTarget("guide:notmarkdown").kind == helpsearch::Target::Kind::Bad);
    CHECK(helpsearch::parseTarget("brush.smooth").kind == helpsearch::Target::Kind::Bad);
}

TEST(help_search_words) {
    const std::vector<std::string> stop = {"the", "my", "it"};
    const auto w = helpsearch::words("Make it SMOOTHER, please! (the Model's)", stop);
    CHECK(w.size() == 4 && w[0] == "make" && w[1] == "smoother" && w[2] == "please" && w[3] == "models");
    CHECK(helpsearch::lowerUtf8("D\xc3\xa9placer \xc3\x84rger \xd0\x93\xd0\x9b\xd0\x90\xd0\x96\xd0\xb5") == "deplacer arger \xd0\xb3\xd0\xbb\xd0\xb0\xd0\xb6\xd0\xb5");
    CHECK(helpsearch::words("").empty());
    // Chinese has no spaces: one word per run, matched by substring.
    const std::string undo = "\xe6\x92\xa4\xe9\x94\x80"; // 撤销
    CHECK(helpsearch::phraseScore("\xe6\x88\x91\xe6\x83\xb3" + undo + "\xe4\xb8\x80\xe4\xb8\x8b", undo, {}) > 0);
    CHECK(helpsearch::phraseScore("\xe4\xbf\x9d\xe5\xad\x98", undo, {}) == 0);
}

TEST(help_search_phrase_scores) {
    const std::vector<std::string> stop = {"the", "a", "my", "it", "to", "i", "how", "do", "can", "want"};
    // every word of the phrase, a word or the start of one
    CHECK(helpsearch::phraseScore("make it smoother", "smooth", stop) > 0);
    CHECK(helpsearch::phraseScore("I want to zoom in", "zoom in", stop) > 0);
    CHECK(helpsearch::phraseScore("zoom", "zoom in", stop) == 0); // "in" is missing
    CHECK(helpsearch::phraseScore("holes", "hole", stop) > 0);
    CHECK(helpsearch::phraseScore("cutting", "cut", stop) == 0); // a 3-letter word does not match every longer word
    CHECK(helpsearch::phraseScore("category", "cat", stop) == 0);
    // the whole query used up scores higher than a phrase inside a longer question
    CHECK(helpsearch::phraseScore("smooth", "smooth", stop) > helpsearch::phraseScore("smooth the whole surface now", "smooth", stop));
    // a phrase of only filler words never matches
    CHECK(helpsearch::phraseScore("how do i", "how do i", stop) == 0);
}

TEST(help_search_english_phrases) {
    std::vector<std::string> errors;
    const helpsearch::Synonyms en = load("en", &errors);
    CHECK(errors.empty());
    for (const std::string& e : errors) std::printf("  synonyms.en.tsv %s\n", e.c_str());
    CHECK(en.rows.size() >= 120);
    CHECK(!en.stop.empty());
    // The beginner phrases of the brief.
    CHECK(first(en, "undo") == "action:edit.undo");
    CHECK(first(en, "go back") == "action:edit.undo");
    CHECK(first(en, "make it smoother") == "action:brush.smooth");
    CHECK(first(en, "soften") == "action:brush.smooth");
    CHECK(first(en, "blur") == "action:brush.smooth");
    CHECK(first(en, "smaller brush") == "action:brush.size_down");
    CHECK(first(en, "bigger brush") == "action:brush.size_up");
    CHECK(first(en, "save") == "action:file.save");
    CHECK(answers(en, "make a hole", "action:cut.circle"));
    CHECK(answers(en, "export for 3d print", "action:file.export_stl"));
    CHECK(answers(en, "mirror", "action:transform.symmetry_x"));
    CHECK(answers(en, "symmetry", "action:transform.symmetry_x"));
    CHECK(answers(en, "colour", "action:draw.paint"));
    CHECK(answers(en, "hide", "action:visibility.hide_group"));
    CHECK(answers(en, "split", "action:part.split_masked"));
    CHECK(answers(en, "more detail", "action:geometry.divide"));
    CHECK(answers(en, "subdivide", "action:geometry.divide"));
    CHECK(answers(en, "I lost my model", "action:view.frame"));
    CHECK(answers(en, "I can't see it", "action:view.frame"));
    CHECK(answers(en, "reset view", "action:view.reset"));
    CHECK(answers(en, "unwrap", "action:uv.unwrap"));
    CHECK(answers(en, "how do I make it flat", "action:uv.unwrap") || answers(en, "how do I make it flat", "action:brush.flatten"));
    // Plain words for features a member could not find in a dense UI (Silhouette, 12-17).
    CHECK(first(en, "silhouette") == "action:view.silhouette");
    CHECK(answers(en, "outline", "action:view.silhouette"));
    CHECK(answers(en, "black shape", "action:view.silhouette"));
    CHECK(answers(en, "reference image", "guide:reference-images.md"));
    CHECK(answers(en, "mask", "action:mask.brush"));
    // a word nothing here is known by finds nothing (the box then shows the starting points)
    CHECK(helpsearch::lookup("qqzzxx", en, nullptr, 4).empty());
}

TEST(help_search_language_files) {
    std::vector<std::string> errors;
    const helpsearch::Synonyms en = load("en", &errors);
    std::set<std::string> guideFiles;
    // The guide: every chapter and heading anchor a synonym can point to.
    std::map<std::string, std::set<std::string>> anchors;
    for (const auto& entry : std::filesystem::directory_iterator(std::string(SF_TEST_DATA_DIR) + "/../../docs/guide")) {
        if (entry.path().extension() != ".md") continue;
        const guide::Document doc = guide::parse(readFile(entry.path().string()));
        auto& set = anchors[entry.path().filename().string()];
        for (const guide::Block& b : doc.blocks)
            if (b.kind == guide::BlockKind::Heading) set.insert(b.anchor);
    }
    for (const char* code : kCodes) {
        std::vector<std::string> errs;
        const helpsearch::Synonyms syn = load(code, &errs);
        for (const std::string& e : errs) std::printf("  synonyms.%s.tsv %s\n", code, e.c_str());
        CHECK(errs.empty());
        CHECK(!syn.stop.empty());
        CHECK(syn.rows.size() == en.rows.size()); // one row per English row, the same targets in the same order
        for (size_t i = 0; i < syn.rows.size() && i < en.rows.size(); ++i) {
            CHECK(syn.rows[i].targets == en.rows[i].targets);
            CHECK(!syn.rows[i].phrases.empty());
        }
        for (const helpsearch::Row& row : syn.rows)
            for (const std::string& t : row.targets) {
                const helpsearch::Target target = helpsearch::parseTarget(t);
                if (target.kind != helpsearch::Target::Kind::Guide) continue;
                const auto it = anchors.find(target.id);
                CHECK(it != anchors.end());
                if (it == anchors.end()) std::printf("  %s: guide chapter %s does not exist\n", code, target.id.c_str());
                else if (!target.anchor.empty() && !it->second.count(target.anchor)) {
                    CHECK(false);
                    std::printf("  %s: %s has no section #%s\n", code, target.id.c_str(), target.anchor.c_str());
                }
            }
    }
}
