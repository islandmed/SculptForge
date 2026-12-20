// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/ValueReset.h"

#include "app/I18n.h"

#include <imgui_internal.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Defined in the patched imgui.cpp (cmake/Dependencies.cmake, which has the same declaration).
extern bool (*g_SfValueItem)(ImGuiID, int, void*, const void*, const void*, bool);

namespace sf::ui {
namespace {

struct Pristine {
    const unsigned char* base = nullptr;
    size_t size = 0;
    std::vector<unsigned char> bytes;
} g_pristine;

struct Next {
    double value = 0.0; // DefaultNext: waits for the SliderInside that follows
    bool set = false;
} g_next;
struct Bound {
    const void* shown = nullptr; // the value pointer of the SliderInside in progress, and the default for it
    double value = 0.0;
} g_bound;

struct Menu {
    ImGuiID id = 0; // the control whose menu is open (it draws it, in its own ID scope: a pop-up palette keeps its pop-up)
    double def = 0.0;
} g_menu;

struct Rc { // the last control right-clicked that has a default, for a host's own menu (ResetMenuItem)
    ImGuiID id = 0;
    double def = 0.0;
} g_rc;
struct Apply { // chosen in a host's menu: written by the control with this id when it is next drawn
    ImGuiID id = 0;
    double def = 0.0;
} g_apply;
struct Toggle { // MenuToggleFor: one extra check item in the menu of the control editing `shown`
    const void* shown = nullptr;
    const char* label = nullptr;
    bool* flag = nullptr;
} g_toggle;
int g_hosted = 0;
void (*g_wake)() = nullptr;
int g_applied = 0;

size_t sizeOf(int type) {
    switch (type) {
    case ImGuiDataType_S32:
    case ImGuiDataType_U32:
    case ImGuiDataType_Float: return 4;
    case ImGuiDataType_Double: return 8;
    default: return 0; // (8, 16 and 64-bit integers: no slider of ours)
    }
}

double read(const void* p, int type) {
    switch (type) {
    case ImGuiDataType_S32: {
        int32_t v;
        std::memcpy(&v, p, 4);
        return v;
    }
    case ImGuiDataType_U32: {
        uint32_t v;
        std::memcpy(&v, p, 4);
        return v;
    }
    case ImGuiDataType_Float: {
        float v;
        std::memcpy(&v, p, 4);
        return v;
    }
    default: {
        double v;
        std::memcpy(&v, p, 8);
        return v;
    }
    }
}

void write(void* p, int type, double value) {
    switch (type) {
    case ImGuiDataType_S32: {
        const int32_t v = int32_t(value < 0 ? value - 0.5 : value + 0.5);
        std::memcpy(p, &v, 4);
        break;
    }
    case ImGuiDataType_U32: {
        const uint32_t v = uint32_t(std::max(0.0, value) + 0.5);
        std::memcpy(p, &v, 4);
        break;
    }
    case ImGuiDataType_Float: {
        const float v = float(value);
        std::memcpy(p, &v, 4);
        break;
    }
    default: std::memcpy(p, &value, 8); break;
    }
}

bool valueItem(ImGuiID id, int type, void* p, const void* lo, const void* hi, bool hovered) {
    bool changed = false;
    if (g_apply.id == id) {
        write(p, type, g_apply.def);
        g_apply = {};
        ++g_applied;
        changed = true;
    }
    if (id == g_menu.id) {
        if (ImGui::BeginPopup("##value.reset")) {
            if (ImGui::MenuItem((std::string(tr("Reset to default")) + "##value.reset.item").c_str())) {
                write(p, type, g_menu.def);
                ++g_applied;
                changed = true;
                ImGui::CloseCurrentPopup();
            }
            if (g_toggle.shown == p && g_toggle.flag) ImGui::MenuItem(tr(g_toggle.label), nullptr, g_toggle.flag);
            ImGui::EndPopup();
        } else {
            g_menu.id = 0; // closed
        }
    } else if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && !ImGui::TempInputIsActive(id)) {
        double def = 0.0;
        if (DefaultFor(p, type, lo, hi, def)) {
            g_rc = {id, def};
            if (!g_hosted) {
                g_menu = {id, def};
                ImGui::OpenPopup("##value.reset");
            }
        }
    }
    return changed;
}

} // namespace

// The control's default, or false when it has none (or one outside what the control can show: a member that was never given a value).
bool DefaultFor(const void* p, int type, const void* lo, const void* hi, double& out) {
    const size_t n = sizeOf(type);
    if (!n) return false;
    bool found = false;
    if (g_bound.shown && g_bound.shown == p) {
        out = g_bound.value;
        found = true;
    } else if (g_pristine.base) {
        const unsigned char* q = static_cast<const unsigned char*>(p);
        if (q >= g_pristine.base && q + n <= g_pristine.base + g_pristine.size) {
            out = read(g_pristine.bytes.data() + (q - g_pristine.base), type);
            found = true;
        }
    }
    if (!found) return false;
    if (lo && hi) { // a default the control's own range excludes is not one (an App member the constructor leaves for later)
        const double a = read(lo, type), b = read(hi, type);
        if (a < b && (out < std::min(a, b) - 1e-6 || out > std::max(a, b) + 1e-6)) return false;
    }
    return true;
}

HostedMenus::HostedMenus() { ++g_hosted; }
HostedMenus::~HostedMenus() { --g_hosted; }

bool ResetMenuItem(ImGuiID item) {
    if (!item || g_rc.id != item) return false;
    if (!ImGui::MenuItem((std::string(tr("Reset to default")) + "##value.reset.item").c_str())) return false;
    g_apply = {item, g_rc.def};
    if (g_wake) g_wake(); // (the control takes it when it is next drawn)
    return true;
}

void MenuToggleFor(const void* shown, const char* label, bool* flag) { g_toggle = {shown, label, flag}; }

bool MenuToggleItem(const char* label, bool* flag) {
    return flag && ImGui::MenuItem(tr(label), nullptr, flag);
}

void InstallValueReset(void (*wake)()) {
    g_wake = wake;
    g_SfValueItem = valueItem;
}

void UninstallValueReset() { g_SfValueItem = nullptr; }

void CapturePristine(const void* base, size_t size) {
    const unsigned char* b = static_cast<const unsigned char*>(base);
    g_pristine.base = b;
    g_pristine.size = size;
    g_pristine.bytes.assign(b, b + size);
}

void DefaultNext(double def) {
    g_next.value = def;
    g_next.set = true;
}

void BeginSliderDefault(const void* shown) {
    if (!g_next.set) return;
    g_bound = {shown, g_next.value};
    g_next.set = false;
}

void EndSliderDefault() { g_bound = {}; }

void DefaultNextOf(const float& member, float scale) {
    const unsigned char* q = reinterpret_cast<const unsigned char*>(&member);
    if (!g_pristine.base || q < g_pristine.base || q + sizeof(float) > g_pristine.base + g_pristine.size) return;
    float v;
    std::memcpy(&v, g_pristine.bytes.data() + (q - g_pristine.base), sizeof v);
    DefaultNext(double(v) * double(scale));
}

int ValueResetsApplied() { return g_applied; }

} // namespace sf::ui
