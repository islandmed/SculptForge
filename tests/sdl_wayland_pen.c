// SDL's Wayland pen handlers before and after cmake/SdlWaylandPen.cmake (#280), run on what a compositor sends for a
// Wacom Intuos Pro whose tip touches while it still reports a hover distance. The handlers are SDL's own text
// (tests/data/sdl_waylandpen_excerpt.c); what is around them (the types, the frame that sends only changes) is a stand-in.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint32_t Uint32;
struct zwp_tablet_tool_v2;
enum { SDL_PEN_AXIS_PRESSURE, SDL_PEN_AXIS_XTILT, SDL_PEN_AXIS_YTILT, SDL_PEN_AXIS_DISTANCE, SDL_PEN_AXIS_COUNT };
#define SDL_PEN_INPUT_DOWN 1u
typedef struct {
    Uint32 instance_id;
    struct {
        float axes[SDL_PEN_AXIS_COUNT];
        Uint32 axes_set;
        enum { WAYLAND_TABLET_TOOL_STATE_NONE, WAYLAND_TABLET_TOOL_STATE_DOWN, WAYLAND_TABLET_TOOL_STATE_UP } tool_state;
    } frame;
} SDL_WaylandPenTool;

static bool touching;                 // SDL's own state of the pen
static float axes[SDL_PEN_AXIS_COUNT]; // ... and its last axes
static int pressures;                 // pressure events the app gets while the tip touches
static Uint32 SDL_GetPenStatus(Uint32 id, float *out, int n) {
    (void)id, (void)out, (void)n;
    return touching ? SDL_PEN_INPUT_DOWN : 0;
}

#define tablet_tool_handle_down old_down
#define tablet_tool_handle_up old_up
#define tablet_tool_handle_pressure old_pressure
#define tablet_tool_handle_distance old_distance
#include "sdl_waylandpen_excerpt.c"
#undef tablet_tool_handle_down
#undef tablet_tool_handle_up
#undef tablet_tool_handle_pressure
#undef tablet_tool_handle_distance
#include "sdl_waylandpen_patched.c"

static void frame(SDL_WaylandPenTool *t) { // tablet_tool_handle_frame: the touch, then the axes that changed
    if (t->frame.tool_state) touching = t->frame.tool_state == WAYLAND_TABLET_TOOL_STATE_DOWN;
    for (int i = 0; i < SDL_PEN_AXIS_COUNT; i++)
        if ((t->frame.axes_set & (1u << i)) && axes[i] != t->frame.axes[i]) {
            axes[i] = t->frame.axes[i];
            if (i == SDL_PEN_AXIS_PRESSURE && touching) pressures++;
        }
    memset(&t->frame, 0, sizeof t->frame);
}

static int failed;
#define CHECK(x) ((x) ? (void)0 : (void)(printf("FAILED line %d: %s\n", __LINE__, #x), failed = 1))

int main(void) {
    for (int patched = 0; patched < 2; patched++) {
        void (*down)(void *, struct zwp_tablet_tool_v2 *, uint32_t) = patched ? tablet_tool_handle_down : old_down;
        void (*up)(void *, struct zwp_tablet_tool_v2 *) = patched ? tablet_tool_handle_up : old_up;
        void (*pressure)(void *, struct zwp_tablet_tool_v2 *, uint32_t) = patched ? tablet_tool_handle_pressure : old_pressure;
        void (*distance)(void *, struct zwp_tablet_tool_v2 *, uint32_t) = patched ? tablet_tool_handle_distance : old_distance;
        SDL_WaylandPenTool t;
        memset(&t, 0, sizeof t);
        memset(axes, 0, sizeof axes);
        t.instance_id = 1;
        touching = false;
        pressures = 0;
        distance(&t, NULL, 9000), frame(&t); // hovering
        CHECK(axes[SDL_PEN_AXIS_DISTANCE] > 0.0f && axes[SDL_PEN_AXIS_PRESSURE] == 0.0f);
        down(&t, NULL, 1), pressure(&t, NULL, 20000), distance(&t, NULL, 900), frame(&t);
        for (uint32_t i = 1; i <= 5; i++) pressure(&t, NULL, 20000 + 1000 * i), distance(&t, NULL, 900 + i), frame(&t);
        if (!patched) {
            CHECK(pressures == 0 && axes[SDL_PEN_AXIS_PRESSURE] == 0.0f); // the fault: the app never hears a pressure
            continue;
        }
        CHECK(pressures == 6);
        CHECK(axes[SDL_PEN_AXIS_PRESSURE] > 0.38f && axes[SDL_PEN_AXIS_PRESSURE] < 0.39f);
        CHECK(axes[SDL_PEN_AXIS_DISTANCE] == 0.0f);
        distance(&t, NULL, 950), frame(&t); // a frame with a distance alone: the pressure stays
        CHECK(axes[SDL_PEN_AXIS_PRESSURE] > 0.38f && axes[SDL_PEN_AXIS_DISTANCE] == 0.0f);
        up(&t, NULL), pressure(&t, NULL, 300), distance(&t, NULL, 800), frame(&t); // lifted: no pressure left over
        CHECK(!touching && axes[SDL_PEN_AXIS_PRESSURE] == 0.0f && axes[SDL_PEN_AXIS_DISTANCE] > 0.0f);
        distance(&t, NULL, 5000), frame(&t);
        CHECK(axes[SDL_PEN_AXIS_PRESSURE] == 0.0f && axes[SDL_PEN_AXIS_DISTANCE] > 0.07f);
        pressure(&t, NULL, 12000), distance(&t, NULL, 0), down(&t, NULL, 2), frame(&t); // the touch said last in its frame
        CHECK(touching && axes[SDL_PEN_AXIS_PRESSURE] > 0.18f && axes[SDL_PEN_AXIS_DISTANCE] == 0.0f);
    }
    if (!failed) printf("ok\n");
    return failed;
}
