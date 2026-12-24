# The macOS pen click patch (cmake/SdlCocoaPen.cmake, #275): a mouse event with a tablet subtype and no pen known for its
# device is let through as the mouse's; the patch is applied once; an SDL whose function differs is refused.
# cmake -DSF_SRC=<source tree> -DSF_WORK=<scratch folder> -P sdl_cocoa_pen.cmake
include(${SF_SRC}/cmake/SdlCocoaPen.cmake)
file(REMOVE_RECURSE "${SF_WORK}")
file(MAKE_DIRECTORY "${SF_WORK}")
set(f "${SF_WORK}/SDL_cocoapen.m")
file(COPY_FILE "${SF_SRC}/tests/data/sdl_cocoapen_excerpt.m" "${f}")
sf_patch_sdl_cocoa_pen("${f}")
file(READ "${f}" once)
string(FIND "${once}" "!Cocoa_FindPenByDeviceID([event deviceID], [event pointingDeviceID])" guard)
string(FIND "${once}" "if (type == NSEventTypeTabletPoint) {
        Cocoa_HandlePenPointEvent" point)
if(guard LESS 0)
  message(FATAL_ERROR "no click guard in the patched function:\n${once}")
endif()
if(guard GREATER point) # (the guard must come before the pen code takes the event)
  message(FATAL_ERROR "the click guard comes after the pen handling")
endif()
# a real tablet event (not a mouse event tagged as one) still goes to the pen code
if(NOT once MATCHES "\\[event type\\] != NSEventTypeTabletPoint && \\[event type\\] != NSEventTypeTabletProximity")
  message(FATAL_ERROR "the guard must leave NSEventTypeTabletPoint / Proximity events to the pen code")
endif()
sf_patch_sdl_cocoa_pen("${f}")
file(READ "${f}" twice)
if(NOT once STREQUAL twice)
  message(FATAL_ERROR "patching twice changed the file again")
endif()
# an SDL that changed the function is refused, not guessed at
file(WRITE "${SF_WORK}/other.m" "static Cocoa_PenHandle *Cocoa_FindPenByDeviceID(NSUInteger a, NSUInteger b) { return 0; }\nbool Cocoa_HandlePenEvent(void) { return false; }\n")
execute_process(COMMAND ${CMAKE_COMMAND} -DSF_SRC=${SF_SRC} -DFILE=${SF_WORK}/other.m -P ${SF_SRC}/tests/sdl_cocoa_pen_refuse.cmake RESULT_VARIABLE rc OUTPUT_QUIET ERROR_QUIET)
if(rc EQUAL 0)
  message(FATAL_ERROR "a changed SDL function was patched")
endif()
