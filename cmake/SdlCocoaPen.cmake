# SDL's macOS pen code takes every mouse event a tablet driver tags as a tablet event (Wacom's driver tags the mouse's
# too, and the tablet's mouse tool) as a pen event, and drops it when no pen was registered for that device: pens
# register on a proximity-in event, which a pen already in range, or a tablet plugged in before the app opened, never
# sends. The window ignored every click (the keyboard worked) until the pen came into range again or the tablet was
# replugged (#275). The patch lets such a mouse event through as the mouse's. Applied to the fetched SDL (3.2.30 and
# 3.4.18 have the same function); an SDL whose code differs stops the configure here.
# sf_patch_sdl_cocoa_pen(<SDL_cocoapen.m>)
function(sf_patch_sdl_cocoa_pen file)
  file(READ "${file}" src)
  if(src MATCHES "SculptForge: a mouse event")
    return()
  endif()
  set(anchor "    if (type == NSEventTypeTabletPoint) {
        Cocoa_HandlePenPointEvent(_data, event);")
  string(FIND "${src}" "${anchor}" at)
  if(at LESS 0 OR NOT src MATCHES "static Cocoa_PenHandle \\*Cocoa_FindPenByDeviceID\\(")
    message(FATAL_ERROR "SDL_cocoapen.m changed: update the pen click guard in cmake/SdlCocoaPen.cmake")
  endif()
  string(REPLACE "${anchor}" "    // SculptForge: a mouse event a tablet driver tagged, with no pen known for that device, is the mouse's (#275)
    if ([event type] != NSEventTypeTabletPoint && [event type] != NSEventTypeTabletProximity &&
        type == NSEventTypeTabletPoint && !Cocoa_FindPenByDeviceID([event deviceID], [event pointingDeviceID])) {
        return false;
    }

${anchor}" src "${src}")
  file(WRITE "${file}" "${src}")
endfunction()
