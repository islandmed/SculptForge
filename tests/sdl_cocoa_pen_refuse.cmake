# (helper of sdl_cocoa_pen.cmake: the patch on a file it must refuse, in its own cmake run since FATAL_ERROR ends it)
include(${SF_SRC}/cmake/SdlCocoaPen.cmake)
sf_patch_sdl_cocoa_pen("${FILE}")
