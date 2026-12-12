// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/ShellGeometry.h"

#include <algorithm>
#include <cmath>

namespace sf {

using namespace shell;

float trayWidth(float stored, float logicalWindowWidth) {
    if (stored == 300.0f && logicalWindowWidth >= kWideWidth) return 320.0f;
    return std::clamp(stored, kTrayMinW, kTrayMaxW);
}

float easeOutCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}

namespace {
bool emptyRect(const CanvasRect& r) { return !(r.w > 0.0f) || !(r.h > 0.0f); }
// `r` squeezed to nothing against the window edge it lies against (vertical: along the height, else the width).
CanvasRect squeezed(const CanvasRect& r, bool vertical, float W, float H) {
    if (vertical) return {r.x, r.y + r.h * 0.5f > H * 0.5f ? r.y + r.h : r.y, r.w, 0.0f};
    return {r.x + r.w * 0.5f > W * 0.5f ? r.x + r.w : r.x, r.y, 0.0f, r.h};
}
CanvasRect blendRect(const CanvasRect& a, const CanvasRect& b, float t, bool vertical, float W, float H) {
    if (emptyRect(a) && emptyRect(b)) return b;
    const CanvasRect from = emptyRect(a) ? squeezed(b, vertical, W, H) : a;
    const CanvasRect to = emptyRect(b) ? squeezed(a, vertical, W, H) : b;
    auto mix = [t](float x, float y) { return x + (y - x) * t; };
    return {mix(from.x, to.x), mix(from.y, to.y), mix(from.w, to.w), mix(from.h, to.h)};
}
} // namespace

ShellGeometry blendShell(const ShellGeometry& from, const ShellGeometry& to, float t, float windowW, float windowH) {
    ShellGeometry g = to;
    if (!(t < 1.0f)) return g;
    t = std::max(t, 0.0f);
    const bool sheet = from.sheet || to.sheet;
    g.topShelf = blendRect(from.topShelf, to.topShelf, t, true, windowW, windowH);
    g.bottomShelf = blendRect(from.bottomShelf, to.bottomShelf, t, true, windowW, windowH);
    g.console = blendRect(from.console, to.console, t, true, windowW, windowH);
    g.leftShelf = blendRect(from.leftShelf, to.leftShelf, t, false, windowW, windowH);
    g.rightShelf = blendRect(from.rightShelf, to.rightShelf, t, false, windowW, windowH);
    g.leftTray = blendRect(from.leftTray, to.leftTray, t, sheet, windowW, windowH);
    g.rightTray = blendRect(from.rightTray, to.rightTray, t, sheet, windowW, windowH);
    g.leftDivider = blendRect(from.leftDivider, to.leftDivider, t, sheet, windowW, windowH);
    g.rightDivider = blendRect(from.rightDivider, to.rightDivider, t, sheet, windowW, windowH);
    g.canvas = blendRect(from.canvas, to.canvas, t, false, windowW, windowH);
    return g;
}

int snapStep(float raw, float compact, float full) {
    if (!(raw >= kFoldShare * compact)) return 0;
    return raw < 0.5f * (compact + full) ? 1 : 2;
}

float trayStepWidth(int step) { return step >= 2 ? kTrayMaxW : kTrayMinW; }

float snapLeftShelfWidth(float raw, float logicalWindowWidth) {
    const float base = leftShelfWidth(0.0f, logicalWindowWidth), mid = std::floor(0.5f * (base + kLeftShelfMaxW));
    const float w = leftShelfWidth(raw, logicalWindowWidth);
    const float cands[3] = {base, mid, std::min(kLeftShelfMaxW, leftShelfWidth(kLeftShelfMaxW, logicalWindowWidth))};
    float best = cands[0];
    for (const float c : cands)
        if (std::fabs(c - w) < std::fabs(best - w)) best = c;
    return best <= base ? 0.0f : best;
}

float leftShelfWidth(float stored, float logicalWindowWidth) {
    const bool narrow = logicalWindowWidth < kNarrowWidth;
    const float base = narrow ? kLeftShelfNarrowW : kLeftShelfW;
    if (!(stored > 0.0f)) return base;
    const float cap = narrow ? std::max(base, logicalWindowWidth * 0.3f) : kLeftShelfMaxW;
    return std::clamp(stored, base, std::min(cap, kLeftShelfMaxW));
}

CircledPlus circledPlus(float cx, float cy, float r, float scale) {
    const float s = scale > 0.0f ? scale : 1.0f;
    CircledPlus p;
    const float t = std::max(1.0f, std::round(1.5f * s)); // whole-pixel bars: crisp, no half-covered rows
    // An odd width centres on a pixel's middle, an even one on a pixel edge: then both bars cover whole pixels and
    // the circle shares their centre exactly.
    const float half = t * 0.5f;
    const bool odd = std::fmod(t, 2.0f) != 0.0f;
    p.cx = odd ? std::floor(cx) + 0.5f : std::round(cx);
    p.cy = odd ? std::floor(cy) + 0.5f : std::round(cy);
    p.r = std::round(r);
    p.stroke = t;
    // Half the +'s length: whole arms plus half the bar, so its ends land on pixel edges like its sides.
    const float arm = std::max(2.0f, std::round(r * 0.5f)) + half;
    p.barX0 = p.cx - arm, p.barX1 = p.cx + arm, p.barY0 = p.cy - half, p.barY1 = p.cy + half;
    p.colX0 = p.cx - half, p.colX1 = p.cx + half, p.colY0 = p.cy - arm, p.colY1 = p.cy + arm;
    return p;
}

WindowFit fitWindow(WindowRect win, bool stored, bool placed, float storedScale, const WindowRect& usable,
                    const WindowBorders& b, float scale) {
    WindowFit fit;
    const float s = scale > 0.0f ? scale : 1.0f, was = storedScale > 0.0f ? storedScale : 1.0f;
    const int availW = std::max(1, usable.w - b.left - b.right), availH = std::max(1, usable.h - b.top - b.bottom);
    int wantW = win.w, wantH = win.h;
    if (!stored) {
        wantW = int(1600.0f * s + 0.5f);
        wantH = int(960.0f * s + 0.5f);
    } else if (std::abs(s - was) >= 0.01f) {
        wantW = int(float(win.w) * s / was + 0.5f);
        wantH = int(float(win.h) * s / was + 0.5f);
    }
    fit.maximize = wantW > availW || wantH > availH;
    win.w = std::min(wantW, availW);
    win.h = std::min(wantH, availH);
    if (!placed) {
        win.x = usable.x + b.left + (availW - win.w) / 2;
        win.y = usable.y + b.top + (availH - win.h) / 2;
    } else {
        win.x = std::clamp(win.x, usable.x + b.left, usable.x + usable.w - b.right - win.w);
        win.y = std::clamp(win.y, usable.y + b.top, usable.y + usable.h - b.bottom - win.h);
    }
    fit.rect = win;
    return fit;
}

ShellMetrics sculptForgeMetrics(float gap) {
    ShellMetrics m;
    m.titleH = 30;
    m.paletteBarH = 0;
    m.topShelfH = 36;
    m.dividerW = gap > 0.0f ? 0.0f : kDividerW;
    m.gap = gap;
    return m;
}

ShellGeometry computeShell(const UiLayout& l, float W, float H, float s, float topInset, const ShellMetrics& m) {
    if (m.bare) { // Clean view: the layout itself is untouched, so leaving it brings every bar and tray back
        ShellGeometry g;
        g.scale = s;
        g.shelves = false;
        g.narrow = (m.windowW > 0.0f ? m.windowW : W) / std::max(s, 0.01f) < kNarrowWidth;
        const float inset = std::clamp(topInset, 0.0f, H * 0.25f);
        g.notchBand = {0, 0, W, inset};
        g.canvas = {0, inset, W, std::max(1.0f, H - inset)};
        return g;
    }
    if (m.gap > 0.0f) { // tiles: lay out in a window `gap` smaller, then inset every region by half the gap
        const float half = m.gap * 0.5f * s;
        ShellMetrics inner = m;
        inner.gap = 0.0f;
        inner.grow = m.gap;
        inner.windowW = W;
        inner.windowH = H;
        UiLayout unmirrored = l; // mirrored at the end, dividers included
        unmirrored.leftHanded = false;
        ShellGeometry g = computeShell(unmirrored, W - 2.0f * half, H - 2.0f * half, s, topInset, inner);
        auto shift = [&](CanvasRect& r) {
            r.x += half;
            r.y += half;
        };
        auto inset = [&](CanvasRect& r) {
            shift(r);
            if (r.w > 0.0f) r.x += half, r.w = std::max(1.0f, r.w - 2.0f * half);
            if (r.h > 0.0f) r.y += half, r.h = std::max(1.0f, r.h - 2.0f * half);
        };
        shift(g.notchBand);
        for (CanvasRect& h : g.shelfHandle)
            if (h.w > 0.0f) shift(h); // (on the canvas edge, which is inset by half the gap on each side)
        for (CanvasRect* r : {&g.title, &g.paletteBar, &g.benchBar, &g.topShelf, &g.leftShelf, &g.rightShelf, &g.bottomShelf, &g.console,
                              &g.leftTray, &g.rightTray, &g.canvas})
            inset(*r);
        // The dividers: the gap beside each tray (between the tray and the shelves, or the window edge when closed).
        if (g.sheet) { // a bottom sheet: its handle strip moves with the rest, the other tray's tab sits on its window edge
            const bool leftOpen = g.leftTray.w > 0.0f;
            CanvasRect& grip = leftOpen ? g.leftDivider : g.rightDivider;
            CanvasRect& tab = leftOpen ? g.rightDivider : g.leftDivider;
            shift(grip);
            const float y = g.topShelf.y, h = std::max(grip.y - y, 0.0f);
            const float leftEdge = std::min(g.topShelf.x, g.leftShelf.x),
                        rightEdge = std::max(g.topShelf.x + g.topShelf.w, g.rightShelf.x + g.rightShelf.w);
            tab = leftOpen ? CanvasRect{rightEdge, y, std::max(2.0f * s, W - rightEdge), h}
                           : CanvasRect{0, y, std::max(2.0f * s, leftEdge), h};
        } else if (g.shelves) {
            const float top = g.topShelf.y, bottom = g.bottomShelf.y + g.bottomShelf.h;
            const float lx = g.leftTray.w > 0.0f ? g.leftTray.x + g.leftTray.w : 0.0f;
            const float rx = g.rightTray.w > 0.0f ? g.rightTray.x : W;
            const float leftEdge = std::min(g.topShelf.x, g.leftShelf.x), rightEdge = std::max(g.topShelf.x + g.topShelf.w,
                                                                                                 g.rightShelf.x + g.rightShelf.w);
            g.leftDivider = {lx, top, std::max(2.0f * s, leftEdge - lx), bottom - top};
            g.rightDivider = {rightEdge, top, std::max(2.0f * s, rx - rightEdge), bottom - top};
        }
        if (l.leftHanded)
            for (CanvasRect* r : {&g.topShelf, &g.leftShelf, &g.rightShelf, &g.bottomShelf, &g.console, &g.leftDivider,
                                  &g.rightDivider, &g.leftTray, &g.rightTray, &g.canvas, &g.shelfHandle[0], &g.shelfHandle[1],
                                  &g.shelfHandle[2], &g.shelfHandle[3]})
                r->x = W - r->x - r->w;
        return g;
    }
    const float bottomBand = m.bottomInset > 0.0f ? std::min(m.bottomInset, H * 0.25f) : 0.0f;
    H = std::max(H - bottomBand, 1.0f); // (the home indicator's band stays clear)
    ShellGeometry g;
    g.scale = s;
    const float windowW = m.windowW > 0.0f ? m.windowW : W;
    const float logicalW = s > 0.0f ? windowW / s : windowW;
    g.narrow = logicalW < kNarrowWidth;
    g.shelves = l.shelvesVisible;

    const float inset = std::clamp(topInset, 0.0f, H * 0.25f);
    g.notchBand = {0, 0, W, inset};
    g.title = {0, inset, W, (m.titleH + m.grow) * s};
    const float barH = l.paletteBarVisible && m.paletteBarH > 0.0f ? (m.paletteBarH + m.grow) * s : 0.0f;
    g.paletteBar = {0, inset + g.title.h, W, barH};
    const float benchH = m.benchBarH > 0.0f ? (m.benchBarH + m.grow) * s : 0.0f;
    g.benchBar = {0, inset + g.title.h + barH, W, benchH};
    const float top = inset + g.title.h + barH + benchH;

    // An empty shelf takes no room outside Customize Shelves (#139).
    int hiddenBits = l.shelvesHidden; // (+ the side shelves the open Library folds on a short window: libraryFolded)
    auto shown = [&](const std::vector<std::string>& items, int bit) {
        return g.shelves && (l.customize || (!shelfEmpty(items) && !(hiddenBits & bit)));
    };
    const float topH = shown(l.topShelf, 1) ? (m.topShelfH + m.grow) * s : 0.0f;
    float bottomH = shown(l.bottomShelf, 8) ? (bottomShelfSize(l.shelfTiles).shelfH + m.grow) * s : 0.0f;

    float left = 0.0f, right = W; // the span between the dividers
    float sheetY = H;             // a bottom sheet's top edge (g.sheet); the canvas and the shelves end there
    if (g.shelves) {
        // A narrow window (a tablet at 240-320 dpi is 760-1000 logical px; upright, 450-800) holds one tray at a time, at
        // most 40 % of its width: the left one if both are open. The right one opens there only once asked for (rightTrayPeek).
        const float cap = g.narrow ? std::max(kPhoneTrayMinW, logicalW * 0.4f) : kTrayMaxW;
        const float lw = l.leftTrayOpen ? std::min(trayWidth(l.leftTrayWidth, logicalW), cap) * s : 0.0f;
        const bool rightWanted = l.rightTrayOpen && (!g.narrow || (l.rightTrayPeek && !l.leftTrayOpen));
        const float rw = rightWanted ? std::min(trayWidth(l.rightTrayWidth, logicalW), cap) * s : 0.0f;
        const float dw = m.dividerW * s;
        const float dwR = m.rightDividerW > 0.0f ? m.rightDividerW * s : dw; // (side by side only: a sheet's tab stays dw)
        // Held upright (taller than wide by 15 %: a phone, an iPad or a tablet turned) a tray is a sheet along the bottom, full
        // width, instead of a column that would leave the model a sliver: it covers the bottom shelf, and the canvas above
        // keeps at least 55 % of the window's height (kSheetCanvasShare). Too short a window for that stays with columns.
        const float handleH = std::max(m.dividerW, kSheetHandleH) * s;
        const float windowH = m.windowH > 0.0f ? m.windowH : H + bottomBand; // (inside gaps: the canvas is inset by them again)
        const float sheetMax = (1.0f - kSheetCanvasShare) * windowH - bottomBand - 2.0f * m.grow * s - (top + topH) - handleH -
                               2.0f * s; // (the view's edges land on whole pixels)
        const bool upright = g.narrow && windowH > kUprightRatio * windowW && sheetMax >= kSheetMinH * s;
        if (upright && (lw > 0.0f || rw > 0.0f)) {
            g.sheet = true;
            const float fullH = std::min(sheetMax, kSheetMaxH * s), compactH = std::min(fullH, kSheetCompactH * s);
            g.sheetFullH = fullH;
            g.sheetCompactH = compactH;
            // (a drag in progress: the height the pointer asked for, not stored)
            const float sheetH = l.sheetDragH > 0.0f ? std::clamp(l.sheetDragH * s, 24.0f * s, fullH) : l.sheetStep == 1 ? compactH : fullH;
            sheetY = H - sheetH;
            const CanvasRect sheet = {0, sheetY, W, sheetH};
            const CanvasRect side = {0, top, dw, std::max(sheetY - handleH - top, 0.0f)}; // (the other tray's tab, on its edge)
            const CanvasRect grip = {0, sheetY - handleH, W, handleH};
            g.leftTray = lw > 0.0f ? sheet : CanvasRect{0, top, 0, H - top};
            g.rightTray = rw > 0.0f ? sheet : CanvasRect{W, top, 0, H - top};
            g.leftDivider = lw > 0.0f ? grip : side;
            g.rightDivider = rw > 0.0f ? grip : CanvasRect{W - dw, side.y, dw, side.h};
            sheetY -= handleH;
            left = dw;
            right = W - dw;
            bottomH = 0.0f; // (the sheet is over it)
        } else {
            g.leftTray = {0, top, lw, H - top};
            g.leftDivider = {lw, top, dw, H - top};
            g.rightTray = {W - rw, top, rw, H - top};
            g.rightDivider = {W - rw - dwR, top, dwR, H - top};
            left = lw + dw;
            right = W - rw - dwR;
        }
    } else {
        g.leftTray = {0, top, 0, H - top};
        g.rightTray = {W, top, 0, H - top};
        g.leftDivider = {0, top, 0, H - top};
        g.rightDivider = {W, top, 0, H - top};
    }
    const float span = std::max(0.0f, right - left);

    g.topShelf = {left, top, span, topH};
    g.bottomShelf = {left, H - bottomH, span, bottomH};
    const float consoleH = l.consoleOpen ? std::clamp(l.consoleHeight, kConsoleMinH, kConsoleMaxH) * s : 0.0f;
    g.console = {left, std::min(g.bottomShelf.y, sheetY) - consoleH, span, consoleH};

    const float y0 = top + topH, y1 = std::max(y0, g.sheet ? std::min(sheetY, g.console.y) : g.console.y);
    // A short overlay window (a phone held sideways: 360 logical px high) has no room for a shelf under the open Library strip: both side
    // shelves fold while it is open (their edge pills stay, and bring the shelf back by closing the Library); closing it restores them.
    g.overlaySides = m.overlaySides && g.narrow;
    if (g.overlaySides && g.shelves && !l.customize && m.libraryH > 0.0f && (y1 - y0) - m.libraryH < kOverlayShelfMinH * s &&
        ((shown(l.leftShelf, 2)) || shown(l.rightShelf, 4))) {
        g.libraryFolded = true;
        hiddenBits |= 2 | 4;
    }
    const float leftW = shown(l.leftShelf, 2) ? (leftShelfWidth(l.leftShelfWidth, logicalW) + m.grow) * s : 0.0f;
    const float rightW = shown(l.rightShelf, 4) ? (kRightShelfW + m.grow) * s : 0.0f;
    g.leftShelf = {left, y0, leftW, y1 - y0};
    g.rightShelf = {right - rightW, y0, rightW, y1 - y0};
    if (g.overlaySides) {
        g.canvas = {left, y0, std::max(1.0f, span), std::max(1.0f, y1 - y0)}; // (the shelves lie over it)
        if (m.libraryH > 0.0f) // the open Library lies over the 3D view too: the side shelves start below it (or end above it), not under it
            for (CanvasRect* r : {&g.leftShelf, &g.rightShelf}) {
                const float lib = std::min(m.libraryH, 0.5f * r->h);
                if (!l.libraryBottom) r->y += lib;
                r->h = std::max(r->h - lib, 1.0f);
            }
    } else g.canvas = {left + leftW, y0, std::max(1.0f, span - leftW - rightW), std::max(1.0f, y1 - y0)};

    CanvasRect sideC = g.canvas; // what the side tabs centre in: the canvas, less the open Library strip the overlaid shelves start below
    if (g.overlaySides && m.libraryH > 0.0f) { // (the strip is drawn at its whole height, or the whole canvas when that is shorter)
        const float lib = std::min(m.libraryH, std::max(sideC.h - 1.0f, 0.0f));
        if (!l.libraryBottom) sideC.y += lib;
        sideC.h -= lib;
    }
    CanvasRect leftC = sideC; // the left pill's room: the History strip (the top of the free canvas) is above it, as the right rail's slot already is
    if (g.overlaySides && m.libraryH > 0.0f) {
        const float hist = std::min(kHistoryReserve * s, std::max(leftC.h - 1.0f, 0.0f));
        leftC.y += hist;
        leftC.h -= hist;
    }
    if (g.shelves && !l.customize) { // a tab on the canvas edge for each shelf Tab hid (not for an emptied one)
        const std::vector<std::string>* lists[4] = {&l.topShelf, &l.leftShelf, &l.rightShelf, &l.bottomShelf};
        const float thick = kShelfTabThick * s, along = std::min(kShelfTabLong * s, std::max(0.0f, std::min(g.canvas.w, g.canvas.h) * 0.5f));
        for (int k = 0; k < 4; ++k) {
            if (!(hiddenBits & (1 << k)) || shelfEmpty(*lists[k])) continue;
            const CanvasRect& c = g.canvas;
            if (k == 0) g.shelfHandle[k] = {c.x + (c.w - along) * 0.5f, c.y, along, thick};
            else if (k == 3) g.shelfHandle[k] = {c.x + (c.w - along) * 0.5f, c.y + c.h - thick, along, thick};
            else if (k == 1) { const float a = std::min(along, leftC.h * 0.5f); g.shelfHandle[k] = {c.x, leftC.y + (leftC.h - a) * 0.5f, thick, a}; }
            else { const float a = std::min(along, sideC.h * 0.5f); g.shelfHandle[k] = {c.x + c.w - thick, sideC.y + (sideC.h - a) * 0.5f, thick, a}; }
        }
    }
    if (g.shelves && !l.customize) { // the collapse tab of each shown shelf, on its inner edge over the canvas
        const float thick = kShelfTabThick * s, longest = kShelfTabLong * s;
        const CanvasRect& c = g.canvas;
        const float alongX = std::min(longest, c.w * 0.5f), alongY = std::min(longest, sideC.h * 0.5f);
        if (topH > 0.0f) g.shelfTab[0] = {c.x + (c.w - alongX) * 0.5f, g.topShelf.y + g.topShelf.h, alongX, thick};
        if (leftW > 0.0f) g.shelfTab[1] = {g.leftShelf.x + g.leftShelf.w, leftC.y + (leftC.h - std::min(alongY, leftC.h * 0.5f)) * 0.5f, thick, std::min(alongY, leftC.h * 0.5f)};
        if (rightW > 0.0f) g.shelfTab[2] = {g.rightShelf.x - thick, sideC.y + (sideC.h - alongY) * 0.5f, thick, alongY};
        if (bottomH > 0.0f && !g.sheet) g.shelfTab[3] = {c.x + (c.w - alongX) * 0.5f, g.bottomShelf.y - thick, alongX, thick};
    }
    if (g.overlaySides && g.shelves && m.libraryH > 0.0f) { // the top (bottom) shelf's tab or pill sat on the open Library's header: it moves to the strip's far edge
        const float lib = std::min(m.libraryH, std::max(g.canvas.h - 1.0f, 0.0f));
        const int k = l.libraryBottom ? 3 : 0;
        for (CanvasRect* r : {&g.shelfHandle[k], &g.shelfTab[k]})
            if (r->w > 0.0f && r->h > 0.0f) r->y += l.libraryBottom ? -lib : lib;
    }
    if (g.overlaySides) { // the right edge's slots, top down: the History strip's buttons, the rail's tab or pill, the tray's own pill (trayHandleRectFor)
        const float reserve = kHistoryReserve * s, gap = 8.0f * s;
        const float availH = std::max(sideC.h - reserve, 1.0f);
        const float trayH = std::min(kTrayHandleH * s, sideC.h * 0.5f);
        for (CanvasRect* r : {&g.shelfHandle[2], &g.shelfTab[2]})
            if (r->w > 0.0f && r->h > 0.0f) {
                r->h = std::min(r->h, std::max(availH - trayH - gap, 1.0f)); // (a short window: the pill gets what is left)
                r->y = sideC.y + reserve + (availH - (r->h + gap + trayH)) * 0.5f;
            }
    }
    if (l.leftHanded) { // the mirrored layout: everything swaps sides
        for (CanvasRect* r : {&g.topShelf, &g.leftShelf, &g.rightShelf, &g.bottomShelf, &g.console, &g.leftDivider,
                              &g.rightDivider, &g.leftTray, &g.rightTray, &g.canvas, &g.shelfHandle[0], &g.shelfHandle[1],
                              &g.shelfHandle[2], &g.shelfHandle[3], &g.shelfTab[0], &g.shelfTab[1], &g.shelfTab[2], &g.shelfTab[3]})
            r->x = W - r->x - r->w;
    }
    return g;
}

} // namespace sf
