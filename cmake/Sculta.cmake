# Sculta Parts (core/ExactPart.h): Sculta's modelling engine, one WebAssembly file from the project's npm package, pinned by
# SHA-256 in cmake/Fetch.cmake (SF_PIN_sculta) and built into the app. Only the desktop builds that have the sandbox
# (cmake/Wasmtime.cmake) get it: never the iPad and Android builds. An update changes the pin here AND the file's own
# hash in core/ExactPart.cpp. Nothing of the package is run at build time.
# Offline packagers (Flatpak, AUR) pass FETCHCONTENT_SOURCE_DIR_SCULTA, or Exact Parts is left out.
option(SCULPTFORGE_EXACT_PARTS "Exact Parts (Sculta, in the wasmtime sandbox)" ON)
set(SF_SCULTA_WASM "")
if(SCULPTFORGE_EXACT_PARTS AND TARGET sf_wasmtime AND NOT IOS AND NOT ANDROID)
  if(FETCHCONTENT_FULLY_DISCONNECTED AND NOT FETCHCONTENT_SOURCE_DIR_SCULTA)
    message(STATUS "Exact Parts: off (offline build without FETCHCONTENT_SOURCE_DIR_SCULTA)")
  else()
    sf_fetch_declare(sculta DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(sculta) # an archive without a CMakeLists.txt: extracted only
    set(SF_SCULTA_WASM ${sculta_SOURCE_DIR}/wasm/sculta.wasm)
    message(STATUS "Exact Parts: Sculta ${SF_SCULTA_VERSION}")
  endif()
endif()
