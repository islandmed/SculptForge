// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/ShellGeometry.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace sf {

using namespace shell;

float trayWidth(float stored, float logicalWindowWidth) {
    if (stored == 300.0f && logicalWindowWidth >= kWideWidth) return 320.0f;
    return std::clamp(stored, kTrayMinW, kTrayMaxW);
}

float dragTrayWidth(float raw) {
    const float w = std::clamp(std::isfinite(raw) ? raw : kTrayMinW, kTrayMinW, kTrayMaxW);
    return w == 300.0f ? 300.5f : w;
}

bool dragFoldsTray(float raw) { return !(raw >= kFoldShare * kTrayMinW); }

float sideDragDelta(float dx, bool onScreenRight) { return onScreenRight ? -dx : dx; }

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
                                  &g.rightDivider, &g.leftTray, &g.rightTray, &g.canvas})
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
    g.shelves = l.shelvesVisible && !l.focusMode;
    g.noShelves = m.noShelves && !l.customize;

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
        return g.shelves && !g.noShelves && (l.customize || (!shelfEmpty(items) && !(hiddenBits & bit)));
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

    // The 2027 header: the tool row, then the view rail wrapped to the tray's width, on top of the open right tray. A sheet,
    // a closed tray, Customize Shelves or a hidden shelf keeps (or leaves) a strip where it always was.
    const bool header = m.headerRail > 0 && g.shelves && !g.noShelves && !l.customize && !g.sheet && g.rightTray.w > 0.0f;
    g.topInHeader = header && topH > 0.0f;
    g.railInHeader = header && shown(l.rightShelf, 4);
    const float headTop = g.topInHeader ? m.headerTopH * s : 0.0f;
    float headRail = 0.0f;
    if (g.railInHeader) {
        const int perRow = std::max(1, int((g.rightTray.w / s - 8.0f + 2.0f) / (m.headerCell + 2.0f)));
        const int rows = (m.headerRail + perRow - 1) / perRow;
        headRail = (float(rows) * m.headerRailRowH + float(rows - 1) * 4.0f + 6.0f) * s;
    }
    const float shelfTopH = g.topInHeader ? 0.0f : topH;
    g.topShelf = {left, top, span, topH};
    g.bottomShelf = {left, H - bottomH, span, bottomH};
    const float consoleH = l.consoleOpen ? std::clamp(l.consoleHeight, kConsoleMinH, kConsoleMaxH) * s : 0.0f;
    g.console = {left, std::min(g.bottomShelf.y, sheetY) - consoleH, span, consoleH};

    const float y0 = top + shelfTopH, y1 = std::max(y0, g.sheet ? std::min(sheetY, g.console.y) : g.console.y);
    // A short overlay window (a phone held sideways: 360 logical px high) has no room for a shelf under the open Library strip: both side
    // shelves fold while it is open (their edge lines stay: one press closes the Library and brings them back); closing it restores them.
    g.overlaySides = m.overlaySides && g.narrow;
    if (g.overlaySides && g.shelves && !l.customize && m.libraryH > 0.0f && (y1 - y0) - m.libraryH < kOverlayShelfMinH * s &&
        (shown(l.leftShelf, 2) || shown(l.rightShelf, 4))) {
        g.libraryFolded = true;
        hiddenBits |= 2 | 4;
    }
    const float leftW = shown(l.leftShelf, 2) ? (leftShelfWidth(l.leftShelfWidth, logicalW) + m.grow) * s : 0.0f;
    const float rightW = !g.railInHeader && shown(l.rightShelf, 4) ? (kRightShelfW + m.grow) * s : 0.0f;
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
    if (g.topInHeader) g.topShelf = {g.rightTray.x, g.rightTray.y, g.rightTray.w, headTop};
    if (g.railInHeader) g.rightShelf = {g.rightTray.x, g.rightTray.y + headTop, g.rightTray.w, headRail};
    g.rightTray.y += headTop + headRail;
    g.rightTray.h = std::max(1.0f, g.rightTray.h - headTop - headRail);

    if (l.leftHanded) { // the mirrored layout: everything swaps sides
        for (CanvasRect* r : {&g.topShelf, &g.leftShelf, &g.rightShelf, &g.bottomShelf, &g.console, &g.leftDivider,
                              &g.rightDivider, &g.leftTray, &g.rightTray, &g.canvas})
            r->x = W - r->x - r->w;
    }
    return g;
}

namespace {
// The longest stretch of [lo, hi] clear of `blocked`; shorter than `need`, it grows about its middle to `need` (over the reserves,
// inside [lo, hi]), so a line is always there to press.
void spanClear(float lo, float hi, std::vector<std::pair<float, float>> blocked, float need, float& y0, float& y1) {
    std::sort(blocked.begin(), blocked.end());
    float best0 = lo, best1 = lo, at = lo;
    for (const auto& [b0, b1] : blocked) {
        if (b0 > at && std::min(b0, hi) - at > best1 - best0) best0 = at, best1 = std::min(b0, hi);
        at = std::max(at, b1);
    }
    if (hi - at > best1 - best0) best0 = at, best1 = hi;
    if (best1 - best0 < need) {
        const float mid = 0.5f * (best0 + best1), len = std::min(need, hi - lo);
        best0 = std::clamp(mid - 0.5f * len, lo, hi - len);
        best1 = best0 + len;
    }
    y0 = best0, y1 = best1;
}
} // namespace

void computeEdges(ShellGeometry& g, const UiLayout& l, const EdgeMetrics& em) {
    for (EdgeSlot& e : g.edge) e = EdgeSlot{};
    const CanvasRect& c = g.canvas;
    if (!g.shelves || l.customize || c.w <= 0.0f || c.h <= 0.0f) return;
    const float s = g.scale, a = em.hitAcross, rw = em.restW, gap = kEdgeSplitGap * s, minHalf = kEdgeMinHalf * s, corner = kEdgeCorner * s;
    const float W = em.windowW > 0.0f ? em.windowW : c.x + c.w, H = em.windowH > 0.0f ? em.windowH : c.y + c.h;
    const float xMin = em.insetL, xMax = W - em.insetR, yMin = em.insetT, yMax = H - em.insetB; // (nothing of ours in the system's margins)
    const float libH = em.libraryH > 0.0f ? std::min(em.libraryH, c.h) : 0.0f;
    const bool libTop = libH > 0.0f && !l.libraryBottom, libBottom = libH > 0.0f && l.libraryBottom;
    // Splits [from, to] into the shelf's half and the drawer's half (`shelfFirst`: the shelf's is the one nearer `from`).
    const float halfGapMin = edgeHalfGapMin(s), halfGap = std::max(kEdgeHalfGap * s, halfGapMin);
    auto halves = [&](float from, float to, bool shelfFirst, bool both, float& s0, float& s1, float& d0, float& d1) {
        if (!both) { // (alone on its edge: the whole of it, whichever it is)
            s0 = d0 = from, s1 = d1 = to;
            return;
        }
        const float mid = 0.5f * (from + to), gp = std::clamp(to - from - 2.0f * minHalf, halfGapMin, halfGap); // (short: the gap gives way, never under halfGapMin)
        const float a0 = from, a1 = mid - 0.5f * gp, b0 = mid + 0.5f * gp, b1 = to;
        if (shelfFirst) s0 = a0, s1 = a1, d0 = b0, d1 = b1;
        else s0 = b0, s1 = b1, d0 = a0, d1 = a1;
    };
    // The side edges: each side's shelf (upper half) and the tray of the same name (lower half).
    for (const bool leftName : {true, false}) {
        const int shelfId = leftName ? kEdgeLeftShelf : kEdgeRightShelf, trayId = leftName ? kEdgeLeftTray : kEdgeRightTray;
        const CanvasRect& shelf = leftName ? g.leftShelf : g.rightShelf;
        const CanvasRect& tray = leftName ? g.leftTray : g.rightTray;
        const bool onLeft = leftName != l.leftHanded; // (the screen side: the mirror swaps them)
        const bool shelfHas = !g.noShelves && !shelfEmpty(leftName ? l.leftShelf : l.rightShelf) && !(!leftName && g.railInHeader);
        const bool shelfOpen = shelfHas && shelf.w > 0.0f;
        const bool trayOpen = tray.w > 0.0f && tray.h > 0.0f;
        const bool trayHas = !(leftName ? l.leftTray : l.rightTray).empty() && !(g.sheet && trayOpen) && // (an open sheet: its grip is the handle)
                             (!g.noShelves || trayOpen); // (a phone: no line for a folded panel, it opens from a labeled button)
        float x = shelfOpen ? (onLeft ? shelf.x + shelf.w : shelf.x) : (onLeft ? c.x : c.x + c.w);
        x = onLeft ? std::max(x, xMin) : std::min(x, xMax);
        // The edge's span: its longest stretch clear of the History buttons' corner, the corner gizmo and the corner margins. Every line
        // that has a panel is always there (owner 12-11: a way back is always on screen): when that stretch is too short, the
        // reserves give way until each half is kEdgeMinHalf long (the gizmo's corner last), never the line.
        float lo = std::max(c.y, yMin) + 0.5f * corner, hi = std::min(c.y + c.h, yMax) - 0.5f * corner;
        if (libTop) lo = std::max(lo, c.y + libH + a);
        if (libBottom) hi = std::min(hi, c.y + c.h - libH - a);
        if (em.topBand1 > em.topBand0) lo = std::max(lo, em.topBand1 + gap); // (clear of the History strip)
        if (em.bottomBand1 > em.bottomBand0) hi = std::min(hi, em.bottomBand0 - gap);
        std::vector<std::pair<float, float>> blocked = {{lo, std::max(c.y, yMin) + std::max(corner, kHistoryReserve * s)},
                                                        {std::min(c.y + c.h, yMax) - corner, hi}};
        for (const CanvasRect& v : em.avoid) // (the corner gizmo takes its own presses)
            if (v.w > 0.0f && v.h > 0.0f && v.x < x + a && v.x + v.w > x - a) blocked.push_back({v.y - gap, v.y + v.h + gap});
        const float need = 2.0f * minHalf + halfGapMin; // (fixed halves: "upper = shelf" holds even with no tray)
        if (hi - lo < need) lo = std::max(c.y, yMin) + (libTop ? libH + a : 0.0f), hi = std::min(c.y + c.h, yMax) - (libBottom ? libH + a : 0.0f); // (a tiny model: the margins go too)
        float y0 = lo, y1 = lo;
        spanClear(lo, hi, blocked, need, y0, y1);
        float s0, s1, d0, d1;
        halves(y0, y1, true, shelfHas && trayHas, s0, s1, d0, d1);
        const float out = shelfOpen ? a / 3.0f : 0.0f; // (an open shelf's padding takes a third of the zone: the model keeps the rest)
        auto put = [&](int id, float from, float to, bool present, bool open) {
            EdgeSlot& e = g.edge[id];
            if (!present || to - from < 1.0f) return;
            e.present = true, e.open = open, e.side = onLeft ? 0 : 1;
            e.line = {onLeft ? x : x - rw, from, rw, to - from};
            e.hit = {onLeft ? x - out : x - a + out, from, a, to - from};
            // (a short model: the History strip may lie beside the line; the zone stops short of it, the rest goes outward)
            for (const bool topBand : {true, false}) {
                const float b0 = topBand ? em.topBand0 : em.bottomBand0, b1 = topBand ? em.topBand1 : em.bottomBand1;
                if (!(b1 > b0) || b1 <= from || b0 >= to) continue;
                const float sx0 = em.bandX1 > em.bandX0 ? em.bandX0 : c.x, sx1 = em.bandX1 > em.bandX0 ? em.bandX1 : c.x + c.w;
                if (onLeft && e.hit.x + e.hit.w > sx0 && e.hit.x < sx1) {
                    const float end = std::max(x + 1.0f, sx0 - 1.0f), start = std::max(0.0f, std::min(e.hit.x, end - a));
                    e.hit.x = start, e.hit.w = end - start;
                } else if (!onLeft && e.hit.x < sx1 && e.hit.x + e.hit.w > sx0) {
                    const float start = std::min(x - 1.0f, sx1 + 1.0f), end = std::min(W, std::max(e.hit.x + e.hit.w, start + a));
                    e.hit.x = start, e.hit.w = end - start;
                }
            }
        };
        put(shelfId, s0, s1, shelfHas, shelfOpen);
        put(trayId, d0, d1, trayHas, trayOpen);
    }
    // The top and bottom edges: the shelf (the left half; the right one when left-handed) and the Library when it lives there.
    for (const bool top : {true, false}) {
        const int shelfId = top ? kEdgeTopShelf : kEdgeBottomShelf;
        const CanvasRect& shelf = top ? g.topShelf : g.bottomShelf;
        const bool shelfHas = !g.noShelves && !shelfEmpty(top ? l.topShelf : l.bottomShelf) && !(!top && g.sheet) && !(top && g.topInHeader);
        const bool shelfOpen = shelfHas && shelf.h > 0.0f;
        const bool libHere = top != l.libraryBottom, libOpenHere = libHere && libH > 0.0f;
        float lo = std::max(c.x, xMin) + 0.5f * corner, hi = std::min(c.x + c.w, xMax) - 0.5f * corner;
        for (const int sideId : {kEdgeLeftShelf, kEdgeRightShelf, kEdgeLeftTray, kEdgeRightTray}) { // (past the side lines' zones: an open shelf's lies over the model)
            const EdgeSlot& e = g.edge[sideId];
            if (!e.present) continue;
            if (e.side == 0) lo = std::max(lo, e.hit.x + e.hit.w + gap);
            else hi = std::min(hi, e.hit.x - gap);
        }
        std::vector<std::pair<float, float>> blocked = {{lo, std::max(c.x, xMin) + std::max(corner, a)}, {std::min(c.x + c.w, xMax) - std::max(corner, a), hi}};
        if (top) { // (the History buttons' corner)
            if (l.leftHanded) blocked.push_back({c.x, c.x + kEdgeHistoryW * s});
            else blocked.push_back({c.x + c.w - kEdgeHistoryW * s, c.x + c.w});
        }
        { // (nor over the corner gizmo)
            const float y = top ? std::max(c.y, yMin) : std::min(c.y + c.h, yMax), zy0 = y - a, zy1 = y + a;
            for (const CanvasRect& v : em.avoid)
                if (v.w > 0.0f && v.h > 0.0f && v.y < zy1 && v.y + v.h > zy0) blocked.push_back({v.x - gap, v.x + v.w + gap});
        }
        float x0 = lo, x1 = lo;
        spanClear(lo, hi, blocked, 2.0f * minHalf + halfGapMin, x0, x1);
        float s0, s1, d0, d1;
        halves(x0, x1, !l.leftHanded, shelfHas && libHere, s0, s1, d0, d1);
        // The edge: the canvas's, or the open Library's when it lives here (the shelf and the Library share it then, artist-qa 12-11:
        // a shelf line on the Library's tab row took its presses). A History strip lying along it: the line goes past the strip
        // (it takes its own presses), or, on the open Library's edge, the zone stays out of it.
        float y = top ? std::max(c.y, yMin) : std::min(c.y + c.h, yMax);
        if (libOpenHere) y = top ? c.y + libH : c.y + c.h - libH;
        float outD = shelfOpen || libOpenHere ? a / 3.0f : 0.0f, inD = a - outD; // (zone depth past the edge, and into the model)
        // The History strip along this edge: the line stays put; the zone goes around the Timeline tab (narrow), or stops short of a
        // strip across the model (ebarranco 12-12: the line moved past the strip floated over the model, half wide).
        const float b0 = top ? em.topBand0 : em.bottomBand0, b1 = top ? em.topBand1 : em.bottomBand1;
        float cut0 = 0.0f, cut1 = 0.0f; // (across: the tab's stretch, kept out of the zone)
        if (b1 > b0 && (top ? b0 < y + a : b1 > y - a)) {
            const bool narrow = em.bandX1 > em.bandX0 && em.bandX1 - em.bandX0 < 0.5f * (x1 - x0);
            if (narrow && !libOpenHere)
                cut0 = em.bandX0 - gap, cut1 = em.bandX1 + gap;
            else {
                inD = std::max(1.0f, top ? b0 - y - 1.0f : y - b1 - 1.0f);
                outD = std::max(outD, a - inD);
            }
        }
        auto put = [&](int id, float from, float to, bool open) {
            if (to - from < 1.0f) return;
            EdgeSlot& e = g.edge[id];
            e.present = true, e.open = open, e.side = top ? 2 : 3;
            e.line = {from, top ? y : y - rw, to - from, rw};
            float h0 = from, h1 = to, iD = inD, oD = outD; // (the zone: the line's stretch, less the tab's; the longer piece)
            if (cut1 > cut0 && cut0 < to && cut1 > from) {
                const float left = cut0 - from, right = to - cut1;
                if (std::max(left, right) >= minHalf) {
                    if (left >= right) h1 = cut0;
                    else h0 = cut1;
                } else { // (no room beside it: short of it instead)
                    iD = std::max(1.0f, top ? b0 - y - 1.0f : y - b1 - 1.0f);
                    oD = std::max(oD, a - iD);
                }
            }
            float z0 = top ? y - oD : y - iD, z1 = top ? y + iD : y + oD;
            z0 = std::max(z0, 0.0f), z1 = std::min(z1, H); // (on screen)
            e.hit = {h0, z0, h1 - h0, z1 - z0};
        };
        if (shelfHas) put(shelfId, s0, s1, shelfOpen);
        if (libHere && (!g.noShelves || libOpenHere)) put(kEdgeLibrary, d0, d1, libOpenHere);
    }
}

LibraryFit libraryFit(float h, float startTile) {
    LibraryFit f;
    const float t0 = std::clamp(startTile, kLibraryTileMin, kLibraryTileMax);
    f.tile = t0;
    if (!(h >= kFoldShare * libraryStripHeight(1, kLibraryTileMin))) {
        f.closed = true;
        return f;
    }
    const float avail = h - kLibraryHeader - kLibraryBottom, extra = kLibraryLabel + 4.0f;
    f.rows = std::clamp(int(std::lround(avail / (t0 + extra))), 1, 4);
    f.tile = std::round(std::clamp(avail / float(f.rows) - extra, kLibraryTileMin, kLibraryTileMax));
    return f;
}

} // namespace sf
