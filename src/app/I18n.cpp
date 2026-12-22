// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The interface language (I18n.h): exact lookups in the compiled-in table, and
// labels put together from a translated part and the parts that never change
// (an icon in front, "##id" behind, "..." or ":" at the end, a printf tail).
#include "app/I18n.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>

namespace sf {

namespace {

std::atomic<int> g_language{int(Language::English)};

struct TransparentHash {
    using is_transparent = void;
    size_t operator()(std::string_view s) const noexcept { return std::hash<std::string_view>{}(s); }
};

using Table = std::unordered_map<std::string_view, const char*>;
Table makeMap(std::span<const i18n::Entry> entries) {
    Table m;
    for (const i18n::Entry& e : entries) m.emplace(e.english, e.translated);
    return m;
}
const Table* tableMap(Language language) {
    static const Table spanish = makeMap(i18n::spanishTable());
    static const Table traditional = makeMap(i18n::traditionalChineseTable());
    static const Table simplified = makeMap(i18n::simplifiedChineseTable());
    static const Table japanese = makeMap(i18n::japaneseTable());
    static const Table french = makeMap(i18n::frenchTable());
    static const Table german = makeMap(i18n::germanTable());
    static const Table italian = makeMap(i18n::italianTable());
    static const Table portuguese = makeMap(i18n::brazilianPortugueseTable());
    static const Table russian = makeMap(i18n::russianTable());
    static const Table korean = makeMap(i18n::koreanTable());
    switch (language) {
    case Language::Spanish: return &spanish;
    case Language::TraditionalChinese: return &traditional;
    case Language::SimplifiedChinese: return &simplified;
    case Language::Japanese: return &japanese;
    case Language::French: return &french;
    case Language::German: return &german;
    case Language::Italian: return &italian;
    case Language::BrazilianPortuguese: return &portuguese;
    case Language::Russian: return &russian;
    case Language::Korean: return &korean;
    default: return nullptr;
    }
}

// Labels put together from a translation (or found to have none), per language, kept for the life of the program
// so the pointers tr() hands out stay valid. Capped: past it, new results go round a small ring instead.
struct Composed {
    bool translated = false;
    std::string text;
};
struct Cache {
    std::mutex mutex;
    std::array<std::unordered_map<std::string, Composed, TransparentHash, std::equal_to<>>, kLanguageCount> byLanguage;
    std::array<std::string, 256> ring;
    size_t ringNext = 0;
};
Cache& cache() {
    static Cache c;
    return c;
}
constexpr size_t kCacheLimit = 1u << 16;

// The translation of `text` appended to `out`: the exact entry, or one for the words before a trailing "...", ":"
// or printf conversion ("Size %.0f" from "Size"). False when there is none.
bool translateCore(Language lang, std::string_view text, std::string& out) {
    if (text.empty()) return false;
    if (const char* exact = i18n::lookup(lang, text)) {
        out += exact;
        return true;
    }
    auto withTail = [&](size_t headEnd, size_t tailStart) {
        const size_t mark = out.size();
        if (headEnd == 0 || !translateCore(lang, text.substr(0, headEnd), out)) {
            out.resize(mark);
            return false;
        }
        out += text.substr(tailStart);
        return true;
    };
    if (text.size() > 3 && text.substr(text.size() - 3) == "...") return withTail(text.size() - 3, text.size() - 3);
    if (text.size() > 1 && text.back() == ':') return withTail(text.size() - 1, text.size() - 1);
    if (const size_t pct = text.find('%'); pct != std::string_view::npos && pct > 0) {
        size_t head = pct;
        while (head > 0 && text[head - 1] == ' ') --head;
        return withTail(head, head);
    }
    return false;
}

// A label in parts: [icon + spaces][words][##id...]. Returns false when the words have no translation.
bool compose(Language lang, std::string_view label, std::string& out) {
    size_t start = 0;
    // Lucide icons (U+E038-U+E798) are UTF-8 0xEE xx xx; the label's words follow after spaces.
    while (start + 3 <= label.size() && static_cast<unsigned char>(label[start]) == 0xEE) {
        start += 3;
        while (start < label.size() && label[start] == ' ') ++start;
    }
    const size_t hash = label.find("##", start);
    const size_t end = hash == std::string_view::npos ? label.size() : hash;
    out.assign(label.substr(0, start));
    if (!translateCore(lang, label.substr(start, end - start), out)) return false;
    out += label.substr(end);
    return true;
}

} // namespace

void setLanguage(Language language) { g_language.store(int(language)); }

Language language() { return Language(g_language.load()); }

const char* languageCode(Language language) {
    switch (language) {
    case Language::Spanish: return "es";
    case Language::TraditionalChinese: return "zh-TW";
    case Language::SimplifiedChinese: return "zh-CN";
    case Language::Japanese: return "ja";
    case Language::French: return "fr";
    case Language::German: return "de";
    case Language::Italian: return "it";
    case Language::BrazilianPortuguese: return "pt-BR";
    case Language::Russian: return "ru";
    case Language::Korean: return "ko";
    default: return "en";
    }
}

Language languageFromCode(std::string_view code) {
    auto is = [&](std::string_view c) { return code == c || (code.size() > c.size() && code.substr(0, c.size()) == c &&
                                                             (code[c.size()] == '-' || code[c.size()] == '_')); };
    if (is("es")) return Language::Spanish;
    if (is("ja")) return Language::Japanese;
    if (is("fr")) return Language::French;
    if (is("de")) return Language::German;
    if (is("it")) return Language::Italian;
    if (is("pt")) return Language::BrazilianPortuguese;
    if (is("ru")) return Language::Russian;
    if (is("ko")) return Language::Korean;
    // Traditional script: zh-TW, zh-HK, zh-MO and zh-Hant-*. Simplified: zh-CN, zh-SG, zh-Hans-* and a bare zh.
    if (is("zh-TW") || is("zh_TW") || is("zh-HK") || is("zh_HK") || is("zh-MO") || is("zh_MO") || is("zh-Hant") ||
        is("zh_Hant"))
        return Language::TraditionalChinese;
    if (is("zh")) return Language::SimplifiedChinese;
    return Language::English;
}

Language languageFromOsLocale(std::string_view tag) {
    // "es_MX.UTF-8@euro" -> "es-mx"; a LANGUAGE-style list ("es:en") -> its first entry.
    std::string t;
    for (const char c : tag) {
        if (c == '.' || c == '@' || c == ':' || c == ',' || c == ';') break;
        t += c == '_' ? '-' : char((c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c);
    }
    const size_t dash = t.find('-');
    const std::string lang = t.substr(0, dash);
    const std::string rest = dash == std::string::npos ? "" : t.substr(dash);
    auto has = [&](const char* part) { return rest.find(part) != std::string::npos; };
    if (lang == "es" || lang == "spa") return Language::Spanish;
    if (lang == "ja" || lang == "jpn") return Language::Japanese;
    if (lang == "fr" || lang == "fra" || lang == "fre") return Language::French;
    if (lang == "de" || lang == "deu" || lang == "ger") return Language::German;
    if (lang == "it" || lang == "ita") return Language::Italian;
    if (lang == "pt" || lang == "por") return Language::BrazilianPortuguese;
    if (lang == "ru" || lang == "rus") return Language::Russian;
    if (lang == "ko" || lang == "kor") return Language::Korean;
    if (lang == "zh" || lang == "zho" || lang == "chi") {
        if (has("-hans")) return Language::SimplifiedChinese;
        if (has("-hant") || has("-tw") || has("-hk") || has("-mo")) return Language::TraditionalChinese;
        return Language::SimplifiedChinese;
    }
    return Language::English;
}

const char* languageName(Language language) {
    switch (language) {
    case Language::Spanish: return "Español";
    case Language::TraditionalChinese: return "繁體中文";
    case Language::SimplifiedChinese: return "简体中文";
    case Language::Japanese: return "日本語";
    case Language::French: return "Français";
    case Language::German: return "Deutsch";
    case Language::Italian: return "Italiano";
    case Language::BrazilianPortuguese: return "Português (Brasil)";
    case Language::Russian: return "Русский";
    case Language::Korean: return "한국어";
    default: return "English";
    }
}

bool languageNeedsCjkFont(Language language) {
    return language == Language::TraditionalChinese || language == Language::SimplifiedChinese || language == Language::Japanese ||
           language == Language::Korean;
}

namespace i18n {

std::span<const Entry> table(Language language) {
    switch (language) {
    case Language::Spanish: return spanishTable();
    case Language::TraditionalChinese: return traditionalChineseTable();
    case Language::SimplifiedChinese: return simplifiedChineseTable();
    case Language::Japanese: return japaneseTable();
    case Language::French: return frenchTable();
    case Language::German: return germanTable();
    case Language::Italian: return italianTable();
    case Language::BrazilianPortuguese: return brazilianPortugueseTable();
    case Language::Russian: return russianTable();
    case Language::Korean: return koreanTable();
    default: return {};
    }
}

const char* lookup(Language language, std::string_view english) {
    const Table* map = tableMap(language);
    if (!map) return nullptr;
    const auto it = map->find(english);
    return it == map->end() ? nullptr : it->second;
}

} // namespace i18n

const char* tr(const char* english) {
    const Language lang = language();
    if (lang == Language::English || !english || !*english) return english;
    const std::string_view key(english);
    if (const char* exact = i18n::lookup(lang, key)) return exact;
    Cache& c = cache();
    std::lock_guard lock(c.mutex);
    auto& map = c.byLanguage[size_t(lang)];
    if (const auto it = map.find(key); it != map.end()) return it->second.translated ? it->second.text.c_str() : english;
    Composed composed;
    composed.translated = compose(lang, key, composed.text);
    if (map.size() < kCacheLimit) {
        const auto it = map.emplace(std::string(key), std::move(composed)).first;
        return it->second.translated ? it->second.text.c_str() : english;
    }
    if (!composed.translated) return english;
    std::string& slot = c.ring[c.ringNext++ % c.ring.size()];
    slot = std::move(composed.text);
    return slot.c_str();
}

std::string tr(const std::string& english) {
    if (language() == Language::English) return english;
    return tr(english.c_str());
}

// "brush.*" actions that are settings, not brushes: their labels are words like any other (tools/i18n/coverage.py
// reads this list too).
constexpr std::string_view kBrushSettingActions[] = {
    "brush.pen_",          "brush.size_",          "brush.scale_size", "brush.share_size", "brush.world_size",
    "brush.new_blank",     "brush.save_settings", "brush.reset_settings", "brush.paste",      "brush.recipe",     "brush.capture_view",
    "brush.asset_activate"};

const char* trAction(std::string_view actionId, const std::string& label) {
    if (actionId.substr(0, 6) == "brush.") {
        bool setting = false;
        for (const std::string_view prefix : kBrushSettingActions) setting = setting || actionId.substr(0, prefix.size()) == prefix;
        if (!setting) return label.c_str(); // a brush: brushes keep their names
    }
    return tr(label.c_str());
}

std::string trPath(std::string_view path) {
    if (language() == Language::English) return std::string(path);
    std::string out;
    size_t start = 0;
    while (true) {
        const size_t sep = path.find(" > ", start);
        out += tr(std::string(path.substr(start, sep == std::string_view::npos ? std::string_view::npos : sep - start)));
        if (sep == std::string_view::npos) break;
        out += " > ";
        start = sep + 3;
    }
    return out;
}

} // namespace sf
