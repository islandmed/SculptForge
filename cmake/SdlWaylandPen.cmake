# SDL's Wayland pen code (3.4.18, still so in 3.4.22) makes a tablet frame's pressure 0 when the frame carries a hover
# distance above 0. A Wacom Intuos Pro may go on reporting a distance while its tip touches: every frame of the stroke
# then had pressure 0, and the stroke never started (#280, about half of all strokes). SDL's main has the fix (commit
# d424cb93d): pressure and distance no longer overwrite each other; the tip says which of them counts. This is that fix
# for the SDL we fetch, and it also leaves out a distance in the later frames of a touch, not only in the first.
# An SDL that has the fix is left alone; one whose code differs in another way stops the configure here.
# sf_patch_sdl_wayland_pen(<SDL_waylandevents.c>)
function(sf_patch_sdl_wayland_pen file)
  file(READ "${file}" src)
  if(src MATCHES "SculptForge: the tip decides" OR
     src MATCHES "tool_state == WAYLAND_TABLET_TOOL_STATE_DOWN\\) {[ \r\n]+return")
    return()
  endif()
  set(down "    sdltool->frame.tool_state = WAYLAND_TABLET_TOOL_STATE_DOWN;\n")
  set(up "    sdltool->frame.tool_state = WAYLAND_TABLET_TOOL_STATE_UP;\n")
  set(pressure "    if (pressure) {
        sdltool->frame.axes[SDL_PEN_AXIS_DISTANCE] = 0.0f;
        sdltool->frame.axes_set |= (1u << SDL_PEN_AXIS_DISTANCE);
    }
")
  set(distance "    if (distance) {
        sdltool->frame.axes[SDL_PEN_AXIS_PRESSURE] = 0.0f;
        sdltool->frame.axes_set |= (1u << SDL_PEN_AXIS_PRESSURE);
    }
")
  set(set_pressure "    sdltool->frame.axes[SDL_PEN_AXIS_PRESSURE] = ((float) pressure) / 65535.0f;\n")
  set(set_distance "    sdltool->frame.axes[SDL_PEN_AXIS_DISTANCE] = ((float) distance) / 65535.0f;\n")
  foreach(part down up pressure distance set_pressure set_distance)
    string(FIND "${src}" "${${part}}" first)
    string(FIND "${src}" "${${part}}" last REVERSE)
    if(first LESS 0 OR NOT first EQUAL last)
      message(FATAL_ERROR "SDL_waylandevents.c changed (${part}): update the pen pressure fix in cmake/SdlWaylandPen.cmake")
    endif()
  endforeach()
  string(REPLACE "${pressure}" "" src "${src}")
  string(REPLACE "${distance}" "" src "${src}")
  string(REPLACE "${down}" "${down}    // SculptForge: the tip decides, distance and pressure don't overwrite each other (cmake/SdlWaylandPen.cmake)
    sdltool->frame.axes[SDL_PEN_AXIS_DISTANCE] = 0.0f;
    sdltool->frame.axes_set |= (1u << SDL_PEN_AXIS_DISTANCE);
" src "${src}")
  string(REPLACE "${up}" "${up}    sdltool->frame.axes[SDL_PEN_AXIS_PRESSURE] = 0.0f;
    sdltool->frame.axes_set |= (1u << SDL_PEN_AXIS_PRESSURE);
" src "${src}")
  string(REPLACE "${set_pressure}" "    if (sdltool->frame.tool_state == WAYLAND_TABLET_TOOL_STATE_UP) {
        return;
    }
${set_pressure}" src "${src}")
  string(REPLACE "${set_distance}" "    if (sdltool->frame.tool_state == WAYLAND_TABLET_TOOL_STATE_DOWN ||
        (sdltool->frame.tool_state == WAYLAND_TABLET_TOOL_STATE_NONE && sdltool->instance_id &&
         (SDL_GetPenStatus(sdltool->instance_id, NULL, 0) & SDL_PEN_INPUT_DOWN))) {
        return; // (touching since an earlier frame)
    }
${set_distance}" src "${src}")
  file(WRITE "${file}" "${src}")
endfunction()
