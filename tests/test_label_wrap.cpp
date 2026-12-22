// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The store screens' button labels on several lines (app/LabelWrap.h): every line fits, nothing is dropped, and a price
// stays in one piece.
#include "TestHarness.h"

#include "app/LabelWrap.h"

#include <string>

namespace {
// One unit per character (not per byte), as if every glyph were as wide as the next.
float chars(std::string_view s) {
    float n = 0;
    for (const char ch : s)
        if ((static_cast<unsigned char>(ch) & 0xC0) != 0x80) n += 1;
    return n;
}
std::string joined(const std::string& text, float room) {
    std::string out;
    for (const std::string_view line : sf::wrapLabel(text, room, chars)) {
        CHECK(chars(line) <= room);
        if (!out.empty()) out += '|';
        out += line;
    }
    return out;
}
} // namespace

TEST(label_wrap_breaks_at_spaces) {
    CHECK(joined("Start the free trial, then US$4.99 a month", 100) == "Start the free trial, then US$4.99 a month");
    CHECK(joined("Start the free trial, then US$4.99 a month", 20) == "Start the free|trial, then US$4.99|a month");
    CHECK(joined("Начать пробный период", 10) == "Начать|пробный|период");
}

TEST(label_wrap_keeps_a_price_in_one_piece) {
    const std::string price = sf::unbrokenPrice("US$ 1.234,99");
    CHECK(chars(price) == 12 && price.find(' ') == std::string::npos);
    CHECK(joined("then " + price + " a month", 13) == "then|" + price + "|a month");
}

TEST(label_wrap_breaks_east_asian_text_between_characters) {
    CHECK(joined("開始免費試用，之後每月 US$4.99", 8) == "開始免費試用，之|後每月|US$4.99");
    CHECK(joined("免費試用，之後", 4) == "免費試|用，之後"); // the comma doesn't start a line
}

TEST(label_wrap_never_drops_a_word_wider_than_the_line) {
    CHECK(joined("wiederherstellen", 6) == "wieder|herste|llen");
    CHECK(joined("", 6).empty());
}
