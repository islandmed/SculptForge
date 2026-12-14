// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Lines for a button label that doesn't fit on one (the store screens: a buy button shows its whole text and price, cto
// 12-13). A line ends at a space, or after any character of East Asian text; a word or a price is never split, unless it
// alone is wider than the line, then it is broken between characters. Nothing is ever dropped but the spaces at a break.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace sf {

// A price as the store formats it, kept on one line: its spaces become non-breaking ones ("US$ 1.234,99").
inline std::string unbrokenPrice(std::string_view price) {
    std::string out;
    for (const char ch : price) {
        if (ch == ' ') out += "\xC2\xA0";
        else out += ch;
    }
    return out;
}

// `width(std::string_view)` is the drawn width of a piece of `text` (UTF-8); the views returned point into `text`.
template <class Width>
std::vector<std::string_view> wrapLabel(std::string_view text, float room, const Width& width) {
    const auto charEnd = [&](size_t at) {
        size_t e = at + 1;
        while (e < text.size() && (static_cast<unsigned char>(text[e]) & 0xC0) == 0x80) ++e;
        return e;
    };
    const auto codepoint = [&](size_t at) {
        const size_t n = charEnd(at) - at;
        unsigned c = static_cast<unsigned char>(text[at]) & (n == 1 ? 0x7F : 0xFFu >> (n + 1));
        for (size_t i = 1; i < n; ++i) c = (c << 6) | (static_cast<unsigned char>(text[at + i]) & 0x3F);
        return c;
    };
    // Chinese and Japanese have no spaces; Korean and the Latin and Cyrillic scripts keep their words.
    const auto eastAsian = [](unsigned c) { return (c >= 0x3000 && c <= 0x30FF) || (c >= 0x3400 && c <= 0x9FFF) || (c >= 0xFF00 && c <= 0xFFEF); };
    // Closing punctuation stays with what it closes.
    const auto closing = [](unsigned c) {
        return c == 0x3001 || c == 0x3002 || c == 0xFF01 || c == 0xFF09 || c == 0xFF0C || c == 0xFF1A || c == 0xFF1B || c == 0xFF1F;
    };
    std::vector<std::string_view> lines;
    size_t begin = 0, end = 0; // the line being filled: [begin, end)
    bool filling = false;
    for (size_t at = 0; at < text.size();) {
        if (text[at] == ' ') {
            ++at;
            continue;
        }
        size_t stop = charEnd(at); // the next piece that stays whole: [at, stop)
        if (!eastAsian(codepoint(at)))
            while (stop < text.size() && text[stop] != ' ' && !eastAsian(codepoint(stop))) stop = charEnd(stop);
        while (stop < text.size() && closing(codepoint(stop))) stop = charEnd(stop);
        if (filling && width(text.substr(begin, stop - begin)) <= room) {
            end = at = stop;
            continue;
        }
        if (filling) lines.push_back(text.substr(begin, end - begin));
        if (width(text.substr(at, stop - at)) > room) { // wider than a whole line: as many characters as fit (at least one)
            size_t cut = charEnd(at);
            while (cut < stop && width(text.substr(at, charEnd(cut) - at)) <= room) cut = charEnd(cut);
            stop = cut;
        }
        begin = at;
        end = at = stop;
        filling = true;
    }
    if (filling) lines.push_back(text.substr(begin, end - begin));
    return lines;
}

} // namespace sf
