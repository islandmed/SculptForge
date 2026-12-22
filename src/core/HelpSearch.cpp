// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/HelpSearch.h"

#include <algorithm>
#include <cstdint>

namespace sf::helpsearch {

namespace {

using U32 = std::u32string;

U32 decode(std::string_view s) {
    U32 out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp = c;
        int extra = 0;
        if (c >= 0xF0) { cp = c & 0x07; extra = 3; }
        else if (c >= 0xE0) { cp = c & 0x0F; extra = 2; }
        else if (c >= 0xC0) { cp = c & 0x1F; extra = 1; }
        ++i;
        for (; extra > 0 && i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80; --extra, ++i)
            cp = (cp << 6) | (static_cast<unsigned char>(s[i]) & 0x3F);
        out.push_back(cp);
    }
    return out;
}

void encode(char32_t cp, std::string& out) {
    if (cp < 0x80) out += char(cp);
    else if (cp < 0x800) { out += char(0xC0 | (cp >> 6)); out += char(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { out += char(0xE0 | (cp >> 12)); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
    else { out += char(0xF0 | (cp >> 18)); out += char(0x80 | ((cp >> 12) & 0x3F)); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
}

std::string encode(const U32& s) {
    std::string out;
    for (char32_t c : s) encode(c, out);
    return out;
}

// Lower case, and the accent taken off: people type "deplacer" for "déplacer". ß is "ss".
void foldInto(char32_t c, U32& out) {
    if (c >= 'A' && c <= 'Z') { out.push_back(c + 32); return; }
    if (c < 0x80) { out.push_back(c); return; }
    if (c == 0xDF) { out.push_back('s'); out.push_back('s'); return; }
    if (c >= 0xC0 && c <= 0xFF && c != 0xD7 && c != 0xF7) {
        static const char kBase[] = "aaaaaaaceeeeiiiidnooooo\0ouuuuyts" // C0-DF (D7 and DF handled)
                                    "aaaaaaaceeeeiiiidnooooo\0ouuuuyty"; // E0-FF
        const char b = kBase[c - 0xC0];
        if (b) { out.push_back(char32_t(b)); return; }
    }
    if (c == 0x153 || c == 0x152) { out.push_back('o'); out.push_back('e'); return; } // œ
    if (c == 0x141 || c == 0x142) { out.push_back('l'); return; }
    if (c >= 0x391 && c <= 0x3A9 && c != 0x3A2) { out.push_back(c + 32); return; } // Greek
    if (c >= 0x410 && c <= 0x42F) { out.push_back(c + 32); return; }              // Cyrillic
    if (c >= 0x400 && c <= 0x40F) { out.push_back(c == 0x401 ? 0x435 : c + 80); return; }
    if (c == 0x451) { out.push_back(0x435); return; } // ё is е
    out.push_back(c);
}

// A script written without spaces between words, or with particles stuck to them (Chinese, Japanese, Korean).
bool spaceless(char32_t c) {
    return (c >= 0x1100 && c <= 0x11FF) || (c >= 0x3040 && c <= 0x30FF) || (c >= 0x3130 && c <= 0x318F) ||
           (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xAC00 && c <= 0xD7AF) ||
           (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFF66 && c <= 0xFF9F);
}

bool joiner(char32_t c) { return c == '\'' || c == 0x2019 || c == 0x2018; } // "can't" is one word

bool letter(char32_t c) {
    if (c < 0x80) return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
    if (c <= 0xBF) return false;                          // Latin-1 punctuation and signs
    if (c >= 0x2000 && c <= 0x206F) return false;         // general punctuation
    if (c >= 0x3000 && c <= 0x303F) return false;         // CJK punctuation
    if (c >= 0xFF00 && c <= 0xFF0F) return false;         // full-width signs
    if (c >= 0xFF1A && c <= 0xFF20) return false;
    if (c >= 0xFF3B && c <= 0xFF40) return false;
    if (c >= 0xFF5B && c <= 0xFF65) return false;
    return true;
}

U32 foldAll(std::string_view s) {
    U32 out;
    for (char32_t c : decode(s)) foldInto(c, out);
    return out;
}

std::vector<U32> splitWords(const U32& folded) {
    std::vector<U32> out;
    U32 cur;
    for (char32_t c : folded) {
        if (joiner(c)) continue;
        if (letter(c)) {
            cur.push_back(c);
        } else if (!cur.empty()) {
            out.push_back(std::move(cur));
            cur.clear();
        }
    }
    if (!cur.empty()) out.push_back(std::move(cur));
    return out;
}

bool hasSpaceless(const U32& s) {
    return std::any_of(s.begin(), s.end(), [](char32_t c) { return spaceless(c); });
}

// Two words that are the same word to a beginner: equal, one the start of the other ("smooth", "smoother"), or a
// plural s. Short words must be exact (a 3-letter word starts too many others).
bool alike(const U32& a, const U32& b) {
    if (a == b) return true;
    const size_t lo = std::min(a.size(), b.size()), hi = std::max(a.size(), b.size());
    size_t common = 0;
    while (common < lo && a[common] == b[common]) ++common;
    if (common < 3) return false;
    if (common == lo && hi - lo <= (lo <= 3 ? 1u : 4u)) return true; // "cut" / "cuts", "smooth" / "smoother"
    return lo >= 5 && common + 3 >= lo && common >= 5 && hi - common <= 5; // "увеличить" / "увеличение": a shared stem
}

std::string trim(std::string_view s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return std::string(s.substr(a, b - a));
}

} // namespace

std::string lowerUtf8(std::string_view text) { return encode(foldAll(text)); }

std::vector<std::string> words(std::string_view text, const std::vector<std::string>& stop) {
    std::vector<std::string> out;
    for (const U32& w : splitWords(foldAll(text))) {
        std::string s = encode(w);
        if (std::find(stop.begin(), stop.end(), s) == stop.end()) out.push_back(std::move(s));
    }
    return out;
}

namespace {

bool isStop(const U32& w, const std::vector<std::string>& stop) {
    if (stop.empty()) return false;
    const std::string s = encode(w);
    return std::find(stop.begin(), stop.end(), s) != stop.end();
}

PhraseInfo prepare(const U32& folded, const std::vector<std::string>& stop) {
    PhraseInfo info;
    info.spaceless = hasSpaceless(folded);
    for (const U32& w : splitWords(folded)) {
        if (info.spaceless) info.compact += w;
        else if (!isStop(w, stop)) info.words.push_back(w);
    }
    return info;
}

int scorePrepared(const PhraseInfo& q, const PhraseInfo& p) {
    if (p.spaceless) {
        if (p.compact.empty() || q.compact.find(p.compact) == U32::npos) return 0;
        return 100 + 40 * int(p.compact.size()) + (q.compact == p.compact ? 300 : 0);
    }
    if (p.words.empty() || q.words.empty()) return 0;
    uint64_t used = 0; // (a query has far fewer than 64 words; the rest are ignored)
    size_t lastAt = 0;
    bool inOrder = true;
    for (size_t i = 0; i < p.words.size(); ++i) {
        size_t found = q.words.size();
        for (size_t k = 0; k < q.words.size() && k < 64; ++k)
            if (!(used >> k & 1) && alike(q.words[k], p.words[i])) {
                found = k;
                break;
            }
        if (found == q.words.size()) return 0;
        used |= uint64_t(1) << found;
        if (i > 0 && found < lastAt) inOrder = false;
        lastAt = found;
    }
    const size_t n = std::min<size_t>(q.words.size(), 64);
    const bool allUsed = n == 64 ? used == ~uint64_t(0) : used == ((uint64_t(1) << n) - 1);
    return 100 * int(p.words.size()) + (allUsed ? 300 : 0) + (inOrder ? 30 : 0);
}

// The query read once for a spaceless phrase (its letters run together) and for a spaced one (its words).
PhraseInfo prepareQuery(std::string_view query, const std::vector<std::string>& stop) {
    const U32 folded = foldAll(query);
    PhraseInfo info;
    for (const U32& w : splitWords(folded)) {
        info.compact += w;
        if (!isStop(w, stop)) info.words.push_back(w);
    }
    info.spaceless = true; // (both forms are filled)
    return info;
}

} // namespace

int phraseScore(std::string_view query, std::string_view phrase, const std::vector<std::string>& stop) {
    return scorePrepared(prepareQuery(query, stop), prepare(foldAll(phrase), stop));
}

std::vector<Match> matchRows(std::string_view query, const Synonyms& syn, size_t limit) {
    std::vector<Match> out;
    const PhraseInfo q = prepareQuery(query, syn.stop);
    for (size_t r = 0; r < syn.rows.size(); ++r) {
        int best = 0;
        const Row& row = syn.rows[r];
        if (row.info.size() == row.phrases.size())
            for (const PhraseInfo& p : row.info) best = std::max(best, scorePrepared(q, p));
        else // (a row built by hand, not by parseSynonyms)
            for (const std::string& p : row.phrases) best = std::max(best, scorePrepared(q, prepare(foldAll(p), syn.stop)));
        if (best > 0) out.push_back({r, best});
    }
    std::stable_sort(out.begin(), out.end(), [](const Match& a, const Match& b) { return a.score > b.score; });
    if (out.size() > limit) out.resize(limit);
    return out;
}

Target parseTarget(std::string_view text) {
    Target t;
    if (text.rfind("action:", 0) == 0 && text.size() > 7) {
        t.kind = Target::Kind::Action;
        t.id = std::string(text.substr(7));
    } else if (text.rfind("guide:", 0) == 0 && text.size() > 6) {
        t.kind = Target::Kind::Guide;
        const std::string_view rest = text.substr(6);
        const size_t hash = rest.find('#');
        t.id = std::string(rest.substr(0, hash));
        if (hash != std::string_view::npos) t.anchor = std::string(rest.substr(hash + 1));
        if (t.id.size() < 4 || t.id.compare(t.id.size() - 3, 3, ".md") != 0) t = Target{};
    }
    return t;
}

Synonyms parseSynonyms(std::string_view text, std::vector<std::string>* errors) {
    Synonyms syn;
    auto fail = [&](int line, const std::string& what) {
        if (errors) errors->push_back("line " + std::to_string(line) + ": " + what);
    };
    int lineNo = 0;
    for (size_t at = 0; at <= text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos) end = text.size();
        const std::string line = trim(text.substr(at, end - at));
        at = end + 1;
        ++lineNo;
        if (line.empty() || line[0] == '#') continue;
        const size_t tab = line.find('\t');
        if (tab == std::string::npos) {
            fail(lineNo, "no TAB between the phrases and the targets");
            continue;
        }
        const std::string left = trim(line.substr(0, tab)), right = trim(line.substr(tab + 1));
        if (left == "@stop") {
            for (const std::string& w : words(right)) syn.stop.push_back(w);
            continue;
        }
        Row row;
        for (size_t p = 0; p <= left.size();) {
            size_t bar = left.find('|', p);
            if (bar == std::string::npos) bar = left.size();
            const std::string phrase = trim(std::string_view(left).substr(p, bar - p));
            if (!phrase.empty()) row.phrases.push_back(phrase);
            p = bar + 1;
        }
        for (size_t p = 0; p < right.size();) {
            size_t sp = right.find_first_of(" \t", p);
            if (sp == std::string::npos) sp = right.size();
            const std::string target = right.substr(p, sp - p);
            p = sp + 1;
            if (target.empty()) continue;
            if (parseTarget(target).kind == Target::Kind::Bad) {
                fail(lineNo, "unreadable target '" + target + "'");
                continue;
            }
            row.targets.push_back(target);
        }
        if (row.phrases.empty() || row.targets.empty()) {
            fail(lineNo, "a row needs at least one phrase and one target");
            continue;
        }
        syn.rows.push_back(std::move(row));
    }
    for (Row& row : syn.rows) // the phrases read once (the stop words are known now)
        for (const std::string& p : row.phrases) row.info.push_back(prepare(foldAll(p), syn.stop));
    return syn;
}

std::vector<Hit> lookup(std::string_view query, const Synonyms& language, const Synonyms* english, size_t limit) {
    std::vector<Hit> out;
    auto add = [&](const Synonyms& syn, int bonus) {
        for (const Match& m : matchRows(query, syn)) {
            const Row& row = syn.rows[m.row];
            for (size_t i = 0; i < row.targets.size(); ++i) {
                const int score = m.score + bonus - int(i); // a row's first target is its best answer
                auto same = std::find_if(out.begin(), out.end(), [&](const Hit& h) { return h.text == row.targets[i]; });
                if (same != out.end()) {
                    same->score = std::max(same->score, score);
                    continue;
                }
                Hit h;
                h.target = parseTarget(row.targets[i]);
                h.text = row.targets[i];
                h.score = score;
                out.push_back(std::move(h));
            }
        }
    };
    add(language, 10);
    if (english && english != &language) add(*english, 0);
    std::stable_sort(out.begin(), out.end(), [](const Hit& a, const Hit& b) { return a.score > b.score; });
    if (out.size() > limit) out.resize(limit);
    return out;
}

} // namespace sf::helpsearch
