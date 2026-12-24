// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/PrimitiveIcons.h"

#include <cmath>
#include <numbers>
#include <vector>

namespace sf {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// One icon: outline strokes on a 24 x 24 grid (y down), drawn with one stroke width, as the interface's other
// outline icons are.
struct Icon {
    struct Stroke {
        std::vector<ImVec2> pts;
        bool closed;
    };
    std::vector<Stroke> strokes;

    void line(std::initializer_list<ImVec2> pts, bool closed = false) { strokes.push_back({pts, closed}); }
    // The ellipse arc about (cx, cy) from angle a0 to a1 (radians; 0 = right, pi/2 = down).
    void arc(float cx, float cy, float rx, float ry, float a0, float a1, bool closed = false) {
        Stroke s{{}, closed};
        const int n = std::max(6, int(std::abs(a1 - a0) / (2.0f * kPi) * 40.0f));
        for (int i = 0; i <= n; ++i) {
            const float a = a0 + (a1 - a0) * float(i) / float(n);
            s.pts.push_back({cx + rx * std::cos(a), cy + ry * std::sin(a)});
        }
        strokes.push_back(std::move(s));
    }
    void ellipse(float cx, float cy, float rx, float ry) { arc(cx, cy, rx, ry, 0.0f, 2.0f * kPi * 39.0f / 40.0f, true); }
    // A closed curve from `f(t)`, t in 0..1.
    template <class F>
    void curve(int n, F f, bool closed = true) {
        Stroke s{{}, closed};
        for (int i = 0; i < n; ++i) s.pts.push_back(f(float(i) / float(closed ? n : n - 1)));
        strokes.push_back(std::move(s));
    }
};

Icon iconFor(const std::string& t) {
    Icon c;
    const float half = 0.5f * kPi, full = 2.0f * kPi;
    if (t == "sphere") {
        c.ellipse(12, 12, 9, 9);
        c.arc(12, 12, 9, 3, 0, kPi);
    } else if (t == "icosphere") {
        Icon::Stroke hex{{}, true};
        for (int k = 0; k < 6; ++k) hex.pts.push_back({12 + 9.5f * std::cos(kPi / 6 + k * kPi / 3), 12 + 9.5f * std::sin(kPi / 6 + k * kPi / 3)});
        c.strokes.push_back(hex);
        c.line({hex.pts[1], hex.pts[3], hex.pts[5]}, true);
    } else if (t == "quadsphere") {
        c.ellipse(12, 12, 9, 9);
        c.arc(12, 12, 9, 3, 0, kPi);
        c.arc(12, 12, 3, 9, -half, half);
    } else if (t == "cube") {
        c.line({{12, 3}, {20, 7.5f}, {20, 16.5f}, {12, 21}, {4, 16.5f}, {4, 7.5f}}, true);
        c.line({{4, 7.5f}, {12, 12}, {20, 7.5f}});
        c.line({{12, 12}, {12, 21}});
    } else if (t == "plane") {
        c.line({{2, 16}, {8, 8}, {22, 8}, {16, 16}}, true);
        c.line({{5, 12}, {19, 12}});
    } else if (t == "cylinder" || t == "pipe") {
        c.ellipse(12, 5.5f, 8, 3);
        c.line({{4, 5.5f}, {4, 18.5f}});
        c.line({{20, 5.5f}, {20, 18.5f}});
        c.arc(12, 18.5f, 8, 3, 0, kPi);
        if (t == "pipe") c.ellipse(12, 5.5f, 4, 1.4f);
    } else if (t == "cone") {
        c.line({{4, 18}, {12, 3}, {20, 18}});
        c.arc(12, 18, 8, 3, 0, kPi);
    } else if (t == "torus") {
        c.ellipse(12, 12, 10, 6);
        c.arc(12, 10.5f, 5, 2.2f, 0.15f, kPi - 0.15f);
        c.arc(12, 13, 3.5f, 1.4f, kPi + 0.2f, full - 0.2f);
    } else if (t == "capsule") {
        c.arc(12, 8, 5, 5, kPi, full);
        c.line({{7, 8}, {7, 16}});
        c.line({{17, 8}, {17, 16}});
        c.arc(12, 16, 5, 5, 0, kPi);
    } else if (t == "roundedbox") {
        const float r = 5;
        Icon::Stroke s{{}, true};
        auto corner = [&](float cx, float cy, float a0) {
            for (int i = 0; i <= 6; ++i) {
                const float a = a0 + half * float(i) / 6.0f;
                s.pts.push_back({cx + r * std::cos(a), cy + r * std::sin(a)});
            }
        };
        corner(17, 17, 0);
        corner(7, 17, half);
        corner(7, 7, kPi);
        corner(17, 7, 1.5f * kPi);
        c.strokes.push_back(s);
        c.arc(12, 12, 4, 4, kPi + 0.3f, 1.5f * kPi - 0.1f);
    } else if (t == "taperedbox") {
        c.line({{4, 20}, {17, 20}, {14, 7}, {8, 7}}, true);
        c.line({{17, 20}, {20, 17}, {17, 5}, {14, 7}});
        c.line({{8, 7}, {11, 5}, {17, 5}});
    } else if (t == "roundedcylinder") {
        c.ellipse(12, 6, 8, 3);
        c.line({{4, 6}, {4, 14}});
        c.line({{20, 6}, {20, 14}});
        c.arc(12, 14, 8, 6, 0, kPi);
    } else if (t == "dome") {
        c.arc(12, 17, 9, 11, kPi, full);
        c.ellipse(12, 17, 9, 3);
    } else if (t == "bowl") {
        c.ellipse(12, 9, 9, 3);
        c.arc(12, 9, 9, 11, 0, kPi);
    } else if (t == "egg") {
        c.curve(48, [](float u) {
            const float a = 2.0f * kPi * u;
            return ImVec2(12 + 7.0f * std::sin(a) * (1.0f + 0.22f * std::cos(a)), 12.5f + 9.5f * std::cos(a));
        });
    } else if (t == "prism") {
        std::vector<ImVec2> top, front;
        for (int k = 0; k < 6; ++k) top.push_back({12 + 8 * std::cos(k * kPi / 3), 6 + 3 * std::sin(k * kPi / 3)});
        c.strokes.push_back({top, true});
        for (int k : {0, 1, 2, 3}) {
            c.line({top[size_t(k)], {top[size_t(k)].x, top[size_t(k)].y + 12}});
            front.push_back({top[size_t(k)].x, top[size_t(k)].y + 12});
        }
        c.strokes.push_back({front, false});
    } else if (t == "star") {
        c.curve(10, [](float u) {
            const int k = int(std::lround(u * 10.0f));
            const float a = -0.5f * kPi + kPi * float(k) / 5.0f, r = k % 2 ? 4.2f : 10.0f;
            return ImVec2(12 + r * std::cos(a), 12.8f + r * std::sin(a));
        });
    } else if (t == "gear") {
        c.curve(32, [](float u) {
            const int k = int(std::lround(u * 32.0f));
            const float a = 2.0f * kPi * (float(k / 4) + (k % 4 == 0 ? 0.0f : k % 4 == 1 ? 0.3f : k % 4 == 2 ? 0.5f : 0.8f)) / 8.0f;
            const float r = k % 4 == 1 || k % 4 == 2 ? 10.0f : 7.5f;
            return ImVec2(12 + r * std::cos(a), 12 + r * std::sin(a));
        });
        c.ellipse(12, 12, 3, 3);
    } else if (t == "thread") {
        c.line({{8, 3}, {8, 21}});
        c.line({{16, 3}, {16, 21}});
        for (float y : {6.0f, 10.0f, 14.0f, 18.0f}) c.line({{8, y + 1.5f}, {16, y - 1.5f}});
    } else if (t == "coil") {
        c.curve(96, [](float u) {
            const float a = 4.0f * 2.0f * kPi * u;
            return ImVec2(12 + 8 * std::sin(a), 4.5f + 15 * u - 2.2f * std::cos(a));
        }, false);
    } else if (t == "knot") {
        c.curve(72, [](float u) {
            const float a = 2.0f * kPi * u;
            return ImVec2(12 + 3.1f * (std::sin(a) + 2 * std::sin(2 * a)), 12.5f + 3.1f * (std::cos(a) - 2 * std::cos(2 * a)));
        });
    } else if (t == "link") {
        for (float w : {6.5f, 2.8f}) {
            Icon::Stroke s{{}, true};
            const float straight = 9.0f - w;
            for (int i = 0; i <= 12; ++i) s.pts.push_back({12 + w * std::cos(kPi + kPi * float(i) / 12.0f), 12 - straight + w * std::sin(kPi + kPi * float(i) / 12.0f)});
            for (int i = 0; i <= 12; ++i) s.pts.push_back({12 + w * std::cos(kPi * float(i) / 12.0f), 12 + straight + w * std::sin(kPi * float(i) / 12.0f)});
            c.strokes.push_back(s);
        }
    } else if (t == "arch") {
        Icon::Stroke s{{{3, 21}, {3, 12}}, true};
        for (int i = 0; i <= 16; ++i) s.pts.push_back({12 - 9 * std::cos(kPi * float(i) / 16.0f), 12 - 9 * std::sin(kPi * float(i) / 16.0f)});
        s.pts.push_back({21, 21});
        s.pts.push_back({16, 21});
        for (int i = 0; i <= 16; ++i) s.pts.push_back({12 + 4 * std::cos(kPi * float(i) / 16.0f), 12 - 4 * std::sin(kPi * float(i) / 16.0f)});
        s.pts.push_back({8, 21});
        c.strokes.push_back(s);
    } else if (t == "stairs") {
        c.line({{3, 21}, {3, 16.5f}, {7.5f, 16.5f}, {7.5f, 12}, {12, 12}, {12, 7.5f}, {16.5f, 7.5f}, {16.5f, 3}, {21, 3}, {21, 21}}, true);
    } else if (t == "ibeam") {
        c.line({{4, 3}, {20, 3}, {20, 7}, {14, 7}, {14, 17}, {20, 17}, {20, 21}, {4, 21}, {4, 17}, {10, 17}, {10, 7}, {4, 7}}, true);
    } else if (t == "angle") {
        c.line({{5, 3}, {10, 3}, {10, 16}, {20, 16}, {20, 21}, {5, 21}}, true);
    } else if (t == "channel") {
        c.line({{3, 3}, {8, 3}, {8, 16}, {16, 16}, {16, 3}, {21, 3}, {21, 21}, {3, 21}}, true);
    }
    return c;
}

} // namespace

void drawPrimitiveIcon(ImDrawList* dl, ImVec2 min, float size, const std::string& type, ImU32 colour) {
    const Icon icon = iconFor(type);
    const float k = size / 24.0f, width = std::max(1.0f, 1.6f * k);
    std::vector<ImVec2> pts;
    for (const Icon::Stroke& s : icon.strokes) {
        pts.clear();
        for (const ImVec2& p : s.pts) pts.push_back({min.x + p.x * k, min.y + p.y * k});
        dl->AddPolyline(pts.data(), int(pts.size()), colour, s.closed ? ImDrawFlags_Closed : ImDrawFlags_None, width);
    }
}

} // namespace sf
