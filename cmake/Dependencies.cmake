# Third-party dependencies. Everything is fetched at configure time so a fresh
# checkout builds the same way on Linux, macOS and Windows.
include(${CMAKE_CURRENT_LIST_DIR}/Fetch.cmake) # include(FetchContent), the pins, sf_fetch_declare
set(FETCHCONTENT_QUIET ON)

# glm (header-only maths)
sf_fetch_declare(glm DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glm)

# wasmtime (sandboxed plugins; the core library uses it, so also without the app)
include(${CMAKE_CURRENT_LIST_DIR}/Wasmtime.cmake)

if(NOT SCULPTFORGE_BUILD_APP)
  return()
endif()

# SDL3 (windowing, input, pen pressure, native file dialogs)
# Linux needs 3.4.18 or later: before 3.4 a Wayland pen was a new pen each time it came into range and its eraser
# end drew as the tip (3.4.18); an older system SDL is replaced by the pinned one.
set(SF_SDL3_MIN 3.2)
if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Android|iOS)$") # (Android and iPad: 3.4's pen and touch fixes too; iPad: Apple Pencil hover)
  set(SF_SDL3_MIN 3.4.18)
  set(SF_PIN_SDL3 ${SF_PIN_SDL3_linux})
endif()
if(SCULPTFORGE_USE_SYSTEM_SDL)
  find_package(SDL3 ${SF_SDL3_MIN} CONFIG QUIET)
  if(NOT SDL3_FOUND)
    message(STATUS "No system SDL3 ${SF_SDL3_MIN} or later")
  endif()
endif()
if(SDL3_FOUND)
  message(STATUS "Using system SDL3 ${SDL3_VERSION}")
else()
  message(STATUS "Fetching SDL3")
  sf_fetch_declare(SDL3 DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  # Static: release packages then need no separate SDL library (zlib licence allows this).
  # Android: shared, as SDLActivity loads libSDL3.so itself (its JNI_OnLoad) before libmain.so.
  if(ANDROID)
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
  else()
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
  endif()
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  if(SF_IOS) # (iPad: no camera, no game controllers over Bluetooth: neither is used, and each needs a privacy prompt text)
    set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
    set(SDL_HIDAPI OFF CACHE BOOL "" FORCE)
  endif()
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  # SDL 3.4 needs the XTest headers for X11 unless told not to; nothing here uses XTest, and the build machines
  # (CI, the PC's Linux builds) don't all have libxtst-dev.
  set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(SDL3)
  if(APPLE AND EXISTS "${sdl3_SOURCE_DIR}/src/video/cocoa/SDL_cocoapen.m") # (a tablet driver's mouse clicks: #275)
    include(${CMAKE_CURRENT_LIST_DIR}/SdlCocoaPen.cmake)
    sf_patch_sdl_cocoa_pen("${sdl3_SOURCE_DIR}/src/video/cocoa/SDL_cocoapen.m")
  endif()
  # SDL 3.4.18's SDL_waylandevents.c names WL_KEYBOARD_KEY_STATE_REPEATED, which wayland-client's headers have only
  # from 1.24 (Ubuntu 22.04/24.04, EL8/9: 1.20-1.22). Which copy of wayland-client-protocol.h a file sees (the
  # system's or SDL's generated one) depends on include order, so the file itself says: without the enum's
  # _SINCE_VERSION macro, the protocol value 2. (SDL binds wl_seat at version 9 there: no compositor sends it.)
  set(sf_wl_events "${sdl3_SOURCE_DIR}/src/video/wayland/SDL_waylandevents.c")
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND EXISTS "${sf_wl_events}") # (elsewhere an older SDL, and the file isn't built)
    include(${CMAKE_CURRENT_LIST_DIR}/SdlWaylandPen.cmake) # (a Wacom Intuos Pro's strokes without pressure: #280)
    sf_patch_sdl_wayland_pen("${sf_wl_events}")
  endif()
  if(EXISTS "${sf_wl_events}")
    file(READ "${sf_wl_events}" sf_src)
    set(sf_anchor "static void keyboard_handle_key(")
    if(NOT sf_src MATCHES "SculptForge: wayland-client" AND sf_src MATCHES "WL_KEYBOARD_KEY_STATE_REPEATED")
      string(FIND "${sf_src}" "${sf_anchor}" sf_at)
      if(sf_at LESS 0)
        message(FATAL_ERROR "SDL_waylandevents.c changed: update the WL_KEYBOARD_KEY_STATE_REPEATED guard in cmake/Dependencies.cmake")
      endif()
      string(REPLACE "${sf_anchor}" "// SculptForge: wayland-client before 1.24 has no repeated key state (cmake/Dependencies.cmake)
#ifndef WL_KEYBOARD_KEY_STATE_REPEATED_SINCE_VERSION
#define WL_KEYBOARD_KEY_STATE_REPEATED 2
#endif
${sf_anchor}" sf_src "${sf_src}")
      file(WRITE "${sf_wl_events}" "${sf_src}")
    endif()
  endif()
endif()

# Dear ImGui (UI) with the SDL3 + OpenGL3 backends
sf_fetch_declare(imgui DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(imgui)

# imgui_draw.cpp is built from a copy with two changes for text people type (src/app/UserGlyphs.cpp), which falls back
# to the system's fonts: ImFont::FindGlyph reports a missing glyph (GImFontMissingGlyph), and AddFont keeps a font
# passed with FontDataOwnedByAtlas = false where it is instead of copying it per font size (1.91.9 copies: a 19 MB
# system font merged into nine sizes cost 190 MB; every font the app adds stays alive while the atlas does). The
# fetched or packaged sources are left as they are; an ImGui whose code differs stops the configure here.
file(READ ${imgui_SOURCE_DIR}/imgui_draw.cpp SF_IMGUI_DRAW)
function(sf_imgui_patch from to)
  string(FIND "${SF_IMGUI_DRAW}" "${from}" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "imgui_draw.cpp changed; update its patches in cmake/Dependencies.cmake:\n${from}")
  endif()
  string(REPLACE "${from}" "${to}" patched "${SF_IMGUI_DRAW}")
  set(SF_IMGUI_DRAW "${patched}" PARENT_SCOPE)
endfunction()
sf_imgui_patch("ImFontGlyph* ImFont::FindGlyph(ImWchar c)
{
    if (c >= (size_t)IndexLookup.Size)
        return FallbackGlyph;
    const ImU16 i = IndexLookup.Data[c];
    if (i == (ImU16)-1)
        return FallbackGlyph;
    return &Glyphs.Data[i];
}" "void (*GImFontMissingGlyph)(ImFont* font, ImWchar c) = NULL; // SculptForge (cmake/Dependencies.cmake)
ImFontGlyph* ImFont::FindGlyph(ImWchar c)
{
    const ImU16 i = c < (size_t)IndexLookup.Size ? IndexLookup.Data[c] : (ImU16)-1;
    if (i == (ImU16)-1)
    {
        if (GImFontMissingGlyph)
            GImFontMissingGlyph(this, c);
        return FallbackGlyph;
    }
    return &Glyphs.Data[i];
}")
sf_imgui_patch("    if (!new_font_cfg.FontDataOwnedByAtlas)
    {
        new_font_cfg.FontData = IM_ALLOC(new_font_cfg.FontDataSize);
        new_font_cfg.FontDataOwnedByAtlas = true;
        memcpy(new_font_cfg.FontData, font_cfg->FontData, (size_t)new_font_cfg.FontDataSize);
    }
" "    // SculptForge: FontDataOwnedByAtlas = false data is the caller's, alive while the atlas is (no copy).
")
# Wrapping Japanese and Chinese: a run without spaces is cut wherever the line ends, which could start a line with 、。」 or
# end one with 「（, or cut "Forge Spheres" in the middle of a Latin name inside a Japanese sentence. Where a word too long
# for the line is cut: a closing mark takes the character before it down to the next line (line-start prohibition), an
# opening mark goes down with what follows (line-end prohibition), and a run of Latin letters right after CJK text moves
# down whole. English text (no non-ASCII character before the run) wraps exactly as before. Checked by the shots of
# tests/ui/language_ja.sfui (wrapped help text in a narrow tray).
sf_imgui_patch("// Simple word-wrapping for English, not full-featured. Please submit failing cases!" "// SculptForge: line-break rules for CJK (cmake/Dependencies.cmake).
static bool SfNoLineStart(unsigned int c)
{
    switch (c)
    {
    case 0x3001: case 0x3002: case 0xFF0C: case 0xFF0E: case 0x30FB: case 0xFF1A: case 0xFF1B: case 0xFF01: case 0xFF1F:
    case 0xFF09: case 0x3015: case 0xFF3D: case 0xFF5D: case 0x3009: case 0x300B: case 0x300D: case 0x300F: case 0x3011:
    case 0x30FC: case 0x3005: case 0x301C: case 0x2026: case 0x2025: case 0x309B: case 0x309C: case 0x30FD: case 0x30FE:
    case 0x309D: case 0x309E: case 0x3041: case 0x3043: case 0x3045: case 0x3047: case 0x3049: case 0x3063: case 0x3083:
    case 0x3085: case 0x3087: case 0x308E: case 0x30A1: case 0x30A3: case 0x30A5: case 0x30A7: case 0x30A9: case 0x30C3:
    case 0x30E3: case 0x30E5: case 0x30E7: case 0x30EE: case 0x30F5: case 0x30F6: return true;
    default: return false;
    }
}
static bool SfNoLineEnd(unsigned int c)
{
    switch (c)
    {
    case 0xFF08: case 0x3014: case 0xFF3B: case 0xFF5B: case 0x3008: case 0x300A: case 0x300C: case 0x300E: case 0x3010: return true;
    default: return false;
    }
}
static bool SfAsciiAlnum(unsigned int c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }

// Simple word-wrapping for English, not full-featured. Please submit failing cases!")
sf_imgui_patch("    const char* word_end = text;
    const char* prev_word_end = NULL;
    bool inside_word = true;

    const char* s = text;
    IM_ASSERT(text_end != NULL);
    while (s < text_end)
    {
        unsigned int c = (unsigned int)*s;" "    const char* word_end = text;
    const char* prev_word_end = NULL;
    bool inside_word = true;
    const char* sf_prev = NULL;            // SculptForge: the character before s, and the Latin run that ends there
    unsigned int sf_prev_c = 0;
    const char* sf_run = NULL;             // (a run of ASCII letters and digits that follows non-ASCII text)

    const char* s = text;
    IM_ASSERT(text_end != NULL);
    while (s < text_end)
    {
        unsigned int c = (unsigned int)*s;")
sf_imgui_patch("            // Words that cannot possibly fit within an entire line will be cut anywhere.
            if (word_width < wrap_width)
                s = prev_word_end ? prev_word_end : word_end;
            break;
        }

        s = next_s;" "            // Words that cannot possibly fit within an entire line will be cut anywhere.
            if (word_width < wrap_width)
                s = prev_word_end ? prev_word_end : word_end;
            else if (sf_prev && sf_prev > text)
            {
                if (SfNoLineStart(c) || SfNoLineEnd(sf_prev_c))
                    s = sf_prev;
                else if (SfAsciiAlnum(c) && sf_run && sf_run > text)
                    s = sf_run;
            }
            break;
        }

        if (SfAsciiAlnum(c))
        {
            if (!(sf_prev && SfAsciiAlnum(sf_prev_c)))
                sf_run = (sf_prev && sf_prev_c >= 0x80) ? s : NULL;
        }
        else
            sf_run = NULL;
        sf_prev = s;
        sf_prev_c = c;
        s = next_s;")
file(WRITE ${CMAKE_BINARY_DIR}/imgui_hooked/imgui_draw.cpp.new "${SF_IMGUI_DRAW}")
configure_file(${CMAKE_BINARY_DIR}/imgui_hooked/imgui_draw.cpp.new ${CMAKE_BINARY_DIR}/imgui_hooked/imgui_draw.cpp COPYONLY)

# imgui_widgets.cpp is built from a copy too: a slider takes a double-click to type an exact value, as ImGui's drag
# numbers already do (Ctrl+click stays; typed values clamp as before, only with ImGuiSliderFlags_AlwaysClamp). The first click of the
# double-click moved the value to where it landed; that one is put back first, so Esc leaves the value as it was.
file(READ ${imgui_SOURCE_DIR}/imgui_widgets.cpp SF_IMGUI_WIDGETS)
function(sf_imgui_widgets_patch from to)
  string(FIND "${SF_IMGUI_WIDGETS}" "${from}" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "imgui_widgets.cpp changed; update its patches in cmake/Dependencies.cmake:\n${from}")
  endif()
  string(REPLACE "${from}" "${to}" patched "${SF_IMGUI_WIDGETS}")
  set(SF_IMGUI_WIDGETS "${patched}" PARENT_SCOPE)
endfunction()
# Two small callbacks of ours are always on in the patched ImGui (src/app/ItemNotes.h): a user gets hover and focus rings and My Panel's
# neighbour test without the test hook, which is off outside recordings and tests (it builds a string per item and rewrites the ID
# stack of every window). ItemAdd calls g_SfItemAdd with the item's rect; every ITEM_INFO of imgui_widgets.cpp calls g_SfItemLabel
# with the label. Both are null until the app installs them (ui::InstallItemNotes): one pointer test per item.
sf_imgui_widgets_patch("#include \"imgui_internal.h\"\n"
"#include \"imgui_internal.h\"
// SculptForge (cmake/Dependencies.cmake): every item's label goes to the always-on item notes (src/app/ItemNotes.h), then to the test hook.
extern void (*g_SfItemLabel)(ImGuiID, const char*);
extern float g_SfCheckSide, g_SfCheckSlop; // the phone menu's small check boxes (defined in imgui.cpp)
#undef IMGUI_TEST_ENGINE_ITEM_INFO
#ifdef IMGUI_ENABLE_TEST_ENGINE
#define IMGUI_TEST_ENGINE_ITEM_INFO(_ID,_LABEL,_FLAGS)      do { if (g_SfItemLabel) g_SfItemLabel(_ID, _LABEL); if (g.TestEngineHookItems) ImGuiTestEngineHook_ItemInfo(&g, _ID, _LABEL, _FLAGS); } while (0)
#else
#define IMGUI_TEST_ENGINE_ITEM_INFO(_ID,_LABEL,_FLAGS)      do { if (g_SfItemLabel) g_SfItemLabel(_ID, _LABEL); } while (0)
#endif
// A slider or drag box asks the app (src/app/ValueReset.h) just before it reads its value: a right click on it offers Reset to default,
// and a reset the app chose is written into p_data here (the hook returns true: the value changed).
extern bool (*g_SfValueItem)(ImGuiID, int, void*, const void*, const void*, bool);
")
sf_imgui_widgets_patch("    ItemSize(total_bb, style.FramePadding.y);
    const bool is_visible = ItemAdd(total_bb, id);
    const bool is_multi_select"
"    ItemSize(total_bb, style.FramePadding.y);
    ImRect sf_hit = total_bb;
    if (g_SfCheckSide > 0.0f)
    {
        sf_hit.Max.x = ImMax(sf_hit.Max.x, window->WorkRect.Max.x); // (SculptForge: the row is the tap area; what follows on it wins)
        g.NextItemData.ItemFlags |= ImGuiItemFlags_AllowOverlap;
    }
    const bool is_visible = ItemAdd(sf_hit, id);
    const bool is_multi_select")
sf_imgui_widgets_patch("    bool pressed = ButtonBehavior(total_bb, id, &hovered, &held);

    // Range-Selection/Multi-selection support (footer)
    if (is_multi_select)
        MultiSelectItemFooter(id, &checked, &pressed);
    else if (pressed)
        checked = !checked;"
"    bool pressed = ButtonBehavior(sf_hit, id, &hovered, &held);
    if (pressed && g_SfCheckSide > 0.0f && g.IO.MouseDragMaxDistanceSqr[0] >= g_SfCheckSlop * g_SfCheckSlop)
        pressed = false;

    // Range-Selection/Multi-selection support (footer)
    if (is_multi_select)
        MultiSelectItemFooter(id, &checked, &pressed);
    else if (pressed)
        checked = !checked;")
sf_imgui_widgets_patch("    const ImRect check_bb(pos, pos + ImVec2(square_sz, square_sz));
    const bool mixed_value"
"    const float sf_side = g_SfCheckSide > 0.0f ? g_SfCheckSide : square_sz;
    const ImRect check_bb(pos + ImVec2(0.0f, (square_sz - sf_side) * 0.5f), pos + ImVec2(sf_side, (square_sz + sf_side) * 0.5f));
    const bool mixed_value")
sf_imgui_widgets_patch("            const float pad = ImMax(1.0f, IM_TRUNC(square_sz / 6.0f));
            RenderCheckMark(window->DrawList, check_bb.Min + ImVec2(pad, pad), check_col, square_sz - pad * 2.0f);"
"            const float pad = ImMax(1.0f, IM_TRUNC(sf_side / 6.0f));
            RenderCheckMark(window->DrawList, check_bb.Min + ImVec2(pad, pad), check_col, sf_side - pad * 2.0f);")
sf_imgui_widgets_patch("    const ImVec2 label_pos = ImVec2(check_bb.Max.x + style.ItemInnerSpacing.x, check_bb.Min.y + style.FramePadding.y);
    if (g.LogEnabled)
        LogRenderedText(&label_pos, mixed_value"
"    const ImVec2 label_pos = ImVec2(g_SfCheckSide > 0.0f ? pos.x + sf_side * 1.5f : check_bb.Max.x + style.ItemInnerSpacing.x, pos.y + style.FramePadding.y);
    if (g.LogEnabled)
        LogRenderedText(&label_pos, mixed_value")
sf_imgui_widgets_patch("    const bool value_changed = SliderBehavior(frame_bb, id, data_type, p_data, p_min, p_max, format, flags, &grab_bb);
"
"    const bool sf_reset = g_SfValueItem && g_SfValueItem(id, data_type, p_data, p_min, p_max, hovered); // (SculptForge: Reset to default)
    bool value_changed = SliderBehavior(frame_bb, id, data_type, p_data, p_min, p_max, format, flags, &grab_bb);
    value_changed |= sf_reset;
")
sf_imgui_widgets_patch("    const bool value_changed = DragBehavior(id, data_type, p_data, v_speed, p_min, p_max, format, flags);
"
"    const bool sf_reset = g_SfValueItem && g_SfValueItem(id, data_type, p_data, p_min, p_max, hovered); // (SculptForge: Reset to default)
    bool value_changed = DragBehavior(id, data_type, p_data, v_speed, p_min, p_max, format, flags);
    value_changed |= sf_reset;
")
sf_imgui_widgets_patch("        // Tabbing or CTRL+click on Slider turns it into an input box
        const bool clicked = hovered && IsMouseClicked(0, ImGuiInputFlags_None, id);
        const bool make_active = (clicked || g.NavActivateId == id);
        if (make_active && clicked)
            SetKeyOwner(ImGuiKey_MouseLeft, id);
        if (make_active && temp_input_allowed)
            if ((clicked && g.IO.KeyCtrl) || (g.NavActivateId == id && (g.NavActivateFlags & ImGuiActivateFlags_PreferInput)))
                temp_input_is_active = true;
"
"        // Tabbing, CTRL+click or double-click on Slider turns it into an input box (SculptForge: the double-click)
        static ImGuiID sf_click_id = 0;
        static ImU64 sf_click_value = 0;
        const bool clicked = hovered && IsMouseClicked(0, ImGuiInputFlags_None, id);
        const bool double_clicked = clicked && g.IO.MouseClickedCount[0] == 2 && sf_click_id == id;
        const bool make_active = (clicked || g.NavActivateId == id);
        if (make_active && clicked)
            SetKeyOwner(ImGuiKey_MouseLeft, id);
        if (clicked && !double_clicked)
        {
            sf_click_id = id;
            memcpy(&sf_click_value, p_data, DataTypeGetInfo(data_type)->Size);
        }
        if (double_clicked && temp_input_allowed)
            memcpy(p_data, &sf_click_value, DataTypeGetInfo(data_type)->Size);
        if (make_active && temp_input_allowed)
            if ((clicked && g.IO.KeyCtrl) || double_clicked || (g.NavActivateId == id && (g.NavActivateFlags & ImGuiActivateFlags_PreferInput)))
                temp_input_is_active = true;
")
# A text field takes the focus read-only (a slider's typed number while Alt or a finger held it: ui::BeginPaletteItems, SliderInside): ImGui
# keeps no text for it (TextA stays empty, its data pointer null). Drawn writable the next frame while still active, it compared and edited
# that null text (gh#184: the app closed on the Size slider; Alt+click on a text box, 11-26). Such a field is closed instead, and a field that
# lost the focus without text applies none: the compare only decides whether a typed text is applied.
sf_imgui_widgets_patch("    if (state != NULL)
        state->TextSrc = is_readonly ? buf : state->TextA.Data;
"
"    if (state != NULL)
    {
        if (!is_readonly && state->TextA.Data == NULL && g.ActiveId == id)
            ClearActiveID(); // (SculptForge: gh#184)
        state->TextSrc = (is_readonly || state->TextA.Data == NULL) ? buf : state->TextA.Data;
    }
")
sf_imgui_widgets_patch("IsItemDeactivatedAfterEdit() && !is_readonly && strcmp(g.InputTextDeactivatedState.TextA.Data, buf) != 0)"
"IsItemDeactivatedAfterEdit() && !is_readonly && g.InputTextDeactivatedState.TextA.Data && strcmp(g.InputTextDeactivatedState.TextA.Data, buf) != 0) // (SculptForge: gh#184)")
# A slider, a drag box and a text box keep ImGuiItemStatusFlags_Inputable on the item (ImGui only hands it to the test hook, which is
# off in a normal run): the touch long press must not start on a control that takes its value from a drag (src/app/Ui.cpp ItemIsValueBox).
sf_imgui_widgets_patch("    IMGUI_TEST_ENGINE_ITEM_INFO(id, label, g.LastItemData.StatusFlags | (temp_input_allowed ? ImGuiItemStatusFlags_Inputable : 0));"
"    if (temp_input_allowed) g.LastItemData.StatusFlags |= ImGuiItemStatusFlags_Inputable; // (SculptForge)
    IMGUI_TEST_ENGINE_ITEM_INFO(id, label, g.LastItemData.StatusFlags);")
sf_imgui_widgets_patch("    IMGUI_TEST_ENGINE_ITEM_INFO(id, label, g.LastItemData.StatusFlags | ImGuiItemStatusFlags_Inputable);"
"    g.LastItemData.StatusFlags |= ImGuiItemStatusFlags_Inputable; // (SculptForge)
    IMGUI_TEST_ENGINE_ITEM_INFO(id, label, g.LastItemData.StatusFlags);")
file(WRITE ${CMAKE_BINARY_DIR}/imgui_hooked/imgui_widgets.cpp.new "${SF_IMGUI_WIDGETS}")
configure_file(${CMAKE_BINARY_DIR}/imgui_hooked/imgui_widgets.cpp.new ${CMAKE_BINARY_DIR}/imgui_hooked/imgui_widgets.cpp COPYONLY)

# imgui.cpp is built from a copy too: ItemAdd tells the item notes where each item is (see above). The hook's own call stays as it is.
file(READ ${imgui_SOURCE_DIR}/imgui.cpp SF_IMGUI_CORE)
function(sf_imgui_core_patch from to)
  string(FIND "${SF_IMGUI_CORE}" "${from}" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "imgui.cpp changed; update its patches in cmake/Dependencies.cmake:\n${from}")
  endif()
  string(REPLACE "${from}" "${to}" patched "${SF_IMGUI_CORE}")
  set(SF_IMGUI_CORE "${patched}" PARENT_SCOPE)
endfunction()
sf_imgui_core_patch("bool ImGui::ItemAdd(const ImRect& bb, ImGuiID id, const ImRect* nav_bb_arg, ImGuiItemFlags extra_flags)
{"
"// SculptForge (cmake/Dependencies.cmake): the always-on item notes (src/app/ItemNotes.h); null until the app installs them.
void (*g_SfItemAdd)(ImGuiContext*, ImGuiID, const ImRect&) = NULL;
void (*g_SfItemLabel)(ImGuiID, const char*) = NULL;
bool (*g_SfValueItem)(ImGuiID, int, void*, const void*, const void*, bool) = NULL;

bool ImGui::ItemAdd(const ImRect& bb, ImGuiID id, const ImRect* nav_bb_arg, ImGuiItemFlags extra_flags)
{")
sf_imgui_core_patch("#ifdef IMGUI_ENABLE_TEST_ENGINE
    if (id != 0)
        IMGUI_TEST_ENGINE_ITEM_ADD(id, g.LastItemData.NavRect, &g.LastItemData);
#endif
"
"    if (id != 0 && g_SfItemAdd)
        g_SfItemAdd(&g, id, g.LastItemData.NavRect); // (SculptForge)
#ifdef IMGUI_ENABLE_TEST_ENGINE
    if (id != 0)
        IMGUI_TEST_ENGINE_ITEM_ADD(id, g.LastItemData.NavRect, &g.LastItemData);
#endif
")
sf_imgui_core_patch("bool ImGui::Begin(const char* name, bool* p_open, ImGuiWindowFlags flags)
{"
"// SculptForge: the phone menu puts a pop-up where a page belongs (src/app/PhoneMenu.cpp).
void (*g_SfPopupBegin)(ImGuiWindowFlags) = NULL;
// ... and there a check box is drawn small (its row stays the tap area) and a finger that slid does not flip it. 0: as ever.
float g_SfCheckSide = 0.0f, g_SfCheckSlop = 0.0f;

bool ImGui::Begin(const char* name, bool* p_open, ImGuiWindowFlags flags)
{")
sf_imgui_core_patch("    // Find or create
    ImGuiWindow* window = FindWindowByName(name);
    const bool window_just_created = (window == NULL);"
"    if ((flags & ImGuiWindowFlags_Popup) && g_SfPopupBegin)
        g_SfPopupBegin(flags); // (SculptForge: after the caller's SetNextWindow*, so these win)

    // Find or create
    ImGuiWindow* window = FindWindowByName(name);
    const bool window_just_created = (window == NULL);")
file(WRITE ${CMAKE_BINARY_DIR}/imgui_hooked/imgui.cpp.new "${SF_IMGUI_CORE}")
configure_file(${CMAKE_BINARY_DIR}/imgui_hooked/imgui.cpp.new ${CMAKE_BINARY_DIR}/imgui_hooked/imgui.cpp COPYONLY)

add_library(imgui STATIC
  ${CMAKE_BINARY_DIR}/imgui_hooked/imgui.cpp
  ${CMAKE_BINARY_DIR}/imgui_hooked/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${CMAKE_BINARY_DIR}/imgui_hooked/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
# Item hooks used by the scripted demo recorder (src/app/Demo.cpp); inert unless enabled at runtime.
target_compile_definitions(imgui PUBLIC IMGUI_ENABLE_TEST_ENGINE)
# Characters past U+FFFF (CJK Extension B and up, e.g. 𠀋 in a Part's name) as themselves, not U+FFFD.
target_compile_definitions(imgui PUBLIC IMGUI_USE_WCHAR32)
target_link_libraries(imgui PUBLIC SDL3::SDL3 ${CMAKE_DL_LIBS})
if(SCULPTFORGE_GLES)
  target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_ES3) # (on a desktop: its GLES headers and libGLESv2)
  if(SF_IOS)
    target_link_libraries(imgui PUBLIC "-framework OpenGLES")
  elseif(NOT ANDROID)
    find_library(SF_GLESV2 GLESv2 REQUIRED)
    target_link_libraries(imgui PUBLIC ${SF_GLESV2})
  endif()
endif()
