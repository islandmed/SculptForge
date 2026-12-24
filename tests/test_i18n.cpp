// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The interface language (#44, app/I18n.h): exact lookups, the English fallback, labels whose "##id" must not
// change, icon prefixes and printf tails, and Spanish, Chinese, Japanese, Italian and Portuguese tables that are safe to hand to printf
// and that the UI fonts can draw.
#include "TestHarness.h"

#include "ai/EeveeLighting.h"

#include "app/I18n.h"
#include "app/NavBindings.h"
#include "core/LitMaterial.h"
#include "core/Parts.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using namespace sf;

namespace {

// Restores the language when a test ends, so the other tests run in English.
struct LanguageScope {
    Language saved = language();
    explicit LanguageScope(Language lang) { setLanguage(lang); }
    ~LanguageScope() { setLanguage(saved); }
};

// The printf conversions of a format string, in order ("%d", "%.1f", "%%" ...). A '%' right after a digit ("10% smaller",
// in help text no one hands to printf) is a plain percent sign; "50%%" is still a conversion.
std::vector<std::string> conversions(std::string_view s) {
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '%') continue;
        if (i > 0 && s[i - 1] >= '0' && s[i - 1] <= '9' && (i + 1 >= s.size() || s[i + 1] != '%')) continue;
        size_t j = i + 1;
        while (j < s.size() && std::string_view("-+ #0123456789.*hlzjt").find(s[j]) != std::string_view::npos) ++j;
        if (j < s.size()) out.emplace_back(s.substr(i, j - i + 1));
        i = j;
    }
    return out;
}

// The code points of a UTF-8 string.
std::vector<unsigned> codepoints(std::string_view s) {
    std::vector<unsigned> out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        unsigned cp = c;
        size_t n = 1;
        if (c >= 0xF0) n = 4, cp = c & 0x07;
        else if (c >= 0xE0) n = 3, cp = c & 0x0F;
        else if (c >= 0xC0) n = 2, cp = c & 0x1F;
        for (size_t k = 1; k < n && i + k < s.size(); ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        out.push_back(cp);
        i += n;
    }
    return out;
}

// In Inter as the UI rasterises it (Basic Latin + Latin-1) or the Lucide icons (U+E000-U+F8FF).
bool inLatinFont(unsigned cp) {
    return cp == '\n' || (cp >= 0x20 && cp <= 0x7E) || (cp >= 0xA0 && cp <= 0xFF) || (cp >= 0xE000 && cp <= 0xF8FF);
}

// The BMP code points an OpenType font maps to a glyph (its format 4 cmap), read straight from the file.
std::set<unsigned> fontCodepoints(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    const std::string d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    auto u16 = [&](size_t o) { return o + 2 <= d.size() ? unsigned(uint8_t(d[o])) << 8 | uint8_t(d[o + 1]) : 0u; };
    auto u32 = [&](size_t o) { return u16(o) << 16 | u16(o + 2); };
    std::set<unsigned> out;
    size_t cmap = 0;
    for (unsigned t = 0, n = u16(4); t < n; ++t)
        if (d.compare(12 + t * 16, 4, "cmap") == 0) cmap = u32(12 + t * 16 + 8);
    if (!cmap) return out;
    for (unsigned t = 0, n = u16(cmap + 2); t < n; ++t) {
        const size_t sub = cmap + u32(cmap + 4 + t * 8 + 4);
        if (u16(sub) != 4) continue;
        const unsigned segs = u16(sub + 6) / 2;
        const size_t ends = sub + 14, starts = ends + segs * 2 + 2, deltas = starts + segs * 2, offsets = deltas + segs * 2;
        for (unsigned i = 0; i < segs; ++i) {
            const unsigned end = u16(ends + i * 2), start = u16(starts + i * 2), delta = u16(deltas + i * 2);
            const unsigned ro = u16(offsets + i * 2);
            for (unsigned c = start; c <= end && c != 0xFFFF; ++c) {
                unsigned glyph = 0;
                if (ro == 0) glyph = (c + delta) & 0xFFFF;
                else if (const unsigned g = u16(offsets + i * 2 + ro + (c - start) * 2)) glyph = (g + delta) & 0xFFFF;
                if (glyph) out.insert(c);
            }
        }
        break;
    }
    return out;
}

} // namespace

TEST(i18n_english_returns_the_argument) {
    LanguageScope scope(Language::English);
    const char* text = "Decimate##remesh";
    CHECK(tr(text) == text); // the very same pointer: no copy, no lookup
    CHECK(tr(std::string("Undo")) == "Undo");
    CHECK(trPath("Tool > Geometry") == "Tool > Geometry");
    CHECK(tr(static_cast<const char*>(nullptr)) == nullptr);
}

TEST(i18n_spanish_lookup_and_fallback) {
    LanguageScope scope(Language::Spanish);
    CHECK(std::string(tr("Preferences")) == "Preferencias");
    CHECK(std::string(tr("Undo")) == "Deshacer");
    CHECK(std::string(tr("Masking")) == "Enmascarado");
    // No entry: the English text, unchanged (and the same pointer).
    const char* missing = "Frobnicate the widget";
    CHECK(tr(missing) == missing);
    CHECK(std::string(tr("Unknown##some.id")) == "Unknown##some.id");
    CHECK(std::string(tr("")) == "");
    // Brand and tool names stay as they are.
    CHECK(std::string(tr("Forge Spheres")) == "Forge Spheres");
    CHECK(std::string(tr("Quad Remesh")) == "Quad Remesh");
    CHECK(std::string(tr("Library")) == "Biblioteca");
    CHECK(std::string(tr("Part")) == "Pieza");
    // Brush names are never translated, even where the word has an entry ("Move" the tool is "Mover").
    const std::string move = "Move";
    CHECK(std::string(trAction("brush.move", move)) == "Move");
    const std::string on = "On"; // a brush setting, not a brush: translated
    CHECK(std::string(trAction("brush.pen_size_on", on)) == "Activado");
    CHECK(std::string(trAction("tool.move", move)) == "Mover");
    CHECK(trPath("Tool > Geometry") == "Herramienta > Geometría");
    CHECK(trPath("Tool > Frobnicate") == "Herramienta > Frobnicate");
}

TEST(i18n_keeps_ids_icons_and_tails) {
    LanguageScope scope(Language::Spanish);
    // Everything from "##" on is kept exactly, so the ImGui id of the item stays the same.
    CHECK(std::string(tr("Decimate##decimate")) == "Diezmar##decimate");
    CHECK(std::string(tr("Keep Masked##remesh")) == "Conservar máscara##remesh");
    CHECK(std::string(tr("Show Face Groups##render")) == "Mostrar grupos de caras##render");
    CHECK(std::string(tr("Display###window.display")) == "Visualización###window.display");
    CHECK(std::string(tr("##only.an.id")) == "##only.an.id");
    // An icon in front is kept, the words after it translated.
    CHECK(std::string(tr("\xee\x80\xb8  Filter")) == "\xee\x80\xb8  Filtrar");
    // "..." and ":" endings, and printf tails, when there is no exact entry.
    CHECK(std::string(tr("Save As...")) == "Guardar como...");
    CHECK(std::string(tr("Open...##file.open")) == "Abrir...##file.open");
    CHECK(std::string(tr("Shelf tiles:")) == "Fichas del estante:");
    CHECK(std::string(tr("Size %.0f")) == "Tamaño de dibujo %.0f");
    CHECK(std::string(tr("Resolution %.0f")) == "Resolución %.0f");
    // An exact entry wins over the pieces.
    CHECK(std::string(tr("Every %d min")) == "Cada %d min");
    // The pointer stays valid and the same on later calls (labels are asked for every frame).
    const char* first = tr("Decimate##decimate");
    CHECK(first == tr("Decimate##decimate"));
    // Back in English the original text comes back.
    setLanguage(Language::English);
    CHECK(std::string(tr("Decimate##decimate")) == "Decimate##decimate");
}

TEST(i18n_language_codes) {
    CHECK(std::string(languageCode(Language::English)) == "en");
    CHECK(std::string(languageCode(Language::Spanish)) == "es");
    CHECK(languageFromCode("es") == Language::Spanish);
    CHECK(languageFromCode("es-MX") == Language::Spanish);
    CHECK(languageFromCode("en") == Language::English);
    CHECK(languageFromCode("klingon") == Language::English);
    CHECK(languageFromCode("") == Language::English);
    CHECK(std::string(languageName(Language::Spanish)) == "Espa\xc3\xb1ol");
    CHECK(std::string(languageCode(Language::TraditionalChinese)) == "zh-TW");
    CHECK(languageFromCode("zh-TW") == Language::TraditionalChinese);
    CHECK(languageFromCode("zh_TW") == Language::TraditionalChinese);
    CHECK(languageFromCode("zh-HK") == Language::TraditionalChinese);
    CHECK(languageFromCode("zh-Hant-TW") == Language::TraditionalChinese);
    CHECK(std::string(languageCode(Language::SimplifiedChinese)) == "zh-CN");
    CHECK(languageFromCode("zh-CN") == Language::SimplifiedChinese);
    CHECK(languageFromCode("zh_CN") == Language::SimplifiedChinese);
    CHECK(languageFromCode("zh-SG") == Language::SimplifiedChinese);
    CHECK(languageFromCode("zh-Hans") == Language::SimplifiedChinese);
    CHECK(languageFromCode("zh-Hans-CN") == Language::SimplifiedChinese);
    CHECK(languageFromCode("zh") == Language::SimplifiedChinese);
    CHECK(languageFromCode("zh-Hant-HK") == Language::TraditionalChinese);
    CHECK(languageFromCode("zh-MO") == Language::TraditionalChinese);
    CHECK(languageFromCode("esperanto") == Language::English);
    CHECK(languageFromCode(languageCode(Language::TraditionalChinese)) == Language::TraditionalChinese);
    CHECK(languageFromCode(languageCode(Language::SimplifiedChinese)) == Language::SimplifiedChinese);
    CHECK(std::string(languageName(Language::SimplifiedChinese)) == "\u7b80\u4f53\u4e2d\u6587");
    CHECK(std::string(languageCode(Language::Japanese)) == "ja");
    CHECK(languageFromCode("ja") == Language::Japanese);
    CHECK(languageFromCode("ja-JP") == Language::Japanese);
    CHECK(languageFromCode("ja_JP") == Language::Japanese);
    CHECK(languageFromCode(languageCode(Language::Japanese)) == Language::Japanese);
    CHECK(std::string(languageName(Language::Japanese)) == "\u65e5\u672c\u8a9e"); // 日本語
    CHECK(languageFromCode("jam") == Language::English);                                // Jamaican Creole is not Japanese
    CHECK(std::string(languageCode(Language::French)) == "fr");
    CHECK(languageFromCode("fr") == Language::French);
    CHECK(languageFromCode("fr-FR") == Language::French);
    CHECK(languageFromCode("fr_CA") == Language::French);
    CHECK(languageFromCode(languageCode(Language::French)) == Language::French);
    CHECK(std::string(languageName(Language::French)) == "Fran\u00e7ais");
    CHECK(std::string(languageCode(Language::German)) == "de");
    CHECK(languageFromCode("de") == Language::German);
    CHECK(languageFromCode("de-AT") == Language::German);
    CHECK(languageFromCode("de_CH") == Language::German);
    CHECK(languageFromCode(languageCode(Language::German)) == Language::German);
    CHECK(std::string(languageName(Language::German)) == "Deutsch");
    CHECK(languageFromCode("frobnicate") == Language::English);
    CHECK(languageFromCode("deutsch") == Language::English); // only the code, not the name
    CHECK(std::string(languageCode(Language::Italian)) == "it");
    CHECK(languageFromCode("it") == Language::Italian);
    CHECK(languageFromCode("it-IT") == Language::Italian);
    CHECK(languageFromCode("it_CH") == Language::Italian);
    CHECK(std::string(languageName(Language::Italian)) == "Italiano");
    CHECK(std::string(languageCode(Language::BrazilianPortuguese)) == "pt-BR");
    CHECK(languageFromCode("pt-BR") == Language::BrazilianPortuguese);
    CHECK(languageFromCode("pt_BR") == Language::BrazilianPortuguese);
    CHECK(languageFromCode("pt") == Language::BrazilianPortuguese);
    CHECK(languageFromCode("pt-PT") == Language::BrazilianPortuguese);
    CHECK(languageFromCode(languageCode(Language::BrazilianPortuguese)) == Language::BrazilianPortuguese);
    CHECK(std::string(languageName(Language::BrazilianPortuguese)) == "Portugu\xc3\xaas (Brasil)");
    CHECK(languageFromCode("itx") == Language::English);
    CHECK(languageFromCode("ptolemaic") == Language::English);
    CHECK(std::string(languageCode(Language::Russian)) == "ru");
    CHECK(languageFromCode("ru") == Language::Russian);
    CHECK(languageFromCode("ru-RU") == Language::Russian);
    CHECK(languageFromCode("ru_UA") == Language::Russian);
    CHECK(languageFromCode(languageCode(Language::Russian)) == Language::Russian);
    CHECK(std::string(languageName(Language::Russian)) == "\u0420\u0443\u0441\u0441\u043a\u0438\u0439"); // Русский
    CHECK(std::string(languageCode(Language::Korean)) == "ko");
    CHECK(languageFromCode("ko") == Language::Korean);
    CHECK(languageFromCode("ko-KR") == Language::Korean);
    CHECK(languageFromCode("ko_KR") == Language::Korean);
    CHECK(languageFromCode(languageCode(Language::Korean)) == Language::Korean);
    CHECK(std::string(languageName(Language::Korean)) == "\ud55c\uad6d\uc5b4"); // 한국어
    CHECK(languageFromCode("rus") == Language::English);  // only the two-letter code, not ISO 639-2
    CHECK(languageFromCode("kon") == Language::English);  // Kongo is not Korean
}

// The first start (App::offerFirstRunLanguage): the OS's own tag -> a shipped language, from what Windows
// (es-MX, zh-TW), macOS (zh-Hant-TW, es-419) and Linux (es_ES.UTF-8, zh_CN.UTF-8@x, C) hand over.
TEST(i18n_os_locale_maps_to_a_shipped_language) {
    const Language es = Language::Spanish, tc = Language::TraditionalChinese, sc = Language::SimplifiedChinese,
                   ja = Language::Japanese, it = Language::Italian, pt = Language::BrazilianPortuguese, en = Language::English;
    for (const char* tag : {"es", "es-ES", "es-MX", "es-419", "es_ES.UTF-8", "es_MX.UTF-8@euro", "ES-es", "es:en"})
        CHECK(languageFromOsLocale(tag) == es);
    for (const char* tag : {"zh-TW", "zh-HK", "zh-MO", "zh-Hant", "zh-Hant-TW", "zh-Hant-HK", "zh_TW.UTF-8", "zh_HK.utf8",
                            "zh-tw"})
        CHECK(languageFromOsLocale(tag) == tc);
    for (const char* tag : {"zh-CN", "zh-SG", "zh-Hans", "zh-Hans-CN", "zh-Hans-HK", "zh_CN.UTF-8", "zh_SG.UTF-8@x", "zh"})
        CHECK(languageFromOsLocale(tag) == sc);
    for (const char* tag : {"ja", "ja-JP", "ja_JP.UTF-8", "ja_JP.eucJP", "JA-jp", "jpn", "ja:en", "ja-JP-u-ca-japanese"})
        CHECK(languageFromOsLocale(tag) == ja);
    for (const char* tag : {"fr", "fr-FR", "fr-CA", "fr_BE.UTF-8", "fr_CH.utf8", "FR-fr", "fra", "fr:en"})
        CHECK(languageFromOsLocale(tag) == Language::French);
    for (const char* tag : {"de", "de-DE", "de-AT", "de-CH", "de_DE.UTF-8", "de_AT.UTF-8@euro", "DE-de", "deu", "de:en"})
        CHECK(languageFromOsLocale(tag) == Language::German);
    for (const char* tag : {"it", "it-IT", "it_IT.UTF-8", "it-CH", "IT-it", "ita", "it:en", "it_IT.UTF-8@euro"})
        CHECK(languageFromOsLocale(tag) == it);
    // One Portuguese: Brazilian (pt-PT readers get it too, until a European table exists).
    for (const char* tag : {"pt", "pt-BR", "pt_BR.UTF-8", "pt-PT", "pt_PT", "pt_PT.UTF-8@euro", "PT-br", "por", "pt:en"})
        CHECK(languageFromOsLocale(tag) == pt);
    for (const char* tag : {"ru", "ru-RU", "ru-UA", "ru_RU.UTF-8", "ru_RU.KOI8-R", "RU-ru", "rus", "ru:en", "ru-Cyrl-RU"})
        CHECK(languageFromOsLocale(tag) == Language::Russian);
    for (const char* tag : {"ko", "ko-KR", "ko_KR.UTF-8", "ko_KR.eucKR", "KO-kr", "kor", "ko:en", "ko-Kore-KR"})
        CHECK(languageFromOsLocale(tag) == Language::Korean);
    // Not shipped, English, or no language at all: English (the welcome's language row is the offer).
    for (const char* tag : {"en-US", "en_GB.UTF-8", "frobnicate", "deutsch", "jam", "kok", "esperanto", "est-EE", "et_EE.UTF-8",
                            "itx", "ptx", "C", "POSIX", "", ".UTF-8", "@euro"})
        CHECK(languageFromOsLocale(tag) == en);
}

TEST(i18n_tables_are_well_formed) {
  for (const Language lang : {Language::Spanish, Language::TraditionalChinese, Language::SimplifiedChinese, Language::Japanese,
                              Language::Italian, Language::BrazilianPortuguese, Language::French, Language::German, Language::Russian, Language::Korean}) {
    std::set<std::string_view> seen;
    int problems = 0;
    for (const i18n::Entry& e : i18n::table(lang)) {
        const std::string_view en = e.english, es = e.translated;
        // One entry per English text, both sides non-empty, no ImGui ids in the table (tr() keeps those).
        if (!seen.insert(en).second || en.empty() || es.empty() || en.find("##") != std::string_view::npos ||
            es.find("##") != std::string_view::npos) {
            std::printf("  bad entry: \"%.*s\"\n", int(en.size()), en.data());
            ++problems;
        }
        // Formats are handed to printf: the translation has the same conversions, in the same order.
        if (conversions(en) != conversions(es)) {
            std::printf("  printf conversions differ: \"%.*s\"\n", int(en.size()), en.data());
            ++problems;
        }
        // Leading and trailing spaces line up with the English (they are layout).
        if ((en.front() == ' ') != (es.front() == ' ') || (en.back() == ' ') != (es.back() == ' ')) {
            std::printf("  spacing differs: \"%.*s\"\n", int(en.size()), en.data());
            ++problems;
        }
    }
    CHECK(problems == 0);
    CHECK(seen.size() > 300);
  }
}

TEST(i18n_latin_tables_fit_the_font) {
    // The UI font is Inter rasterised with ImGui's default ranges, Basic Latin + Latin-1 (U+0020-U+00FF), plus the
    // Lucide icons (U+E000-U+F8FF): every character of the table has to be in those, or it draws as "?".
    // (French and German too: no oe ligature, curly quotes or typographic dashes, which Latin-1 lacks.)
    int outside = 0;
    for (const Language lang : {Language::Spanish, Language::Italian, Language::BrazilianPortuguese, Language::French, Language::German}) {
        for (const i18n::Entry& e : i18n::table(lang))
            for (const unsigned cp : codepoints(e.translated))
                if (!inLatinFont(cp)) {
                    std::printf("  U+%04X is not in the UI font: \"%s\"\n", cp, e.translated);
                    ++outside;
                }
        for (const unsigned cp : codepoints(languageName(lang)))
            if (!inLatinFont(cp)) ++outside;
    }
    CHECK(outside == 0);
}

TEST(i18n_cjk_table_fits_the_font) {
    // Chinese and Japanese text is Inter, the icons, and a Noto Sans CJK subset merged in (App::mergeCjkFont): NotoSansTC-UI.otf
    // for Traditional, NotoSansSC-UI.otf for Simplified, NotoSansJP-UI.otf for Japanese, each with only the characters its
    // table uses. A character it lacks
    // draws as "?": run tools/i18n/subset_cjk_font.py.
    const std::string fonts = std::string(SF_TEST_DATA_DIR) + "/../../assets/fonts/";
    struct Face {
        Language language;
        const char* file;
    };
    for (const Face face : {Face{Language::TraditionalChinese, "NotoSansTC-UI.otf"},
                            Face{Language::SimplifiedChinese, "NotoSansSC-UI.otf"},
                            Face{Language::Japanese, "NotoSansJP-UI.otf"},
                            Face{Language::Korean, "NotoSansKR-UI.otf"}}) {
        const std::set<unsigned> cjk = fontCodepoints(fonts + face.file);
        CHECK(cjk.size() > 500);
        std::set<unsigned> missing;
        for (const i18n::Entry& e : i18n::table(face.language))
            for (const unsigned cp : codepoints(e.translated))
                if (!inLatinFont(cp) && !cjk.count(cp) && missing.insert(cp).second)
                    std::printf("  U+%04X is not in %s: \"%s\"\n", cp, face.file, e.translated);
        // The Preferences button shows the language's own name in every language (App::mergeCjkFont's name ranges).
        for (const unsigned cp : codepoints(languageName(face.language)))
            if (!cjk.count(cp)) missing.insert(cp);
        CHECK(missing.empty());
    }
}

TEST(i18n_russian_table_fits_the_font) {
    // Russian is Inter (Cyrillic included), merged for U+0400-U+04FF by App::mergeCjkFont: every character of the table is
    // Latin-1, an icon, or a Cyrillic letter both Inter faces (Regular, SemiBold for titles) have.
    const std::string fonts = std::string(SF_TEST_DATA_DIR) + "/../../assets/fonts/";
    const std::set<unsigned> regular = fontCodepoints(fonts + "Inter-Regular.ttf"), semibold = fontCodepoints(fonts + "Inter-SemiBold.ttf");
    CHECK(regular.size() > 500);
    CHECK(semibold.size() > 500);
    int outside = 0;
    auto check = [&](const char* text) {
        for (const unsigned cp : codepoints(text))
            if (!inLatinFont(cp) && !(cp >= 0x400 && cp <= 0x4FF && regular.count(cp) && semibold.count(cp))) {
                std::printf("  U+%04X is not drawn in Russian: \"%s\"\n", cp, text);
                ++outside;
            }
    };
    for (const i18n::Entry& e : i18n::russianTable()) check(e.translated);
    check(languageName(Language::Russian)); // (the Preferences button, in every language)
    CHECK(outside == 0);
}

TEST(i18n_chinese_lookup_keeps_ids_and_brush_names) {
    LanguageScope scope(Language::TraditionalChinese);
    CHECK(std::string(tr("Preferences##palette.preferences")) == "\u504f\u597d\u8a2d\u5b9a##palette.preferences");
    CHECK(std::string(tr("Open...##file.open")) == "\u958b\u555f...##file.open");
    CHECK(std::string(tr("Frobnicate")) == "Frobnicate"); // no entry: English
    const std::string move = "Move";
    CHECK(std::string(trAction("brush.move", move)) == "Move");
    const std::string on = "On"; // a brush setting, not a brush: translated
    CHECK(std::string(trAction("brush.pen_size_on", on)) == "\u958b\u555f");
    CHECK(trPath("Tool > Geometry") == "\u5de5\u5177 > \u5e7e\u4f55");
}

TEST(i18n_italian_and_portuguese_lookup) {
    {
        LanguageScope scope(Language::Italian);
        CHECK(std::string(tr("Undo")) == "Annulla");
        CHECK(std::string(tr("Preferences##palette.preferences")).find("##palette.preferences") != std::string::npos);
        CHECK(std::string(trAction("brush.move", std::string("Move"))) == "Move"); // brushes keep their names
        CHECK(std::string(tr("Frobnicate")) == "Frobnicate");                      // no entry: English
        CHECK(std::string(tr("Forge Spheres")) == "Forge Spheres");
        CHECK(std::string(tr("Lit Sphere")) == "Lit Sphere");
    }
    {
        LanguageScope scope(Language::BrazilianPortuguese);
        CHECK(std::string(tr("Undo")) == "Desfazer");
        CHECK(std::string(tr("Preferences##palette.preferences")).find("##palette.preferences") != std::string::npos);
        CHECK(std::string(trAction("brush.move", std::string("Move"))) == "Move");
        CHECK(std::string(tr("Frobnicate")) == "Frobnicate");
        CHECK(std::string(tr("Forge Spheres")) == "Forge Spheres");
        CHECK(std::string(tr("Lit Sphere")) == "Lit Sphere");
    }
    // European Portuguese words and Spanish leftovers must not creep into the Brazilian table (a quick tripwire).
    int european = 0;
    for (const i18n::Entry& e : i18n::brazilianPortugueseTable())
        for (const char* pt : {"ecr\xc3\xa3", "Ficheiro", "ficheiro", "utilizador", "Utilizador", " a carregar"})
            if (std::strstr(e.translated, pt) && !std::strstr(e.english, pt)) {
                std::printf("  European Portuguese form in: \"%s\"\n", e.translated);
                ++european;
            }
    CHECK(european == 0);
}

TEST(i18n_japanese_lookup) {
    LanguageScope scope(Language::Japanese);
    CHECK(std::string(tr("Undo")) == "\u5143\u306b\u623b\u3059");                                     // 元に戻す
    CHECK(std::string(tr("Preferences##palette.preferences")).find("##palette.preferences") != std::string::npos);
    CHECK(std::string(trAction("brush.move", std::string("Move"))) == "Move");                     // brushes keep their names
    CHECK(std::string(tr("Frobnicate")) == "Frobnicate");                                          // no entry: English
    // Our own names stay Latin, the generic words are Japanese (no Chinese-only forms slipped in).
    CHECK(std::string(tr("Forge Spheres")).find("Forge Spheres") != std::string::npos);
    int rival = 0;
    for (const i18n::Entry& e : i18n::japaneseTable())
        for (const char* simplified : {"\u8bbe\u7f6e", "\u9009\u62e9", "\u7f51\u683c", "\u7ed8\u5236"}) // 设置 选择 网格 绘制
            if (std::strstr(e.translated, simplified)) {
                std::printf("  Simplified Chinese form in: \"%s\"\n", e.translated);
                ++rival;
            }
    CHECK(rival == 0);
}

TEST(i18n_french_and_german_lookup) {
    {
        LanguageScope scope(Language::French);
        CHECK(std::string(tr("Undo")) == "Annuler");
        CHECK(std::string(tr("Preferences##palette.preferences")).find("##palette.preferences") != std::string::npos);
        CHECK(std::string(trAction("brush.move", std::string("Move"))) == "Move"); // brushes keep their names
        CHECK(std::string(tr("Frobnicate")) == "Frobnicate");                       // no entry: English
        CHECK(std::string(tr("Forge Spheres")).find("Forge Spheres") != std::string::npos);
    }
    {
        LanguageScope scope(Language::German);
        CHECK(std::string(tr("Preferences##palette.preferences")).find("##palette.preferences") != std::string::npos);
        CHECK(std::string(trAction("brush.move", std::string("Move"))) == "Move");
        CHECK(std::string(tr("Frobnicate")) == "Frobnicate");
        CHECK(std::string(tr("Forge Spheres")).find("Forge Spheres") != std::string::npos);
        CHECK(std::string(tr("Quad Remesh")).find("Quad Remesh") != std::string::npos);
    }
}

TEST(i18n_russian_and_korean_lookup) {
    {
        LanguageScope scope(Language::Russian);
        CHECK(std::string(tr("Preferences##palette.preferences")).find("##palette.preferences") != std::string::npos);
        CHECK(std::string(tr("Preferences")) != "Preferences");
        CHECK(std::string(trAction("brush.move", std::string("Move"))) == "Move"); // brushes keep their names
        CHECK(std::string(tr("Frobnicate")) == "Frobnicate");                       // no entry: English
        CHECK(std::string(tr("Forge Spheres")).find("Forge Spheres") != std::string::npos);
        CHECK(std::string(tr("Quad Remesh")).find("Quad Remesh") != std::string::npos);
    }
    {
        LanguageScope scope(Language::Korean);
        CHECK(std::string(tr("Preferences##palette.preferences")).find("##palette.preferences") != std::string::npos);
        CHECK(std::string(tr("Preferences")) != "Preferences");
        CHECK(std::string(trAction("brush.move", std::string("Move"))) == "Move");
        CHECK(std::string(tr("Frobnicate")) == "Frobnicate");
        CHECK(std::string(tr("Forge Spheres")).find("Forge Spheres") != std::string::npos);
        CHECK(std::string(tr("Quad Remesh")).find("Quad Remesh") != std::string::npos);
        // Hangul only: no Chinese or Japanese forms slipped in (the font has Hangul and the punctuation, not Hanzi).
        int hanzi = 0;
        for (const i18n::Entry& e : i18n::koreanTable())
            for (const unsigned cp : codepoints(e.translated))
                if ((cp >= 0x3040 && cp <= 0x30FF) || (cp >= 0x4E00 && cp <= 0x9FFF)) {
                    std::printf("  kana or Hanzi in: \"%s\"\n", e.translated);
                    ++hanzi;
                    break;
                }
        CHECK(hanzi == 0);
    }
}

TEST(i18n_simplified_chinese_lookup) {
    LanguageScope scope(Language::SimplifiedChinese);
    CHECK(std::string(tr("Preferences##palette.preferences")) == "\u504f\u597d\u8bbe\u7f6e##palette.preferences"); // 偏好设置
    CHECK(std::string(tr("Undo")) == "\u64a4\u9500");                                                     // 撤销
    CHECK(std::string(trAction("brush.move", std::string("Move"))) == "Move");
    CHECK(trPath("Tool > Geometry") == "\u5de5\u5177 > \u51e0\u4f55"); // 工具 > 几何
    // Mainland words, not the Taiwan ones the table was converted from.
    int taiwanese = 0;
    for (const i18n::Entry& e : i18n::simplifiedChineseTable())
        for (const char* tw : {"\u9884\u8bbe\u503c", "\u5de5\u5177\u5217", "\u62d6\u66f3", "\u6309\u4e00\u4e0b",
                               "\u7b97\u7ed8", "\u5feb\u901f\u952e"}) // 预设值 工具列 拖曳 按一下 算绘 快速键
            if (std::strstr(e.translated, tw)) {
                std::printf("  Taiwan term in: \"%s\"\n", e.translated);
                ++taiwanese;
            }
    CHECK(taiwanese == 0);
}

// The built-in insert sets' names, tooltips and their pieces' names (from the set's file, so a new piece needs its entry)
// are shown through tr() (PanelParts.cpp): each language has them.
TEST(i18n_builtin_insert_sets_translated) {
    for (const sf::BuiltinInsertSet& b : sf::builtinInsertSets()) {
        std::vector<sf::InsertSetItem> items;
        std::string err;
        CHECK(sf::listInsertSet(std::string(sf::kBuiltinInsertSetPrefix) + b.id, items, err));
        std::vector<std::string> names{b.name, b.about};
        for (const sf::InsertSetItem& it : items) names.push_back(it.name);
        for (const sf::Language l : {sf::Language::Spanish, sf::Language::TraditionalChinese, sf::Language::SimplifiedChinese,
                                     sf::Language::Japanese, sf::Language::Italian, sf::Language::BrazilianPortuguese,
                                     sf::Language::French, sf::Language::German, sf::Language::Russian, sf::Language::Korean})
            for (const std::string& n : names) {
                if (!sf::i18n::lookup(l, n)) std::printf("  no %s translation for \"%s\"\n", sf::languageCode(l), n.c_str());
                CHECK(sf::i18n::lookup(l, n) != nullptr);
            }
    }
}

TEST(i18n_eevee_lighting_labels_are_translated) {
    // The Render window's lighting options show these through tr() from tables (ai/EeveeLighting.h), not as literals at the
    // call, so tools/i18n/coverage.py cannot see them. AgX is a name and stays as it is.
    std::set<std::string> texts{"Light", "Lights", "World"};
    int count = 0;
    const char* const* worlds = sf::renderbridge::blender::eeveeWorldTypes(count);
    for (int i = 0; i < count; ++i)
        if (std::string(worlds[i]) != "hdri") texts.insert(sf::renderbridge::blender::eeveeWorldLabel(worlds[i])); // (HDRI: a name)
    const char* const* views = sf::renderbridge::blender::eeveeViewTransforms(count);
    for (int i = 0; i < count; ++i)
        if (std::string(views[i]) != "agx") texts.insert(sf::renderbridge::blender::eeveeViewTransformLabel(views[i]));
    for (const char* kind : {"area", "sun", "point"}) texts.insert(sf::renderbridge::blender::eeveeKindLabel(kind));
    for (const Language language : {Language::Spanish, Language::TraditionalChinese, Language::SimplifiedChinese, Language::Japanese,
                                    Language::Italian, Language::BrazilianPortuguese, Language::French, Language::German, Language::Russian, Language::Korean})
        for (const std::string& t : texts) {
            if (!i18n::lookup(language, t)) std::printf("  %s has no translation of \"%s\"\n", languageCode(language), t.c_str());
            CHECK(i18n::lookup(language, t) != nullptr);
        }
}

TEST(i18n_nav_gesture_names_are_translated) {
    // Preferences > Navigation's warning names what a gesture already does (navStyleGesture, NavBindings.h) and the panel
    // runs it through tr(): those texts are not literals at the call, so tools/i18n/coverage.py cannot see them. Every one
    // the four key styles can return needs an entry in every language, keeping the chord (Ctrl / Shift / Alt) as written.
    std::set<std::string> texts;
    for (int style = 0; style < 4; ++style)
        for (int button = 1; button <= 3; ++button)
            for (int mods = 0; mods < 8; ++mods) {
                NavDrag d;
                d.button = button, d.ctrl = mods & 1, d.shift = mods & 2, d.alt = mods & 4;
                if (const char* t = navStyleGesture(style, d); t[0]) texts.insert(t);
            }
    CHECK(texts.size() >= 20);
    for (const Language language : {Language::Spanish, Language::TraditionalChinese, Language::SimplifiedChinese, Language::Japanese,
                                    Language::Italian, Language::BrazilianPortuguese, Language::French, Language::German, Language::Russian, Language::Korean})
        for (const std::string& t : texts) {
            const char* tr = i18n::lookup(language, t);
            if (!tr) std::printf("  %s has no translation of \"%s\"\n", languageCode(language), t.c_str());
            CHECK(tr != nullptr);
            if (!tr) continue;
            const size_t open = t.find('(');
            if (open == std::string::npos) continue;
            const std::string chord = t.substr(open + 1, t.find_first_of(";,)", open) - open - 1); // "Ctrl+Shift+right-drag"
            const std::string keys = chord.substr(0, chord.find_first_of("-"));
            for (const char* key : {"Ctrl", "Shift", "Alt"})
                CHECK((keys.find(key) != std::string::npos) == (std::string(tr).find(key) != std::string::npos));
        }
}

// The material families are headings, handed to tr() at run time: the coverage script does not see them.
TEST(i18n_material_families_translated) {
    for (int lang = int(Language::English) + 1; lang < kLanguageCount; ++lang) {
        LanguageScope scope{Language(lang)};
        for (const std::string& family : litMaterialFamilies()) CHECK(std::string(tr(family.c_str())) != family);
    }
}
