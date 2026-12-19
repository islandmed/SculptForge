// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Help search, the part with no interface: what a first-time sculptor types ("make it smoother", "lost my model")
// matched against the plain-word phrases of a synonym file (one per language, embedded; docs/help-search/synonyms.*.tsv),
// each phrase leading to the actions and guide sections that answer it. The app ranks the rest (action labels, the
// guide's own text) around these rows; src/app/HelpSearch.cpp.
//
// A synonym file is UTF-8 text, one row per line, columns separated by a TAB:
//     # a comment
//     @stop <TAB> words that carry no meaning in this language, separated by spaces ("the a an to my it")
//     undo | go back | take it back <TAB> action:edit.undo guide:navigation.md#undo
// The first column holds the phrases (separated by " | "), the second the targets, separated by spaces:
// "action:ID" is an entry of the action registry, "guide:FILE" or "guide:FILE#anchor" a section of the guide.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace sf::helpsearch {

// A phrase read once for matching (parseSynonyms makes one per phrase): its words without the stop words, folded; or, for a
// script written without spaces, its letters run together.
struct PhraseInfo {
    std::vector<std::u32string> words;
    std::u32string compact;
    bool spaceless = false;
};

struct Row {
    std::vector<std::string> phrases; // as written
    std::vector<std::string> targets; // "action:edit.undo", "guide:masking.md#mask-by-cavity"
    std::vector<PhraseInfo> info;     // one per phrase, made by parseSynonyms
};

struct Synonyms {
    std::vector<std::string> stop; // lower case
    std::vector<Row> rows;
    std::string language; // the file's language code ("en"), set by the caller
};

// Reads a synonym file. A line that cannot be read is skipped and described in ERRORS ("line 12: ...").
Synonyms parseSynonyms(std::string_view text, std::vector<std::string>* errors = nullptr);

struct Target {
    enum class Kind { Bad, Action, Guide } kind = Kind::Bad;
    std::string id;     // the action id, or the guide file ("masking.md")
    std::string anchor; // a guide section's anchor ("" = the chapter's start)
};
Target parseTarget(std::string_view text);

// Lower case (ASCII, Latin, Greek and Cyrillic letters) in UTF-8.
std::string lowerUtf8(std::string_view text);

// The words of TEXT, lower case, punctuation gone, with every word in STOP dropped. A script written without spaces
// (Chinese, Japanese) or with particles stuck on its words (Korean) gives one "word" per run of letters: matching it
// is by substring, see `phraseMatches`.
std::vector<std::string> words(std::string_view text, const std::vector<std::string>& stop = {});

// How well one PHRASE answers QUERY: 0 = not at all. Every word of the phrase has to be in the query (as a word, or as
// the start of one: "smooth" is in "smoother"; a run of Chinese, Japanese or Korean letters as a part of one). More words
// matched, the whole query used up and the words in order score higher.
int phraseScore(std::string_view query, std::string_view phrase, const std::vector<std::string>& stop);

struct Match {
    size_t row = 0;
    int score = 0;
};
// The rows of SYN that answer QUERY, best first (at most LIMIT).
std::vector<Match> matchRows(std::string_view query, const Synonyms& syn, size_t limit = 12);

// Both the language's rows and the English ones: the targets of every row that answers QUERY in either, best first,
// without repeats, tagged with the score of the row that named them.
struct Hit {
    Target target;
    std::string text; // as written in the row ("action:edit.undo")
    int score = 0;
};
std::vector<Hit> lookup(std::string_view query, const Synonyms& language, const Synonyms* english, size_t limit = 16);

} // namespace sf::helpsearch
