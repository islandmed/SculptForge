cmake_minimum_required(VERSION 3.24)
project(SculptForge VERSION 0.16.28 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJCXX) # src/app/MacAppMenu.mm (here: enabled later, CMake leaves its rule variables unset)
endif()
# "beta.1" while this is a beta of that version (title bar and About: "0.11.0 Beta 1"), "" for a stable release.
# scripts/release.sh sets it; release.yml checks the tag against both (v0.11.0-beta.1).
set(SCULPTFORGE_PRERELEASE "")
# A beta keeps its own settings, autosaves and log beside the stable app's (core/DataDir.h).
if(SCULPTFORGE_PRERELEASE)
  add_compile_definitions(SF_BETA_DATA=1) # (a number: the Windows resource files get it too, and a value with a space would break them)
endif()
include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SCULPTFORGE_BUILD_APP "Build the SculptForge desktop application" ON)
option(SCULPTFORGE_BUILD_PYTHON "Build the Python module (import sculptforge)" OFF)
option(SCULPTFORGE_APP_PYTHON "Python scripting in the app (the sculptforge_pyhost library, loaded on first use)" ${SCULPTFORGE_BUILD_PYTHON})
# An unpacked CPython (python-build-standalone's install_only layout) to build the app's Python against and ship
# beside it (lib/sculptforge/python, the Windows bin\python, the macOS bundle's Frameworks/python). Empty: the
# Python CMake finds, not shipped (source builds, distribution packages that depend on their own python).
set(SCULPTFORGE_PYTHON_RUNTIME "" CACHE PATH "CPython to build the app's Python against and install with it")
set(SCULPTFORGE_PACKAGE_SUFFIX "" CACHE STRING "Extra tag in package file names, e.g. vfx2026")
option(SCULPTFORGE_BUILD_TESTS "Build unit tests" ON)
option(SCULPTFORGE_USE_SYSTEM_SDL "Use an installed SDL3 if one is found" ON)
option(SCULPTFORGE_UPDATE_CHECK "The app checks the website for a newer version once a day (OFF for package managers)" ON)
# The membership asks and their links to pay outside the app (the membership page, its checkouts, the shop; app/Support.h
# kExternalPaymentLinks). ON for the desktop builds and our own APK. OFF for a store build that must use the store's billing
# (Play, App Store: proposals/store-membership.md): no membership ask shows and those links are refused; the rest stays.
option(SCULPTFORGE_EXTERNAL_PAYMENT_LINKS "Membership asks and links to pay on the website (OFF for app-store builds)" ON)
# The macOS one-click update (core/SelfUpdate.h installMacApp). OFF: the banner's Download link on a Mac, as before 0.14.1
# (a release cut before a real-Mac tester has run its checklist ships OFF; release manager's call).
option(SCULPTFORGE_MAC_SELF_UPDATE "The update banner's Update button replaces the macOS app bundle itself" ON)
# Android (android/README.md): the app is libmain.so inside an APK, drawing with OpenGL ES 3.2. SCULPTFORGE_GLES=ON on a
# desktop builds that same ES path against the desktop's GLES driver (Mesa), to test it without a device.
# Android: the once-a-day update check (the banner links to the download page; no in-app APK install). ON for the
# sideloaded APKs; a Play or F-Droid build sets it OFF (the store updates it).
option(SCULPTFORGE_ANDROID_UPDATE_CHECK "Android: check the website for a newer version once a day (OFF for store builds)" ON)
# Membership sold through the store's billing (core/StoreMembership.h, app/StoreBilling.h): ON only for the Google Play build
# (scripts/android-build.sh --play), which also adds the Play Billing Library on the Java side (Gradle -PsfPlay). Never in the
# desktop builds, the sideloaded APK or F-Droid. Needs SCULPTFORGE_EXTERNAL_PAYMENT_LINKS OFF (no website membership in it).
option(SCULPTFORGE_STORE_BILLING "Membership through the store's billing (the Google Play build only)" OFF)
# A members-only store build (core/StoreMembership.h: the gate): sculpting needs an active store subscription, its free trial
# included; opening, saving and exporting your own files never do. The owner's decision (12-05: the Play build is members-only).
option(SCULPTFORGE_STORE_GATE "Members-only store build: the store subscription (or its trial) unlocks the app" OFF)
# The app's own 7-day trial and a one-time purchase, no plans (core/StoreMembership.h ownOnce; owner 12-20). The store scripts
# turn it on (scripts/ios-build.sh, android-build.sh --play); OFF, a store build sells the membership and is members only.
option(SCULPTFORGE_STORE_OWN "Store builds: a 7-day app trial and a one-time purchase instead of the plans" OFF)
# Our own diagnosis only, never in a build that goes to a store or to testers' review: Purchase and restore in the App Store's sandbox
# shows one line with what the App Store answered (product names and counts, no ids or account; src/app/IosStoreKit.swift).
option(SCULPTFORGE_STORE_FACTS "iPad store builds: a line with the App Store's raw answer (diagnosis only)" OFF)
# Member sign-in (core/MemberToken.h, app/MemberSignin.h, docs/design/member-signin.md): a member enters the member code from
# their welcome mail and the app keeps a signed token from our sign-in service (services/member-worker). ON for the Android
# builds for members: the members' APK (scripts/android-build.sh --members, where it is the members-only gate on its own)
# and the Play build (next to Play Billing: "existing members sign in"). Never in desktop releases (they stay free); a
# desktop build with it ON has a stand-in service with fixed test tokens (UI tests).
option(SCULPTFORGE_MEMBER_SIGNIN "Member sign-in with the member code (the Android builds for members)" OFF)
if(SCULPTFORGE_MEMBER_SIGNIN AND ANDROID)
  file(READ "${CMAKE_CURRENT_SOURCE_DIR}/src/core/MemberToken.h" _sf_token_h)
  if(_sf_token_h MATCHES "kKeyCurrentHex = \"\";")
    message(WARNING "SCULPTFORGE_MEMBER_SIGNIN: no sign-in public key in src/core/MemberToken.h yet (the owner's key ceremony, "
                    "services/member-worker/README.md): no answer can verify, so nobody gets in through sign-in")
  endif()
endif()
if(SCULPTFORGE_STORE_BILLING AND SCULPTFORGE_EXTERNAL_PAYMENT_LINKS AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS") # (the iPad block below forces them OFF)
  message(FATAL_ERROR "SCULPTFORGE_STORE_BILLING needs SCULPTFORGE_EXTERNAL_PAYMENT_LINKS=OFF (a store build sells only through the store)")
endif()
if(SCULPTFORGE_STORE_OWN AND NOT SCULPTFORGE_STORE_BILLING)
  message(FATAL_ERROR "SCULPTFORGE_STORE_OWN needs SCULPTFORGE_STORE_BILLING (the trial and the purchase are the store's)")
endif()
if(SCULPTFORGE_STORE_GATE)
  # (cto review: never by accident, never without a way to become a member; the gate covers all input by construction,
  # App::storeGateEvent, so every mesh-changing tool is behind it)
  if(NOT SCULPTFORGE_STORE_BILLING)
    message(FATAL_ERROR "SCULPTFORGE_STORE_GATE needs SCULPTFORGE_STORE_BILLING (nothing to sell: everyone would be locked)")
  endif()
  if(ANDROID) # (the Play build verifies purchases against Play's licence key; the iPad's StoreKit verifies on the device itself)
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/android/play-license-key.txt" _sf_play_key)
    string(REGEX REPLACE "(^|\n)#[^\n]*" "" _sf_play_key "${_sf_play_key}")
    string(STRIP "${_sf_play_key}" _sf_play_key)
    if(NOT _sf_play_key MATCHES "^[A-Za-z0-9+/=]+$" OR _sf_play_key STREQUAL "")
      message(FATAL_ERROR "SCULPTFORGE_STORE_GATE needs the Play licence key in android/play-license-key.txt (no purchase could "
                          "verify without it: everyone would be locked)")
    endif()
  endif()
endif()
option(SCULPTFORGE_GLES "Draw with OpenGL ES 3.2 instead of desktop OpenGL 3.3 (ON for Android)" ${ANDROID})
if(ANDROID)
  set(SCULPTFORGE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(SCULPTFORGE_WEBRTC OFF CACHE BOOL "" FORCE) # the live face feed is the phone's job, not the tablet's (M1)
  set(SCULPTFORGE_UPDATE_CHECK ${SCULPTFORGE_ANDROID_UPDATE_CHECK} CACHE BOOL "" FORCE)
endif()
# iPad (docs/ipad.md, scripts/ios-build.sh): -DCMAKE_SYSTEM_NAME=iOS, the Xcode generator for the device archive, Ninja for the
# simulator. OpenGL ES 3.0 (render/GL.h es30Tier), no plugins (no JIT on iPadOS), no live face feed, no update check (the install script renews it;
# no store). SCULPTFORGE_IOS_TESTS: the core test suite for the simulator (xcrun simctl spawn), nothing else.
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  set(SF_IOS TRUE)
  if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET 16.0 CACHE STRING "" FORCE) # (iPadOS 16: the base iPads from the 6th generation, 2018)
  endif()
  set(SF_IOS_DEPLOYMENT_TARGET ${CMAKE_OSX_DEPLOYMENT_TARGET}) # (packaging/ios/Info.plist.in)
  set(SCULPTFORGE_GLES ON CACHE BOOL "" FORCE)
  set(SCULPTFORGE_PLUGINS OFF CACHE BOOL "" FORCE)
  set(SCULPTFORGE_WEBRTC OFF CACHE BOOL "" FORCE)
  set(SCULPTFORGE_UPDATE_CHECK OFF CACHE BOOL "" FORCE)
  set(SCULPTFORGE_BUILD_TESTS OFF CACHE BOOL "" FORCE) # (the desktop suite runs programs, Python and the app's UI scripts)
  option(SCULPTFORGE_IOS_TESTS "iPad: build the core test suite for the simulator" OFF)
  set(SCULPTFORGE_IOS_BUILD "1" CACHE STRING "iPad: the build number (CFBundleVersion, rises with every install)")
  set(SCULPTFORGE_IOS_BUNDLE_ID "app.sculptforge.ipad" CACHE STRING "iPad: the bundle id (scripts/ios-install.sh uses its own for a free personal team)")
  set(SCULPTFORGE_IOS_TEAM "" CACHE STRING "iPad: the developer team id (a TestFlight build, scripts/ios-testflight.sh)")
  set(SCULPTFORGE_IOS_PROFILE "" CACHE STRING "iPad: the App Store provisioning profile's name (a TestFlight build)")
  add_compile_definitions(SF_IOS=1 GLES_SILENCE_DEPRECATION=1)
  # (App Store guideline 3.1.1: no purchase path in the app, app/Support.h)
  set(SCULPTFORGE_EXTERNAL_PAYMENT_LINKS OFF CACHE BOOL "" FORCE)
endif()
if(SCULPTFORGE_BUILD_TESTS OR SCULPTFORGE_IOS_TESTS)
  enable_testing()
endif()
# Position-independent code so the core libraries can also go into the Python module.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(cmake/BuildSpeed.cmake)
include(cmake/Dependencies.cmake)

# A non-literal printf/ImGui format is an error everywhere (as distro package flags make it, e.g. Arch/CachyOS makepkg,
# #162): a translated or user string holding '%' must never be read as a format. Our targets, CI, T0 and packages.
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wformat -Werror=format-security)
endif()

# --- Core library: geometry, sculpting, undo, commands, file IO (no GPU/UI) ---
# A custom studio build (docs/studios.md): the profile is compiled in (core/StudioProfile.h); empty for public builds.
set(SCULPTFORGE_STUDIO_PROFILE "" CACHE FILEPATH "studio.json to bake into a studio build (empty: public build)")
set(SF_STUDIO_JSON "")
if(SCULPTFORGE_STUDIO_PROFILE)
  file(READ ${SCULPTFORGE_STUDIO_PROFILE} SF_STUDIO_JSON)
endif()
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/StudioBuild.cpp CONTENT
  "// Generated by CMake (SCULPTFORGE_STUDIO_PROFILE)\nnamespace sf { const char* builtInStudioProfile() { return R\"sfstudio(${SF_STUDIO_JSON})sfstudio\"; } }\n")
add_library(sculptforge_core STATIC
  src/core/Mesh.cpp
  src/core/LoadedValues.cpp
  src/core/BVH.cpp
  src/core/SurfaceCursor.cpp
  src/core/IndexBits.cpp
  src/core/ThreadPool.cpp
  src/core/UploadOrder.cpp
  src/core/Benchmark.cpp
  src/core/BenchPack.cpp
  src/core/HardwareProfile.cpp
  src/core/DriverEnv.cpp
  src/core/FrameGovernor.cpp
  src/core/PerfTrace.cpp
  src/core/TierConfig.cpp
  src/core/HardwareTier.cpp
  src/core/MemoryGuard.cpp
  src/core/Sculpt.cpp
  src/core/StrokeSynth.cpp
  src/core/ModifierBrush.cpp
  src/core/SculptBatch.cpp
  src/core/ScreenSculpt.cpp
  src/core/ScreenSculptAgain.cpp
  src/core/ScreenSculptAhead.cpp
  src/core/ScreenSculptAheadWorker.cpp
  src/core/ScreenSculptLay.cpp
  src/core/ScreenSculptStamp.cpp
  src/core/ScreenSculptNow.cpp
  src/core/ScreenSculptRay.cpp
  src/core/ScreenSculptRayBoxes.cpp
  src/core/ScreenSculptWait.cpp
  src/core/MirrorPairs.cpp
  src/core/ScreenSculptMirror.cpp
  src/core/ScreenSculptWeights.cpp
  src/core/ScreenSculptCover.cpp
  src/core/Dyntopo.cpp
  src/core/DyntopoCommands.cpp
  src/core/Undo.cpp
  src/core/UndoBatch.cpp
  src/core/Timeline.cpp
  src/core/TurntablePlan.cpp
  src/core/Primitives.cpp
  src/core/Document.cpp
  src/core/Commands.cpp
  src/core/CommandParse.cpp
  src/core/FaceGroups.cpp
  src/core/PolyExtrude.cpp
  src/core/SelectionSets.cpp
  src/core/ScreenSelect.cpp
  src/core/Parts.cpp
  src/core/PartArray.cpp
  src/core/PartGlass.cpp
  src/core/Units.cpp
  src/core/Garment.cpp
  src/core/GarmentMesh.cpp
  src/core/GarmentFiles.cpp
  src/core/GarmentCommands.cpp
  src/core/GarmentDrape.cpp
  src/core/GarmentPrint.cpp
  src/core/GarmentTemplates.cpp
  src/core/ExtractMirror.cpp
  src/core/Solidify.cpp
  src/core/PanelStrips.cpp
  src/core/PrimitiveKit.cpp
  src/core/CutterPresets.cpp
  src/core/PrimitivePack.cpp
  src/core/MeshTransform.cpp
  src/core/FigurePose.cpp
  src/core/Skeleton.cpp
  src/core/Deform.cpp
  src/core/Noise.cpp
  src/core/UvBridge.cpp
  src/core/DisplaceMap.cpp
  src/core/BigHeight.cpp
  src/core/BigImageExr.cpp
  src/core/BigImageTiff.cpp
  src/core/TransformCommands.cpp
  src/core/Decimate.cpp
  src/core/ViewFigure.cpp
  src/core/ViewFigureData.cpp
  src/core/Script.cpp
  src/core/Macro.cpp
  src/core/Pack.cpp
  src/core/Plugin.cpp
  src/core/NetworkPolicy.cpp
  src/core/StudioProfile.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/StudioBuild.cpp
  src/core/Json.cpp
  src/core/BrushRecipe.cpp
  src/core/BrushPacks.cpp
  src/core/BrushSets.cpp
  src/core/BrushSettings.cpp
  src/core/AutoMask.cpp
  src/core/FileReplace.cpp
  src/core/Utf8Path.cpp
  src/core/AlphaOptions.cpp
  src/core/BrushLibrary.cpp
  src/core/ScriptPath.cpp
  src/core/DataDir.cpp
  src/core/SingleInstance.cpp
  src/core/Image.cpp
  src/core/ImageTo3D.cpp
  src/core/Splats.cpp
  src/core/SplatCapture.cpp
  src/core/Sculptable.cpp
  src/core/Voxel.cpp
  src/core/VoxelSparse.cpp
  src/core/QuickRemesh.cpp
  src/core/EnginePresets.cpp
  src/core/Masking.cpp
  src/core/Cut.cpp
  src/core/BooleanBlend.cpp
  src/core/MeshBoolean.cpp
  src/core/PartBlend.cpp
  src/core/PartBoolean.cpp
  src/core/CloseHoles.cpp
  src/core/PolySpan.cpp
  src/core/PolyBevel.cpp
  src/core/PolyInset.cpp
  src/core/MeshCheck.cpp
  src/core/BrushAlpha.cpp
  src/core/AlphaCatalog.cpp
  src/core/AlphaKindsShapes.cpp
  src/core/AlphaKindsOrganic.cpp
  src/core/AlphaKindsNature.cpp
  src/core/AlphaKindsMade.cpp
  src/core/AlphaKindsOrnament.cpp
  src/core/CreatureSkin.cpp
  src/core/Stencil.cpp
  src/core/Reference.cpp
  src/core/Stroke.cpp
  src/core/Precision.cpp
  src/core/PathStroke.cpp
  src/core/CurveBrush.cpp
  src/core/Sha256.cpp
  src/core/ReviewPack.cpp
  src/core/ReviewNotes.cpp
  src/core/Ed25519.cpp
  src/core/MemberKey.cpp
  src/core/MemberToken.cpp
  src/core/StoreMembership.cpp
  src/core/SelfUpdate.cpp
  src/core/MemberBuilds.cpp
  src/core/Keychain.cpp
  src/core/ManagedPolicy.cpp
  src/core/AuditLog.cpp
  src/core/BrushGallery.cpp
  src/core/VertexPaint.cpp
  src/core/PaintLayer.cpp
  src/core/Texture.cpp
  src/core/TextureCommands.cpp
  src/core/EdgeSelect.cpp
  src/core/PolyMode.cpp
  src/core/PolySymmetry.cpp
  src/core/PolyOps.cpp
  src/core/EdgeLoopInsert.cpp
  src/core/PolyEdgeLoop.cpp
  src/core/PolyDissolve.cpp
  src/core/PolyRebuild.cpp
  src/core/PolyMerge.cpp
  src/core/Uv.cpp
  src/core/UvCommands.cpp
  src/core/UvPack.cpp
  src/core/UvTransfer.cpp
  src/core/UvUnwrap.cpp
  src/core/TileImage.cpp
  src/core/Wavelet.cpp
  src/core/EnvironmentMath.cpp
  src/core/LightingPreset.cpp
  src/core/StillRender.cpp
  src/core/MeshMaps.cpp
  src/core/LayerStack.cpp
  src/core/MaterialRecipe.cpp
  src/core/TextureChannels.cpp
  src/core/TextureChannelCommands.cpp
  src/core/LayerStackIO.cpp
  src/core/MapExport.cpp
  src/core/Multires.cpp
  src/core/Ink.cpp
  src/core/Micro.cpp
  src/core/MicroHistory.cpp
  src/core/MicroSculpt.cpp
  src/core/MicroCommands.cpp
  src/core/MicroStore.cpp
  src/core/MicroTiles.cpp
  src/core/FocusDetail.cpp
  src/core/FocusBench.cpp
  src/core/MultiresCommands.cpp
  src/core/AutoUv.cpp
  src/core/TextureTransfer.cpp
  src/core/SurfaceQuery.cpp
  src/core/QRemesh.cpp
  src/core/GeneratedRemesh.cpp
  src/core/AiProvenance.cpp
  src/core/MeshPreview.cpp
  src/core/Backdrop.cpp
  src/core/QRemeshGuides.cpp
  src/core/QRemesh2.cpp
  src/core/QRemesh2Proxy.cpp
  src/core/QRemeshCheck.cpp
  src/core/QRemesh2Field.cpp
  src/core/QRemesh2Param.cpp
  src/core/QuadQuality.cpp
  src/core/ForgeSpheres.cpp src/core/Mannequins.cpp src/core/AgentTools.cpp src/core/DetailPass.cpp
  src/core/Tube.cpp
  src/core/CurveBridge.cpp
  src/core/TubeSource.cpp
  src/core/TubeRing.cpp
  src/core/Scatter.cpp
  src/core/Projection.cpp
  src/core/RetopoCommands.cpp
  third_party/xatlas/xatlas.cpp
  src/core/Bake.cpp
  src/core/BakeImage.cpp
  src/core/BigImage.cpp
  src/core/Tangents.cpp
  third_party/mikktspace/mikktspace.c
  src/core/Vdm.cpp
  src/core/CardSteps.cpp
  src/core/ElasticPath.cpp
  src/core/GrabField.cpp
  src/core/VisibleDepth.cpp
  src/core/Kelvinlet.cpp
  src/core/Cloth.cpp
  src/core/ClothBrush.cpp
  src/core/Drape.cpp
  src/core/KeepMasked.cpp
  src/core/ViewCapture.cpp
  third_party/tinyexr/tinyexr_impl.cpp
  src/core/LitSphere.cpp
  src/core/LitMaterial.cpp
  src/core/LitMaterialPresets.cpp
  src/core/Trash.cpp
  src/core/DiscordPresence.cpp
  src/core/UiTestSeed.cpp
  src/core/ExitWatchdog.cpp
  src/core/Project.cpp
  src/core/Guide.cpp
  src/core/HelpSearch.cpp
  src/core/WhatsNew.cpp
  src/core/UpdateCheck.cpp
  src/core/Featured.cpp
  src/core/Tablet.cpp
  src/core/RadialMenu.cpp
  src/core/StrokePopup.cpp
  src/core/SpaceMouse.cpp
  src/core/HidProbe.cpp
  src/core/Controller.cpp
  src/core/TouchGesture.cpp
  src/io/ObjIO.cpp
  src/io/FbxIO.cpp
  third_party/ufbx/ufbx.c
  src/io/GltfIO.cpp
  src/io/PlyIO.cpp
  src/io/UsdIO.cpp
  src/io/UsdWatch.cpp
  src/io/Zip.cpp
  src/io/BridgeIO.cpp
  src/io/BridgeCommands.cpp
  src/io/BlenderBridge.cpp
  src/io/BlenderMultires.cpp
  src/io/BlenderCommands.cpp
  src/io/FolderBridge.cpp
  src/io/MayaBridge.cpp
  src/io/MayaCommands.cpp
  src/io/StlIO.cpp
  src/io/ArExport.cpp
)
# Facial shapes (core/Face.h): the template head with the 52 ARKit shapes, built from ICT-FaceKit (MIT) by
# tools/face/build_ict_template.py, embedded so the app, the CLI and the tests all have it.
include(cmake/EmbedFile.cmake)
embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedFace.cpp sf::assets
  faceTemplateData ${CMAKE_CURRENT_SOURCE_DIR}/assets/face/ict-arkit.sfface)
target_sources(sculptforge_core PRIVATE src/core/Face.cpp src/core/FaceCommands.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedFace.cpp)
# Starter meshes (core/StarterMeshes.h): base cages in compressed projects, built by tools/starter/build.sh from
# scratch or from the MakeHuman base mesh (CC0; docs/starter-meshes.md).
embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedStarterMeshes.cpp sf::assets
  starterHumanHead ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/human-head.sfproj.z
  starterBust ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/bust.sfproj.z
  starterFullBody ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/full-body.sfproj.z
  starterHumanMale ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/human-male.sfproj.z
  starterHand ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/hand.sfproj.z
  starterFoot ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/foot.sfproj.z
  starterEar ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/ear.sfproj.z
  starterEye ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/eye.sfproj.z
  starterStylisedHead ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/stylised-head.sfproj.z
  starterCreatureHead ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/creature-head.sfproj.z
  starterTorso ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/torso.sfproj.z
  starterRoundedBox ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/rounded-box.sfproj.z
  starterCylinder ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/cylinder.sfproj.z
  starterCapsule ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/capsule.sfproj.z
  starterRing ${CMAKE_CURRENT_SOURCE_DIR}/assets/starter/ring.sfproj.z)
target_sources(sculptforge_core PRIVATE src/core/StarterMeshes.cpp ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedStarterMeshes.cpp)
# Parametric Head (core/GnmHead.h): a reduced copy of Google's GNM Head v4 model (Apache-2.0), baked by
# tools/gnm/bake_gnm_head.py (docs/parametric-head.md).
embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedGnmHead.cpp sf::assets
  gnmHeadData ${CMAKE_CURRENT_SOURCE_DIR}/assets/gnm/gnm-head.bin.z)
target_sources(sculptforge_core PRIVATE src/core/GnmHead.cpp ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedGnmHead.cpp)
# Head from face (core/FaceFit.h): Google GLR v4's 729 face points -> Parametric Head vertices + calibration
# (Apache-2.0 landmark indices), written by tools/gnm/bake_face_landmarks.py.
embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedFaceLandmarks.cpp sf::assets
  faceLandmarkTableData ${CMAKE_CURRENT_SOURCE_DIR}/assets/gnm/face-landmarks.tsv)
target_sources(sculptforge_core PRIVATE src/core/FaceFit.cpp ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedFaceLandmarks.cpp)
# The PBR viewport's bundled environments (core/EnvironmentMath.h): CC0 HDRIs from Poly Haven, 512 x 256
# (THIRD_PARTY_NOTICES.md).
embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedHdri.cpp sf::assets
  hdriPhotoStudio ${CMAKE_CURRENT_SOURCE_DIR}/assets/hdri/brown_photostudio_02.hdr
  hdriSmallStudio ${CMAKE_CURRENT_SOURCE_DIR}/assets/hdri/studio_small_09.hdr
  hdriOutdoorSky ${CMAKE_CURRENT_SOURCE_DIR}/assets/hdri/kloofendal_48d_partly_cloudy_puresky.hdr)
target_sources(sculptforge_core PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedHdri.cpp)
# The built-in Material Recipes (core/MaterialRecipe.h): Fill layer stacks as data files.
embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedRecipes.cpp sf::assets
  recipeWornMetal ${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/worn_metal.sfmaterial
  recipePaintedEdges ${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/painted_edges.sfmaterial
  recipeDirtAndDust ${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/dirt_and_dust.sfmaterial
  recipeRustedIron ${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/rusted_iron.sfmaterial
  recipeWax ${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/wax.sfmaterial
  recipeOilStain ${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/oil_stain.sfmaterial
  recipeClearGlass ${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/clear_glass.sfmaterial
  recipeWater ${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/water.sfmaterial
  recipeDiamond ${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/diamond.sfmaterial
  recipeFrostedGlass ${CMAKE_CURRENT_SOURCE_DIR}/assets/materials/frosted_glass.sfmaterial)
target_sources(sculptforge_core PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedRecipes.cpp)
# The built-in insert sets (core/Parts.h builtinInsertSets): Creature bones (#154), Eyes, Ears and fins, Hard-surface bits,
# original pieces made by tools/creature-bones/build.sh, each a zlib-compressed multi-object OBJ.
embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedInsertSets.cpp sf::assets
  insertSetCreatureBones ${CMAKE_CURRENT_SOURCE_DIR}/assets/insert-sets/creature-bones.obj.z
  insertSetEyes ${CMAKE_CURRENT_SOURCE_DIR}/assets/insert-sets/eyes.obj.z
  insertSetEarsAndFins ${CMAKE_CURRENT_SOURCE_DIR}/assets/insert-sets/ears-and-fins.obj.z
  insertSetHardSurfaceBits ${CMAKE_CURRENT_SOURCE_DIR}/assets/insert-sets/hard-surface-bits.obj.z)
target_sources(sculptforge_core PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedInsertSets.cpp)
# Forge Notes (core/ReviewPack.h): the offline viewer page, its style and its script (CSP-hashed when the page is written).
embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedReviewViewer.cpp sf::assets
  reviewViewerHtml ${CMAKE_CURRENT_SOURCE_DIR}/assets/review/viewer.html
  reviewViewerCss ${CMAKE_CURRENT_SOURCE_DIR}/assets/review/viewer.css
  reviewViewerJs ${CMAKE_CURRENT_SOURCE_DIR}/assets/review/viewer.js)
target_sources(sculptforge_core PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedReviewViewer.cpp)
target_include_directories(sculptforge_core PUBLIC src PRIVATE third_party/stb third_party/ufbx third_party/xatlas third_party/mikktspace third_party/tinyexr)
if(WIN32)
  target_link_libraries(sculptforge_core PRIVATE shell32 advapi32) # core/Trash.cpp: the Recycle Bin; core/DiscordPresence.cpp: the pipe server's user
  target_link_libraries(sculptforge_core PRIVATE dxgi) # core/HardwareTier.cpp: the graphics cards (GPU picker)
endif()
# Third-party C code: compile quietly.
if(MSVC)
  set_source_files_properties(third_party/ufbx/ufbx.c third_party/xatlas/xatlas.cpp third_party/mikktspace/mikktspace.c third_party/tinyexr/tinyexr_impl.cpp PROPERTIES COMPILE_OPTIONS "/w")
else()
  set_source_files_properties(third_party/ufbx/ufbx.c third_party/xatlas/xatlas.cpp third_party/mikktspace/mikktspace.c third_party/tinyexr/tinyexr_impl.cpp PROPERTIES COMPILE_OPTIONS "-w")
endif()
find_package(Threads REQUIRED)
target_link_libraries(sculptforge_core PUBLIC glm::glm Threads::Threads)
if(TARGET sf_wasmtime)
  target_link_libraries(sculptforge_core PRIVATE sf_wasmtime) # core/Plugin.cpp: sandboxed plugins (cmake/Wasmtime.cmake)
endif()
if(UNIX AND NOT APPLE)
  target_link_libraries(sculptforge_core PRIVATE ${CMAKE_DL_LIBS}) # core/Keychain.cpp: libsecret, loaded at run time
endif()
if(APPLE)
  target_link_libraries(sculptforge_core PRIVATE "-framework Security" "-framework CoreFoundation") # core/Keychain.cpp
endif()
# zstd for Focus Detail tiles (core/FocusDetail.h), when the system has it; without it the tiles use our own codec.
# Not on macOS: Homebrew's zstd is single-architecture and breaks the universal (x86_64 + arm64) build.
# Not on Android: pkg-config finds the build machine's zstd, and the NDK has no zstd.h.
# SF_SYSTEM_ZSTD=OFF: the vendored decoder alone, as Windows and macOS build (tests the reader everywhere).
option(SF_SYSTEM_ZSTD "Use the system libzstd for Focus Detail tiles when it is found" ON)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND AND NOT APPLE AND NOT ANDROID AND SF_SYSTEM_ZSTD)
  pkg_check_modules(SF_ZSTD QUIET IMPORTED_TARGET libzstd)
endif()
if(SF_ZSTD_FOUND AND SF_SYSTEM_ZSTD) # (the found result is cached: turning the option off later still takes effect)
  target_link_libraries(sculptforge_core PRIVATE PkgConfig::SF_ZSTD)
  target_compile_definitions(sculptforge_core PRIVATE SF_HAVE_ZSTD)
else()
  # Elsewhere the release's decoder (third_party/zstd/VENDORED.md): zstd tiles written on Linux open everywhere; these
  # builds write their own codec, which every build reads.
  target_sources(sculptforge_core PRIVATE third_party/zstd/lib/zstddeclib.c)
  target_include_directories(sculptforge_core PRIVATE third_party/zstd/lib)
  target_compile_definitions(sculptforge_core PRIVATE SF_HAVE_ZSTD_DECODER)
  set_source_files_properties(third_party/zstd/lib/zstddeclib.c PROPERTIES COMPILE_OPTIONS "$<IF:$<C_COMPILER_ID:MSVC>,/w,-w>"
                              SKIP_PRECOMPILE_HEADERS ON)
endif()
target_compile_definitions(sculptforge_core PUBLIC GLM_FORCE_XYZW_ONLY
                                                   SF_MAC_SELF_UPDATE=$<BOOL:${SCULPTFORGE_MAC_SELF_UPDATE}>) # core/SelfUpdate.h, app and tests alike
target_compile_definitions(sculptforge_core PRIVATE SCULPTFORGE_VERSION="${PROJECT_VERSION}") # written into projects
if(MSVC)
  target_compile_options(sculptforge_core PRIVATE /W4 /utf-8 /permissive-)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang") # clang-cl: the float rules of the GCC/Clang branch below
    # clang-cl's driver ignores the GCC spellings ("unknown argument ignored") and its default is -ffp-contract=on
    # (fused multiply-adds wherever the target has them, e.g. Windows on ARM). /clang: hands them to clang itself
    # (no /fp:precise beside them: it is the default, and clang warns that -ffp-contract=off overrides its model).
    target_compile_options(sculptforge_core PUBLIC /clang:-ffp-contract=off /clang:-fno-fast-math) # (PUBLIC: see the GCC/Clang branch)
  endif()
  target_compile_definitions(sculptforge_core PUBLIC NOMINMAX _USE_MATH_DEFINES)
else()
  # -ffp-contract=off: no fused multiply-adds, so a result doesn't depend on the optimisation level (distro
  # packages build at -O2; face_weights' fast path is tested to match a full evaluation exactly).
  # -fno-fast-math: a packager's -ffast-math / -Ofast (CFLAGS come first, these win) would turn the brushes' NaN
  # guards (std::isfinite, gh#229) into nothing.
  target_compile_options(sculptforge_core PRIVATE -Wall -Wextra -Wno-unused-parameter)
  # PUBLIC: the core's headers hold inline functions (core/SculptKernel.h and others) that the app, the tests and the tools
  # compile too, and the linker keeps ONE copy of each for everybody. A copy compiled without these flags brought fused
  # multiply-adds into the core's own loops on ARM (Apple clang: a Clay dab's carried normals came out one unit in the last
  # place off, depending on which copy the linker kept).
  target_compile_options(sculptforge_core PUBLIC -ffp-contract=off -fno-fast-math)
endif()
sculptforge_pch(sculptforge_core)
set_source_files_properties(third_party/xatlas/xatlas.cpp third_party/tinyexr/tinyexr_impl.cpp ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedRecipes.cpp
                            PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
if(NOT MSVC) # (std::sqrt that need not set errno: else the loop over kCardLanes points is no vector loop. The numbers stay the same; not for clang-cl, which has it so.)
  set_source_files_properties(src/core/ElasticPath.cpp PROPERTIES COMPILE_OPTIONS -fno-math-errno SKIP_PRECOMPILE_HEADERS ON)
endif()

# --- Bring-your-own-AI (brush assistant). HTTPS via WinHTTP or libcurl. ---
add_library(sculptforge_ai STATIC src/ai/Http.cpp src/ai/HttpWorkers.cpp src/ai/AiPolicy.cpp src/ai/Providers.cpp src/ai/Consent.cpp src/ai/Secrets.cpp src/ai/Oidc.cpp src/ai/BrushAssistant.cpp src/ai/Generator3D.cpp
  src/ai/ImageTo3DService.cpp src/ai/Hyper3D.cpp src/ai/GlbFetch.cpp src/ai/ArtCraft.cpp src/ai/SpaceHealth.cpp src/ai/Tripo.cpp src/ai/GradioClient.cpp src/ai/ComfyUI.cpp src/ai/AiCommands.cpp src/ai/BrushGalleryClient.cpp src/link/Socket.cpp
  src/link/UnrealLink.cpp src/ai/Process.cpp src/ai/VideoEncoder.cpp src/ai/TurntableOutput.cpp src/ai/SplatTrainer.cpp src/ai/RenderBridge.cpp src/ai/RenderBlender.cpp src/ai/EeveeLighting.cpp)
# Eevee in the render bridge (ai/RenderBlender.h): the script the app writes into each job folder and runs in the user's own
# Blender, embedded so it is only ever OUR text (never read from a user folder).
embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedBlenderScript.cpp sf::assets
  sfRenderPy ${CMAKE_CURRENT_SOURCE_DIR}/src/ai/blender/sf_render.py)
target_sources(sculptforge_ai PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedBlenderScript.cpp)
target_include_directories(sculptforge_ai PRIVATE third_party/tinyexr) # (the render bridge reads EXR stills)
# Lets a build run from its tree find the bundled ComfyUI workflows (integrations/comfyui/workflows).
if(NOT ANDROID) # (an APK runs nowhere near its source tree; the path in the library would also differ between two build folders)
  target_compile_definitions(sculptforge_ai PRIVATE SF_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
endif()
# The OS's own H.264 encoder for MP4 exports with nothing to install (ai/OsVideoEncoder.h): Media Foundation on Windows,
# AVAssetWriter on macOS / iPadOS; ffmpeg elsewhere and as the fallback. System libraries only, no new dependency.
target_sources(sculptforge_ai PRIVATE src/ai/OsVideoEncoder.cpp src/ai/MfLoad.cpp)
if(WIN32)
  target_sources(sculptforge_ai PRIVATE src/ai/OsVideoEncoderWin.cpp)
  target_link_libraries(sculptforge_ai PRIVATE mfplat mfreadwrite mfuuid ole32)
  # Windows N has no mfplat / mfreadwrite: delay-loaded, or no program starts there (ai/MfLoad.h). PUBLIC: every program that links this.
  if(MSVC)
    target_link_options(sculptforge_ai PUBLIC /DELAYLOAD:mfplat.dll /DELAYLOAD:mfreadwrite.dll)
    target_link_libraries(sculptforge_ai PUBLIC delayimp)
  endif()
elseif(APPLE)
  target_sources(sculptforge_ai PRIVATE src/ai/OsVideoEncoderApple.mm)
  set_source_files_properties(src/ai/OsVideoEncoderApple.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON COMPILE_OPTIONS -fobjc-arc)
  target_link_libraries(sculptforge_ai PRIVATE "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo"
                                               "-framework Foundation")
endif()
find_package(Threads REQUIRED)
target_link_libraries(sculptforge_ai PUBLIC sculptforge_core Threads::Threads)
# OFF: no HTTP transport at all (the Python wheels: no libcurl to bundle, and a library that never reaches the network);
# the AI service commands then say so.
option(SCULPTFORGE_HTTP "HTTPS for AI services and the brush gallery (WinHTTP or libcurl)" ON)
if(NOT SCULPTFORGE_HTTP)
  target_compile_definitions(sculptforge_ai PRIVATE SF_NO_HTTP)
  if(WIN32)
    target_link_libraries(sculptforge_ai PRIVATE ws2_32)
  endif()
elseif(WIN32)
  target_link_libraries(sculptforge_ai PRIVATE winhttp ws2_32)
else()
  find_package(CURL QUIET)
  if(CURL_FOUND)
    target_link_libraries(sculptforge_ai PRIVATE CURL::libcurl)
    target_compile_definitions(sculptforge_ai PRIVATE SF_HAVE_CURL)
  else()
    message(WARNING "libcurl not found: AI features will report that HTTP is unavailable")
  endif()
endif()
if(MSVC)
  target_compile_options(sculptforge_ai PRIVATE /W4 /utf-8 /permissive-)
else()
  target_compile_options(sculptforge_ai PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
sculptforge_pch(sculptforge_ai)

# --- Phone link (src/link/PhoneLink.h, docs/phone-link.md): the capture page server, AR export, live face feed ---
option(SCULPTFORGE_WEBRTC "Live face feed over WebRTC (fetches libdatachannel and Mbed TLS; OFF: capture and AR only)" ON)
include(cmake/EmbedFile.cmake)
embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedPhone.cpp sf::phone_assets
  capturePage ${CMAKE_CURRENT_SOURCE_DIR}/assets/phone/capture.html
  facePage ${CMAKE_CURRENT_SOURCE_DIR}/website/link/index.html)
add_library(sculptforge_phone STATIC ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedPhone.cpp src/link/HttpServer.cpp
  src/link/PhoneLink.cpp src/link/DeckCommands.cpp src/link/FaceFeed.cpp src/link/PhoneRtc.cpp src/link/Qr.cpp third_party/qrcodegen/qrcodegen.cpp)
target_include_directories(sculptforge_phone PRIVATE third_party/qrcodegen)
target_link_libraries(sculptforge_phone PUBLIC sculptforge_ai)
if(SCULPTFORGE_WEBRTC)
  include(cmake/WebRTC.cmake)
  target_link_libraries(sculptforge_phone PRIVATE LibDataChannel::LibDataChannelStatic MbedTLS::MbedTLS)
  target_compile_definitions(sculptforge_phone PRIVATE SF_HAVE_WEBRTC=1)
else()
  target_compile_definitions(sculptforge_phone PRIVATE SF_HAVE_WEBRTC=0)
endif()
if(MSVC)
  target_compile_options(sculptforge_phone PRIVATE /W4 /utf-8 /permissive-)
  set_source_files_properties(third_party/qrcodegen/qrcodegen.cpp PROPERTIES COMPILE_OPTIONS "/w")
else()
  target_compile_options(sculptforge_phone PRIVATE -Wall -Wextra -Wno-unused-parameter)
  set_source_files_properties(third_party/qrcodegen/qrcodegen.cpp PROPERTIES COMPILE_OPTIONS "-w")
endif()
sculptforge_pch(sculptforge_phone)
set_source_files_properties(third_party/qrcodegen/qrcodegen.cpp ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedPhone.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)

# --- Headless command-line tool (pipelines, build farms, AI agents) ---
# The MCP server (src/cli/McpServer.cpp) is a library of its own: the tool and the tests link it, nobody compiles it twice.
add_library(sculptforge_mcp STATIC src/cli/McpServer.cpp src/cli/McpBatch.cpp src/cli/McpTools.cpp src/cli/McpScene.cpp src/cli/McpAttach.cpp src/link/AiLink.cpp src/link/AiLinkSession.cpp src/link/AiFiles.cpp
  src/link/MayaLink.cpp)
target_compile_definitions(sculptforge_mcp PRIVATE SCULPTFORGE_VERSION="${PROJECT_VERSION}")
target_link_libraries(sculptforge_mcp PUBLIC sculptforge_core sculptforge_ai)
if(WIN32)
  target_link_libraries(sculptforge_mcp PRIVATE advapi32) # live mode's pipe ACL (src/link/AiLink.cpp)
endif()
if(NOT SF_IOS) # (no command line on iPadOS)
  add_executable(sculptforge-cli src/cli/main.cpp)
  target_compile_definitions(sculptforge-cli PRIVATE SCULPTFORGE_VERSION="${PROJECT_VERSION}")
  target_link_libraries(sculptforge-cli PRIVATE sculptforge_core sculptforge_ai sculptforge_mcp)
endif()

# App code the tests also run (layout, looks, translations, Library, brush previews, camera, clusters): one static
# library both link, so an edit to one of these files compiles once, not once per program.
if(SCULPTFORGE_BUILD_APP OR SCULPTFORGE_BUILD_TESTS)
  add_library(sculptforge_appshared STATIC src/app/AssetLibrary.cpp src/app/BrushPreview.cpp src/app/OpenUrl.cpp src/app/PickedFile.cpp src/app/UiLayout.cpp src/app/Benches.cpp
    src/app/ShellGeometry.cpp src/app/LookSchemes.cpp src/app/I18n.cpp src/app/I18nSpanish.cpp
    src/app/I18nTraditionalChinese.cpp src/app/I18nSimplifiedChinese.cpp src/app/I18nJapanese.cpp src/app/I18nItalian.cpp src/app/I18nBrazilianPortuguese.cpp src/app/I18nFrench.cpp src/app/I18nGerman.cpp src/app/I18nRussian.cpp src/app/I18nKorean.cpp src/app/StartupSplash.cpp src/app/ConnectAi.cpp src/app/AndroidHttp.cpp src/app/StoreBilling.cpp src/app/MemberSignin.cpp src/render/Camera.cpp src/render/Clusters.cpp src/render/Ghost.cpp)
  target_link_libraries(sculptforge_appshared PUBLIC sculptforge_core)
  target_include_directories(sculptforge_appshared PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lucide) # (Benches.cpp: the tabs' icons)
  if(ANDROID)
    target_link_libraries(sculptforge_appshared PUBLIC SDL3::SDL3) # (AndroidHttp.cpp: the activity's JNI)
  endif()
  # The iPad's StoreKit glue (src/app/IosStoreKit.swift): one Swift file, compiled by swiftc into a static library for the device or
  # the simulator (not CMake's own Swift support: it varies by generator), linked into everything that links StoreBilling.cpp.
  # Only with SCULPTFORGE_STORE_BILLING on iOS (scripts/ios-build.sh --store); no other build has a line of it.
  if(SF_IOS AND (SCULPTFORGE_STORE_BILLING OR SCULPTFORGE_MEMBER_SIGNIN))
    string(TOLOWER "${CMAKE_OSX_SYSROOT}" _sf_sysroot_l)
    if(_sf_sysroot_l MATCHES "simulator")
      set(_sf_sdk_name iphonesimulator)
      set(_sf_swift_triple "arm64-apple-ios${SF_IOS_DEPLOYMENT_TARGET}-simulator")
    else()
      set(_sf_sdk_name iphoneos)
      set(_sf_swift_triple "arm64-apple-ios${SF_IOS_DEPLOYMENT_TARGET}")
    endif()
    execute_process(COMMAND xcrun --sdk ${_sf_sdk_name} --show-sdk-path OUTPUT_VARIABLE _sf_swift_sdk OUTPUT_STRIP_TRAILING_WHITESPACE)
    execute_process(COMMAND xcrun --find swiftc OUTPUT_VARIABLE _sf_swiftc OUTPUT_STRIP_TRAILING_WHITESPACE)
    get_filename_component(_sf_swift_lib "${_sf_swiftc}/../../lib/swift/${_sf_sdk_name}" ABSOLUTE)
    set(_sf_swift_src "")
    if(SCULPTFORGE_STORE_BILLING)
      list(APPEND _sf_swift_src ${CMAKE_CURRENT_SOURCE_DIR}/src/app/IosStoreKit.swift)
    endif()
    if(SCULPTFORGE_MEMBER_SIGNIN)
      list(APPEND _sf_swift_src ${CMAKE_CURRENT_SOURCE_DIR}/src/app/IosMemberSignin.swift)
    endif()
    set(_sf_swift_flags "")
    if(SCULPTFORGE_STORE_OWN)
      set(_sf_swift_flags -DSF_STORE_OWN)
      if(SCULPTFORGE_STORE_FACTS)
        list(APPEND _sf_swift_flags -DSF_STORE_FACTS)
      endif()
    endif()
    set(_sf_swift_lib_a ${CMAKE_CURRENT_BINARY_DIR}/libsf_storekit.a)
    add_custom_command(OUTPUT ${_sf_swift_lib_a}
      COMMAND xcrun --sdk ${_sf_sdk_name} swiftc -swift-version 5 -parse-as-library -O -target ${_sf_swift_triple}
              -sdk ${_sf_swift_sdk} ${_sf_swift_flags} -wmo -module-name sf_ios_membership -c ${_sf_swift_src} -o ${CMAKE_CURRENT_BINARY_DIR}/IosStoreKit.o
      COMMAND xcrun libtool -static -o ${_sf_swift_lib_a} ${CMAKE_CURRENT_BINARY_DIR}/IosStoreKit.o
      DEPENDS ${_sf_swift_src} VERBATIM COMMENT "Compiling the iPad membership glue (StoreKit 2, member sign-in)")
    add_custom_target(sf_storekit_swift DEPENDS ${_sf_swift_lib_a})
    add_library(sf_storekit INTERFACE)
    add_dependencies(sf_storekit sf_storekit_swift)
    target_link_libraries(sf_storekit INTERFACE ${_sf_swift_lib_a} "-framework StoreKit" "-framework Foundation" "-framework UIKit" "-framework Security" "-framework CryptoKit"
                          "-L${_sf_swift_sdk}/usr/lib/swift" "-L${_sf_swift_lib}" "-Wl,-rpath,/usr/lib/swift")
    target_link_libraries(sculptforge_appshared PUBLIC sf_storekit)
  endif()
  # The UI tests' store verbs (the trial's clock, a crash left behind) exist only beside the desktop stand-in store: never in
  # a build that is shipped (tests/store_build/check_store_release.py).
  set(_sf_store_standin 0)
  if(SCULPTFORGE_STORE_BILLING AND NOT ANDROID AND NOT SF_IOS)
    set(_sf_store_standin 1)
  endif()
  set_property(SOURCE src/app/UiTest.cpp APPEND PROPERTY COMPILE_DEFINITIONS SF_STORE_STANDIN=${_sf_store_standin})
  # The store's billing and the cut-over: on this one file only (app/StoreBilling.h), so the Play and F-Droid builds of one
  # native folder differ by one object.
  set_source_files_properties(src/app/StoreBilling.cpp PROPERTIES COMPILE_DEFINITIONS
    "SF_STORE_BILLING=$<BOOL:${SCULPTFORGE_STORE_BILLING}>;SF_STORE_GATE=$<BOOL:${SCULPTFORGE_STORE_GATE}>;SF_STORE_OWN=$<BOOL:${SCULPTFORGE_STORE_OWN}>;SF_STORE_FACTS=$<BOOL:${SCULPTFORGE_STORE_FACTS}>")
  set_source_files_properties(src/app/MemberSignin.cpp PROPERTIES COMPILE_DEFINITIONS
    "SF_MEMBER_SIGNIN=$<BOOL:${SCULPTFORGE_MEMBER_SIGNIN}>;SF_STORE_BILLING=$<BOOL:${SCULPTFORGE_STORE_BILLING}>")
  if(MSVC)
    target_compile_options(sculptforge_appshared PRIVATE /W4 /utf-8 /permissive-)
  else()
    target_compile_options(sculptforge_appshared PRIVATE -Wall -Wextra -Wno-unused-parameter)
  endif()
  sculptforge_pch(sculptforge_appshared)
endif()
# The action registry (key chords, shortcut overrides; needs SDL's key names): the app and its tests.
if(SCULPTFORGE_BUILD_APP)
  add_library(sculptforge_actions STATIC src/app/Actions.cpp src/app/BlenderKeymap.cpp)
  target_link_libraries(sculptforge_actions PUBLIC sculptforge_core SDL3::SDL3)
  if(MSVC)
    target_compile_options(sculptforge_actions PRIVATE /W4 /utf-8 /permissive-)
  else()
    target_compile_options(sculptforge_actions PRIVATE -Wall -Wextra -Wno-unused-parameter)
  endif()
endif()

# --- Desktop application ---
if(SCULPTFORGE_BUILD_APP)
  include(cmake/EmbedFile.cmake)
  embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedFonts.cpp sf::assets
    fontRegular ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-Regular.ttf
    fontSemiBold ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-SemiBold.ttf
    fontLucide ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/lucide.ttf
    fontMono ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/JetBrainsMono-Regular.ttf # the looks (Preferences > Interface > Look)
    fontMonoBold ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/JetBrainsMono-SemiBold.ttf
    fontCjk ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/NotoSansTC-UI.otf # Traditional Chinese (tools/i18n/subset_cjk_font.py)
    fontCjkSc ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/NotoSansSC-UI.otf # Simplified Chinese (the same tool)
    fontCjkJp ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/NotoSansJP-UI.otf # Japanese (the same tool)
    fontCjkKo ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/NotoSansKR-UI.otf # Korean (the same tool)
    appIcon ${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/sculptforge-256.png # the cube app icon: window, title bar (BrandMark.cpp)
    appIconSmall ${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/sculptforge-32.png # its small cut (up to 32 px)
    startPickClassic ${CMAKE_CURRENT_SOURCE_DIR}/assets/start/pick-classic.png # the first start's interface choice: a capture of each (PanelStartPick.cpp; tools/start-pick/capture.sh)
    startPick2027 ${CMAKE_CURRENT_SOURCE_DIR}/assets/start/pick-2027.png
    splashWordmark ${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/splash-wordmark.png # the start-up splash: wordmark and brand bust
    splashBust ${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/splash-bust.png # (StartupSplashWindow.cpp; the bust is website/press/sculptforge-bust-1024.png at 576 px, 256 colours)
    appealHero ${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/appeal-hero-lion.png # the launch appeal's picture (PanelLaunchAppeal.cpp; <= 300 KB, LaunchAppeal.h)
    appealHeroCyclops ${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/appeal-hero-cyclops.png # its other picture, in turn: fxrtst's Cyclops (their consent: this panel only)
    bustMark ${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/bust/bust-256.png # the illustration: About, What's New, support card
    sourceforgeBadge ${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/sourceforge-rising-star-256.png # SourceForge's Rising Star badge, as SourceForge serves it (About; permission in their award notice)
    socialIcons ${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/social/social-icons.png # the community icon strip (Welcome; tools/brand/make_social_icons.py)
    supporters ${CMAKE_CURRENT_SOURCE_DIR}/docs/supporters.txt # Help > About (never empty: it starts with comments)
    foundingMembers ${CMAKE_CURRENT_SOURCE_DIR}/website/founding.json) # Help > About and the membership card
  include(cmake/EmbedGuide.cmake)
  embed_guide(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedGuide.cpp ${CMAKE_CURRENT_SOURCE_DIR}/docs/guide)
  # Help search (app/HelpSearch.h): the plain-word phrases a first-time sculptor types, one file per language.
  embed_files(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedHelpSearch.cpp sf::assets
    helpSynEn ${CMAKE_CURRENT_SOURCE_DIR}/docs/help-search/synonyms.en.tsv
    helpSynEs ${CMAKE_CURRENT_SOURCE_DIR}/docs/help-search/synonyms.es.tsv
    helpSynZhTW ${CMAKE_CURRENT_SOURCE_DIR}/docs/help-search/synonyms.zh-TW.tsv
    helpSynZhCN ${CMAKE_CURRENT_SOURCE_DIR}/docs/help-search/synonyms.zh-CN.tsv
    helpSynJa ${CMAKE_CURRENT_SOURCE_DIR}/docs/help-search/synonyms.ja.tsv
    helpSynIt ${CMAKE_CURRENT_SOURCE_DIR}/docs/help-search/synonyms.it.tsv
    helpSynPtBR ${CMAKE_CURRENT_SOURCE_DIR}/docs/help-search/synonyms.pt-BR.tsv
    helpSynFr ${CMAKE_CURRENT_SOURCE_DIR}/docs/help-search/synonyms.fr.tsv
    helpSynDe ${CMAKE_CURRENT_SOURCE_DIR}/docs/help-search/synonyms.de.tsv
    helpSynRu ${CMAKE_CURRENT_SOURCE_DIR}/docs/help-search/synonyms.ru.tsv
    helpSynKo ${CMAKE_CURRENT_SOURCE_DIR}/docs/help-search/synonyms.ko.tsv)
  if(ANDROID)
    add_library(sculptforge SHARED) # SDL's Java activity loads libmain.so and calls SDL_main
    set_target_properties(sculptforge PROPERTIES OUTPUT_NAME main)
  else()
    add_executable(sculptforge)
  endif()
  target_sources(sculptforge PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedFonts.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedGuide.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedHelpSearch.cpp
    src/app/main.cpp
    src/app/Bench.cpp
    src/app/Calibration.cpp
    src/app/StartupSplashWindow.cpp
    src/app/StartupTimes.cpp
    src/app/OptimisticBench.cpp
    src/app/PanelPerformanceProfile.cpp
    src/app/PanelHardwareTier.cpp
    src/app/CrashLog.cpp
    src/app/App.cpp
    src/app/AppLifecycle.cpp
    src/app/Precision.cpp
    src/app/AsyncStroke.cpp
    src/app/Demo.cpp
    src/app/UiTest.cpp
    src/app/UiTestModes.cpp
    src/app/UiTestSynth.cpp
    src/app/UiTestRender.cpp
    src/app/NativeDialog.cpp
    src/app/UiServe.cpp
    src/app/Ui.cpp
    src/app/ItemNotes.cpp
    src/app/ValueReset.cpp
    src/app/UserGlyphs.cpp
    src/app/Shell.cpp
    src/app/Ui2027.cpp
    src/app/Ui2027Bar.cpp
    src/app/Ui2027Phone.cpp
    src/app/PanelWindows.cpp
    src/app/PanelMyPanel.cpp
    src/app/Palettes.cpp
    src/app/PanelBenches.cpp
    src/app/Theme.cpp
    src/app/CommandPalette.cpp
    src/app/HelpSearch.cpp
    src/app/CommandBar.cpp
    src/app/Console.cpp
    src/app/Python.cpp
    src/python/CoreCalls.cpp
    src/app/PanelPython.cpp
    src/app/Config.cpp
    src/app/LibraryBrowser.cpp
    src/app/Thumbnails.cpp
    src/app/Pickers.cpp
    src/app/UserGuide.cpp
    src/app/BrandMark.cpp
    src/app/PanelMasking.cpp
    src/app/PanelCut.cpp
    src/app/PanelView.cpp
    src/app/PanelLighting.cpp
    src/app/SplitView.cpp
    src/app/PanelSilhouette.cpp
    src/app/PanelFaceGroups.cpp
    src/app/PanelFaceGroupBrush.cpp
    src/app/PanelSelectionSets.cpp
    src/app/PanelMorph.cpp
    src/app/Selection.cpp
    src/app/PanelBrushes.cpp
    src/app/BrushSettingsUi.cpp
    src/app/ModifierBrush.cpp
    src/app/PanelVdm.cpp
    src/app/PanelKelvinlet.cpp
    src/app/PanelAutoMask.cpp
    src/app/PanelCloth.cpp
    src/app/PanelDrape.cpp
    src/app/PanelFace.cpp
    src/app/PanelBrushLibrary.cpp
    src/app/PanelBrushGallery.cpp
    src/app/PanelVertexPaint.cpp
    src/app/LineGradient.cpp
    src/app/StencilOverlay.cpp
    src/app/ReferenceImages.cpp
    src/app/PanelPacks.cpp
    src/app/PanelForgeNotes.cpp
    src/app/PanelPlugins.cpp
    src/app/PanelBrushSets.cpp
    src/app/MemoryConfirm.cpp
    src/app/PanelPaintLayers.cpp
    src/app/PanelTexture.cpp
    src/app/PanelGarments.cpp
    src/app/PanelGarmentDrape.cpp
    src/app/PanelUvEditor.cpp
    src/app/PanelPbr.cpp
    src/app/PanelFill.cpp
    src/app/PanelGeometry.cpp
    src/app/PanelEdges.cpp
    src/app/PanelPolygon.cpp
    src/app/Gizmo.cpp
    src/app/CornerGizmo.cpp
    src/app/ScreencastKeys.cpp
    src/app/PanelBake.cpp
    src/app/FocusDetailApp.cpp
    src/app/PanelRetopo.cpp
    src/app/PanelGenerate3D.cpp
    src/app/PanelForgeSpheres.cpp
    src/app/PanelMannequins.cpp
    src/app/PanelParamHead.cpp
    src/app/PanelTube.cpp
    src/app/InsertPreview.cpp
    src/app/PanelInsert.cpp
    src/app/PanelSkeleton.cpp
    src/app/PanelScatter.cpp
    src/app/PanelSplatTrain.cpp
    src/app/PanelRenderBridge.cpp
    src/app/PanelStillRender.cpp
    src/app/PanelTurntable.cpp
    src/app/PanelSculptable.cpp
    src/app/PanelPerformance.cpp
    src/app/PerfSettings.cpp
    src/app/PanelBridge.cpp
    src/app/PanelBlender.cpp
    src/app/PanelUsdWatch.cpp
    src/app/PanelMaya.cpp
    src/app/PanelMax.cpp
    src/app/PanelArtCraft.cpp
    src/app/PanelPhone.cpp
    src/app/PanelDeck.cpp
    src/app/PanelProject.cpp
    src/app/PanelRecovery.cpp
    src/app/PanelUpdate.cpp
    src/app/PanelImportFit.cpp
    src/app/PanelParts.cpp
    src/app/PrimitiveIcons.cpp
    src/app/BooleanPreview.cpp
    src/app/PanelSupport.cpp
    src/app/QuickTour.cpp
    src/app/PanelAi.cpp
    src/app/PanelAiConsent.cpp
    src/app/PanelAiLink.cpp
    src/app/PanelConnectAi.cpp
    src/app/PanelSupportCard.cpp
    src/app/PanelFirstLoad.cpp
    src/app/PanelStartBar.cpp
    src/app/PanelStartPick.cpp
    src/app/PanelPhoneSheet.cpp
    src/app/PanelStoreMembership.cpp
    src/app/PanelMemberSignin.cpp
    src/app/PanelLaunchAppeal.cpp
  src/app/PanelFeatured.cpp
    src/app/PanelIntegrations.cpp
    src/app/WhatsNewPopup.cpp
    src/app/PanelDeform.cpp
    src/app/PanelNoise.cpp
    src/app/PanelDisplace.cpp
    src/app/PanelExtract.cpp
    src/app/PanelMeshCheck.cpp
    src/app/PanelTimeline.cpp
    src/app/ProofMode.cpp
    src/app/BenchVideo.cpp
    src/app/BenchTake.cpp
    src/app/Tablet.cpp
    src/app/PopupLog.cpp
    src/app/OsModifiers.cpp
    src/app/Wintab.cpp
    src/app/SpaceMouse.cpp
    src/app/HidProbe.cpp
    src/app/Controller.cpp
    src/app/Touch.cpp
    src/app/SoftKeyboard.cpp
    src/app/Input.cpp
    src/app/FlyNav.cpp
    src/app/RadialMenu.cpp
    src/app/StrokePopup.cpp
    src/app/ScreenFirst.cpp
    src/app/ScreenFirstHeld.cpp
    src/app/ScreenFirstStamp.cpp
    src/app/ScreenFirstParts.cpp
    src/render/GL.cpp
    src/render/ScreenStroke.cpp
    src/render/PictureSurface.cpp
    src/render/PictureShade.cpp
    src/render/CardKept.cpp
    src/render/CardShader.cpp
    src/render/GrabWeights.cpp
    src/render/Occlusion.cpp
    src/render/GlassBackdrop.cpp
    src/render/Renderer.cpp
    src/render/RendererStill.cpp
    src/render/RendererPicture.cpp
    src/render/ProgramMaking.cpp
    src/render/RendererAhead.cpp
    src/render/StillImage.cpp
    src/render/UvView.cpp
    src/render/MicroFocus.cpp
    src/render/MicroTilePages.cpp
    src/render/MicroRenderer.cpp
  )
  target_link_libraries(sculptforge PRIVATE sculptforge_core sculptforge_ai sculptforge_phone sculptforge_appshared
                                            sculptforge_mcp sculptforge_actions imgui SDL3::SDL3)
  target_include_directories(sculptforge PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lucide)
  if(SCULPTFORGE_GLES)
    target_compile_definitions(sculptforge PRIVATE SF_GLES=1)
  endif()
  if(ANDROID)
    target_link_libraries(sculptforge PRIVATE android log GLESv3 EGL)
  endif()
  target_compile_definitions(sculptforge PRIVATE SCULPTFORGE_VERSION="${PROJECT_VERSION}"
                                                 SCULPTFORGE_PRERELEASE="${SCULPTFORGE_PRERELEASE}"
                                                 SF_UPDATE_CHECK=$<BOOL:${SCULPTFORGE_UPDATE_CHECK}>
                                                 SF_EXTERNAL_PAYMENT_LINKS=$<BOOL:${SCULPTFORGE_EXTERNAL_PAYMENT_LINKS}>)
  # The commit a build came from (proof mode's results and HUD, src/app/ProofMode.cpp, BenchTake.cpp) and a developer's
  # build says so beside the version (window title, top bar): "0.11.13 dev 1a2b3c4". Taken at BUILD time: a target that runs
  # every build and rewrites BuildStamp.cpp only when the commit changes (cmake/BuildStamp.cmake), so an incremental build after
  # a commit shows the new one. AUTO = a git checkout built outside CI; release packages build in CI or from a tarball
  # (AUR, brew, Flatpak skip .git) and carry no dev stamp.
  set(SCULPTFORGE_DEV_BUILD AUTO CACHE STRING "Show 'dev <commit>' beside the version: AUTO, ON or OFF")
  if(SCULPTFORGE_DEV_BUILD STREQUAL "ON" OR (SCULPTFORGE_DEV_BUILD STREQUAL "AUTO" AND NOT DEFINED ENV{CI}))
    set(SF_STAMP_DEV ON)
  else()
    set(SF_STAMP_DEV OFF)
  endif()
  set(SF_BUILD_STAMP_CPP ${CMAKE_CURRENT_BINARY_DIR}/BuildStamp.cpp)
  add_custom_target(sf_build_stamp
    COMMAND ${CMAKE_COMMAND} -DSF_SRC=${CMAKE_CURRENT_SOURCE_DIR} -DSF_OUT=${SF_BUILD_STAMP_CPP} -DSF_DEV=${SF_STAMP_DEV}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/BuildStamp.cmake
    BYPRODUCTS ${SF_BUILD_STAMP_CPP} COMMENT "Build stamp" VERBATIM)
  target_sources(sculptforge PRIVATE ${SF_BUILD_STAMP_CPP})
  set_source_files_properties(${SF_BUILD_STAMP_CPP} PROPERTIES GENERATED TRUE SKIP_PRECOMPILE_HEADERS ON)
  add_dependencies(sculptforge sf_build_stamp)
  if(MSVC)
    target_compile_options(sculptforge PRIVATE /W4 /utf-8 /permissive-)
  else()
    target_compile_options(sculptforge PRIVATE -Wall -Wextra -Wno-unused-parameter)
  endif()
  sculptforge_pch(sculptforge <imgui.h>)
  set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedFonts.cpp ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedGuide.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
  if(WIN32)
    set_target_properties(sculptforge PROPERTIES WIN32_EXECUTABLE $<CONFIG:Release,MinSizeRel>)
    set(ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/sculptforge.ico")
    if(CMAKE_HOST_WIN32)
      string(REPLACE "/" "\\\\" ICON_PATH "${ICON_PATH}")
    endif()
    configure_file(packaging/windows/sculptforge.rc ${CMAKE_CURRENT_BINARY_DIR}/sculptforge.rc @ONLY)
    target_sources(sculptforge PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/sculptforge.rc)
    configure_file(packaging/windows/sculptforge-cli.rc ${CMAKE_CURRENT_BINARY_DIR}/sculptforge-cli.rc @ONLY)
    target_sources(sculptforge-cli PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/sculptforge-cli.rc)
    # Per-monitor DPI v2 from the first instruction (a window moved between 100 % and 150 % monitors stays sharp
    # and SDL reports each monitor's scale); MSVC merges it into the manifest the linker writes. (SDL 3 also asks
    # for it at start-up; the manifest covers what runs before, and other toolchains rely on that.)
    if(MSVC) # (the same manifest, UTF-8 code page included, for the command-line program: its argv and paths)
      target_sources(sculptforge PRIVATE packaging/windows/sculptforge.manifest)
      target_sources(sculptforge-cli PRIVATE packaging/windows/sculptforge.manifest)
    endif()
  endif()
  if(SF_IOS)
    # The iPad app (packaging/ios): bundle id app.sculptforge.ipad, the cube icon from an asset catalog (Xcode compiles it;
    # the simulator build with Ninja goes without), signed by Xcode for the owner's own iPad (scripts/ios-install.sh).
    set_target_properties(sculptforge PROPERTIES
      MACOSX_BUNDLE TRUE
      OUTPUT_NAME "SculptForge"
      MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/packaging/ios/Info.plist.in
      MACOSX_BUNDLE_GUI_IDENTIFIER "${SCULPTFORGE_IOS_BUNDLE_ID}"
      MACOSX_BUNDLE_EXECUTABLE_NAME "SculptForge"
      MACOSX_BUNDLE_COPYRIGHT "Copyright (C) 2026 The SculptForge contributors. GPL-3.0-or-later."
      MACOSX_BUNDLE_BUNDLE_VERSION "${SCULPTFORGE_IOS_BUILD}"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
      XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${SCULPTFORGE_IOS_BUNDLE_ID}"
      XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "2"
      XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon"
      XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Automatic"
      XCODE_ATTRIBUTE_SKIP_INSTALL "NO" # (the one target in the archive: CMAKE_XCODE_ATTRIBUTE_SKIP_INSTALL=YES for the rest)
      XCODE_ATTRIBUTE_INSTALL_PATH "$(LOCAL_APPS_DIR)")
    if(SCULPTFORGE_IOS_PROFILE) # (scripts/ios-testflight.sh: the App Store profile and its distribution certificate, for this target only)
      set_target_properties(sculptforge PROPERTIES
        XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Manual"
        XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY "Apple Distribution"
        XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${SCULPTFORGE_IOS_TEAM}"
        XCODE_ATTRIBUTE_PROVISIONING_PROFILE_SPECIFIER "${SCULPTFORGE_IOS_PROFILE}")
    endif()
    if(CMAKE_GENERATOR STREQUAL "Xcode")
      target_sources(sculptforge PRIVATE packaging/ios/Assets.xcassets)
      set_source_files_properties(packaging/ios/Assets.xcassets PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    endif()
    target_sources(sculptforge PRIVATE src/app/IosDocumentPicker.mm) # (Open: the system's document picker)
    target_sources(sculptforge PRIVATE src/app/IosKeyboard.mm) # (the on-screen keyboard's top; no Scribble on SDL's text field)
    # Apple's privacy manifest (App Store upload): no tracking, nothing collected, the two API reasons the code has
    target_sources(sculptforge PRIVATE packaging/ios/PrivacyInfo.xcprivacy)
    set_source_files_properties(packaging/ios/PrivacyInfo.xcprivacy PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_source_files_properties(src/app/IosDocumentPicker.mm src/app/IosKeyboard.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON COMPILE_OPTIONS -fobjc-arc)
    target_link_libraries(sculptforge PRIVATE "-framework OpenGLES" "-framework UIKit" "-framework QuartzCore"
                                              "-framework UniformTypeIdentifiers")
  elseif(APPLE)
    # SculptForge > Preferences... in the app menu (#111): SDL's item, given its action (src/app/MacAppMenu.h).
    target_sources(sculptforge PRIVATE src/app/MacAppMenu.mm)
    set_source_files_properties(src/app/MacAppMenu.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    target_link_libraries(sculptforge PRIVATE "-framework Cocoa" "-framework IOKit" "-framework CoreFoundation") # IOKit: --hid-probe
    # App icon: assets/branding/sculptforge.icns (tools/brand/make_icons.py: the SF mark on Apple's icon grid).
    set(ICNS ${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/sculptforge.icns)
    target_sources(sculptforge PRIVATE ${ICNS})
    set_source_files_properties(${ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(sculptforge PROPERTIES
      MACOSX_BUNDLE TRUE
      OUTPUT_NAME "SculptForge"
      MACOSX_BUNDLE_BUNDLE_NAME "SculptForge"
      MACOSX_BUNDLE_GUI_IDENTIFIER "org.sculptforge.SculptForge"
      MACOSX_BUNDLE_ICON_FILE "sculptforge.icns"
      MACOSX_BUNDLE_COPYRIGHT "Copyright (C) 2026 The SculptForge contributors. GPL-3.0-or-later."
      MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
    install(TARGETS sculptforge BUNDLE DESTINATION .)
    # The command-line tool travels inside the app bundle.
    install(TARGETS sculptforge-cli RUNTIME DESTINATION SculptForge.app/Contents/MacOS)
  else()
    install(TARGETS sculptforge RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  endif()
endif()

# --- Install layout and packages ---
if(NOT APPLE)
  install(TARGETS sculptforge-cli RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
# The iPad's core suite (SCULPTFORGE_IOS_TESTS): the same tests, run in the simulator by tools/ci/ios-sim-run.sh (ctest's emulator).
if(SCULPTFORGE_IOS_TESTS)
  file(GLOB SCULPTFORGE_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_*.cpp)
  add_executable(sculptforge_tests ${SCULPTFORGE_TEST_SOURCES})
  target_include_directories(sculptforge_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/third_party/tinyexr)
  target_compile_definitions(sculptforge_tests PRIVATE SF_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data" SF_TEST_ACTIONS
                                                       SF_EXTERNAL_PAYMENT_LINKS=$<BOOL:${SCULPTFORGE_EXTERNAL_PAYMENT_LINKS}>)
  target_link_libraries(sculptforge_tests PRIVATE sculptforge_core sculptforge_ai sculptforge_phone sculptforge_mcp sculptforge_appshared
                                                  sculptforge_actions)
  set_target_properties(sculptforge_tests PROPERTIES CROSSCOMPILING_EMULATOR ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/ios-sim-run.sh)
  foreach(k RANGE 7)
    set(shard_tmp ${CMAKE_CURRENT_BINARY_DIR}/test-tmp/shard${k})
    file(MAKE_DIRECTORY ${shard_tmp})
    add_test(NAME sculptforge_tests_${k}of8 COMMAND sculptforge_tests --shard ${k}/8)
    set_tests_properties(sculptforge_tests_${k}of8 PROPERTIES ENVIRONMENT "TMPDIR=${shard_tmp}")
  endforeach()
endif()
if(UNIX AND NOT APPLE)
  install(FILES packaging/linux/org.sculptforge.SculptForge.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES packaging/linux/org.sculptforge.SculptForge.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
  foreach(size 16 24 32 48 64 128 256 512) # (tools/brand/make_icons.py; up to 32 px the SF mark's small cut)
    install(FILES assets/branding/sculptforge-${size}.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
            RENAME org.sculptforge.SculptForge.png)
  endforeach()
endif()
if(APPLE)
  set(SF_DOC_DIR .)
elseif(WIN32)
  set(SF_DOC_DIR doc)
else()
  set(SF_DOC_DIR ${CMAKE_INSTALL_DOCDIR})
endif()
# Windows: the Visual C++ runtime (msvcp140, vcruntime140, vcruntime140_1) goes next to the exe, so the portable zip
# and the installer start on a PC without the Visual C++ Redistributable (#109: nothing happened at all).
if(MSVC)
  set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ${CMAKE_INSTALL_BINDIR})
  set(CMAKE_INSTALL_UCRT_LIBRARIES OFF) # the Universal CRT is part of Windows 10 and 11
  include(InstallRequiredSystemLibraries)
endif()
install(FILES LICENSE LICENSE-EXCEPTION.md THIRD_PARTY_NOTICES.md README.md CHANGELOG.md DESTINATION ${SF_DOC_DIR})
if(SF_WASMTIME_LIB) # the notices of the Rust crates inside it (tools/licenses/rust_notices.py)
  install(FILES third_party/wasmtime/CRATE_NOTICES.md DESTINATION ${SF_DOC_DIR})
endif()
install(FILES docs/ai-services.md docs/unreal.md docs/generators.md docs/comfyui.md DESTINATION ${SF_DOC_DIR}/docs)
# A studio build: the profile's folder (packs, preferences, logo) where core/StudioProfile.h looks for it.
if(SCULPTFORGE_STUDIO_PROFILE)
  get_filename_component(SF_STUDIO_DIR ${SCULPTFORGE_STUDIO_PROFILE} DIRECTORY)
  if(APPLE)
    install(DIRECTORY ${SF_STUDIO_DIR}/ DESTINATION SculptForge.app/Contents/Resources/studio)
  else()
    install(DIRECTORY ${SF_STUDIO_DIR}/ DESTINATION ${CMAKE_INSTALL_DATADIR}/sculptforge/studio)
  endif()
endif()
# Bundled ComfyUI workflows, where the Generate 3D window looks for them (see src/ai/ComfyUI.cpp).
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/integrations/comfyui/workflows)
  if(APPLE)
    set(SF_COMFY_DIR SculptForge.app/Contents/Resources/comfyui)
  else()
    set(SF_COMFY_DIR ${CMAKE_INSTALL_DATADIR}/sculptforge/comfyui)
  endif()
  install(DIRECTORY integrations/comfyui/workflows DESTINATION ${SF_COMFY_DIR})
endif()

set(CPACK_PACKAGE_NAME "sculptforge")
set(CPACK_PACKAGE_VENDOR "The SculptForge contributors")
set(CPACK_PACKAGE_CONTACT "https://github.com/islandmed/SculptForge/issues")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Free and open-source digital sculpting with game-engine pipelines")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://sculptforge.app/")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_RESOURCE_FILE_LICENSE ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE)
set(CPACK_PACKAGE_INSTALL_DIRECTORY "SculptForge")
set(CPACK_PACKAGE_EXECUTABLES "sculptforge" "SculptForge")
string(TOLOWER "${CMAKE_SYSTEM_NAME}" SF_OS)
set(SF_ARCH ${CMAKE_SYSTEM_PROCESSOR})
if(SF_ARCH MATCHES "^(AMD64|amd64|x86_64)$")
  set(SF_ARCH x86_64)
elseif(SF_ARCH MATCHES "^(arm64|ARM64|aarch64)$")
  set(SF_ARCH arm64)
endif()
if(APPLE AND CMAKE_OSX_ARCHITECTURES MATCHES ";")
  set(SF_ARCH universal)
endif()
set(CPACK_PACKAGE_FILE_NAME "SculptForge-${PROJECT_VERSION}-${SF_OS}-${SF_ARCH}")
if(SCULPTFORGE_PACKAGE_SUFFIX)
  string(APPEND CPACK_PACKAGE_FILE_NAME "-${SCULPTFORGE_PACKAGE_SUFFIX}")
endif()
set(CPACK_STRIP_FILES ON)
# Debian / Ubuntu
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_SECTION graphics)
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "The SculptForge contributors <https://github.com/islandmed/SculptForge>")
# Fedora / RHEL
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE "GPL-3.0-or-later")
set(CPACK_RPM_PACKAGE_GROUP "Applications/Multimedia")
set(CPACK_RPM_PACKAGE_URL "https://sculptforge.app/")
set(CPACK_RPM_PACKAGE_AUTOREQ ON)
# Python scripting's runtime (lib/sculptforge/python, cmake/PythonRuntime.cmake) ships whole: rpmbuild leaves its
# scripts' shebangs alone and doesn't byte-compile them with the system's Python, and it neither needs nor offers
# system packages (the host's libpython is the bundled one).
set(CPACK_RPM_SPEC_MORE_DEFINE "%global __brp_mangle_shebangs_exclude_from ^/usr/lib/sculptforge/python/
%global _python_bytecompile_extra 0
%global _python_bytecompile_errors_terminate_build 0
%global __requires_exclude_from ^/usr/lib/sculptforge/python/
%global __provides_exclude_from ^/usr/lib/sculptforge/python/
%global __requires_exclude ^libpython3")
# Windows installer
set(CPACK_NSIS_DISPLAY_NAME "SculptForge")
set(CPACK_NSIS_PACKAGE_NAME "SculptForge")
set(CPACK_NSIS_MUI_ICON ${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/sculptforge.ico)
set(CPACK_NSIS_INSTALLED_ICON_NAME "bin\\\\sculptforge.exe")
set(CPACK_NSIS_URL_INFO_ABOUT "https://sculptforge.app/")
set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
# The installer's own version resource: SignPath's artifact configuration requires product name and version on every
# signed file (docs/releasing.md "Windows code signing"; tools/ci/check_pe_metadata.ps1 checks it in CI).
# (NSIS single quotes: CPack writes this value into CPackConfig.cmake without escaping double ones.)
set(CPACK_NSIS_DEFINES "VIProductVersion ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}.0
VIAddVersionKey ProductName 'SculptForge'
VIAddVersionKey ProductVersion '${PROJECT_VERSION}'
VIAddVersionKey FileVersion '${PROJECT_VERSION}'
VIAddVersionKey FileDescription 'SculptForge installer'
VIAddVersionKey CompanyName 'The SculptForge contributors'
VIAddVersionKey LegalCopyright 'Copyright (C) 2026 The SculptForge contributors. GPL-3.0-or-later.'")
set(CPACK_NSIS_CREATE_ICONS_EXTRA "CreateShortCut '$SMPROGRAMS\\\\$STARTMENU_FOLDER\\\\SculptForge.lnk' '$INSTDIR\\\\bin\\\\sculptforge.exe'")
# The "Check for updates once a day" page before the files are copied (packaging/windows/update-check.nsh): its choice goes
# to bin\installer.json, which the app applies once per installer run (core/UpdateCheck.h). CPack puts
# CPACK_NSIS_PAGE_COMPONENTS between the Start Menu page and the install page (the installer has no components).
# (NSIS wants backslashes in !include; CPack stores the value unescaped, so each is doubled, as for CPACK_NSIS_CREATE_ICONS_EXTRA.)
string(REPLACE "/" "\\\\" SF_UPDATE_NSH "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/update-check.nsh")
string(APPEND CPACK_NSIS_DEFINES "\n!include '${SF_UPDATE_NSH}'")
set(CPACK_NSIS_PAGE_COMPONENTS "Page custom SfUpdatePage SfUpdatePageLeave")
set(CPACK_NSIS_EXTRA_INSTALL_COMMANDS "!insertmacro SfWriteInstallerJson")
set(CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS "!insertmacro SfRemoveInstallerJson")
# macOS disk image
set(CPACK_DMG_VOLUME_NAME "SculptForge")
if(APPLE)
  set(CPACK_PRE_BUILD_SCRIPTS ${CMAKE_CURRENT_SOURCE_DIR}/cmake/MacSign.cmake)
endif()
if(WIN32)
  set(CPACK_GENERATOR "NSIS;ZIP")
elseif(APPLE)
  set(CPACK_GENERATOR "DragNDrop")
else()
  set(CPACK_GENERATOR "DEB;RPM;TGZ")
endif()
include(CPack)

# --- Python module, and the app's Python host ---
if(SCULPTFORGE_BUILD_PYTHON OR (SCULPTFORGE_APP_PYTHON AND SCULPTFORGE_BUILD_APP))
  if(SCULPTFORGE_PYTHON_RUNTIME)
    set(Python_ROOT_DIR ${SCULPTFORGE_PYTHON_RUNTIME})
    set(Python_FIND_STRATEGY LOCATION)
  endif()
  set(SF_PYTHON_COMPONENTS Interpreter Development.Module)
  if(SCULPTFORGE_APP_PYTHON AND SCULPTFORGE_BUILD_APP)
    list(APPEND SF_PYTHON_COMPONENTS Development.Embed)
  endif()
  find_package(Python 3.9 REQUIRED COMPONENTS ${SF_PYTHON_COMPONENTS})
  sf_fetch_declare(pybind11 DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(pybind11)
endif()
if(SCULPTFORGE_APP_PYTHON AND SCULPTFORGE_BUILD_APP AND NOT ANDROID)
  # The app loads it the first time a script runs (src/app/Python.cpp): CPython in it, nothing at start-up.
  add_library(sculptforge_pyhost MODULE src/python/AppHost.cpp src/python/Bindings.cpp)
  # No core of its own: every core function it calls is the app's (src/python/CoreCalls.h), so it takes only the core's
  # headers, and the linker refuses a call that bypasses that (no undefined symbols).
  target_link_libraries(sculptforge_pyhost PRIVATE pybind11::embed glm::glm ${CMAKE_DL_LIBS}) # (dladdr/dlopen: libdl on older glibc)
  target_include_directories(sculptforge_pyhost PRIVATE $<TARGET_PROPERTY:sculptforge_core,INTERFACE_INCLUDE_DIRECTORIES>)
  target_compile_definitions(sculptforge_pyhost PRIVATE $<TARGET_PROPERTY:sculptforge_core,INTERFACE_COMPILE_DEFINITIONS>)
  target_compile_options(sculptforge_pyhost PRIVATE $<TARGET_PROPERTY:sculptforge_core,INTERFACE_COMPILE_OPTIONS>) # (the core's float rules)
  target_compile_definitions(sculptforge_pyhost PRIVATE SCULPTFORGE_VERSION="${PROJECT_VERSION}")
  set_target_properties(sculptforge_pyhost PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
  if(APPLE)
    set_target_properties(sculptforge_pyhost PROPERTIES SUFFIX ".dylib" INSTALL_RPATH "@loader_path/../Resources/python/lib")
    set(SF_PYHOST_DIR SculptForge.app/Contents/Frameworks)
  elseif(WIN32)
    set(SF_PYHOST_DIR ${CMAKE_INSTALL_BINDIR})
    configure_file(packaging/windows/sculptforge-pyhost.rc ${CMAKE_CURRENT_BINARY_DIR}/sculptforge-pyhost.rc @ONLY)
    target_sources(sculptforge_pyhost PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/sculptforge-pyhost.rc)
  else()
    set_target_properties(sculptforge_pyhost PROPERTIES INSTALL_RPATH "$ORIGIN/python/lib")
    target_link_options(sculptforge_pyhost PRIVATE -Wl,--no-undefined)
    set(SF_PYHOST_DIR lib/sculptforge)
  endif()
  # In a build folder it sits where the installed app has it: next to the executable, or in the macOS bundle's
  # Frameworks.
  if(APPLE)
    set_target_properties(sculptforge_pyhost PROPERTIES LIBRARY_OUTPUT_DIRECTORY $<TARGET_BUNDLE_CONTENT_DIR:sculptforge>/Frameworks)
  else()
    set_target_properties(sculptforge_pyhost PROPERTIES LIBRARY_OUTPUT_DIRECTORY $<TARGET_FILE_DIR:sculptforge>)
  endif()
  execute_process(COMMAND ${Python_EXECUTABLE} -c "import sys; print(sys.base_prefix)" OUTPUT_VARIABLE SF_PYTHON_BUILD_HOME
                  OUTPUT_STRIP_TRAILING_WHITESPACE)
  file(TO_CMAKE_PATH "${SF_PYTHON_BUILD_HOME}" SF_PYTHON_BUILD_HOME)
  if(SCULPTFORGE_PYTHON_RUNTIME)
    # Packages: only the runtime shipped beside the host, never a path baked in at build time (it would name a folder
    # anyone could create on a user's computer). The build folder gets that same layout, for the tests.
    if(APPLE)
      set(SF_PYRT_STAGE $<TARGET_BUNDLE_CONTENT_DIR:sculptforge>/Resources/python)
    else()
      set(SF_PYRT_STAGE $<TARGET_FILE_DIR:sculptforge>/python)
    endif()
    if(WIN32)
      add_custom_command(TARGET sculptforge_pyhost POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${SCULPTFORGE_PYTHON_RUNTIME}/Lib" "${SF_PYRT_STAGE}/Lib"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${SCULPTFORGE_PYTHON_RUNTIME}/DLLs" "${SF_PYRT_STAGE}/DLLs")
    else()
      add_custom_command(TARGET sculptforge_pyhost POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${SF_PYRT_STAGE}"
        COMMAND ${CMAKE_COMMAND} -E create_symlink "${SCULPTFORGE_PYTHON_RUNTIME}/lib" "${SF_PYRT_STAGE}/lib")
    endif()
  else()
    # Source and distribution builds against an installed Python (no runtime shipped): that Python's own home.
    target_compile_definitions(sculptforge_pyhost PRIVATE SF_PYTHON_BUILD_HOME="${SF_PYTHON_BUILD_HOME}")
  endif()
  if(WIN32) # the Python DLLs the host links, beside it in the build folder (the installer puts them next to the exe)
    file(GLOB SF_PYTHON_DLLS "${SF_PYTHON_BUILD_HOME}/python3*.dll" "${Python_RUNTIME_LIBRARY_DIRS}/python3*.dll")
    foreach(dll ${SF_PYTHON_DLLS})
      add_custom_command(TARGET sculptforge_pyhost POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${dll}"
                         $<TARGET_FILE_DIR:sculptforge_pyhost>)
    endforeach()
  endif()
  add_dependencies(sculptforge sculptforge_pyhost)
  install(TARGETS sculptforge_pyhost LIBRARY DESTINATION ${SF_PYHOST_DIR})
  if(SCULPTFORGE_PYTHON_RUNTIME)
    include(cmake/PythonRuntime.cmake)
    sf_install_python_runtime(${SCULPTFORGE_PYTHON_RUNTIME} ${SF_PYHOST_DIR})
  endif()
endif()
if(SCULPTFORGE_BUILD_PYTHON)
  # The package `sculptforge` (python/sculptforge: __init__.py, type stubs) around the compiled sculptforge._core. In the
  # build folder it is laid out as installed, in python-package/ (not python/: the app's Python home), for the tests.
  # The wheel (pyproject.toml, scikit-build-core) installs only component python.
  pybind11_add_module(sculptforge_python MODULE src/python/module.cpp src/python/Bindings.cpp src/python/CoreCalls.cpp)
  set(SF_PY_PACKAGE_DIR ${CMAKE_CURRENT_BINARY_DIR}/python-package/sculptforge)
  set_target_properties(sculptforge_python PROPERTIES OUTPUT_NAME _core LIBRARY_OUTPUT_DIRECTORY ${SF_PY_PACKAGE_DIR})
  foreach(cfg ${CMAKE_CONFIGURATION_TYPES}) # (multi-config generators: no Release/ subfolder)
    string(TOUPPER ${cfg} CFG)
    set_target_properties(sculptforge_python PROPERTIES LIBRARY_OUTPUT_DIRECTORY_${CFG} ${SF_PY_PACKAGE_DIR})
  endforeach()
  target_link_libraries(sculptforge_python PRIVATE sculptforge_core sculptforge_ai)
  target_compile_definitions(sculptforge_python PRIVATE SCULPTFORGE_VERSION="${PROJECT_VERSION}")
  file(GLOB SF_PY_PACKAGE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/python/sculptforge/*)
  add_custom_command(TARGET sculptforge_python POST_BUILD
                     COMMAND ${CMAKE_COMMAND} -E copy_if_different ${SF_PY_PACKAGE_FILES} ${SF_PY_PACKAGE_DIR})
  if(SKBUILD) # a wheel: the package at the root of site-packages
    set(SCULPTFORGE_PYTHON_INSTALL_DIR "." CACHE STRING "Where to install the Python package")
  else()
    set(SCULPTFORGE_PYTHON_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/python${Python_VERSION_MAJOR}.${Python_VERSION_MINOR}/site-packages"
        CACHE STRING "Where to install the Python package")
  endif()
  install(TARGETS sculptforge_python LIBRARY DESTINATION ${SCULPTFORGE_PYTHON_INSTALL_DIR}/sculptforge COMPONENT python)
  install(FILES ${SF_PY_PACKAGE_FILES} DESTINATION ${SCULPTFORGE_PYTHON_INSTALL_DIR}/sculptforge COMPONENT python)
  if(SCULPTFORGE_BUILD_TESTS)
    add_test(NAME python_api COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH=${CMAKE_CURRENT_BINARY_DIR}/python-package
             ${Python_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_python.py)
    # The package's own suite (the wheels run it too), here also against sculptforge-cli: the same bytes from both.
    execute_process(COMMAND ${Python_EXECUTABLE} -c "import pytest, numpy" RESULT_VARIABLE SF_NO_PYTEST OUTPUT_QUIET ERROR_QUIET)
    if(SF_NO_PYTEST EQUAL 0)
      add_test(NAME python_package COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH=${CMAKE_CURRENT_BINARY_DIR}/python-package
               SF_CLI=$<TARGET_FILE:sculptforge-cli> ${Python_EXECUTABLE} -m pytest -q -p no:cacheprovider
               ${CMAKE_CURRENT_SOURCE_DIR}/tests/python)
    endif()
  endif()
endif()

# --- Blender add-on (addons/blender): `cmake --build build --target blender_addon` writes its zips ---
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_custom_target(blender_addon
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/addons/blender/build_addon.py --check
            --out ${CMAKE_CURRENT_BINARY_DIR}/blender-addon
    COMMENT "Packaging the Blender add-on (its own version: addons/blender/sculptforge_bridge/blender_manifest.toml)")
endif()

# --- Tests ---
if(SCULPTFORGE_BUILD_TESTS)
  # tests/test_main.cpp plus every tests/test_*.cpp (add a file to add tests; see tests/TestHarness.h).
  file(GLOB SCULPTFORGE_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_*.cpp)
  add_executable(sculptforge_tests ${SCULPTFORGE_TEST_SOURCES})
  target_include_directories(sculptforge_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/third_party/tinyexr)
  target_compile_definitions(sculptforge_tests PRIVATE SF_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data"
                                                       SF_EXTERNAL_PAYMENT_LINKS=$<BOOL:${SCULPTFORGE_EXTERNAL_PAYMENT_LINKS}>)
  if(Python3_EXECUTABLE) # the Maya shelf script as a real Live link client (tests/test_maya_live.cpp)
    target_compile_definitions(sculptforge_tests PRIVATE SF_PYTHON_EXE="${Python3_EXECUTABLE}")
  endif()
  target_link_libraries(sculptforge_tests PRIVATE sculptforge_core sculptforge_ai sculptforge_phone sculptforge_mcp sculptforge_appshared)
  if(TARGET sculptforge_pyhost) # the app's Python host, loaded as the app loads it (tests/test_python_host.cpp)
    target_compile_definitions(sculptforge_tests PRIVATE SF_PYHOST_PATH="$<TARGET_FILE:sculptforge_pyhost>"
                                                         SF_PYHOST_BUILD="${PROJECT_VERSION}")
    target_link_libraries(sculptforge_tests PRIVATE SDL3::SDL3)
    add_dependencies(sculptforge_tests sculptforge_pyhost)
    target_sources(sculptforge_tests PRIVATE src/python/CoreCalls.cpp)
  endif()
  sculptforge_pch(sculptforge_tests)
  if(SCULPTFORGE_BUILD_APP) # the action registry (key chords, shortcut overrides) needs SDL's key names
    target_link_libraries(sculptforge_tests PRIVATE sculptforge_actions)
    target_compile_definitions(sculptforge_tests PRIVATE SF_TEST_ACTIONS SF_TEST_IMGUI)
    target_link_libraries(sculptforge_tests PRIVATE imgui) # tests/test_hooks_off.cpp: a headless ImGui context, the item hook off
    target_sources(sculptforge_tests PRIVATE src/app/ItemNotes.cpp src/app/ValueReset.cpp) # (the item notes the patched ImGui calls, no hook needed; Reset to default's defaults)
  endif()
  if(MSVC)
    target_compile_options(sculptforge_tests PRIVATE /utf-8)
  endif()
  # The suite as SCULPTFORGE_TEST_SHARDS processes (sculptforge_tests_0of16 ...; `ctest -j` runs them at once, CI does;
  # more shards than cores balance better), each with its own temporary folder so tests in different shards never
  # share a scratch file.
  set(SCULPTFORGE_TEST_SHARDS 24 CACHE STRING "Number of ctest entries the sculptforge_tests suite is split into")
  math(EXPR last_shard "${SCULPTFORGE_TEST_SHARDS} - 1")
  # macOS: the system video encoder's case has an entry of its own. On a hosted Mac whose virtual graphics driver is gone it crashes, and the
  # rerun of its whole shard hung until the job's limit (12-22, twice).
  set(own_entry)
  if(APPLE)
    set(encoder_case os_video_mp4_without_ffmpeg_where_the_os_has_an_encoder)
    set(own_entry --skip ${encoder_case})
    set(encoder_tmp ${CMAKE_CURRENT_BINARY_DIR}/test-tmp/os-video-encoder)
    file(MAKE_DIRECTORY ${encoder_tmp})
    # The probe runs it, says whether that driver is there, and ends as it ended: a crash is red with or without the driver.
    add_executable(mac_driver_probe tests/tools/mac_driver_probe.cpp)
    target_link_libraries(mac_driver_probe PRIVATE "-framework IOKit" "-framework CoreFoundation")
    add_test(NAME os_video_encoder_mac COMMAND mac_driver_probe AppleM2ScalerParavirtDriver $<TARGET_FILE:sculptforge_tests> ${encoder_case})
    # Its own three ways out. IOPlatformExpertDevice is always there, SfNoSuchDriver never.
    add_test(NAME mac_driver_probe_passes COMMAND /bin/sh -c "'$<TARGET_FILE:mac_driver_probe>' IOPlatformExpertDevice /bin/sh -c 'exit 0'; echo ended $?")
    add_test(NAME mac_driver_probe_fails COMMAND /bin/sh -c "'$<TARGET_FILE:mac_driver_probe>' SfNoSuchDriver /bin/sh -c 'exit 77'; echo ended $?")
    add_test(NAME mac_driver_probe_crashes COMMAND /bin/sh -c "'$<TARGET_FILE:mac_driver_probe>' SfNoSuchDriver /bin/sh -c 'kill -SEGV $$'; echo ended $?")
    set_tests_properties(mac_driver_probe_passes PROPERTIES TIMEOUT 30 PASS_REGULAR_EXPRESSION "result: PASSED, driver yes\nended 0\n")
    set_tests_properties(mac_driver_probe_fails PROPERTIES TIMEOUT 30 PASS_REGULAR_EXPRESSION "result: FAILED, exit code 77, driver no\nended 77\n")
    set_tests_properties(mac_driver_probe_crashes PROPERTIES TIMEOUT 30 PASS_REGULAR_EXPRESSION "result: CRASHED by signal 11 [^\n]*driver no\n(.*\n)?ended 139\n")
    set_tests_properties(os_video_encoder_mac PROPERTIES TIMEOUT 180 FAIL_REGULAR_EXPRESSION "\n0 tests," # (case renamed: red, not empty)
                         ENVIRONMENT "TMPDIR=${encoder_tmp};TMP=${encoder_tmp};TEMP=${encoder_tmp};SF_TEST_AREA=")
  endif()
  # The pen's ray on a Micro level against every fine triangle: minutes in all, so six entries side by side and none in a shard, whose time it would eat
  # (12-29: 125 s of one that then ran past its 600).
  list(APPEND own_entry --skip mesh_ray_on_a_micro_level_meets_what_is_shown --skip mesh_ray_on_a_micro_level_loses_no_triangle)
  foreach(part meets_what_is_shown_standard_wide_waves meets_what_is_shown_standard_fine_waves meets_what_is_shown_clay_wide_waves meets_what_is_shown_clay_fine_waves
               loses_no_triangle_clay loses_no_triangle_pinch)
    string(REGEX REPLACE "_what_is_shown|_no_triangle" "" entry sculptforge_tests_ray_${part})
    add_test(NAME ${entry} COMMAND sculptforge_tests mesh_ray_on_a_micro_level_${part})
    set_tests_properties(${entry} PROPERTIES COST 900 TIMEOUT 600 FAIL_REGULAR_EXPRESSION "\n0 tests," ENVIRONMENT "SF_TEST_AREA=") # (renamed: red, not empty)
  endforeach()
  # A ratio of two times, so an entry of its own with nothing beside it: 8 s alone, 246 s of a Windows share that then ran past its 600, and the ratio red with it (12-31).
  list(APPEND own_entry --skip qremesh2_invariant_pulled_horns_stay_fast)
  add_test(NAME sculptforge_tests_horns_alone COMMAND sculptforge_tests qremesh2_invariant_pulled_horns_stay_fast)
  set_tests_properties(sculptforge_tests_horns_alone PROPERTIES RUN_SERIAL TRUE TIMEOUT 600 FAIL_REGULAR_EXPRESSION "\n0 tests," ENVIRONMENT "SF_TEST_AREA=") # (renamed: red, not empty)
  # The rays against what is laid beside the mesh: the longest case of the fullest Windows share (55 s of 452 on a slow machine, 12-31), so beside it.
  list(APPEND own_entry --skip mesh_ray_from_what_is_laid_beside_the_mesh_is_the_same_to_the_bit)
  add_test(NAME sculptforge_tests_ray_from_what_is_laid COMMAND sculptforge_tests mesh_ray_from_what_is_laid_beside_the_mesh_is_the_same_to_the_bit)
  set_tests_properties(sculptforge_tests_ray_from_what_is_laid PROPERTIES COST 900 TIMEOUT 600 FAIL_REGULAR_EXPRESSION "\n0 tests," ENVIRONMENT "SF_TEST_AREA=") # (renamed: red, not empty)
  # Quad Remesh at low targets on the filled head: 19 s alone on Windows, but 331 and 337 s with three other tests beside it (12-31), so an entry of its own with nothing beside it.
  list(APPEND own_entry --skip quad_remesh_invariant_low_target_clean_shell_filled_head)
  add_test(NAME sculptforge_tests_low_target_filled_head COMMAND sculptforge_tests quad_remesh_invariant_low_target_clean_shell_filled_head)
  set_tests_properties(sculptforge_tests_low_target_filled_head PROPERTIES RUN_SERIAL TRUE TIMEOUT 600 FAIL_REGULAR_EXPRESSION "\n0 tests," ENVIRONMENT "SF_TEST_AREA=") # (renamed: red, not empty)
  foreach(k RANGE ${last_shard})
    set(shard_tmp ${CMAKE_CURRENT_BINARY_DIR}/test-tmp/shard${k})
    file(MAKE_DIRECTORY ${shard_tmp})
    add_test(NAME sculptforge_tests_${k}of${SCULPTFORGE_TEST_SHARDS}
             COMMAND sculptforge_tests --shard ${k}/${SCULPTFORGE_TEST_SHARDS} ${own_entry})
    set_tests_properties(sculptforge_tests_${k}of${SCULPTFORGE_TEST_SHARDS} PROPERTIES COST 1000 # the longest: start first
                         ENVIRONMENT "TMPDIR=${shard_tmp};TMP=${shard_tmp};TEMP=${shard_tmp}")
  endforeach()
  # SF_NETWORK_GUARD=1 (CI's UI tests, below): a request off this machine ends the process with the guard's message.
  # SF_TEST_AREA is cleared: T0 sets it, its area filter hides this ai case ("0 tests"), and the PASS regex never prints.
  add_test(NAME http_network_guard COMMAND sculptforge_tests http_network_guard_ends_the_run)
  set_tests_properties(http_network_guard PROPERTIES ENVIRONMENT "SF_NETWORK_GUARD=1;SF_TEST_AREA=" TIMEOUT 60
                       PASS_REGULAR_EXPRESSION "SF_NETWORK_GUARD: a test run asked for https://sculptforge.app/latest.json")
  # The build stamp follows the commit at build time (cmake/BuildStamp.cmake), and a release build carries no dev stamp.
  # app/Support.h as a store build has it (SCULPTFORGE_EXTERNAL_PAYMENT_LINKS OFF), whatever this build's option:
  # tests/store_build/test_no_payment_links.cpp checks the payment links are refused and the rest stays.
  add_executable(sculptforge_tests_no_payment_links tests/test_main.cpp tests/store_build/test_no_payment_links.cpp)
  target_include_directories(sculptforge_tests_no_payment_links PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_compile_definitions(sculptforge_tests_no_payment_links PRIVATE SF_EXTERNAL_PAYMENT_LINKS=0
                                                                     SF_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
  target_link_libraries(sculptforge_tests_no_payment_links PRIVATE sculptforge_core)
  if(MSVC)
    target_compile_options(sculptforge_tests_no_payment_links PRIVATE /utf-8)
  endif()
  add_test(NAME no_payment_links COMMAND sculptforge_tests_no_payment_links)
  add_test(NAME sdl_cocoa_pen COMMAND ${CMAKE_COMMAND} -DSF_SRC=${CMAKE_CURRENT_SOURCE_DIR}
           -DSF_WORK=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/sdl-cocoa-pen -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/sdl_cocoa_pen.cmake)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # SDL's Wayland pen pressure fix (cmake/SdlWaylandPen.cmake, #280): the patch, and SDL's handlers run before and after it
    add_test(NAME sdl_wayland_pen COMMAND ${CMAKE_COMMAND} -DSF_SRC=${CMAKE_CURRENT_SOURCE_DIR}
             -DSF_WORK=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/sdl-wayland-pen -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/sdl_wayland_pen.cmake)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/SdlWaylandPen.cmake)
    file(READ ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sdl_waylandpen_excerpt.c sf_pen_excerpt)
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/sdl_wayland_pen/sdl_waylandpen_patched.c "${sf_pen_excerpt}")
    sf_patch_sdl_wayland_pen(${CMAKE_CURRENT_BINARY_DIR}/sdl_wayland_pen/sdl_waylandpen_patched.c)
    add_executable(sculptforge_sdl_wayland_pen tests/sdl_wayland_pen.c)
    target_include_directories(sculptforge_sdl_wayland_pen PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests/data ${CMAKE_CURRENT_BINARY_DIR}/sdl_wayland_pen)
    add_test(NAME sdl_wayland_pen_run COMMAND sculptforge_sdl_wayland_pen)
  endif()
  add_test(NAME build_stamp COMMAND ${CMAKE_COMMAND} -DSF_SCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/cmake/BuildStamp.cmake
           -DSF_WORK=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/build-stamp -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/build_stamp_test.cmake)
  if(SCULPTFORGE_BUILD_APP) # the binary reports the version, plus "dev <commit>" only when this is a dev build
    add_test(NAME build_stamp_version COMMAND sculptforge --version)
    set_tests_properties(build_stamp_version PROPERTIES PASS_REGULAR_EXPRESSION "SculptForge ${PROJECT_VERSION}[^\n]*\n")
    if(NOT SF_STAMP_DEV)
      set_tests_properties(build_stamp_version PROPERTIES FAIL_REGULAR_EXPRESSION " dev ")
    endif()
  endif()
  if(SCULPTFORGE_BUILD_APP AND UNIX AND NOT APPLE) # the held picture's colours when its normals turn, for every material, on a graphics context without a window
    add_executable(picture_shade tests/tools/picture_shade.cpp src/render/PictureShade.cpp src/render/GL.cpp)
    target_include_directories(picture_shade PRIVATE src)
    target_link_libraries(picture_shade PRIVATE sculptforge_core SDL3::SDL3)
    add_test(NAME picture_shade COMMAND picture_shade)
    set_tests_properties(picture_shade PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen" SKIP_RETURN_CODE 77) # (77 only where the job says it has no OpenGL)
    # A drag the card draws from a list of steps (core/CardSteps.h): what it shows is what the mesh gets, for every kind.
    add_executable(card_steps tests/tools/card_steps.cpp src/render/Camera.cpp src/render/CardKept.cpp src/render/CardShader.cpp src/render/Clusters.cpp src/render/GrabWeights.cpp src/render/GL.cpp)
    target_include_directories(card_steps PRIVATE src)
    target_link_libraries(card_steps PRIVATE sculptforge_core SDL3::SDL3)
    add_test(NAME card_steps COMMAND card_steps)
    set_tests_properties(card_steps PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen" SKIP_RETURN_CODE 77)
  endif()
  if(SCULPTFORGE_BUILD_APP) # the start-up splash by each of its three ways onto the window (surface, renderer, software), on SDL's dummy driver
    add_test(NAME splash_paths COMMAND sculptforge --splash-selftest)
    set_tests_properties(splash_paths PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
  endif()
  if(MSVC AND SCULPTFORGE_BUILD_APP) # the manifest's UTF-8 code page took effect, in the app and in the command-line program (gh#223)
    add_test(NAME windows_utf8_codepage COMMAND sculptforge --acp-selftest)
    add_test(NAME windows_utf8_codepage_cli COMMAND sculptforge-cli --acp-selftest)
  endif()
  if(TARGET sculptforge_pyhost) # Python scripting's host starts from the build folder (packages run it on their install)
    add_test(NAME python_selftest COMMAND sculptforge --python-selftest)
  endif()
  # T3 (docs/testing-flow.md): the TEST(nightly_*) cases, which no shard runs. Label nightly: tools/test/run.py and CI
  # leave it out; the nightly workflow and tools/test/nightly.sh run `ctest -L nightly`.
  add_test(NAME sculptforge_tests_nightly COMMAND sculptforge_tests --nightly)
  set_tests_properties(sculptforge_tests_nightly PROPERTIES LABELS nightly TIMEOUT 3600
                       ENVIRONMENT "TMPDIR=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TEMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly")
  # The strict speed checks (docs/testing-flow.md "Timing gate"): only on the maintainers' PC, seen by Windows' load counter from WSL, and on
  # a Mac that is no hosted runner. So no hosted runner can run or judge it. scripts/release.sh --stage does, before anything is pushed.
  if(EXISTS "/mnt/c/Windows/System32/typeperf.exe" OR (APPLE AND NOT DEFINED ENV{GITHUB_ACTIONS} AND NOT DEFINED ENV{CI}))
    add_test(NAME timing_gate COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test/timing_gate.py $<TARGET_FILE:sculptforge_tests>)
    set_tests_properties(timing_gate PROPERTIES LABELS "nightly;timing" TIMEOUT 600 RUN_SERIAL TRUE)
  endif()
  # The voxel and remesh real-model nightlies alone: T0 runs them when Voxel/Remesh/MemoryGuard change (tools/test/impacted.py).
  # On Windows in two entries (12-22: a slow hosted runner needed more than the 900 s for all of it): the repeated crease strokes, about
  # 40 % of the time, and everything but those, so a new test is always in one of them.
  # tests/test_harness.cpp checks on every system that these lists put each case in exactly one entry.
  set(voxel_all voxel remesh)
  set(voxel_strokes remesh_repeated_crease_strokes)
  # A wall-clock bar, so an entry of its own that runs with nothing beside it: beside other tests the same case took ten times as long (12-29).
  set(voxel_alone qremesh_small_mesh_at_the_defaults)
  set(voxel_rest ${voxel_all} --skip ${voxel_strokes} --skip ${voxel_alone})
  foreach(list IN ITEMS all strokes rest alone)
    string(JOIN "," joined ${voxel_${list}})
    string(TOUPPER ${list} upper)
    set_property(SOURCE tests/test_harness.cpp APPEND PROPERTY COMPILE_DEFINITIONS "SF_VOXEL_${upper}=\"${joined}\"")
  endforeach()
  set(voxel_entries sculptforge_tests_nightly_voxel sculptforge_tests_nightly_voxel_alone)
  add_test(NAME sculptforge_tests_nightly_voxel_alone COMMAND sculptforge_tests --nightly ${voxel_alone})
  if(WIN32)
    add_test(NAME sculptforge_tests_nightly_voxel COMMAND sculptforge_tests --nightly ${voxel_rest})
    add_test(NAME sculptforge_tests_nightly_voxel_strokes COMMAND sculptforge_tests --nightly ${voxel_strokes})
    list(APPEND voxel_entries sculptforge_tests_nightly_voxel_strokes)
  else()
    add_test(NAME sculptforge_tests_nightly_voxel COMMAND sculptforge_tests --nightly ${voxel_all} --skip ${voxel_alone})
  endif()
  set_tests_properties(${voxel_entries} PROPERTIES LABELS nightly_area TIMEOUT 900
                       ENVIRONMENT "TMPDIR=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TEMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly")
  set_tests_properties(sculptforge_tests_nightly_voxel_alone PROPERTIES RUN_SERIAL TRUE)
  # The Dynamic topology nightlies alone (a painted Part's UVs: its strays only show in the nightly, 0.13.14).
  add_test(NAME sculptforge_tests_nightly_dyntopo COMMAND sculptforge_tests --nightly dyntopo)
  set_tests_properties(sculptforge_tests_nightly_dyntopo PROPERTIES LABELS nightly_area TIMEOUT 1800
                       ENVIRONMENT "TMPDIR=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TEMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly")
  # Dynamic fold / needle / fan scenes (#244) with every guard, then with each guard off on its own: the per-guard table behind the
  # fix (one ctest entry each, so none runs past the PC watchdog's 10 min).
  foreach(guard IN ITEMS "" split needle edge)
    set(name sculptforge_tests_nightly_dyn_fold)
    if(NOT guard STREQUAL "")
      set(name ${name}_no${guard})
    endif()
    add_test(NAME ${name} COMMAND sculptforge_tests --nightly dyn_fold_needle_each)
    set_tests_properties(${name} PROPERTIES LABELS nightly_area TIMEOUT 1200
                         ENVIRONMENT "SF_DYN_GUARDS_OFF=${guard};TMPDIR=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TEMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly")
  endforeach()
  add_test(NAME sculptforge_tests_nightly_dyn_fold_long COMMAND sculptforge_tests --nightly dyn_fold_needle_long)
  set_tests_properties(sculptforge_tests_nightly_dyn_fold_long PROPERTIES LABELS nightly_area TIMEOUT 1800
                       ENVIRONMENT "TMPDIR=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TEMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly")
  # The painted-head Dynamic row over 8 jittered trajectories, on every OS (#244: another compiler's last-bit differences take other
  # trajectories, and one of them knotted a fan whose collapses cost seconds a dab on macOS and Windows CI).
  add_test(NAME sculptforge_tests_nightly_dyn_fold_trajectories COMMAND sculptforge_tests --nightly dyn_fold_needle_head)
  set_tests_properties(sculptforge_tests_nightly_dyn_fold_trajectories PROPERTIES LABELS nightly_area TIMEOUT 1200
                       ENVIRONMENT "TMPDIR=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly;TEMP=${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly")
  # The ray's long rows on a Micro level, one entry each, in a filter run on GitHub only (the file .t0-filter is nowhere else): it shows what each costs there.
  # The night runs them in sculptforge_tests_nightly; in a full T0 they would run a second time.
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.t0-filter")
    # (names in full: t0-ci.sh reads them here before it starts a filter run)
    add_test(NAME sculptforge_tests_nightly_ray_meets COMMAND sculptforge_tests --nightly nightly_mesh_ray_on_a_micro_level_meets)
    add_test(NAME sculptforge_tests_nightly_ray_loses_small COMMAND sculptforge_tests --nightly nightly_mesh_ray_on_a_micro_level_loses_no_triangle_small_brush)
    add_test(NAME sculptforge_tests_nightly_ray_loses_wide_long COMMAND sculptforge_tests --nightly nightly_mesh_ray_on_a_micro_level_loses_no_triangle_wide_brush_long_waves)
    add_test(NAME sculptforge_tests_nightly_ray_loses_wide_short COMMAND sculptforge_tests --nightly nightly_mesh_ray_on_a_micro_level_loses_no_triangle_wide_brush_short_waves)
    add_test(NAME sculptforge_tests_nightly_ray_clay COMMAND sculptforge_tests --nightly nightly_mesh_ray_clay_built_up)
    set_tests_properties(sculptforge_tests_nightly_ray_meets sculptforge_tests_nightly_ray_loses_small sculptforge_tests_nightly_ray_loses_wide_long sculptforge_tests_nightly_ray_loses_wide_short sculptforge_tests_nightly_ray_clay
                         PROPERTIES LABELS nightly_area TIMEOUT 1500 RUN_SERIAL TRUE)
  endif()
  file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/test-tmp/nightly)
  # Opt-in benches: own entry, labels bench + nightly (T0, CI and the shards never run them), hard timeout.
  # SF_FIGURE_POSE_MTRIS=2,20,50 selects the sizes (tests/test_figure_pose.cpp); without it the entry does nothing.
  add_test(NAME figure_pose_bench COMMAND sculptforge_tests --nightly nightly_figure_pose_bench)
  set_tests_properties(figure_pose_bench PROPERTIES LABELS "bench;nightly" TIMEOUT 1800 RUN_SERIAL TRUE)
  # SF_TEXTURE_16K_BENCH=1: 2K to 16K texture painting, PNG save / load and a layer composite (tests/test_texture_16k.cpp).
  add_test(NAME texture_16k_bench COMMAND sculptforge_tests --nightly nightly_texture_16k_bench)
  set_tests_properties(texture_16k_bench PROPERTIES LABELS "bench;nightly" TIMEOUT 1800 RUN_SERIAL TRUE)
  # SF_VIDEO_BENCH=1: the system's H.264 encoder vs ffmpeg on a 30 s 1080p timelapse and a 360 turntable (tests/test_os_video_encoder.cpp).
  add_test(NAME video_encoder_bench COMMAND sculptforge_tests --nightly nightly_video_encoder_bench)
  set_tests_properties(video_encoder_bench PROPERTIES LABELS "bench;nightly" TIMEOUT 1800 RUN_SERIAL TRUE)
  # SF_BOOLEAN_BENCH=1: Part Booleans on 2 x 100k and 2 x 1M triangles (tests/test_mesh_boolean.cpp).
  add_test(NAME boolean_bench COMMAND sculptforge_tests --nightly nightly_boolean_bench)
  set_tests_properties(boolean_bench PROPERTIES LABELS "bench;nightly" TIMEOUT 1800 RUN_SERIAL TRUE)
  # SF_TUBE_SUBTRACT_BENCH=1: Tube Subtract on 100k, 1M and 5M triangle spheres (tests/test_tube.cpp).
  add_test(NAME tube_subtract_bench COMMAND sculptforge_tests --nightly nightly_tube_subtract_bench)
  set_tests_properties(tube_subtract_bench PROPERTIES LABELS "bench;nightly" TIMEOUT 1800 RUN_SERIAL TRUE)
  # SF_TUBE_REPEAT_BENCH=1: a Repeat Part of ~200 copies following a curve point dragged on a 1M-triangle sphere (tests/test_tube.cpp).
  add_test(NAME tube_repeat_bench COMMAND sculptforge_tests --nightly nightly_tube_repeat_drag_bench)
  set_tests_properties(tube_repeat_bench PROPERTIES LABELS "bench;nightly" TIMEOUT 1800 RUN_SERIAL TRUE)
  # SF_DECIMATE_AB=1: decimate() with and without its valence cap (tests/test_decimate_valence.cpp).
  add_test(NAME decimate_valence_ab COMMAND sculptforge_tests --nightly nightly_decimate_valence_cap)
  set_tests_properties(decimate_valence_ab PROPERTIES LABELS "bench;nightly" TIMEOUT 1800 RUN_SERIAL TRUE)
  # A stand-in for Brush, COLMAP and ffmpeg (tests/tools/fake_splat_tools.cpp): splat training is tested without a GPU.
  add_executable(sf_fake_splat_tools tests/tools/fake_splat_tools.cpp)
  target_include_directories(sf_fake_splat_tools PRIVATE third_party/stb)
  target_link_libraries(sf_fake_splat_tools PRIVATE sculptforge_core)
  add_dependencies(sculptforge_tests sf_fake_splat_tools)
  # A stand-in for ffmpeg as the video encoder calls it (tests/tools/fake_ffmpeg.cpp): exits 1, stalls, writes nothing.
  add_executable(sf_fake_ffmpeg tests/tools/fake_ffmpeg.cpp)
  add_dependencies(sculptforge_tests sf_fake_ffmpeg)
  target_compile_definitions(sculptforge_tests PRIVATE SF_FAKE_FFMPEG="$<TARGET_FILE:sf_fake_ffmpeg>")
  # Every file reader under damaged copies of a good file for N seconds (tests/fuzz/fuzz_parsers.cpp); the nightly
  # Sanitizers job runs it built with ASan + UBSan. Built here too, so it keeps compiling; no ctest entry.
  add_executable(sf_fuzz_parsers tests/fuzz/fuzz_parsers.cpp)
  target_link_libraries(sf_fuzz_parsers PRIVATE sculptforge_core sculptforge_appshared sculptforge_ai) # (appshared: the Bench file reader)
  target_include_directories(sf_fuzz_parsers PRIVATE third_party/tinyexr)
  # Remesh timings per path and stage at the UI defaults (tests/tools/remesh_bench.cpp).
  add_executable(sf_remesh_bench tests/tools/remesh_bench.cpp)
  target_link_libraries(sf_remesh_bench PRIVATE sculptforge_core)
  # One Clay Block stroke with dynamic topology on a dense Part: per-dab and stroke-end ms (tests/tools/dyntopo_bench.cpp).
  add_executable(sf_dyntopo_bench tests/tools/dyntopo_bench.cpp)
  target_link_libraries(sf_dyntopo_bench PRIVATE sculptforge_core)
  # Forge Ink on a Micro level (core-200m head in memory): edit ms vs the micro points touched (tests/tools/ink_micro_bench.cpp).
  add_executable(sf_ink_micro_bench tests/tools/ink_micro_bench.cpp)
  target_link_libraries(sf_ink_micro_bench PRIVATE sculptforge_core)
  # Every Micro stroke editable (core/MicroHistory.h): edit ms vs how deep the stroke is (tests/tools/ink_replay_bench.cpp).
  add_executable(sf_ink_replay_bench tests/tools/ink_replay_bench.cpp)
  target_link_libraries(sf_ink_replay_bench PRIVATE sculptforge_core)
  # Detail per stroke (10x scoreboard axis 3): edge width and line FWHM one alpha dab resolves on a Micro level, and its cost (tests/tools/detail_bench.cpp).
  add_executable(sf_detail_bench tests/tools/detail_bench.cpp)
  target_link_libraries(sf_detail_bench PRIVATE sculptforge_core)
  # Adaptive Detail tiles, step 0 (10x scoreboard axis 2): a standalone tile-store prototype's memory, undo ring, page re-resolve and LOD walk on the floor (tests/tools/tiles_probe_bench.cpp).
  add_executable(sf_tiles_probe_bench tests/tools/tiles_probe_bench.cpp)
  target_link_libraries(sf_tiles_probe_bench PRIVATE sculptforge_core)
  # The scene Boolean on a sculpted base with many cutters: preview per change, Make Boolean Mesh, peak RSS (tests/tools/boolean_bench.cpp).
  add_executable(sf_boolean_bench tests/tools/boolean_bench.cpp)
  target_link_libraries(sf_boolean_bench PRIVATE sculptforge_core)
  # Make panel (core/PanelStrips.h): the live preview's per-change cost on a 1M-triangle Part and the step (tests/tools/panel_strips_bench.cpp).
  add_executable(sf_panel_strips_bench tests/tools/panel_strips_bench.cpp)
  target_link_libraries(sf_panel_strips_bench PRIVATE sculptforge_core)
  # One big dab on a dense mesh, part by part (query, plane, offsets, moving, BVH, normals) and by thread count (tests/tools/dab_bench.cpp).
  add_executable(sf_dab_bench tests/tools/dab_bench.cpp)
  target_link_libraries(sf_dab_bench PRIVATE sculptforge_core)
  # (by hand, on a quiet machine: pc.sh . -C Bench -L nightly -R '^dab_bench' -V; 28M triangles, a quarter of the mesh a dab; 1 thread, the floor
  # tier's 4, all. CONFIGURATIONS Bench: no run takes these unless it says -C Bench, whatever labels it picks.)
  foreach(t 1 4 0)
    add_test(NAME dab_bench_t${t} CONFIGURATIONS Bench COMMAND sf_dab_bench --threads ${t} --brush standard,clay,smooth)
    add_test(NAME dab_bench_one_by_one_t${t} CONFIGURATIONS Bench COMMAND sf_dab_bench --threads ${t} --brush standard,clay --one-by-one)
    set_tests_properties(dab_bench_one_by_one_t${t} PROPERTIES LABELS nightly TIMEOUT 1800 RUN_SERIAL TRUE)
    set_tests_properties(dab_bench_t${t} PROPERTIES LABELS nightly TIMEOUT 1800 RUN_SERIAL TRUE)
  endforeach()
  # ... the fused pass against dab by dab on one dab list (difference in % of a dab's depth), at 1 thread and all (same fingerprints wanted).
  foreach(t 1 0)
    add_test(NAME dab_bench_compare_t${t} CONFIGURATIONS Bench COMMAND sf_dab_bench --threads ${t} --compare 32 --dabs 65 --brush standard,clay)
    set_tests_properties(dab_bench_compare_t${t} PROPERTIES LABELS nightly TIMEOUT 3000 RUN_SERIAL TRUE)
  endforeach()
  # ... and the waiting dabs of a whole stroke taken 32 at a time (fused batches): the exact solve behind a stroke, per dab.
  foreach(t 4 0)
    add_test(NAME dab_bench_fused_t${t} CONFIGURATIONS Bench COMMAND sf_dab_bench --threads ${t} --fast --batch 32 --dabs 96 --brush standard,clay)
    set_tests_properties(dab_bench_fused_t${t} PROPERTIES LABELS nightly TIMEOUT 1800 RUN_SERIAL TRUE)
  endforeach()
  # Nightly (and the 3060 sanity row: pc.sh . -L nightly -R '^remesh_bench$' -V): the matrix at the UI defaults.
  add_test(NAME remesh_bench COMMAND sf_remesh_bench --runs 3 --tris 1000,10000,100000,1000000 --bumpy)
  # Dense sculpts at a high Target (the 2M head with and without Symmetry); other cases with SF_REMESH_BENCH_ARGS.
  add_test(NAME remesh_bench_scale COMMAND sf_remesh_bench --env-args --runs 1 --tris 1700000 --shape starter:human-head --target 200000 --paths qr2)
  set_tests_properties(remesh_bench_scale PROPERTIES LABELS nightly TIMEOUT 3600)
  set_tests_properties(remesh_bench PROPERTIES LABELS nightly TIMEOUT 1800)
  # gh#226 (Quad Remesh held at 52%, Cancel ignored): a member's size and target (2.4M triangles, 50000 quads) smooth, with
  # grain along the normals, on the bust with grain, and cancelled after 9 s. Each finished in 15-140 s after the fix;
  # the grainy ones ran past the 600 s limit before it.
  set(qr226 sf_remesh_bench --runs 1 --tris 2378056 --target 50000 --paths qr2)
  add_test(NAME remesh_bench_226 COMMAND ${qr226} --bumpy)
  add_test(NAME remesh_bench_226_grain COMMAND ${qr226} --bumpy --noise 0.002)
  add_test(NAME remesh_bench_226_bust COMMAND ${qr226} --shape starter:bust --noise 0.0005)
  add_test(NAME remesh_bench_226_cancel COMMAND ${qr226} --bumpy --noise 0.002 --cancel-after 9000)
  set_tests_properties(remesh_bench_226 remesh_bench_226_grain remesh_bench_226_bust remesh_bench_226_cancel PROPERTIES LABELS nightly
                       TIMEOUT 600)
  target_compile_definitions(sculptforge_tests PRIVATE SF_FAKE_SPLAT_TOOLS="$<TARGET_FILE:sf_fake_splat_tools>")

  # Tests that launch our programs from Python get a path they can run directly. When cross-compiling
  # (e.g. a Windows build tested under Wine, tools/wintest.sh) that is a script calling the emulator.
  function(sculptforge_runner out target)
    if(CMAKE_CROSSCOMPILING_EMULATOR)
      list(JOIN CMAKE_CROSSCOMPILING_EMULATOR " " emulator)
      file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/run-${target}.sh
           CONTENT "#!/bin/sh\nexec ${emulator} \"$<TARGET_FILE:${target}>\" \"$@\"\n"
           FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
      set(${out} ${CMAKE_CURRENT_BINARY_DIR}/run-${target}.sh PARENT_SCOPE)
    else()
      set(${out} $<TARGET_FILE:${target}> PARENT_SCOPE)
    endif()
  endfunction()

  # The seeded community brush gallery (tools/brush-gallery/repo) must stay valid
  # and its index.json current: every brush is round-tripped through sculptforge-cli.
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    sculptforge_runner(SCULPTFORGE_CLI_RUNNER sculptforge-cli)
    add_test(NAME brush_gallery_index
             COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/brush-gallery/build_index.py
                     ${CMAKE_CURRENT_SOURCE_DIR}/tools/brush-gallery/repo --check --cli ${SCULPTFORGE_CLI_RUNNER})
    # The user guide (docs/guide): every link, anchor and image resolves, only characters the app's font has,
    # and the website pages build.
    # The Blender add-on's exchange code (addons/blender) against sculptforge-cli: a round trip through the
    # bridge is the identity (needs numpy, which Blender bundles).
    execute_process(COMMAND ${Python3_EXECUTABLE} -c "import numpy" RESULT_VARIABLE SCULPTFORGE_NO_NUMPY OUTPUT_QUIET ERROR_QUIET)
    if(SCULPTFORGE_NO_NUMPY EQUAL 0)
      add_test(NAME blender_exchange COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/blender/test_exchange.py
                                           --cli ${SCULPTFORGE_CLI_RUNNER})
    endif()
    # The add-on's zips build and its manifest passes the checks Blender's validator makes.
    add_test(NAME blender_addon_package COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/addons/blender/build_addon.py
                                              --check --out ${CMAKE_CURRENT_BINARY_DIR}/blender-addon)
    # The Maya shelf script (integrations/maya, #42) with a mocked maya.cmds, round-tripped through sculptforge-cli.
    add_test(NAME maya_shelf_script COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/maya/test_sculptforge_maya.py
                                            --cli ${SCULPTFORGE_CLI_RUNNER})
    # The 3ds Max script (integrations/max) with a mocked pymxs, round-tripped through sculptforge-cli.
    add_test(NAME max_script COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/max/test_sculptforge_max.py
                                     --cli ${SCULPTFORGE_CLI_RUNNER})
    # The add-on inside a real Blender, when one is installed (tests/blender/test_in_blender.py).
    find_program(SCULPTFORGE_BLENDER blender)
    if(SCULPTFORGE_BLENDER)
      add_test(NAME blender_addon COMMAND ${SCULPTFORGE_BLENDER} -b --factory-startup -noaudio --python-exit-code 1
                                        --python ${CMAKE_CURRENT_SOURCE_DIR}/tests/blender/test_in_blender.py
                                        -- --cli ${SCULPTFORGE_CLI_RUNNER})
      set_tests_properties(blender_addon PROPERTIES TIMEOUT 300)
    endif()
    # The release smoke test (tests/release_smoke.py, run by release.yml on every package): open, sculpt, save, reopen.
    add_test(NAME release_smoke COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_smoke.py
                                      --cli ${SCULPTFORGE_CLI_RUNNER} --out ${CMAKE_CURRENT_BINARY_DIR}/release-smoke)
    # turntable_video on the CPU (tests/cli_turntable_test.py): a tiny MP4 and GIF read back with ffprobe; skipped without ffmpeg.
    add_test(NAME cli_turntable COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_turntable_test.py ${SCULPTFORGE_CLI_RUNNER})
    set_tests_properties(cli_turntable PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
    # Proof mode results: the validator and website list tool (tools/benchmark/submit.py, docs/benchmark.md).
    # Insider daily drops (tools/drops): the generator is deterministic, the gate rejects blank, seamed, torn and
    # duplicate candidates, and every kind makes a pack that passes the install checks.
    add_test(NAME insider_drops COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/drops/drops.py selftest
                                        --cli ${SCULPTFORGE_CLI_RUNNER})
    set_tests_properties(insider_drops PROPERTIES TIMEOUT 300)
    # Member Requests (tools/member-requests): only approved items, "Requested by" in each, no other apps' names,
    # public a month later, and the month's pack passes the install checks.
    add_test(NAME member_requests COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/member-requests/requests.py
                                          selftest --cli ${SCULPTFORGE_CLI_RUNNER})
    # Release notes from note fragments (tools/release/assemble_notes.py, changes/README.md): the assembler, and
    # every fragment on this branch parses.
    # --cache: the files found clean stay in the build folder by blob id, so a rerun reads only what changed (cold ~6 s on Linux).
    add_test(NAME marks COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_marks.py
             --cache ${CMAKE_BINARY_DIR}/check_marks_cache.json
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}) # docs/legal/trademarks.md
    # No raw string literal in src/ over MSVC's ~16K characters (C2026: only the Windows build would fail).
    # The fonts load only the Lucide icons src/ uses (src/app/IconsUsed.h, generated): a new ICON_LC_* needs the script run.
    add_test(NAME icons_used COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/dev/icons_used.py --check)
    add_test(NAME raw_literal_size COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/dev/check_literals.py)
    # Every shader the renderer compiles is valid GLSL ES 3.20 too (the Android renderer; desktop Mesa accepts what a phone's driver
    # rejects) and desktop GLSL 3.30, and each program's stages link the way Apple's linker wants (every input written by the
    # stage before, same interpolation), for every mesh variant (tests/data/mesh_variants.txt). Skipped (exit 77) where
    # glslangValidator isn't installed; CI installs glslang-tools.
    add_test(NAME gles_shaders COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/dev/check_gles_shaders.py)
    set_tests_properties(gles_shaders PROPERTIES SKIP_RETURN_CODE 77)
    add_test(NAME gles_shaders_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/dev/check_gles_shaders.py --self-test)
    # assets/branding/sculptforge.icns: every slot decodes at its size, 16/32 px as RGB + mask, never PNG (#156).
    add_test(NAME icns COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/brand/icns.py)
    add_test(NAME icns_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/brand/icns.py --self-test)
    add_test(NAME macos_api COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/dev/check_macos_api.py)
    add_test(NAME macos_api_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/dev/check_macos_api.py --self-test)
    # website/brushes.html #packs matches src/core/BrushPacks.cpp: every brush, its preview and the guide links.
    add_test(NAME website_brush_packs COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/brush-packs/sync_website.py --check)
    # Every interface label has a Spanish, a Traditional and a Simplified Chinese translation (or is a name kept in English,
    # tools/i18n/keep_english.txt): a new label without one fails here, not in a release.
    add_test(NAME i18n_coverage COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/i18n/coverage.py --check)
    # A store build never shows the website's membership: every call site is behind kSiteMembershipShown or explained.
    add_test(NAME store_site_membership COMMAND ${Python3_EXECUTABLE}
             ${CMAKE_CURRENT_SOURCE_DIR}/tests/store_build/check_site_membership.py ${CMAKE_CURRENT_SOURCE_DIR})
    # What is shipped has no stand-in switch or store test verb; the trial and unlock are off unless asked; the Play build
    # backs up the trial's preferences alone.
    add_test(NAME store_release_sources COMMAND ${Python3_EXECUTABLE}
             ${CMAKE_CURRENT_SOURCE_DIR}/tests/store_build/check_store_release.py ${CMAKE_CURRENT_SOURCE_DIR})
    # An Android store build is offline (no INTERNET): its Help and Updates have no "Check for updates" to fail.
    add_test(NAME store_offline_controls COMMAND ${Python3_EXECUTABLE} -I
             ${CMAKE_CURRENT_SOURCE_DIR}/tests/store_build/check_offline_controls.py ${CMAKE_CURRENT_SOURCE_DIR})
    # ...and no label reaches ImGui without tr() unless tools/i18n/raw_allow.txt lists it (names that stay English, and
    # the 11-06 backlog, which only shrinks): coverage can't see a label that never goes through tr().
    add_test(NAME i18n_raw_labels COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/i18n/coverage.py --raw-check)
    # The release's SBOM (tools/release/sbom.py, docs/guide/security.md): every fetched archive is a listed component.
    add_test(NAME sbom COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/sbom.py --check)
    # Member betas are paused: no member-facing copy (app strings, guide, README, site) promises them; exceptions in
    # tools/ci/betas_allow.txt, each with a reason.
    add_test(NAME betas_paused COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_betas_paused.py)
    add_test(NAME timing_gate_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/test/timing_gate.py --self-test)
    add_test(NAME betas_paused_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_betas_paused.py --self-test)
    # Every workflow cache save is main-only or listed in tools/ci/cache_save_allow.txt (a tag's cache evicts main's compiler caches).
    add_test(NAME cache_save_guard COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_cache_saves.py)
    add_test(NAME cache_save_guard_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_cache_saves.py --self-test)
    add_test(NAME marks_self_test COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_marks.py --self-test)
    # Our email address stays off everything public (website/, docs/, README*): hello@ is a private support inbox.
    add_test(NAME public_email COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_public_email.py
             ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME public_email_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_public_email.py --self-test)
    # The same marks read off the pixels of every tracked image and video (OCR, cached by file hash), and the deploy's
    # takedown of flagged ones (tools/media_takedown.py). --cached-only reads it as CI does (no OCR there), so a new image
    # without its committed cache entry fails here too, not only in CI (0.11.12 staging).
    add_test(NAME marks_media COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_marks_media.py --cached-only
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    # Without .git (the PC's shipped tree) both report "skipped", not "passed"; t0.sh runs marks locally first.
    set_tests_properties(marks marks_media PROPERTIES SKIP_RETURN_CODE 77)
    add_test(NAME marks_media_self_test COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_marks_media.py --self-test)
    add_test(NAME media_takedown_self_test COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/media_takedown.py --self-test)
    # The public gallery repository matches tools/brush-gallery/repo (the live compare is in release.sh: network).
    add_test(NAME gallery_published_self_test COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/brush-gallery/check_published.py --self-test)
    # Credited @handles are GitHub accounts (the live check is in release.sh's preflight: network).
    # Which diffs may go out as a hotfix without the PC suite (tools/release/hotfix_eligible.py: allowlist, DENY wins).
    add_test(NAME hotfix_eligible_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/hotfix_eligible.py --self-test)
    add_test(NAME credits_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/check_credits.py --self-test)
    # The Claude Desktop bundle and its MCP registry entry (tools/release/build_mcpb.py, mcp_server_json.py): packed
    # from the built CLI and its server run from the unpacked bundle, as packages.yml does on every OS.
    add_test(NAME mcpb_self_test COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/build_mcpb.py --self-test)
    add_test(NAME reply_drafts_self_test COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/reply_drafts.py --self-test)
    add_test(NAME mcp_server_json_self_test COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/mcp_server_json.py --self-test)
    if(NOT CMAKE_CROSSCOMPILING)
      if(WIN32)
        set(SF_MCPB_PLATFORM win32)
      elseif(APPLE)
        set(SF_MCPB_PLATFORM darwin)
      else()
        set(SF_MCPB_PLATFORM linux)
      endif()
      add_test(NAME mcpb_bundle COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/build_mcpb.py
               --cli $<TARGET_FILE:sculptforge-cli> --version auto --platform ${SF_MCPB_PLATFORM}
               --out ${CMAKE_CURRENT_BINARY_DIR}/mcpb-test/SculptForge-test.mcpb)
    endif()
    add_test(NAME release_notes COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/assemble_notes.py --self-test)
    # step winget: the manifests render with the release's version, installer checksum and date (tools/release/winget_manifest.py),
    # and reach main + the winget-pkgs PR (open: replace commit and title; merged: a PR per release) without ever failing the release.
    add_test(NAME release_winget_manifest COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/winget_manifest.py --self-test)
    add_test(NAME release_notes_fragments COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/assemble_notes.py --check)
    # The quick tour stays current: every note that tells users something names the tour slide it changed (or why none), and the
    # slide list matches QuickTour.cpp and docs/guide/quick-tour.md (docs/releasing.md, "The quick tour").
    add_test(NAME tour_check COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/check_tour.py)
    add_test(NAME tour_check_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/check_tour.py --self-test)
    # The members' publishing path stays locked down: release.yml's actions pinned to commit SHAs, INSIDERS_REPO_TOKEN only
    # in GitHub Environments, no pull_request_target (tools/release/check_workflows.py; release.sh check runs it too).
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux") # (the scripts that run release.sh run on the Linux release host only)
      add_test(NAME release_card COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_card_test.sh)
      set_tests_properties(release_card PROPERTIES TIMEOUT 60)
      add_test(NAME release_overlap COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_overlap_test.sh)
      set_tests_properties(release_overlap PROPERTIES TIMEOUT 60)
      # scripts/release.sh --hotfix (docs/releasing.md "Hotfix"): refusals (minor bump, sha not on main, ineligible diff, conflict), the picks, the merge into main.
      add_test(NAME release_hotfix COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_hotfix_test.sh)
      set_tests_properties(release_hotfix PROPERTIES TIMEOUT 120)
      # Input's go for a release is good for one staged commit: used up at the push, asked again by the tag (docs/releasing.md).
      add_test(NAME release_go COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_go_test.sh)
      set_tests_properties(release_go PROPERTIES TIMEOUT 60)
    endif()
    add_test(NAME discord_announce COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/discord_announce_test.py)
    # The members' beta step creates the release in the insiders repository with --target (its checkout has the tag, that repository not).
    # That step only runs on the Linux release host (input 11-21: the release-script self-tests are Linux only; 11-21 the winget one failed on macOS).
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_test(NAME release_insiders_target COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_insiders_target_test.py)
        add_test(NAME release_public_beta COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_public_beta_test.py)
    endif()
    add_test(NAME release_workflows COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/check_workflows.py)
    # The iPad's TestFlight group step (scripts/ios-testflight-group.py) against a fake App Store Connect: token, group, testers, compliance, rerun.
    add_test(NAME ios_testflight_group COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/ios_testflight_group_test.py)
    set_tests_properties(ios_testflight_group PROPERTIES TIMEOUT 120)
    add_test(NAME ios_testflight_scripts COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/ios_testflight_scripts_test.sh)
    set_tests_properties(ios_testflight_scripts PROPERTIES TIMEOUT 60)
    add_test(NAME release_workflows_self_test COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/check_workflows.py --self-test)
    # Google Play releases from CI (.github/workflows/play.yml, docs/design/android-play-ci.md): the uploader against a fake Play API, and the
    # upload-certificate check against throwaway keys (skipped without a JDK).
    add_test(NAME android_play_upload COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/android_play_upload_test.py)
    add_test(NAME android_fastlane_changelog COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/android_fastlane_changelog_test.py)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      add_test(NAME android_play_verify COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/android_play_verify_test.sh)
      set_tests_properties(android_play_verify PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
      # Play's subscriptions and one-time answers pair only within one refresh (PurchaseAnswers.java; skipped without a JDK).
      add_test(NAME android_purchase_answers COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/android_purchase_answers_test.sh)
      set_tests_properties(android_purchase_answers PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
    endif()
    # Every asset install/install.sh and install.ps1 download is one release.yml publishes (#159; release.sh checks
    # the real release's asset list too).
    add_test(NAME release_install_assets COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/check_install_assets.py)
    add_test(NAME release_install_assets_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/check_install_assets.py --self-test)
    # install.ps1 with stand-ins for the downloads and the installer: a right checksum installs, a wrong or missing one never does. In
    # every PowerShell there is: 5.1 is what Windows has, 7 is on the CI runners (Linux too).
    foreach(shell powershell pwsh)
      find_program(SF_${shell} ${shell})
      if(SF_${shell})
        add_test(NAME install_ps1_${shell} COMMAND ${SF_${shell}} -NoProfile -ExecutionPolicy Bypass -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/install_ps1_test.ps1)
        set_tests_properties(install_ps1_${shell} PROPERTIES TIMEOUT 120)
      endif()
    endforeach()
    # The website's download links name the versioned files (pages.yml); every rule finds its asset in a real release's list.
    add_test(NAME release_site_download_names COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/site_download_names.py --self-test)
    # release.sh --stage warns (never fails) when the CMO's launch headline is missing or its keywords miss HIGHLIGHTS line 1 / the tagline.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      add_test(NAME release_headline COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_headline_test.sh)
      set_tests_properties(release_headline PROPERTIES TIMEOUT 60)
      add_test(NAME release_body_headline COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_body_headline_test.sh)
      set_tests_properties(release_body_headline PROPERTIES TIMEOUT 60)
      add_test(NAME release_apk COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_apk_test.sh)
      set_tests_properties(release_apk PROPERTIES TIMEOUT 60)
      # scripts/merge-queue.sh run (batch mode) from a linked worktree: merges the PR's checked sha, drops a conflict or a moved head.
      add_test(NAME merge_queue COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/merge_queue_test.sh)
      set_tests_properties(merge_queue PROPERTIES TIMEOUT 120)
      # scripts/merge-queue.sh staging takes hold-main for its CI window and lifts it (retro 40); someone else's hold stays.
      add_test(NAME merge_queue_hold COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/merge_queue_hold_test.sh)
      set_tests_properties(merge_queue_hold PROPERTIES TIMEOUT 120)
      # A members' beta through the whole release step (floor, sums, install check, APKs): tests/release_beta_path_test.sh.
      add_test(NAME release_beta_path COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_beta_path_test.sh)
      set_tests_properties(release_beta_path PROPERTIES TIMEOUT 60)
      add_test(NAME release_winget COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_winget_test.sh)
      set_tests_properties(release_winget PROPERTIES TIMEOUT 120)
    endif()
    add_test(NAME release_paperwork COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/paperwork_only.py --self-test)
    # Build once, promote: only a maintainer's push run on staging is promotable (staged_run.py), and every package must
    # match its recorded SHA-256 and attestation before publishing (verify_staged.py).
    add_test(NAME release_staged_run COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/staged_run.py --self-test)
    add_test(NAME release_flaky_log COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/flaky_log.py --self-test)
    add_test(NAME release_verify_staged COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/verify_staged.py --self-test)
    # Step bump pins tests/ui/whats_new.sfui to the newest What's New sections (tools/release/pin_whats_new_test.py).
    add_test(NAME release_pin_whats_new COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/pin_whats_new_test.py --self-test)
    # The launch headline, README line and HIGHLIGHTS name only what the release's notes name (release.sh stage/check).
    add_test(NAME release_notes_names COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/release/notes_names.py --self-test)
    # Production code never reads what only the ImGui test hook fills (docs/testing-flow.md): the check, and its fixtures.
    add_test(NAME test_hook_guard COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_test_hook.py
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME test_hook_guard_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_test_hook.py --self-test)
    # Every wall-clock assert in tests/test_*.cpp (the iPad simulator runs them all) goes through timeLimit() or #ifndef SF_IOS.
    add_test(NAME test_timing_guard COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_test_timing.py
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME test_timing_guard_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_test_timing.py --self-test)
    # A test that runs the app with --ui-test (or another window/GL flag) carries the `ui` label: `ctest -LE ui` would run it headless.
    add_test(NAME ui_label_guard COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_ui_labels.py
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME ui_label_guard_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_ui_labels.py --self-test)
    # Every tracked .py runs on Python 3.9 (the VFX package jobs run these tests on it): the check, and its fixtures.
    add_test(NAME py39_syntax COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_py39.py
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME py39_syntax_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_py39.py --self-test)
    # The built Windows programs statically import only DLLs every edition has (tools/ci/check_pe_imports.py; Windows N).
    add_test(NAME pe_imports_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_pe_imports.py --self-test)
    if(WIN32 AND TARGET sculptforge AND TARGET sculptforge-cli)
      add_test(NAME pe_imports CONFIGURATIONS Release COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_pe_imports.py
               $<TARGET_FILE:sculptforge> $<TARGET_FILE:sculptforge-cli>)
    endif()
    # tools/ci/slop_check.py (T0, report-only): a hit and a near miss for each of its six rules, in a throw-away git repository. Not on
    # Windows: the tool runs in T0 on Linux only, and its hundreds of git processes took 185 to 301 s beside the other tests there (18 s alone; 12-23).
    if(NOT WIN32)
      add_test(NAME slop_check COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/slop_check_test.py)
    endif()
    # scripts/merge-queue.sh refuses a merge or squash that throws away the other side's change (tools/ci/no_revert.py).
    add_test(NAME ci_no_revert COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/no_revert.py --self-test)
    # A branch made from an old tree (a squash with reset --soft onto a moved origin/main) put older main files back (0.11.11).
    add_test(NAME stale_tree COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/no_revert.py --stale origin/main HEAD WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    # scripts/release.sh's beta (X.Y.Z-beta.N), its promotion to stable, and build once (--stage, then promote), in a
    # sandbox with stand-ins for gh and curl.
    if(UNIX AND NOT APPLE AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.git)
      add_test(NAME release_script_beta COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_beta_test.sh)
      set_tests_properties(release_script_beta PROPERTIES TIMEOUT 300)
      add_test(NAME release_mac_timing COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/mac_timing_test.sh)
    endif()
    # release.sh's guide check before the bump (a colon in the What's New tagline stops the stage at once, not an hour in), and T0's
    # gallery gate (a branch changing tools/brush-gallery/repo must match the public gallery repo first).
    if(UNIX AND NOT APPLE AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.git)
      add_test(NAME release_guide_check COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_guide_check_test.sh)
      set_tests_properties(release_guide_check PROPERTIES TIMEOUT 120)
      add_test(NAME release_beta_site COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_beta_site_test.sh)
      set_tests_properties(release_beta_site PROPERTIES TIMEOUT 120)
      add_test(NAME gallery_gate COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/gallery_gate_test.sh)
      set_tests_properties(gallery_gate PROPERTIES TIMEOUT 60)
    endif()
    # release.sh's one rerun of a CI run red in a test step: flaky.md row when it passes, red and named when it fails again.
    if(UNIX AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.git)
      add_test(NAME release_rerun COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_rerun_test.sh)
      set_tests_properties(release_rerun PROPERTIES TIMEOUT 60)
    endif()
    # scripts/merge-queue.sh wait_ci: a gh watch error while the run is still going is retried, never read as red.
    if(UNIX AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.git)
      add_test(NAME merge_queue_wait_ci COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/merge_queue_wait_ci_test.sh)
      set_tests_properties(merge_queue_wait_ci PROPERTIES TIMEOUT 60)
    endif()
    # packaging/linux/apt-retry.sh: apt-get through a mirror that fails DNS (stand-in apt-get, sandbox /etc/apt).
    if(UNIX AND NOT APPLE)
      add_test(NAME apt_retry COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/apt_retry_test.sh)
      # release.yml takes a Packages run by id only when it built every platform: the real step, with a fake gh.
      find_program(SF_JQ jq)
      if(SF_JQ)
        add_test(NAME release_promote_run COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/release_promote_run_test.sh)
      endif()
      set_tests_properties(apt_retry PROPERTIES TIMEOUT 60)
    endif()
    # tools/ci/ci_status.sh: the ci-status branch's one line per finished run (ci-status.yml), in a local bare remote.
    if(UNIX AND NOT APPLE) # (it only ever runs on the Ubuntu runner; macOS's BSD tools differ and 0.12.6's staging failed there)
      add_test(NAME ci_status COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/ci_status.sh --self-test)
      set_tests_properties(ci_status PROPERTIES TIMEOUT 60)
    endif()
    # The Actions cache pruner keeps the newest cache of each kind (tools/ci/prune_caches.py).
    add_test(NAME ci_prune_caches COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/prune_caches.py --self-test)
    # The line's compiler cache (t0-line-cache.yml): only t0.yml's build job reads it, no release, store or package workflow can (check_line_cache.py).
    add_test(NAME ci_line_cache COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_line_cache.py)
    add_test(NAME ci_line_cache_selftest COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/check_line_cache.py --self-test)
    add_test(NAME test_warm_ui COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test/warm_ui.py self-test)
    add_test(NAME ci_slowest_tests COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/slowest_tests.py --self-test)
    # T0's test jobs: the split by measured duration and the merged verdict (t0.yml, tools/ci/t0.sh).
    add_test(NAME ci_sanitize_units COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/sanitize_units.py --self-test)
    if(WIN32) # (its stand-in for the test program is a script with a #! line; the job runs on Linux only)
      set_tests_properties(ci_sanitize_units PROPERTIES DISABLED TRUE)
    endif()
    add_test(NAME ci_shard COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/shard.py --self-test)
    add_test(NAME ci_verdict COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/verdict.py --self-test)
    add_test(NAME ci_full_reuse COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/full_reuse.py --self-test)
    # The full matrix's parts together are the whole test list, once each (ci.yml, job parts).
    add_test(NAME ci_parts COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/parts.py --self-test)
    # The filter tier (SF_T0_FILTER): the regex file's guards (at least 1 test, at most 400, shell syntax is data).
    add_test(NAME ci_t0_filter COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/t0_filter.py --self-test)
    # The stage's CI leaves out its Linux x86_64 test shards only on the tree of a green full T0 (ci.yml step t0).
    add_test(NAME ci_t0_reuse COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/t0_reuse.py --self-test)
    # The merge queue stops before main on a second try under a name nobody confirmed, or without a job's list of them.
    add_test(NAME ci_second_tries COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/second_tries.py --self-test)
    # T0's notes tier: a diff of only changes/, docs/ and website/ runs the Python-only checks and no build (tools/ci/t0_notes.py).
    add_test(NAME ci_t0_notes COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/t0_notes.py --self-test)
    add_test(NAME test_impact COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test/impacted.py --self-test)
    add_test(NAME test_run COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test/run.py --self-test)
    # Its part that mostly waits (4 s at a time), apart so that each stays under the 20 s budget; the same script, so picked with it.
    add_test(NAME test_run_waits COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test/run.py --self-test-waits)
    # Areas (tests/areas.map, docs/testing-flow.md): the picker's self-test, and every test in exactly one area.
    add_test(NAME test_affected COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test/affected.py --self-test)
    add_test(NAME test_areas COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test/check_areas.py
             --map ${CMAKE_CURRENT_SOURCE_DIR}/tests/areas.map --tsv ${CMAKE_CURRENT_BINARY_DIR}/test-areas.tsv
             --units $<TARGET_FILE:sculptforge_tests>)
    add_test(NAME benchmark_submit COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/benchmark/submit.py selftest)
    # The scene pack (bench/pack, the Creature Head starter it names) hashes to the published one: changing it needs a new version.
    add_test(NAME bench_pack_hash COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/benchmark/make_pack.py check)
    # The upstream watch (tools/upstream-watch, .github/workflows/upstream-watch.yml) against recorded API responses.
    add_test(NAME upstream_watch COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/upstream/test_upstream_watch.py)
    add_test(NAME guide_site COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/guide/build_site.py --check
                                     --out ${CMAKE_CURRENT_BINARY_DIR}/guide-site)
    # The home page says the newest release's news once (the announcement bar), not in the hero, lede and first card too.
    add_test(NAME guide_home_news COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/guide/home_news_test.py)
    # The site's guide is the last release tag's docs plus docs/guide/ERRATA.txt, never main's (build_site.py --docs-ref).
    add_test(NAME guide_docs_ref COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/guide/docs_ref_test.py)
    set_tests_properties(guide_docs_ref PROPERTIES TIMEOUT 120)
    # Menu paths in the guide name the SculptForge layout's task menus (Edit > Preferences, not Preferences).
    add_test(NAME guide_menu_paths COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/guide/menu_paths.py --check)
    # No system dialog or URL opens from a test or an agent's run: every SDL_Show*Dialog / SDL_OpenURL call goes
    # through src/app/NativeDialog.cpp (tests/check_native_dialogs.py names any that doesn't).
    add_test(NAME native_dialogs COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_dialogs.py
                                         ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME native_dialogs_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_dialogs.py --self-test)
    # MSVC stops at about 128 nested blocks (C1061) and every `else if` nests one: a chain of 100 under src/ fails on Linux
    # first (0.12.13: UiTest.cpp's step dispatch broke the Windows stage twice). Use a table or a switch.
    add_test(NAME else_if_chains COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_else_if_chains.py
                                         ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME else_if_chains_self_test COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_else_if_chains.py --self-test)
  endif()

  # The phone link's relay (services/link-worker, a Cloudflare Worker) under plain Node, when Node 20+ is installed.
  find_program(SCULPTFORGE_NODE node)
  if(SCULPTFORGE_NODE)
    add_test(NAME link_worker COMMAND ${SCULPTFORGE_NODE} --test test/relay.test.mjs test/deck.test.mjs
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/services/link-worker)
    # The member sign-in service (services/member-worker): grants, refusals, limits, enrol, the members' APK download.
    add_test(NAME member_worker COMMAND ${SCULPTFORGE_NODE} --test test/issuer.test.mjs
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/services/member-worker)
  endif()

  # UI tests: each tests/ui/*.sfui script drives the real app headless (needs an
  # OpenGL 3.3 context; CI runs them on Linux under Xvfb with Mesa). Label "ui".
  if(SCULPTFORGE_BUILD_APP)
    # Warm UI tests (tools/test/warm_ui.py): the fixture ui_warm starts a pool of `sculptforge --ui-serve` servers
    # (one window and GL context each, made once) and each ui_* script test is a thin client of it, with the same
    # output and exit code as a cold run. SF_UI_COLD=1 when running ctest runs them cold, as does
    # -DSCULPTFORGE_UI_WARM=OFF; a script with a `# cold` line always runs cold. Not yet on Windows (cold there).
    option(SCULPTFORGE_UI_WARM "Run UI test scripts in a pool of warm servers" ON)
    set(SF_UI_WARM_DIR ${CMAKE_CURRENT_BINARY_DIR}/ui-warm)
    if(SCULPTFORGE_UI_WARM AND Python3_Interpreter_FOUND AND NOT WIN32)
      sculptforge_runner(SF_UI_WARM_APP sculptforge)
      set(SF_UI_WARM_PY ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test/warm_ui.py)
      add_test(NAME ui_warm_start COMMAND ${SF_UI_WARM_PY} start --dir ${SF_UI_WARM_DIR} --app ${SF_UI_WARM_APP})
      add_test(NAME ui_warm_stop COMMAND ${SF_UI_WARM_PY} stop --dir ${SF_UI_WARM_DIR})
      set_tests_properties(ui_warm_start PROPERTIES FIXTURES_SETUP ui_warm LABELS ui TIMEOUT 60
                           ENVIRONMENT_MODIFICATION "SF_NETWORK_GUARD=set:1") # (the servers' scripts: below)
      set_tests_properties(ui_warm_stop PROPERTIES FIXTURES_CLEANUP ui_warm LABELS ui TIMEOUT 400)
      # A server that runs 40 scripts in a row stays under 1000 MB (software Mesa on the Actions runner, 12-02: 702-756 MB at the end on main
      # 57645c47 and 6c3704e5 alike; it held 2180 when each script left its capture targets, ~50 MB, behind).
      # 40 scripts take ~2 min on the PC (0.12.4 stage: 125.7 s, budget 20 s): nightly, not in every full suite.
      add_test(NAME ui_serve_leak COMMAND ${SF_UI_WARM_PY} leak-check --app ${SF_UI_WARM_APP} --runs 40 --max-mb 1000)
      set_tests_properties(ui_serve_leak PROPERTIES LABELS "ui;nightly" TIMEOUT 600)
      # What a script leaves behind must not reach the next one in a warm server (tools/test/warm_leftovers.py).
      add_test(NAME ui_serve_leftovers COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test/warm_leftovers.py
               --app ${SF_UI_WARM_APP} --scripts ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui)
      set_tests_properties(ui_serve_leftovers PROPERTIES LABELS ui TIMEOUT 600)
      # A save still waiting for a stroke at quit keeps the file's thumbnail (tools/test/quit_save_thumbnail.py).
      add_test(NAME ui_quit_save_thumbnail COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test/quit_save_thumbnail.py
               --app ${SF_UI_WARM_APP})
      set_tests_properties(ui_quit_save_thumbnail PROPERTIES LABELS ui TIMEOUT 600)
      # Two servers on one display: the second's scripts leave the clipboard the first one's script holds (UiServe.cpp).
      add_test(NAME ui_serve_clipboard COMMAND ${SF_UI_WARM_PY} clipboard-check --app ${SF_UI_WARM_APP})
      set_tests_properties(ui_serve_clipboard PROPERTIES LABELS ui TIMEOUT 120 RESOURCE_LOCK sf_clipboard)
    endif()
    # sculptforge_ui_test(NAME SCRIPT [ARGS...]): ui_NAME runs tests/ui/SCRIPT.sfui, screenshots in ui-shots/NAME.
    set(SF_UI_SHARED_DIR_SCRIPTS splat_train blender_addon_notice) # (see sculptforge_ui_test)
    function(sf_check_ui_variant_dirs)
      get_property(scripts GLOBAL PROPERTY SF_UI_SCRIPTS)
      list(REMOVE_DUPLICATES scripts)
      foreach(script ${scripts})
        get_property(entries GLOBAL PROPERTY SF_UI_SCRIPT_TESTS_${script})
        list(LENGTH entries n)
        if(n GREATER 1 AND NOT script IN_LIST SF_UI_SHARED_DIR_SCRIPTS)
          file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui/${script}.sfui lines)
          foreach(line IN LISTS lines)
            if(NOT line MATCHES "^[ \t]*#" AND line MATCHES "ui-shots/")
              message(FATAL_ERROR "tests/ui/${script}.sfui names a fixed ui-shots/ folder (${line}) and runs as ${n} ctest entries "
                      "(${entries}): they share that folder when ctest runs them at once. Add ${script} to SF_UI_SHARED_DIR_SCRIPTS "
                      "in CMakeLists.txt (the entries then take turns) or give each its own folder.")
            endif()
          endforeach()
        endif()
      endforeach()
    endfunction()
    cmake_language(DEFER DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} CALL sf_check_ui_variant_dirs)
    function(sculptforge_ui_test name script)
      set(args --ui-test ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui/${script}.sfui ${ARGN}
               --ui-out ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/${name})
      if(TEST ui_warm_start)
        add_test(NAME ui_${name} COMMAND ${SF_UI_WARM_PY} client --dir ${SF_UI_WARM_DIR} --app ${SF_UI_WARM_APP} -- ${args})
        set_tests_properties(ui_${name} PROPERTIES FIXTURES_REQUIRED ui_warm)
      else()
        add_test(NAME ui_${name} COMMAND sculptforge ${args})
      endif()
      # SF_NETWORK_GUARD=1 (ai/Http.h): a script that would reach the network ends with exit code 86, so it fails.
      # (ENVIRONMENT_MODIFICATION: a test's own ENVIRONMENT, set below, doesn't replace it.)
      set_tests_properties(ui_${name} PROPERTIES LABELS ui TIMEOUT 300 ENVIRONMENT_MODIFICATION "SF_NETWORK_GUARD=set:1")
      # A script that names a fixed folder under ui-shots/ (not its test's own ui-out) shares it with its size variants: those
      # must not run at once (splat_train.sfui's capture: "Good enough - stop" read Cancelled or Failed when two wiped each
      # other's checkpoints). The scripts listed in SF_UI_SHARED_DIR_SCRIPTS take turns on one RESOURCE_LOCK; the check below
      # fails the configure for a script with several entries that names such a folder and is not listed.
      set_property(GLOBAL APPEND PROPERTY SF_UI_SCRIPT_TESTS_${script} ui_${name})
      set_property(GLOBAL APPEND PROPERTY SF_UI_SCRIPTS ${script})
      if(script IN_LIST SF_UI_SHARED_DIR_SCRIPTS)
        set_tests_properties(ui_${name} PROPERTIES RESOURCE_LOCK sf_ui_dir_${script})
      endif()
      # Each TEST starts in a folder of its own (size variants too; the warm servers take the folder over from the test): ctest starts all
      # of them in the build folder, where ten save scripts wrote one waits.sfproj and those that ran at once opened each other's file.
      # Not a script that names ui-shots/ paths: those are meant from the build folder. tools/test/run.py makes and empties the folders
      # before each try, so a file of the try before can't stand in for one that was never written (plain ctest: it can, as it always could).
      file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui/${script}.sfui build_paths ENCODING UTF-8 REGEX "^[^#]*ui-shots/")
      if(NOT build_paths)
        file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/ui-work/${name})
        set_tests_properties(ui_${name} PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/ui-work/${name})
      endif()
      # Tests that run at once share one display (CI: ctest -j4 under one xvfb-run), so one system clipboard: a script that
      # copies or pastes takes turns with the others that do, or one takes the clipboard between another's copy and paste.
      file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui/${script}.sfui clipboard_lines
           REGEX "^[ \t]*((expect_)?clipboard[ \t]|key .*ctrl\\+[cxv]|(click|touch_tap|pen_tap) .*(Copy|Paste))")
      if(clipboard_lines)
        set_property(TEST ui_${name} APPEND PROPERTY RESOURCE_LOCK sf_clipboard)
      endif()
    endfunction()
    file(GLOB SCULPTFORGE_UI_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui/*.sfui)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/mode_matrix\\.sfui$") # (four shards, below)
    if(SCULPTFORGE_PRERELEASE) # a beta's own build: there the other app's snapshots are the stable one's, with another mark
      list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/snapshots_two_apps\\.sfui$")
    endif()
    if(WIN32) # a new Windows install starts with Discord off unless the installer's box said otherwise: its own script
      list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/discord_presence\\.sfui$")
    else()
      list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/discord_presence_windows\\.sfui$")
    endif()
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux") # (SDL's Linux pens lose pressure; the app looks for that only there)
      list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/pen_lost_pressure\\.sfui$")
    endif()
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/android_phone_(pixel10|nav_insets)\\.sfui$") # (a phone window of its own size, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/bench_texture_16k_(2k|8k|16k)\\.sfui$") # (opt-in benches, next)
    foreach(size 2k 8k 16k) # frame times of a stroke on a 2K / 16K texture: labels ui + bench + nightly: GL, so T0, CI, Packages and the nightly never run them
      add_test(NAME texture_16k_frames_${size} COMMAND sculptforge --ui-test ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui/bench_texture_16k_${size}.sfui
                                                       --ui-out ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/texture_16k_frames_${size})
      set_tests_properties(texture_16k_frames_${size} PROPERTIES LABELS "ui;bench;nightly" TIMEOUT 900 RUN_SERIAL TRUE)
    endforeach()
    # Skipped, not failed, only where the app itself refuses 16K for the card memory it reads (WSL: 2 GB); any other refusal stays red.
    set_tests_properties(texture_16k_frames_16k PROPERTIES SKIP_REGULAR_EXPRESSION "16K textures need about [0-9.]+ GB of video memory .this computer.s budget is")
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/parts_eye_multi(_2x|_scaled)?\\.sfui$") # (dragged by pixels: only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/sweep_ids\\.sfui$") # (only at 1440, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/engine_(after_crash|crash_start)\\.sfui$") # (any model counts as heavy there, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/sweep_ids_languages\\.sfui$") # (only at 1440, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/held_flyout_(tiles|narrow)\\.sfui$") # (only at 1440 and 2880 / 640 wide, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/qremesh_fuse_overlap\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/texture_16k_gate\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/hardware_tier_panel\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/(first_room_[a-z0-9]+|first_start_check_ipad)\\.sfui$") # (the first start's free room, each at its screen's size, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/(switch_2027_(new|new_phone|upgrade)|parts_solo_chip_switch)\\.sfui$") # (2027 for everyone: the one switch, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/start_pick(_2027|_esc|_existing|_ipad|_phone|_phone_landscape|_capture|_timeout_held|_timeout_sculpted)?\\.sfui$") # (the first start's interface choice: 1440 + 2880, an iPad and phone sizes, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/preview_2027_wide\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/layout_restore_2027\\.sfui$") # (1440 and 2880: the point-vs-pixel scale of macOS, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/preview_2027_header\\.sfui$") # (1280x720, 1440, 2880 below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/preview_2027_bar\\.sfui$") # (1440 and 2880 below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/library_2027_close(_ipad)?\\.sfui$") # (1440 + 2880 + an iPad, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/preview_2027_calm(_ipad11|_phone)?\\.sfui$") # (1280x720, 1440, 2880, an iPad and a phone, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/preview_2027_shelf_add(_ipad|_phone)?\\.sfui$") # (1440, 2880, an iPad held upright and a phone, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/preview_2027_(bench_strip(_narrow)?|declutter|pins(_budget)?)\\.sfui$") # (1280x720, 1440, 2880 and a narrow 1100 px window, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/preview_2027_(figure(_ipad11|_rightclick)?|glass)\\.sfui$") # (1280x720, 1440, 2880 and an iPad, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/preview_2027_phone(_wide)?\\.sfui$") # (6.1 and 6.7 inch phones, upright and sideways, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/preview_2027_first_start(_ipad(11(_portrait)?|13)?)?\\.sfui$") # (1440 + 2880 + an iPad landscape, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/material_library\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/poly_orbit\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/touch_(dismiss(_appeal)?|phone_cards|phone_welcome)\\.sfui$") # (an iPad's two shapes and a phone, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/touch_file_menu\\.sfui$") # (a phone's window, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/file_menu_desktop\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/color_panel_layers\\.sfui$") # (only at 1440 and 2880, below: the default window is short enough that the Color window scrolls while rows are added)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/launch_appeal_shots\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/(first_five(_ipad)?|first_launch_calm(_esc)?)\\.sfui$") # (1440 + 2880 + an iPad landscape, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/primitives_pack\\.sfui$") # (only at 1440 and 2880, below)
    if(WIN32) # (its Blender is a Python stand-in, which Windows never runs as Blender: only a .exe does; ai/RenderBlender.h)
      list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/render_eevee\\.sfui$")
    endif()
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/skeleton_(pose|bind_symmetry)\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/quickmenu_xray_slider\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/quickmenu_symmetry\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/help_search_shots\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/alpha_library\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/alpha_search_focus\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/tray_section_jump\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/import_winding\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/export_active_part_only\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/usd_watch(_streamlined)?\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/noise_panel\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/ai_status_line\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/slider_reset\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/tube_curve_polish\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/tube_keep_curve\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/tube_edit_controls\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/tube_spiral\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/still_render\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/insert_mask\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/shelf_(handle_visible|chips_slim|chips_slim_classic|chips_slim_states|focus_mode_key_states)\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/insert_preview\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/insert_brush_picker\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/symmetry_origin_hint\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/(parts_list_no_jump|symmetry_line)\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/insert_mask_classic\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/insert_(pivot(_classic)?|brushes)\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/mask_shape_visible_only\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/tool_export_button\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/tray_leave_undo\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/part_reorder\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/history_label_size_mm\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/ipad_save_chip\\.sfui$") # (only at an iPad's sizes, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/view_figure_ipad\\.sfui$") # (only at an iPad's size, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/view_figure_(choices|large)\\.sfui$") # (only at 1440 and 2880, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/launch_appeal_heroes\\.sfui$") # (only at 1280 and on a tablet, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/(ipad_top_bar|android_top_bar_(phone|phone_landscape|tablet))\\.sfui$") # (each at an iPad's size, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/android_ui_scale(_portrait|_phone|_shots)?\\.sfui$") # (each at its device's size, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/(brush_tiles_phone|touch_tray_handle(_phone)?|shelf_handles_(phone|phone_landscape|tablet)|menu_size|drag_resize_(snaps|sheet)|left_shelf_drag_scaled|ipad_upright_overlay_clear|ipad_resume_resize|shell_fold_motion|touch_edge_swipe|sculpt_hint_phone|hint_under_window_phone|turntable_no_ffmpeg_phone(_ru)?)\\.sfui$") # (each at its device's size, below)
    list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/(picker_sort_header(_desktop)?|picker_choice_closes(_desktop)?)\\.sfui$") # (at a tablet's and the desktop sizes, below)
    if(NOT SCULPTFORGE_MAC_SELF_UPDATE) # (the banner shows Download on a Mac: nothing of that script to drive)
      list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/self_update_mac\\.sfui$")
    endif()
    if(NOT TARGET sculptforge_pyhost) # (a build without Python in the app: its console says so, nothing to drive)
      list(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "/python_[a-z_]+\\.sfui$")
    endif()
    foreach(script ${SCULPTFORGE_UI_TESTS})
      get_filename_component(name ${script} NAME_WE)
      sculptforge_ui_test(${name} ${name})
    endforeach()
    # Member small asks 12-05: right-click Reset to default, Insert > Mask the inserted piece, mask shapes' Visible surface only, the Tool Export button, the tray Undo note.
    # Still Render (12-08): the Material section and the window at both bars.
    # Brush tiles and the touch layout's folded tray (owner 12-09): a phone, and an iPad 11 inch held landscape.
    sculptforge_ui_test(brush_tiles_phone brush_tiles_phone --size 1080x2400)
    sculptforge_ui_test(touch_tray_handle touch_tray_handle --size 2388x1668)
    sculptforge_ui_test(picker_sort_header picker_sort_header --size 1668x2388)
    sculptforge_ui_test(picker_sort_header_1440 picker_sort_header_desktop --size 1440x900)
    sculptforge_ui_test(picker_sort_header_2880 picker_sort_header_desktop --size 2880x1800)
    sculptforge_ui_test(picker_choice_closes picker_choice_closes --size 1668x2388)
    sculptforge_ui_test(picker_choice_closes_landscape picker_choice_closes --size 2388x1668)
    sculptforge_ui_test(picker_choice_closes_1440 picker_choice_closes_desktop --size 1440x900)
    sculptforge_ui_test(picker_choice_closes_2880 picker_choice_closes_desktop --size 2880x1800)
    sculptforge_ui_test(touch_tray_handle_phone touch_tray_handle_phone --size 1080x2400)
    # Collapse tabs on every shelf (owner 12-09, "make sure people can SEE that they can collapse the menus"): a phone both ways up, a tablet.
    sculptforge_ui_test(shelf_handles_phone shelf_handles_phone --size 1080x2400)
    sculptforge_ui_test(shelf_handles_phone_landscape shelf_handles_phone_landscape --size 2400x1080)
    sculptforge_ui_test(android_phone_pixel10 android_phone_pixel10 --size 1344x2992)
    sculptforge_ui_test(android_phone_nav_insets android_phone_nav_insets --size 1344x2992)
    sculptforge_ui_test(shelf_handles_tablet shelf_handles_tablet --size 1640x2360)
    sculptforge_ui_test(menu_size menu_size --size 1080x2400)
    sculptforge_ui_test(drag_resize_snaps drag_resize_snaps --size 1440x900)
    sculptforge_ui_test(left_shelf_drag_scaled left_shelf_drag_scaled --size 1440x900)
    sculptforge_ui_test(ipad_upright_overlay_clear ipad_upright_overlay_clear --size 1640x2360)
    sculptforge_ui_test(ipad_resume_resize ipad_resume_resize --size 1366x1024)
    sculptforge_ui_test(drag_resize_sheet drag_resize_sheet --size 1080x2400)
    sculptforge_ui_test(shell_fold_motion shell_fold_motion --size 1440x900)
    sculptforge_ui_test(touch_edge_swipe touch_edge_swipe --size 1080x2400)
    sculptforge_ui_test(sculpt_hint_phone sculpt_hint_phone --size 1080x2400)
    sculptforge_ui_test(view_figure_choices_1440 view_figure_choices --size 1440x900)
    sculptforge_ui_test(view_figure_choices_2880 view_figure_choices --size 2880x1800)
    sculptforge_ui_test(view_figure_large_1440 view_figure_large --size 1440x900)
    sculptforge_ui_test(view_figure_large_2880 view_figure_large --size 2880x1800)
    sculptforge_ui_test(view_figure_ipad_11 view_figure_ipad --size 1668x2388)
    sculptforge_ui_test(still_render_1440 still_render --size 1440x900)
    sculptforge_ui_test(still_render_2880 still_render --size 2880x1800)
    sculptforge_ui_test(drag_resize_snaps_2880 drag_resize_snaps --size 2880x1800)
    sculptforge_ui_test(drag_resize_left_handed_2880 drag_resize_left_handed --size 2880x1800)
    sculptforge_ui_test(slider_reset_1440 slider_reset --size 1440x900)
    sculptforge_ui_test(eyedropper_button_1440 eyedropper_button --size 1440x900)
    sculptforge_ui_test(eyedropper_button_2880 eyedropper_button --size 2880x1800)
    sculptforge_ui_test(eyedropper_touch_ipad_1180 eyedropper_touch_ipad --size 1180x820)
    sculptforge_ui_test(eyedropper_touch_ipad_2360 eyedropper_touch_ipad --size 2360x1640)
    sculptforge_ui_test(slider_reset_2880 slider_reset --size 2880x1800)
    sculptforge_ui_test(insert_mask_1440 insert_mask --size 1440x900)
    sculptforge_ui_test(insert_mask_2880 insert_mask --size 2880x1800)
    sculptforge_ui_test(focus_mode_key_states_1440 focus_mode_key_states --size 1440x900)
    sculptforge_ui_test(focus_mode_key_states_2880 focus_mode_key_states --size 2880x1800)
    sculptforge_ui_test(shelf_handle_visible_1440 shelf_handle_visible --size 1440x900)
    sculptforge_ui_test(shelf_handle_visible_2880 shelf_handle_visible --size 2880x1800)
    sculptforge_ui_test(shelf_chips_slim_1440 shelf_chips_slim --size 1440x900)
    sculptforge_ui_test(shelf_chips_slim_2880 shelf_chips_slim --size 2880x1800)
    sculptforge_ui_test(blender_addon_notice_1440 blender_addon_notice --size 1440x900)
    sculptforge_ui_test(blender_addon_notice_2880 blender_addon_notice --size 2880x1800)
    sculptforge_ui_test(shelf_chips_slim_classic_1440 shelf_chips_slim_classic --size 1440x900)
    sculptforge_ui_test(shelf_chips_slim_classic_2880 shelf_chips_slim_classic --size 2880x1800)
    sculptforge_ui_test(shelf_chips_slim_states_1440 shelf_chips_slim_states --size 1440x900)
    sculptforge_ui_test(shelf_chips_slim_states_2880 shelf_chips_slim_states --size 2880x1800)
    # The Library strip in the 2027 layout (fxrtst 12-21): never over the Tool Shelf, a close button, Esc and the Library button close it.
    sculptforge_ui_test(library_2027_close_1440 library_2027_close --size 1440x900)
    sculptforge_ui_test(library_2027_close_2880 library_2027_close --size 2880x1800)
    sculptforge_ui_test(library_2027_close_ipad library_2027_close_ipad --size 2388x1668)
    sculptforge_ui_test(layout_restore_2027_1440 layout_restore_2027 --size 1440x900)
    sculptforge_ui_test(layout_restore_2027_2880 layout_restore_2027 --size 2880x1800)
    sculptforge_ui_test(preview_2027_wide_1440 preview_2027_wide --size 1440x900)
    sculptforge_ui_test(preview_2027_wide_2880 preview_2027_wide --size 2880x1800)
    sculptforge_ui_test(preview_2027_figure_1280 preview_2027_figure --size 1280x720)
    sculptforge_ui_test(preview_2027_figure_1440 preview_2027_figure --size 1440x900)
    sculptforge_ui_test(preview_2027_figure_2880 preview_2027_figure --size 2880x1800)
    sculptforge_ui_test(preview_2027_figure_ipad11 preview_2027_figure_ipad11 --size 2388x1668)
    sculptforge_ui_test(preview_2027_glass_1440 preview_2027_glass --size 1440x900)
    sculptforge_ui_test(preview_2027_glass_2880 preview_2027_glass --size 2880x1800)
    sculptforge_ui_test(preview_2027_calm_1280 preview_2027_calm --size 1280x720)
    sculptforge_ui_test(preview_2027_calm_1440 preview_2027_calm --size 1440x900)
    sculptforge_ui_test(preview_2027_calm_2880 preview_2027_calm --size 2880x1800)
    sculptforge_ui_test(preview_2027_calm_ipad11 preview_2027_calm_ipad11 --size 2388x1668)
    sculptforge_ui_test(preview_2027_shelf_add_1440 preview_2027_shelf_add --size 1440x900)
    sculptforge_ui_test(preview_2027_shelf_add_2880 preview_2027_shelf_add --size 2880x1800)
    sculptforge_ui_test(preview_2027_shelf_add_ipad preview_2027_shelf_add_ipad --size 1668x2388)
    sculptforge_ui_test(preview_2027_shelf_add_phone preview_2027_shelf_add_phone --size 1179x2556) # (no shelves: no shelf rows)
    sculptforge_ui_test(preview_2027_header_1280 preview_2027_header --size 1280x720)
    sculptforge_ui_test(preview_2027_header_1440 preview_2027_header --size 1440x900)
    sculptforge_ui_test(preview_2027_header_2880 preview_2027_header --size 2880x1800)
    sculptforge_ui_test(preview_2027_bar_1440 preview_2027_bar --size 1440x900)
    sculptforge_ui_test(preview_2027_bar_2880 preview_2027_bar --size 2880x1800)
    sculptforge_ui_test(preview_2027_bench_strip_1280 preview_2027_bench_strip --size 1280x720)
    sculptforge_ui_test(preview_2027_bench_strip_1440 preview_2027_bench_strip --size 1440x900)
    sculptforge_ui_test(preview_2027_bench_strip_2880 preview_2027_bench_strip --size 2880x1800)
    sculptforge_ui_test(preview_2027_bench_strip_narrow preview_2027_bench_strip_narrow --size 1100x700)
    sculptforge_ui_test(preview_2027_declutter_1440 preview_2027_declutter --size 1440x900)
    sculptforge_ui_test(preview_2027_declutter_2880 preview_2027_declutter --size 2880x1800)
    sculptforge_ui_test(preview_2027_pins_1440 preview_2027_pins --size 1440x900)
    sculptforge_ui_test(preview_2027_pins_2880 preview_2027_pins --size 2880x1800)
    sculptforge_ui_test(preview_2027_pins_budget_1440 preview_2027_pins_budget --size 1440x900)
    sculptforge_ui_test(preview_2027_pins_budget_2880 preview_2027_pins_budget --size 2880x1800)
    sculptforge_ui_test(preview_2027_figure_rightclick_1440 preview_2027_figure_rightclick --size 1440x900)
    sculptforge_ui_test(preview_2027_figure_rightclick_2880 preview_2027_figure_rightclick --size 2880x1800)
    sculptforge_ui_test(preview_2027_figure_rightclick_ipad11 preview_2027_figure_rightclick --size 2388x1668)
    sculptforge_ui_test(preview_2027_first_start_1440 preview_2027_first_start --size 1440x900)
    sculptforge_ui_test(preview_2027_first_start_2880 preview_2027_first_start --size 2880x1800)
    sculptforge_ui_test(preview_2027_first_start_ipad preview_2027_first_start_ipad --size 1366x1024)
    sculptforge_ui_test(preview_2027_first_start_ipad11 preview_2027_first_start_ipad11 --size 2388x1668)
    sculptforge_ui_test(preview_2027_first_start_ipad11_portrait preview_2027_first_start_ipad11_portrait --size 1668x2388)
    sculptforge_ui_test(preview_2027_first_start_ipad13 preview_2027_first_start_ipad13 --size 2752x2064)
    # The first start's interface choice (PanelStartPick.cpp): Classic or the 2027 preview, each with a capture.
    sculptforge_ui_test(first_room_ipad129 first_room_ipad129 --size 2048x2732)
    sculptforge_ui_test(first_room_ipad11 first_room_ipad11 --size 1668x2388)
    sculptforge_ui_test(first_room_ipadmini first_room_ipadmini --size 1488x2266)
    sculptforge_ui_test(first_room_ipad102 first_room_ipad102 --size 1620x2160)
    sculptforge_ui_test(first_room_android600 first_room_android600 --size 1200x1920)
    sculptforge_ui_test(first_room_phone360 first_room_phone360 --size 720x1280)
    sculptforge_ui_test(first_start_check_ipad first_start_check_ipad --size 2048x2732) # (the machine check runs, as for a person)
    set_tests_properties(ui_first_start_check_ipad PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1")
    sculptforge_ui_test(engine_after_crash engine_after_crash --size 1280x720)
    set_tests_properties(ui_stroke_programs_ready PROPERTIES # (SF_PICTURE_AT_ONCE=0: the press waits for no program, as for a person)
                         ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_PICTURE_AT_ONCE=0;SF_STROKE_BACKLOG=0;SF_FRAME_LOG=1000")
    sculptforge_ui_test(engine_after_crash_1440 engine_after_crash --size 1440x900)
    set_tests_properties(ui_engine_after_crash ui_engine_after_crash_1440 PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1")
    sculptforge_ui_test(engine_crash_start engine_crash_start --size 1280x720)
    sculptforge_ui_test(engine_crash_start_1440 engine_crash_start --size 1440x900)
    set_tests_properties(ui_engine_crash_start ui_engine_crash_start_1440 PROPERTIES
                         ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_TEST_LAST_SESSION_CRASHED=engine")
    # (SF_STROKE_BACKLOG=0: every dab of the stroke as before is laid; on a slow computer it leaves out some at its start, 2 to 7 on GitHub, and was a third lower there)
    set_tests_properties(ui_engine_parts ui_engine_one_part ui_engine_parts_ahead PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0")
    set_tests_properties(ui_engine_micro ui_engine_micro_turned ui_engine_micro_small ui_engine_micro_spray PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_PICTURE_MICRO=1")
    # (the same with the picture moved by the processor, as where the card can't)
    sculptforge_ui_test(engine_parts_processor engine_parts)
    set_tests_properties(ui_engine_parts_processor PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_PICTURE_CARD=0;SF_PICTURE_BY_PROCESSOR=1;SF_STROKE_BACKLOG=0")
    set_tests_properties(ui_move_and_picture ui_picture_and_move ui_undo_waiting_strokes ui_undo_waiting_strokes_order ui_undo_waiting_strokes_place ui_picture_strokes_ahead ui_undo_redo_moving ui_undo_with_layer ui_undo_with_layer_moved ui_undo_with_layer_packed ui_undo_with_layer_over ui_undo_with_layer_short ui_undo_with_layer_read ui_picture_two_sizes ui_ahead_marked ui_ahead_held PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1")
    set_tests_properties(ui_picture_budget ui_picture_budget_lift PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    set_tests_properties(ui_close_trailing_stroke ui_ring_at_lift PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    sculptforge_ui_test(press_beside_waiting_1440 press_beside_waiting --size 1440x900)
    sculptforge_ui_test(press_beside_waiting_2880 press_beside_waiting --size 2880x1800)
    set_tests_properties(ui_picture_lift_ways ui_press_beside_waiting ui_press_beside_waiting_1440 ui_press_beside_waiting_2880 ui_dabs_before_panels ui_strokes_between ui_strokes_between_file ui_picture_lift_resize ui_picture_lift_spacemouse PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    set_tests_properties(ui_picture_lift_turned ui_turn_while_catching_up ui_turn_and_back_catching_up ui_turn_catching_up_edits ui_turn_catching_up_tools PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    set_tests_properties(ui_camera_never_waits ui_camera_behind_a_press ui_cut_shows_at_once ui_cut_round_shows_at_once ui_cut_waits_in_order ui_press_modes_wait ui_boxes_show_at_once ui_boxes_wait_in_order PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    set_tests_properties(ui_boxes_leave_the_view PROPERTIES ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=60;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    set_tests_properties(ui_picture_turned_no_wait PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1;SF_PICTURE_SYMMETRY=1;SF_PICTURE_POINTS=60000")
    set_tests_properties(ui_picture_lift_turned_laying PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    set_tests_properties(ui_undo_trailing_stroke ui_held_press_frame PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    set_tests_properties(ui_picture_press_one_place PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1;SF_PICTURE_LAY_DELAY_MS=2000")
    sculptforge_ui_test(picture_stroke_lift_1440 picture_stroke_lift --size 1440x900)
    sculptforge_ui_test(picture_stroke_lift_2880 picture_stroke_lift --size 2880x1800)
    set_tests_properties(ui_picture_stroke_lift ui_picture_stroke_lift_1440 ui_picture_stroke_lift_2880 PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    set_tests_properties(ui_picture_undone_hide ui_picture_undone_held PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    set_tests_properties(ui_picture_mirror ui_picture_late_twins ui_picture_late_twins_beside_pen ui_picture_late_twins_beside_pen_turned ui_turn_catching_up_again ui_picture_twins_kept PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_PICTURE_SYMMETRY=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    set_tests_properties(ui_picture_held ui_picture_weights_fresh PROPERTIES ENVIRONMENT "SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1;SF_STROKE_BACKLOG=0;SF_STROKE_LOG=1")
    sculptforge_ui_test(switch_2027_upgrade_1440 switch_2027_upgrade --size 1440x900)
    sculptforge_ui_test(switch_2027_upgrade_2880 switch_2027_upgrade --size 2880x1800)
    sculptforge_ui_test(parts_solo_chip_switch_1440 parts_solo_chip_switch --size 1440x900) # the Solo chip clears the 2027 switch note
    sculptforge_ui_test(parts_solo_chip_switch_2880 parts_solo_chip_switch --size 2880x1800)
    sculptforge_ui_test(switch_2027_new_1440 switch_2027_new --size 1440x900)
    set_tests_properties(ui_switch_2027_new_1440 PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1;SF_NO_CALIBRATION=1;SF_HW_SIMULATE=high")
    sculptforge_ui_test(start_pick_1440 start_pick --size 1440x900)
    sculptforge_ui_test(start_pick_2880 start_pick --size 2880x1800)
    sculptforge_ui_test(start_pick_2027_1440 start_pick_2027 --size 1440x900)
    sculptforge_ui_test(start_pick_2027_2880 start_pick_2027 --size 2880x1800)
    sculptforge_ui_test(start_pick_esc_1440 start_pick_esc --size 1440x900)
    sculptforge_ui_test(start_pick_capture_1440 start_pick_capture --size 1440x900) # (the two pictures of the card: tools/start-pick/capture.sh)
    sculptforge_ui_test(start_pick_existing_1440 start_pick_existing --size 1440x900)
    sculptforge_ui_test(start_pick_timeout_held_1440 start_pick_timeout_held --size 1440x900)
    sculptforge_ui_test(start_pick_timeout_sculpted_1440 start_pick_timeout_sculpted --size 1440x900)
    sculptforge_ui_test(start_pick_ipad start_pick_ipad --size 1366x1024)
    set_tests_properties(ui_start_pick_1440 ui_start_pick_2880 ui_start_pick_2027_1440 ui_start_pick_2027_2880 ui_start_pick_esc_1440 ui_start_pick_capture_1440 ui_start_pick_existing_1440 ui_start_pick_ipad ui_start_pick_timeout_held_1440 ui_start_pick_timeout_sculpted_1440 PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1;SF_NO_CALIBRATION=1;SF_HW_SIMULATE=high")
    set_tests_properties(ui_preview_2027_calm_ipad11 ui_preview_2027_first_start_1440 ui_preview_2027_first_start_2880 ui_preview_2027_first_start_ipad ui_preview_2027_first_start_ipad11 ui_preview_2027_first_start_ipad11_portrait ui_preview_2027_first_start_ipad13 PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1;SF_NO_CALIBRATION=1;SF_HW_SIMULATE=high")
    # The 2027 preview's phone layout has one switch, kPhoneLayout2027 in src/app/StartPick.h: the phone tests follow it.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/app/StartPick.h)
    file(STRINGS src/app/StartPick.h SF_PHONE_LAYOUT_2027 REGEX "kPhoneLayout2027 = true")
    if(SF_PHONE_LAYOUT_2027)
        sculptforge_ui_test(preview_2027_phone_1080 preview_2027_phone --size 1080x2400)
        sculptforge_ui_test(preview_2027_phone_61 preview_2027_phone --size 1179x2556)
        sculptforge_ui_test(preview_2027_phone_67 preview_2027_phone --size 1290x2796)
        sculptforge_ui_test(preview_2027_phone_wide_61 preview_2027_phone_wide --size 2556x1179)
        sculptforge_ui_test(preview_2027_phone_wide_67 preview_2027_phone_wide --size 2796x1290)
        sculptforge_ui_test(start_pick_phone_390 start_pick_phone --size 390x844)
        sculptforge_ui_test(start_pick_phone_360 start_pick_phone --size 360x780)
        sculptforge_ui_test(start_pick_phone_landscape start_pick_phone_landscape --size 844x390)
        sculptforge_ui_test(switch_2027_new_phone_390 switch_2027_new_phone --size 390x844)
        set_tests_properties(ui_switch_2027_new_phone_390 ui_start_pick_phone_390 ui_start_pick_phone_360 ui_start_pick_phone_landscape PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1;SF_NO_CALIBRATION=1;SF_HW_SIMULATE=high")
    else()
        sculptforge_ui_test(preview_2027_calm_phone preview_2027_calm_phone --size 1080x2400)
    endif()
    sculptforge_ui_test(insert_preview_1440 insert_preview --size 1440x900)
    sculptforge_ui_test(insert_preview_2880 insert_preview --size 2880x1800)
    sculptforge_ui_test(insert_brush_picker_1440 insert_brush_picker --size 1440x900)
    sculptforge_ui_test(insert_brush_picker_2880 insert_brush_picker --size 2880x1800)
    sculptforge_ui_test(symmetry_origin_hint_1440 symmetry_origin_hint --size 1440x900)
    sculptforge_ui_test(symmetry_origin_hint_2880 symmetry_origin_hint --size 2880x1800)
    sculptforge_ui_test(insert_mask_classic_1440 insert_mask_classic --size 1440x900) # Insert's mask choice in the Classic setup
    sculptforge_ui_test(insert_mask_classic_2880 insert_mask_classic --size 2880x1800)
    sculptforge_ui_test(insert_pivot_1440 insert_pivot --size 1440x900) # the Insert bar's Pivot choice
    sculptforge_ui_test(insert_pivot_2880 insert_pivot --size 2880x1800)
    sculptforge_ui_test(insert_pivot_classic_1440 insert_pivot_classic --size 1440x900)
    sculptforge_ui_test(insert_pivot_classic_2880 insert_pivot_classic --size 2880x1800)
    sculptforge_ui_test(insert_brushes_1440 insert_brushes --size 1440x900) # primitives as brushes, the Insert bar, the Library drop
    sculptforge_ui_test(insert_brushes_2880 insert_brushes --size 2880x1800)
    sculptforge_ui_test(insert_touch_ipad insert_touch --size 2388x1668) # a finger on the iPad: the Insert bar leaves Brush free
    sculptforge_ui_test(mask_shape_visible_only_1440 mask_shape_visible_only --size 1440x900)
    sculptforge_ui_test(mask_shape_visible_only_2880 mask_shape_visible_only --size 2880x1800)
    sculptforge_ui_test(alt_background_nav_1440 alt_background_nav --size 1440x900)
    sculptforge_ui_test(alt_background_nav_2880 alt_background_nav --size 2880x1800)
    sculptforge_ui_test(held_flyout_tiles_1440 held_flyout_tiles --size 1440x900)
    sculptforge_ui_test(held_flyout_tiles_2880 held_flyout_tiles --size 2880x1800)
    sculptforge_ui_test(held_flyout_narrow_640 held_flyout_narrow --size 640x900)
    sculptforge_ui_test(mask_polyline_1440 mask_polyline --size 1440x900)
    sculptforge_ui_test(mask_polyline_2880 mask_polyline --size 2880x1800)
    sculptforge_ui_test(tool_export_button_1440 tool_export_button --size 1440x900)
    sculptforge_ui_test(tool_export_button_2880 tool_export_button --size 2880x1800)
    sculptforge_ui_test(tray_leave_undo_1440 tray_leave_undo --size 1440x900)
    sculptforge_ui_test(tray_leave_undo_2880 tray_leave_undo --size 2880x1800)
    sculptforge_ui_test(fly_nav_1440 fly_nav --size 1440x900) # Fly navigation: the flight's status line
    sculptforge_ui_test(fly_nav_2880 fly_nav --size 2880x1800)
    sculptforge_ui_test(hover_rings_hook_off_1440 hover_rings_hook_off --size 1440x900) # the rings with the item hook off
    sculptforge_ui_test(hover_rings_hook_off_2880 hover_rings_hook_off --size 2880x1800)
    sculptforge_ui_test(launch_appeal_shots_1440 launch_appeal_shots --size 1440x900) # the launch appeal's look, a/b/c
    sculptforge_ui_test(launch_appeal_shots_2880 launch_appeal_shots --size 2880x1800)
    sculptforge_ui_test(launch_appeal_heroes_1280 launch_appeal_heroes --size 1280x720) # the two pictures in turn + the credit
    sculptforge_ui_test(launch_appeal_heroes_tablet launch_appeal_heroes --size 2560x1600)
    sculptforge_ui_test(import_winding_1440 import_winding --size 1440x900) # the import's winding fix, its preference and the Find Problems note
    sculptforge_ui_test(import_winding_2880 import_winding --size 2880x1800)
    sculptforge_ui_test(network_offline_1440 network_offline --size 1440x900) # UI tests' update check: "offline", no network
    sculptforge_ui_test(network_offline_2880 network_offline --size 2880x1800)
    # Quitting while the update check waits on a stalled local server, 10 times (the 50-run check under ASan is
    # `tests/quit_during_request.py --runs 50 --tls`): no crash, out within the 2 s network wait. Only with a
    # transport (WinHTTP on Windows; elsewhere a build without libcurl fails every request at once: nothing is ever in flight).
    if(Python3_Interpreter_FOUND AND (WIN32 OR TARGET CURL::libcurl))
      sculptforge_runner(SF_QUIT_APP sculptforge)
      add_test(NAME ui_quit_during_request COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/quit_during_request.py
               --app ${SF_QUIT_APP} --runs 10 --tls --out ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/quit_during_request)
      set_tests_properties(ui_quit_during_request PROPERTIES LABELS ui TIMEOUT 300)
    endif()
    sculptforge_ui_test(look_custom_colours_1440 look_custom_colours --size 1440x900) # Custom colours' shots
    sculptforge_ui_test(look_custom_colours_2880 look_custom_colours --size 2880x1800)
    sculptforge_ui_test(tooltip_shortcut_keys_1440 tooltip_shortcut_keys --size 1440x900) # the key in a tooltip, shots at both sizes
    sculptforge_ui_test(tooltip_shortcut_keys_2880 tooltip_shortcut_keys --size 2880x1800)
    sculptforge_ui_test(cut_split_1440 cut_split --size 1440x900) # Cut > Split: the mode in the tray and a line across the Part, shots at both sizes
    sculptforge_ui_test(cut_split_2880 cut_split --size 2880x1800)
    sculptforge_ui_test(parts_list_no_jump_1440 parts_list_no_jump --size 1440x900) # the Parts list stays put under a click, shots at both sizes
    sculptforge_ui_test(parts_list_no_jump_2880 parts_list_no_jump --size 2880x1800)
    sculptforge_ui_test(symmetry_line_1440 symmetry_line --size 1440x900) # View > Show symmetry line, shots at both sizes
    sculptforge_ui_test(symmetry_line_2880 symmetry_line --size 2880x1800)
    sculptforge_ui_test(tray_section_jump_1440 tray_section_jump --size 1440x900) # a header click that closes a section above keeps it in view, shots at both sizes
    sculptforge_ui_test(tray_section_jump_2880 tray_section_jump --size 2880x1800)
    sculptforge_ui_test(export_active_part_only_1440 export_active_part_only --size 1440x900) # File > Active Part only, shots at both sizes
    sculptforge_ui_test(export_active_part_only_2880 export_active_part_only --size 2880x1800)
    sculptforge_ui_test(usd_watch_1440 usd_watch --size 1440x900) # File > Watch USD file, shots at both sizes
    sculptforge_ui_test(usd_watch_2880 usd_watch --size 2880x1800)
    sculptforge_ui_test(usd_watch_streamlined_1440 usd_watch_streamlined --size 1440x900)
    sculptforge_ui_test(usd_watch_streamlined_2880 usd_watch_streamlined --size 2880x1800)
    sculptforge_ui_test(tab_one_shelf_1440 tab_one_shelf --size 1440x900) # Tab over a shelf hides that shelf only
    sculptforge_ui_test(tab_one_shelf_2880 tab_one_shelf --size 2880x1800)
    sculptforge_ui_test(tab_shelf_combo_1440 tab_shelf_combo --size 1440x900) # each shelf hides and shows on its own, any combination
    sculptforge_ui_test(tab_shelf_combo_2880 tab_shelf_combo --size 2880x1800)
    sculptforge_ui_test(tab_shelf_contrast_1440 tab_shelf_contrast --size 1440x900) # the hidden-shelf tabs, both layouts, dark + light
    sculptforge_ui_test(tab_shelf_contrast_2880 tab_shelf_contrast --size 2880x1800)
    sculptforge_ui_test(edge_lone_half_1920 edge_lone_half --size 1920x1080) # the Timeline tab at the bottom, the lone brushes line (a 0.16.8 report)
    sculptforge_ui_test(split_view_1440 split_view --size 1440x900) # View > Split view: both panes, the divider, the chips
    sculptforge_ui_test(split_view_2880 split_view --size 2880x1800)
    sculptforge_ui_test(export_fbx_plain_1440 export_fbx_plain --size 1440x900) # File > Export FBX... beside the Unreal export
    sculptforge_ui_test(export_fbx_plain_2880 export_fbx_plain --size 2880x1800)
    sculptforge_ui_test(quickmenu_xray_slider_1440 quickmenu_xray_slider --size 1440x900) # the Quick Menu's See-through slider
    sculptforge_ui_test(quickmenu_xray_slider_2880 quickmenu_xray_slider --size 2880x1800)
    sculptforge_ui_test(quickmenu_symmetry_1440 quickmenu_symmetry --size 1440x900) # the Quick Menu's X Y Z R switches
    sculptforge_ui_test(quickmenu_symmetry_2880 quickmenu_symmetry --size 2880x1800)
    sculptforge_ui_test(help_search_shots_1440 help_search_shots --size 1440x900) # Search help: the right-click menu and Help with results, the empty state, touch
    sculptforge_ui_test(help_search_shots_2880 help_search_shots --size 2880x1800)
    sculptforge_ui_test(alpha_library_1440 alpha_library --size 1440x900) # the alpha catalogue: families, favourites, the Library tab
    sculptforge_ui_test(alpha_library_2880 alpha_library --size 2880x1800)
    sculptforge_ui_test(alpha_search_focus_1440 alpha_search_focus --size 1440x900) # opening an alpha list: typing searches, one Esc closes
    sculptforge_ui_test(alpha_search_focus_2880 alpha_search_focus --size 2880x1800)
    sculptforge_ui_test(curve_edit_1440 curve_edit --size 1440x900) # standalone curves: Points, Straight / Smooth, gizmo on points
    sculptforge_ui_test(curve_edit_2880 curve_edit --size 2880x1800)
    sculptforge_ui_test(tube_curve_polish_1440 tube_curve_polish --size 1440x900) # Points turns the view, select all / grow / shrink, Thickness
    sculptforge_ui_test(tube_curve_polish_2880 tube_curve_polish --size 2880x1800)
    sculptforge_ui_test(tube_keep_curve_1440 tube_keep_curve --size 1440x900) # Bake keeps the curve, Edit curve, Back to the tube, Ring round model
    sculptforge_ui_test(tube_keep_curve_2880 tube_keep_curve --size 2880x1800)
    sculptforge_ui_test(tube_edit_controls_1440 tube_edit_controls --size 1440x900) # Set radius, Repeat Rotate X/Y/Z + Vary, Bake low-poly quads
    sculptforge_ui_test(tube_edit_controls_2880 tube_edit_controls --size 2880x1800)
    sculptforge_ui_test(tube_spiral_1440 tube_spiral --size 1440x900) # Spiral: whole / start and end / each point, Subdivide
    sculptforge_ui_test(tube_spiral_2880 tube_spiral --size 2880x1800)
    sculptforge_ui_test(screencast_keys_1440 screencast_keys --size 1440x900) # Screencast keys: the stack of pressed keys, text fields hidden
    sculptforge_ui_test(screencast_keys_2880 screencast_keys --size 2880x1800)
    sculptforge_ui_test(curve_from_edges_1440 curve_from_edges --size 1440x900) # curves part 3: Curve from Edges, Fit Smooth
    sculptforge_ui_test(curve_from_edges_2880 curve_from_edges --size 2880x1800)
    sculptforge_ui_test(color_material_entries_1440 color_material_entries --size 1440x900) # Color > Material rows before any channel is on
    sculptforge_ui_test(color_material_entries_2880 color_material_entries --size 2880x1800)
    sculptforge_ui_test(color_panel_layers_1440 color_panel_layers --size 1440x900) # Color > Layers: the compact paint layer list
    sculptforge_ui_test(color_panel_layers_2880 color_panel_layers --size 2880x1800)
    sculptforge_ui_test(qremesh_keeps_uv_1440 qremesh_keeps_uv --size 1440x900) # Quad Remesh keeps the UV map: the UV Editor before and after
    sculptforge_ui_test(qremesh_keeps_uv_2880 qremesh_keeps_uv --size 2880x1800)
    sculptforge_ui_test(qremesh_fuse_overlap_1440 qremesh_fuse_overlap --size 1440x900) # Fuse Overlapping Pieces: a kitbash as one quad shell
    sculptforge_ui_test(qremesh_fuse_overlap_2880 qremesh_fuse_overlap --size 2880x1800)
    sculptforge_ui_test(texture_16k_gate_1440 texture_16k_gate --size 1440x900) # the greyed 16K size choice
    sculptforge_ui_test(texture_16k_gate_2880 texture_16k_gate --size 2880x1800)
    sculptforge_ui_test(local_symmetry_turned_1440 local_symmetry_turned --size 1440x900) # Local symmetry on a turned head: counts and the Reset button
    sculptforge_ui_test(local_symmetry_turned_2880 local_symmetry_turned --size 2880x1800)
    sculptforge_ui_test(mirror_all_parts_1440 mirror_all_parts --size 1440x900) # Symmetry > Mirror with Visible Parts: the Eyes follow the head
    sculptforge_ui_test(mirror_all_parts_2880 mirror_all_parts --size 2880x1800)
    sculptforge_ui_test(mirror_copy_apart_1440 mirror_copy_apart --size 1440x900) # Mirror Copy posed apart: Follow, Re-mirror, a stroke on the turned copy
    sculptforge_ui_test(mirror_copy_apart_2880 mirror_copy_apart --size 2880x1800)
    sculptforge_ui_test(local_symmetry_every_brush_1440 local_symmetry_every_brush --size 1440x900) # Local symmetry with every brush
    sculptforge_ui_test(local_symmetry_every_brush_2880 local_symmetry_every_brush --size 2880x1800)
    sculptforge_ui_test(local_axes_pre_turned_1440 local_axes_pre_turned --size 1440x900) # a head already turned: Set local axes, and the saved axes
    sculptforge_ui_test(local_axes_pre_turned_2880 local_axes_pre_turned --size 2880x1800)
    sculptforge_ui_test(color_panel_layers_menu_1440 color_panel_layers_menu --size 1440x900)
    sculptforge_ui_test(color_panel_layers_menu_2880 color_panel_layers_menu --size 2880x1800)
    sculptforge_ui_test(color_panel_layers_classic_1440 color_panel_layers_classic --size 1440x900) # off in the Classic layout
    sculptforge_ui_test(color_panel_layers_classic_2880 color_panel_layers_classic --size 2880x1800)
    sculptforge_ui_test(fill_effect_slider_keeps_1440 fill_effect_slider_keeps --size 1440x900)
    sculptforge_ui_test(fill_effect_slider_keeps_2880 fill_effect_slider_keeps --size 2880x1800)
    sculptforge_ui_test(scatter_1440 scatter --size 1440x900) # Tool > Scatter, its live redo and Separate Parts over 500
    sculptforge_ui_test(scatter_2880 scatter --size 2880x1800)
    sculptforge_ui_test(floor_grid_fixed_1440 floor_grid_fixed --size 1440x900) # View > Display > Floor grid at Y=0
    sculptforge_ui_test(floor_grid_fixed_2880 floor_grid_fixed --size 2880x1800)
    sculptforge_ui_test(part_reorder_1440 part_reorder --size 1440x900) # drag a Part row between rows / onto a folder (member request)
    sculptforge_ui_test(part_reorder_2880 part_reorder --size 2880x1800)
    sculptforge_ui_test(parts_numbered_duplicates_1440 parts_numbered_duplicates --size 1440x900) # Head.01, Head.02 in the Parts list
    sculptforge_ui_test(parts_numbered_duplicates_2880 parts_numbered_duplicates --size 2880x1800)
    sculptforge_ui_test(parts_eye_multi_1440 parts_eye_multi --size 1440x900) # drag down the eyes, Alt+click solo
    sculptforge_ui_test(parts_eye_multi_2880 parts_eye_multi_2x --size 2880x1800)
    sculptforge_ui_test(parts_eye_multi_scaled_1440 parts_eye_multi_scaled --size 1440x900) # the same drag at Menu size 85%
    sculptforge_ui_test(parts_solo_sticky_1440 parts_solo_sticky --size 1440x900) # Solo follows the Part picked; Exit Solo chip; Alt+S
    sculptforge_ui_test(parts_solo_sticky_2880 parts_solo_sticky --size 2880x1800)
    sculptforge_ui_test(parts_solo_chip_note_1440 parts_solo_chip_note --size 1440x900) # the chip clears the symmetry note and the update banner
    sculptforge_ui_test(parts_solo_chip_note_2880 parts_solo_chip_note --size 2880x1800)
    sculptforge_ui_test(parts_solo_chip_note_ipad parts_solo_chip_note --size 2388x1668)
    sculptforge_ui_test(parts_solo_chip_note_phone parts_solo_chip_note --size 1080x2400)
    sculptforge_ui_test(parts_solo_chip_banner_1440 parts_solo_chip_banner --size 1440x900)
    sculptforge_ui_test(parts_solo_chip_banner_2880 parts_solo_chip_banner --size 2880x1800)
    sculptforge_ui_test(stop_at_mesh_depth_1440 stop_at_mesh_depth --size 1440x900) # Crease Line ten laps over one line: no sawtooth; Stop at mesh depth
    sculptforge_ui_test(stop_at_mesh_depth_2880 stop_at_mesh_depth --size 2880x1800)
    sculptforge_ui_test(surface_distance_1440 surface_distance --size 1440x900) # Brush > Surface distance: the row in both setups, on and off, a Move and an Elastic Grab stroke with it on
    sculptforge_ui_test(surface_distance_2880 surface_distance --size 2880x1800)
    sculptforge_ui_test(visible_surface_only_1440 visible_surface_only --size 1440x900) # Brush > Visible surface only: the row in both setups, on and off
    sculptforge_ui_test(visible_surface_only_2880 visible_surface_only --size 2880x1800)
    sculptforge_ui_test(blend_across_parts_1440 blend_across_parts --size 1440x900) # Brush > Blend across Parts: the row, a fillet, a merge
    sculptforge_ui_test(blend_across_parts_2880 blend_across_parts --size 2880x1800)
    sculptforge_ui_test(mask_zoom_hint_1440 mask_zoom_hint --size 1440x900) # Ctrl+drag on the background zooms with nothing masked: the note, once
    sculptforge_ui_test(mask_zoom_hint_2880 mask_zoom_hint --size 2880x1800)
    sculptforge_ui_test(gizmo_reorient_1440 gizmo_reorient --size 1440x900)
    sculptforge_ui_test(gizmo_reorient_2880 gizmo_reorient --size 2880x1800)
    sculptforge_ui_test(gizmo_pivot_menu_1440 gizmo_pivot_menu --size 1440x900)
    sculptforge_ui_test(gizmo_pivot_menu_2880 gizmo_pivot_menu --size 2880x1800)
    sculptforge_ui_test(gizmo_reorient_720 gizmo_reorient --size 1280x720) # the panel with Reset gizmo orientation and the pivot menu, not crowded
    sculptforge_ui_test(gizmo_pick_clarity_1440 gizmo_pick_clarity --size 1440x900)
    sculptforge_ui_test(gizmo_pick_clarity_2880 gizmo_pick_clarity --size 2880x1800)
    sculptforge_ui_test(gizmo_ortho_view_ring_1440 gizmo_ortho_view_ring --size 1440x900) # Rotate: facing ring + view ring, ortho/perspective, Front/Top/Side
    sculptforge_ui_test(gizmo_ortho_view_ring_2880 gizmo_ortho_view_ring --size 2880x1800)
    sculptforge_ui_test(gizmo_edge_on_hint_1440 gizmo_edge_on_hint --size 1440x900) # All: the faint edge-on ring says why it is no handle
    sculptforge_ui_test(gizmo_edge_on_hint_2880 gizmo_edge_on_hint --size 2880x1800)
    sculptforge_ui_test(gizmo_all_ortho_axes_1440 gizmo_all_ortho_axes --size 1440x900) # All, several Parts, Front/Side/Top: every axis has a handle
    sculptforge_ui_test(gizmo_all_ortho_axes_2880 gizmo_all_ortho_axes --size 2880x1800)
    sculptforge_ui_test(gizmo_all_arrows_outside_1440 gizmo_all_arrows_outside --size 1440x900) # All: the option Arrows outside, grabbing follows the drawing
    sculptforge_ui_test(gizmo_all_arrows_outside_2880 gizmo_all_arrows_outside --size 2880x1800)
    sculptforge_ui_test(gizmo_pivot_follows_1440 gizmo_pivot_follows --size 1440x900) # a Move drag carries the pivot with the Part, mid-drag and after
    sculptforge_ui_test(gizmo_pivot_follows_2880 gizmo_pivot_follows --size 2880x1800)
    sculptforge_ui_test(gizmo_copy_drag_modes_1440 gizmo_copy_drag_modes --size 1440x900) # Ctrl+drag a handle copies in every stroke mode, and a Tube Part
    sculptforge_ui_test(gizmo_copy_drag_modes_2880 gizmo_copy_drag_modes --size 2880x1800)
    sculptforge_ui_test(gizmo_appearance_1440 gizmo_appearance --size 1440x900) # All: the outer scale ring, and the gizmo's look (size, lines, opacity, fade)
    sculptforge_ui_test(gizmo_appearance_2880 gizmo_appearance --size 2880x1800)
    sculptforge_ui_test(gizmo_all_ortho_boolean_1440 gizmo_all_ortho_boolean --size 1440x900) # the same in a scene with Boolean previews
    sculptforge_ui_test(gizmo_all_ortho_boolean_2880 gizmo_all_ortho_boolean --size 2880x1800)
    sculptforge_ui_test(gizmo_ortho_move_scale_1440 gizmo_ortho_move_scale --size 1440x900) # Move / Scale: the axis at the viewer keeps its arrow
    sculptforge_ui_test(gizmo_ortho_move_scale_2880 gizmo_ortho_move_scale --size 2880x1800)
    sculptforge_ui_test(gizmo_symmetry_sides_1440 gizmo_symmetry_sides --size 1440x900) # X symmetry, pivot on the plane: per side
    sculptforge_ui_test(gizmo_symmetry_sides_2880 gizmo_symmetry_sides --size 2880x1800)
    sculptforge_ui_test(orientation_widget_1440 orientation_widget --size 1440x900) # Draw > Camera > Corner gizmo > Orientation
    sculptforge_ui_test(orientation_widget_2880 orientation_widget --size 2880x1800)
    sculptforge_ui_test(guide_window_look_1440 guide_window_look --size 1440x900) # the guide's Learn edge, strip and surface
    sculptforge_ui_test(guide_window_look_2880 guide_window_look --size 2880x1800)
    sculptforge_ui_test(guide_window_look_800 guide_window_look --size 800x1280)
    sculptforge_ui_test(prefs_updates_1440 prefs_updates --size 1440x900) # the installer's update-check box lands on this switch
    sculptforge_ui_test(prefs_updates_2880 prefs_updates --size 2880x1620)
    sculptforge_ui_test(timelapse_failure_1440 timelapse_failure --size 1440x900) # the missing-ffmpeg dialog
    sculptforge_ui_test(timelapse_failure_2880 timelapse_failure --size 2880x1800)
    sculptforge_ui_test(turntable_window_1440 turntable_window --size 1440x900) # File > Export > Turntable video...: the window, GIF note, no ffmpeg
    sculptforge_ui_test(turntable_window_2880 turntable_window --size 2880x1800)
    sculptforge_ui_test(turntable_window_phone turntable_window --size 1080x2424) # never wider than the screen: lines wrap, rows of choices break
    sculptforge_ui_test(turntable_no_ffmpeg_1440 turntable_no_ffmpeg --size 1440x900) # no ffmpeg: the system's MP4, else the steps + PNG frames
    sculptforge_ui_test(turntable_no_ffmpeg_2880 turntable_no_ffmpeg --size 2880x1800)
    sculptforge_ui_test(turntable_no_ffmpeg_phone turntable_no_ffmpeg_phone --size 1080x2340) # de, upright phone: Close stays on screen
    sculptforge_ui_test(turntable_no_ffmpeg_phone_ru turntable_no_ffmpeg_phone_ru --size 1080x2340)
    sculptforge_ui_test(keep_strokes_editable_checkbox_1440 keep_strokes_editable_checkbox --size 1440x900)
    sculptforge_ui_test(keep_strokes_editable_checkbox_2880 keep_strokes_editable_checkbox --size 2880x1800)
    sculptforge_ui_test(undo_no_replay_lod_1440 undo_no_replay_lod --size 1440x900) # gh#184: the view after undo + a stroke
    sculptforge_ui_test(undo_no_replay_lod_2880 undo_no_replay_lod --size 2880x1800)
    sculptforge_ui_test(generate_candidates_1440 generate_candidates --size 1440x900) # Generate 3D's Result choice + the AI tag (0.14)
    sculptforge_ui_test(generate_candidates_2880 generate_candidates --size 2880x1800)
    sculptforge_ui_test(remesh_quickmenu_1440 remesh_quickmenu --size 1440x900) # the Quick Menu's remesh row (0.14.0)
    sculptforge_ui_test(remesh_quickmenu_2880 remesh_quickmenu --size 2880x1800)
    sculptforge_ui_test(quickmenu_view_toggles_1440 quickmenu_view_toggles --size 1440x900) # X-Ray, Cursor, PBR in the Quick Menu
    sculptforge_ui_test(quickmenu_view_toggles_2880 quickmenu_view_toggles --size 2880x1800)
    sculptforge_ui_test(remesh_after_stroke_levels_1440 remesh_after_stroke_levels --size 1440x900) # the levels confirm after a stretching stroke (0.15)
    sculptforge_ui_test(remesh_after_stroke_levels_2880 remesh_after_stroke_levels --size 2880x1800)
    sculptforge_ui_test(remesh_after_stroke_keeps_hidden_1440 remesh_after_stroke_keeps_hidden --size 1440x900) # #244: Hide Outside survives the remesh
    sculptforge_ui_test(remesh_after_stroke_keeps_hidden_2880 remesh_after_stroke_keeps_hidden --size 2880x1800)
    # (gh#184, the stroke thread: settings read once at startup, so these run cold with their environment set here)
    sculptforge_ui_test(async_stroke_undo_view_1440 async_stroke_undo_view --size 1440x900)
    sculptforge_ui_test(async_stroke_undo_view_2880 async_stroke_undo_view --size 2880x1800)
    set_tests_properties(ui_async_stroke_undo_view ui_async_stroke_undo_view_1440 ui_async_stroke_undo_view_2880 PROPERTIES
                         ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=100")
    # (any widen splits over two frames here, whatever this computer's speed; tests/ui/micro_widen_live_stroke.sfui)
    set_tests_properties(ui_micro_widen_live_stroke PROPERTIES ENVIRONMENT "SF_WIDEN_SPLIT_MS=0")
    # (the remark under the Quad Remesh button after every good remesh: tests/ui/qremesh_lost_tip_note.sfui)
    sculptforge_ui_test(qremesh_lost_tip_note_1440 qremesh_lost_tip_note --size 1440x900)
    sculptforge_ui_test(qremesh_lost_tip_note_2880 qremesh_lost_tip_note --size 2880x1800)
    set_tests_properties(ui_qremesh_lost_tip_note ui_qremesh_lost_tip_note_1440 ui_qremesh_lost_tip_note_2880 PROPERTIES
                         ENVIRONMENT "SF_QR_SHOW_LOST_TIP_NOTE=1")
    # Every way to save, 1, 2, 3 and 5 strokes waiting: the file is the window. (No dab dropped: a slow runner thinned
    # the waiting ones out, and the stroke was done before the script looked whether it was still draining.)
    foreach(way command ctrl_s button save_as visible export background)
      set_tests_properties(ui_save_waits_${way} PROPERTIES ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=20;SF_STROKE_BACKLOG=0")
    endforeach()
    # Each start-up step is named when it is reached, in order, in the real app (StartupTimes.h). (The variable is set here too: on
    # Windows ctest starts the app itself, without warm_ui.py; and a line may end in \r\n there.)
    set_tests_properties(ui_startup_steps PROPERTIES ENVIRONMENT "SF_STARTUP_TIMES=1" PASS_REGULAR_EXPRESSION
                         "startup [^\n]*: main\r?\n.*startup [^\n]*: SDL video\r?\n.*startup [^\n]*: window\r?\n.*startup [^\n]*: GL context\r?\n.*OpenGL .*startup [^\n]*: running\r?\n"
                         FAIL_REGULAR_EXPRESSION "FAIL;timed out;crashed")
    # A wait_idle that fails names the job that still runs and since when: one is held busy, and the line has that one and no other.
    set_tests_properties(ui_still_busy_names PROPERTIES PASS_REGULAR_EXPRESSION
                         "still_busy_names.sfui:[0-9]+: still busy after 0.5 s [(][0-9]+ frames, [0-9.]+ s by the clock[)]: library scan for [0-9.]+ s\r?\n")
    set_tests_properties(ui_save_question_strokes ui_save_after_panel_ended_stroke PROPERTIES ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=40")
    # (The first dab hangs: with the third, a slow runner saved before the stroke thread had come to it, and the app rightly placed the rest itself.)
    set_tests_properties(ui_save_stuck_stroke PROPERTIES ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_HANG_AT=1;SF_SETTLE_LIMIT_S=1")
    # (150 ms a dab: a save that waits a tenth of a second never sees a batch end; 3 s a batch is this test's limit, far above any batch of its stroke)
    set_tests_properties(ui_save_after_stuck PROPERTIES ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=150;SF_STROKE_BACKLOG=0;SF_SETTLE_LIMIT_S=3")
    set_tests_properties(ui_open_heavy_card PROPERTIES ENVIRONMENT "SF_HEAVY_OPEN_MB=0;SF_HEAVY_OPEN_FRAMES=40;SF_HEAVY_OPEN_MS=600000")
    # (draft strokes leave every dab's normals to the end; 40 ms a dab, so that dabs are still waiting when the pen lifts)
    set_tests_properties(ui_stroke_end_leaves_nothing PROPERTIES
                         ENVIRONMENT "SF_PREDICTIVE_STROKE=1;SF_DRAFT_STROKE=1;SF_DAB_DELAY_MS=40;SF_STROKE_BACKLOG=0")
    # (the brush search's list in steps of 0.2 ms, about a hundred frames: the stroke begins before it is ready)
    set_tests_properties(ui_stroke_before_brush_list PROPERTIES
                         ENVIRONMENT "SF_BRUSH_LIST_MS=0.2;SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=25;SF_STROKE_BACKLOG=0")
    set_tests_properties(ui_timeline_stroke_end PROPERTIES ENVIRONMENT "SF_BACKGROUND_DABS=1")
    set_tests_properties(ui_undo_first_stroke PROPERTIES
                         ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=100")
    set_tests_properties(ui_async_stroke_press_waits PROPERTIES
                         ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=40")
    set_tests_properties(ui_held_picture_steps ui_held_picture_steps_wide ui_held_picture_steps_mesh ui_held_clay_deep ui_held_clay_deep_mesh PROPERTIES # (any model counts as heavy)
                         ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=40;SF_STROKE_BACKLOG=0;SF_SCREEN_FIRST_VERTICES=1000;SF_PICTURE_SOFTWARE=1")
    set_tests_properties(ui_async_stroke_press_pen ui_async_stroke_press_alt ui_async_stroke_press_ctrl PROPERTIES # (slow enough that the pen / key is up first)
                         ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=100;SF_STROKE_BACKLOG=0") # (the reference unthinned, as the replay is)
    set_tests_properties(ui_held_press_view ui_held_press_brush ui_stroke_end_view ui_mode_switch_keeps_stroke ui_waiting_stroke_switches PROPERTIES # (the reference unthinned; 80 to 130 dabs, 2 to 4 s of waiting dabs)
                         ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=25;SF_STROKE_BACKLOG=0")
    set_tests_properties(ui_layer_weight_ends_stroke ui_layer_weight_zero_ends_stroke ui_layer_weight_low_ends_stroke ui_layer_play_ends_stroke ui_layer_delete_ends_stroke ui_face_weight_ends_stroke ui_face_take_waits_for_stroke PROPERTIES # (no dab dropped: the late stroke is the reference's)
                         ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=25;SF_STROKE_BACKLOG=0")
    set_tests_properties(ui_backface_culling_waits PROPERTIES # (every dab placed, slowly enough that the box is ticked while they wait)
                         ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=100;SF_STROKE_BACKLOG=0")
    set_tests_properties(ui_async_stroke_undo PROPERTIES
                         ENVIRONMENT "SF_TRIANGLE_BUDGET=40000;SF_STILL_FRAME_MS=0.001;SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=40")
    set_tests_properties(ui_cavity_copies PROPERTIES ENVIRONMENT "SF_BACKGROUND_DABS=1;SF_DAB_DELAY_MS=40") # (a vertex's GPU copies, tests/ui/cavity_copies.sfui)
    sculptforge_ui_test(keep_strokes_editable_checkbox_tablet keep_strokes_editable_checkbox --size 1024x768)
    sculptforge_ui_test(primitives_kit_1440 primitives_kit --size 1440x900) # Parts > Append primitive settings, Solidify
    sculptforge_ui_test(primitives_kit_2880 primitives_kit --size 2880x1800)
    sculptforge_ui_test(panel_strips_1440 panel_strips --size 1440x900) # Tool > Parts > Extract > Panel strips
    sculptforge_ui_test(panel_strips_2880 panel_strips --size 2880x1800)
    sculptforge_ui_test(part_array_1440 part_array --size 1440x900) # Parts > Array: radial, linear, grid; Apply, Merge
    sculptforge_ui_test(part_array_2880 part_array --size 2880x1800)
    sculptforge_ui_test(glass_array_1440 glass_array --size 1440x900) # an arrayed glass Part: every copy draws as glass
    sculptforge_ui_test(glass_array_2880 glass_array --size 2880x1800)
    sculptforge_ui_test(primitives_pack_1440 primitives_pack --size 1440x900) # the shape pack: each kind, its icon, its settings
    sculptforge_ui_test(primitives_pack_2880 primitives_pack --size 2880x1800)
    sculptforge_ui_test(figure_pose_gizmo_1440 figure_pose_gizmo --size 1440x900) # Pose all Parts: the Pose Mesh detail slider, the Gizmo through masks
    sculptforge_ui_test(figure_pose_gizmo_2880 figure_pose_gizmo --size 2880x1800)
    sculptforge_ui_test(skeleton_pose_1440 skeleton_pose --size 1440x900) # Pose with a skeleton: pick a joint, turn it, apply
    sculptforge_ui_test(skeleton_pose_2880 skeleton_pose --size 2880x1800)
    sculptforge_ui_test(skeleton_bind_symmetry_1440 skeleton_bind_symmetry --size 1440x900) # Symmetry follows the bind pose: the mirror dot, the checkbox
    sculptforge_ui_test(skeleton_bind_symmetry_2880 skeleton_bind_symmetry --size 2880x1800)
    sculptforge_ui_test(append_at_origin_1440 append_at_origin --size 1440x900) # Parts > Append > Place at origin
    sculptforge_ui_test(append_at_origin_2880 append_at_origin --size 2880x1800)
    sculptforge_ui_test(append_at_origin_classic_1440 append_at_origin_classic --size 1440x900)
    sculptforge_ui_test(append_at_origin_classic_2880 append_at_origin_classic --size 2880x1800)
    sculptforge_ui_test(render_lights_1440 render_lights --size 1440x900) # Material > Light > Lights, Shadow strength
    sculptforge_ui_test(render_lights_2880 render_lights --size 2880x1800)
    sculptforge_ui_test(render_lights_balance_1440 render_lights_balance --size 1440x900) # several lights share one light's exposure
    sculptforge_ui_test(render_lights_balance_2880 render_lights_balance --size 2880x1800)
    sculptforge_ui_test(render_bridge_1440 render_bridge --size 1440x900) # File > Render with... (the Render window)
    sculptforge_ui_test(render_bridge_2880 render_bridge --size 2880x1620)
    if(NOT WIN32) # (the stand-in Blender is a Python script: POSIX only)
      sculptforge_ui_test(render_eevee_1440 render_eevee --size 1440x900) # Eevee in the Render window
      sculptforge_ui_test(render_eevee_2880 render_eevee --size 2880x1620)
    endif()
    # Heavy-mesh and benchmark scripts (tests/perf/*.sfui, e.g. 33M-triangle precision): nightly only (T3).
    file(GLOB SCULPTFORGE_PERF_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/perf/*.sfui)
    foreach(script ${SCULPTFORGE_PERF_TESTS})
      get_filename_component(name ${script} NAME_WE)
      add_test(NAME perf_${name} COMMAND sculptforge --ui-test ${script} --ui-out ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/perf_${name})
      set_tests_properties(perf_${name} PROPERTIES LABELS "ui;nightly" TIMEOUT 3600 RUN_SERIAL TRUE)
    endforeach()
    # End-to-end modelling scenarios (tests/e2e/*.sfui, docs/testing-flow.md "End-to-end"): each is a real artist workflow with
    # numeric asserts. ui_e2e_NAME, labels ui + e2e, so every suite that runs the UI tests runs them: no extra release step.
    # `ctest -L e2e` runs just these. A `# xfail: BUG-ID` line in a script marks a bug whose fix isn't merged yet (XFAIL, XPASS).
    # quit_*.sfui are driven by quit_clean.py (below), not run alone.
    file(GLOB SCULPTFORGE_E2E_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e/*.sfui)
    foreach(script ${SCULPTFORGE_E2E_TESTS})
      get_filename_component(name ${script} NAME_WE)
      if(name MATCHES "^quit_")
        continue()
      endif()
      sculptforge_ui_test(e2e_${name} ../e2e/${name})
      set_tests_properties(ui_e2e_${name} PROPERTIES LABELS "ui;e2e")
    endforeach()
    # The Dynamic-on-a-painted-Part scenario at the shots bar's sizes too (the stills of the paint surviving the stroke).
    foreach(size 1440x900 2880x1800)
      string(REGEX REPLACE "x.*" "" w ${size})
      sculptforge_ui_test(e2e_dynamic_keeps_texture_${w} ../e2e/dynamic_keeps_texture --size ${size})
      set_tests_properties(ui_e2e_dynamic_keeps_texture_${w} PROPERTIES LABELS "ui;e2e")
    endforeach()
    if(NOT WIN32 AND Python3_Interpreter_FOUND AND TARGET sf_fake_splat_tools)
      # Quitting the app, every way, with a trainer child running: nothing outside it is signalled (#183).
      add_test(NAME e2e_quit_clean COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e/quit_clean.py
               $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/e2e_quit_clean)
      set_tests_properties(e2e_quit_clean PROPERTIES LABELS "ui;e2e" TIMEOUT 600 ENVIRONMENT
        "SCULPTFORGE_BRUSH=$<TARGET_FILE:sf_fake_splat_tools>;SCULPTFORGE_COLMAP=$<TARGET_FILE:sf_fake_splat_tools>;SCULPTFORGE_FFMPEG=$<TARGET_FILE:sf_fake_splat_tools>")
    endif()
    # The render matrix (tests/render_matrix, docs/testing-flow.md): the model is drawn in every shading mode on every mesh path,
    # the over-the-GPU-limit ones included. Label t0: it is in the T0 set whenever the app or its renderer changes.
    sculptforge_ui_test(render_matrix ../render_matrix/matrix)
    set_tests_properties(ui_render_matrix PROPERTIES LABELS "ui;t0" TIMEOUT 180 RUN_SERIAL TRUE) # 12-27: beside two core shards 180 s was not enough (47 s alone)
    # The same cells on the OpenGL ES 3.0 tier (iPad; gl::es30Tier, src/render/GL.cpp): buffer textures as 2D stand-ins, base
    # vertex by attribute offsets, on whatever driver CI has. Its own process (the tier is chosen when GL loads, so never warm).
    add_test(NAME ui_render_matrix_es30 COMMAND sculptforge --ui-test ${CMAKE_CURRENT_SOURCE_DIR}/tests/render_matrix/matrix.sfui
             --ui-out ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/render_matrix_es30)
    set_tests_properties(ui_render_matrix_es30 PROPERTIES LABELS "ui;t0" TIMEOUT 180 RUN_SERIAL TRUE ENVIRONMENT "SF_GLES_LEVEL=300")
    # Nightly, on the PC's real GPU: the benchmark scenes (a plain mesh and a micro level) drawn in every shading mode, failing when the
    # model is not in the picture (SF_BENCH_RENDER_CHECK, src/app/Bench.cpp). The same cells as the matrix, at size.
    add_test(NAME render_check_gpu COMMAND sculptforge --bench --bench-view --bench-sizes 1 --bench-no-project
             --bench-out ${CMAKE_CURRENT_BINARY_DIR}/render_check_gpu.md)
    add_test(NAME render_check_gpu_micro COMMAND sculptforge --bench --bench-view --bench-micro --bench-sizes 2 --bench-no-project
             --bench-out ${CMAKE_CURRENT_BINARY_DIR}/render_check_gpu_micro.md)
    set_tests_properties(render_check_gpu render_check_gpu_micro PROPERTIES LABELS "ui;nightly" TIMEOUT 900 RUN_SERIAL TRUE
                         ENVIRONMENT "SF_BENCH_RENDER_CHECK=1;GALLIUM_THREAD=0")
    # GALLIUM_THREAD=0: Mesa 25.2.8's threaded buffer path over D3D12 (the PC's WSL; Windows on ARM) removes the device ("D3D12: Removing
    # Device") on the first big orbit frames of render_check_gpu's 1M-triangle mesh and then segfaults inside the driver's own draw
    # call, so no reset check of ours can get in first (11-29: red in every PC run since 11-13; 3 of 3 runs pass with it off, every run failed with it
    # on; the micro strokes had the same cause on 11-17, render/BufferUpload.h). It only switches off Mesa's own thread: other drivers
    # ignore it.
    # --ui-test x.sfui --record out.mp4: the before/after clips of bug fixes (needs ffmpeg + ffprobe, else the test skips: exit 77).
    if(NOT WIN32 AND Python3_Interpreter_FOUND)
      add_test(NAME e2e_record_clip COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e/record_clip.py
               $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/record_clip.sfui ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/e2e_record_clip)
      set_tests_properties(e2e_record_clip PROPERTIES LABELS "ui;e2e" TIMEOUT 300 SKIP_RETURN_CODE 77)
    endif()
    # Splat training (also started by a phone scan) runs the fake Brush / COLMAP / ffmpeg.
    sculptforge_ui_test(splat_train_1440 splat_train --size 1440x900) # the tool prompts and the progress overlay (shots)
    sculptforge_ui_test(splat_train_2880 splat_train --size 2880x1800)
    foreach(t ui_splat_train ui_splat_train_1440 ui_splat_train_2880 ui_phone_link)
      if(TEST ${t})
        set_tests_properties(${t} PROPERTIES ENVIRONMENT
          "SCULPTFORGE_BRUSH=$<TARGET_FILE:sf_fake_splat_tools>;SCULPTFORGE_COLMAP=$<TARGET_FILE:sf_fake_splat_tools>;SCULPTFORGE_FFMPEG=$<TARGET_FILE:sf_fake_splat_tools>;SF_FAKE_SPLAT_TOOLS=$<TARGET_FILE:sf_fake_splat_tools>")
      endif()
    endforeach()
    # The hardware profile panel with a real calibration (tests/ui/hardware_profile.sfui).
    if(TEST ui_hardware_profile)
      set_tests_properties(ui_hardware_profile PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1")
    endif()
    # Hardware tiers: the first-run card, the tier chip, Turbo, the panel (tests/ui/hardware_tier.sfui).
    # Also at 2880 px wide, so the 200 % top bar has room for the chip and the bolt (the shots show them).
    sculptforge_ui_test(hardware_tier_panel_1440 hardware_tier_panel --size 1440x900) # the tier's panel (shots)
    sculptforge_ui_test(hardware_tier_panel_2880 hardware_tier_panel --size 2880x1800)
    sculptforge_ui_test(hardware_tier_2880 hardware_tier --size 2880x1620)
    sculptforge_ui_test(first_run_modal_order_2880 first_run_modal_order --size 2880x1620)
    # Every dismiss control of the first-run and after-update screens is finger sized (>= 44 px): iPad both ways up, a phone upright.
    sculptforge_ui_test(touch_dismiss_ipad_landscape touch_dismiss --size 1366x1024)
    sculptforge_ui_test(touch_dismiss_ipad_portrait touch_dismiss --size 1024x1366)
    sculptforge_ui_test(touch_dismiss_phone touch_dismiss --size 390x844)
    sculptforge_ui_test(touch_dismiss_appeal_landscape touch_dismiss_appeal --size 1366x1024)
    sculptforge_ui_test(touch_dismiss_appeal_portrait touch_dismiss_appeal --size 1024x1366)
    # The first-run cards are a sheet on a phone: every control inside the window, at least 44 px, Not now / Close / Maybe later work.
    sculptforge_ui_test(touch_phone_cards_390 touch_phone_cards --size 390x844)
    sculptforge_ui_test(touch_phone_cards_360 touch_phone_cards --size 360x780)
    sculptforge_ui_test(touch_phone_cards_landscape touch_phone_cards --size 844x390)
    # The welcome window on a phone: full-width, text at the touch scale, wrapping rows, Close in view.
    # The Welcome back card after a crash (made up by recovery_card): inside the screen at the shot sizes, and on an upright phone and
    # tablet inside the safe area with both big buttons a finger tall.
    sculptforge_ui_test(recovery_card_1440 recovery_card --size 1440x900)
    sculptforge_ui_test(recovery_card_2880 recovery_card --size 2880x1800)
    sculptforge_ui_test(recovery_card_touch_390 recovery_card_touch --size 390x844)
    sculptforge_ui_test(recovery_card_touch_360 recovery_card_touch --size 360x780)
    sculptforge_ui_test(recovery_card_touch_landscape recovery_card_touch --size 844x390)
    sculptforge_ui_test(recovery_card_tablet_820 recovery_card_tablet --size 820x1180)
    sculptforge_ui_test(touch_phone_welcome_390 touch_phone_welcome --size 390x844)
    sculptforge_ui_test(touch_phone_welcome_360 touch_phone_welcome --size 360x780)
    sculptforge_ui_test(touch_phone_welcome_landscape touch_phone_welcome --size 844x390)
    if(TEST ui_hardware_tier)
      set_tests_properties(ui_hardware_tier ui_hardware_tier_2880 ui_hardware_tier_panel_1440 ui_hardware_tier_panel_2880 PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1;SF_NO_CALIBRATION=1;SF_HW_SIMULATE=high")
    endif()
    # Putting the first-run tier card away: every way, first press, any scale, nothing under it sculpted (#161).
    # The store builds' screens (tests/ui/store: not in the default glob; only a billing build has them, with the desktop
    # stand-in store, which sells instantly and never charges). T0 builds one and runs them with SCULPTFORGE_STORE_OWN off
    # and on (tools/ci/store_t0.sh).
    function(sculptforge_store_test name script size)
      add_test(NAME ui_store_${name} COMMAND sculptforge --ui-test ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui/store/${script}.sfui
               --size ${size} --ui-out ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/store_${name})
      set_tests_properties(ui_store_${name} PROPERTIES LABELS ui TIMEOUT 300 ENVIRONMENT
                           "SF_HW_PROFILE_IN_TESTS=1;SF_NO_CALIBRATION=1;SF_HW_SIMULATE=high;SDL_VIDEO_DRIVER=offscreen")
    endfunction()
    if(SCULPTFORGE_STORE_BILLING)
      # A members-only build's gate and the first-run cards on a phone held upright, the welcome waiting under the gate then
      # every footer button and its X (owner 12-12, iPad TestFlight), and the quick tour's last slide. OFF runs them as
      # released; the app trial and one-time unlock have their own words for the same screens.
      set(_sf_own "")
      if(SCULPTFORGE_STORE_OWN)
        set(_sf_own own_)
      endif()
      set(_sf_first_run store_gate_first_run)
      if(SCULPTFORGE_STORE_OWN)
        set(_sf_first_run own_gate_first_run)
      endif()
      sculptforge_store_test(gate_first_run ${_sf_first_run} 1080x2424)
      foreach(sz 2752x2064 2064x2752 2360x1640 1640x2360 1080x2424)
        sculptforge_store_test(welcome_gate_${sz} ${_sf_own}welcome_gate_ipad ${sz})
      endforeach()
      sculptforge_store_test(quick_tour_trial ${_sf_own}quick_tour_trial 1280x900)
      sculptforge_store_test(quick_tour_trial_used ${_sf_own}quick_tour_trial_used 1280x900)
      if(SCULPTFORGE_STORE_OWN)
        # The app trial and the one-time unlock: the gate's choices, buying, owning, no plans, the trial's
        # start, end and clock, Restore purchases, offline from the remembered entitlement, work kept when the gate closes.
        sculptforge_store_test(own_start_pick own_start_pick 1080x2424)
        sculptforge_store_test(own_second_start own_second_start 2048x2732)
        set_tests_properties(ui_store_own_second_start PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1;SDL_VIDEO_DRIVER=offscreen")
        foreach(flow unlock_gate_options unlock_buy unlock_owned unlock_restore
                     unlock_no_plans unlock_offline_nothing unlock_not_sold unlock_outcomes trial_start trial_start_window trial_over
                     trial_ends_work_kept trial_clock_back trial_restore)
          sculptforge_store_test(${flow} ${flow} 1280x900)
        endforeach()
      else()
        sculptforge_store_test(off_members_only off_members_only 1280x900) # (the unlock and trial on offer change nothing)
      endif()
      # With member sign-in too: a code that says the app is theirs (core/MemberToken.h appOwned) opens the gate only with
      # SCULPTFORGE_STORE_OWN, gives no member perks, and is kept between starts (check_signin_own_kept.py).
      if(SCULPTFORGE_MEMBER_SIGNIN AND SCULPTFORGE_STORE_OWN)
        foreach(flow signin_own signin_return signin_upgrade signin_own_member signin_own_unchecked signin_own_over_member signin_monthly signin_service_older)
          sculptforge_store_test(${flow} ${flow} 1280x900)
        endforeach()
        # A regular check that got no answer says why, with Check again (held a minute); iPad sized (the case came from an iPad Pro).
        foreach(flow signin_check_offline signin_check_limited signin_check_refused signin_check_failed signin_yearly)
          sculptforge_store_test(${flow} ${flow} 2048x2732)
        endforeach()
        # A first sign-in that fails names only what that screen has (Sign in, the code field), one test per reason.
        foreach(flow signin_first_refused signin_first_failed signin_first_limited signin_first_offline)
          sculptforge_store_test(${flow} ${flow} 2048x2732)
        endforeach()
        sculptforge_store_test(signin_first_refused_1440 signin_first_refused 1440x900)
        sculptforge_store_test(signin_first_refused_2880 signin_first_refused 2880x1800)
        sculptforge_store_test(signin_check_offline_1440 signin_check_offline 1440x900)
        sculptforge_store_test(signin_check_offline_2880 signin_check_offline 2880x1800)
        add_test(NAME ui_store_signin_own_kept COMMAND ${Python3_EXECUTABLE}
                 ${CMAKE_CURRENT_SOURCE_DIR}/tests/store_build/check_signin_own_kept.py $<TARGET_FILE:sculptforge>
                 ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/store_signin_own_kept)
        set_tests_properties(ui_store_signin_own_kept PROPERTIES LABELS ui TIMEOUT 300)
      elseif(SCULPTFORGE_MEMBER_SIGNIN)
        sculptforge_store_test(signin_own_off signin_own_off 1280x900)
      endif()
    endif()
    # The gate's words in the flows below: a store build that sells the membership, or the app itself (SCULPTFORGE_STORE_OWN).
    set(SF_GATE_TEXT "SculptForge on this device is for members.")
    set(SF_GATE_START "Start the free trial, then US$4.99 a month##store.monthly")
    set(SF_GATE_LAPSE "env SF_STORE_FAKE_LAPSED 1")
    set(SF_GATE_ENDED "Your membership has ended.")
    if(SCULPTFORGE_STORE_OWN)
      set(SF_GATE_TEXT "Sculpt on this device: try the whole app first, or own it with one payment.")
      set(SF_GATE_START "Try free for 7 days##store.trial")
      set(SF_GATE_LAPSE "store_clock 8")
      set(SF_GATE_ENDED "Your free trial has ended.")
    endif()
    # Android screens both ways up (WxH@dpi: a small, a 420 dpi and a large phone, a 10-inch tablet) and two desktop sizes
    # (@0). The tier card's Got it is whole (every build); a store build's gate answers Restore purchases on screen.
    foreach(shape 720x1280@320 1280x720@320 1080x2424@420 2424x1080@420 1440x3120@560 3120x1440@560 1600x2560@320 2560x1600@320
                  1440x900@0 2880x1800@0)
      string(REGEX MATCH "^(([0-9]+)x([0-9]+))@([0-9]+)$" _ "${shape}")
      set(screen ${CMAKE_MATCH_1})
      set(SF_SCREEN "touch_display ${CMAKE_MATCH_2} ${CMAKE_MATCH_3} ${CMAKE_MATCH_4} fresh")
      if(CMAKE_MATCH_4 EQUAL 0)
        set(SF_SCREEN "touch_display off")
      endif()
      configure_file(tests/ui/android_tier_card.sfui.in ui-scripts/android_tier_card_${screen}.sfui @ONLY)
      add_test(NAME ui_android_tier_card_${screen} COMMAND sculptforge --ui-test ${CMAKE_CURRENT_BINARY_DIR}/ui-scripts/android_tier_card_${screen}.sfui
               --size ${screen} --ui-out ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/android_tier_card_${screen})
      set_tests_properties(ui_android_tier_card_${screen} PROPERTIES LABELS ui TIMEOUT 300 ENVIRONMENT
                           "SF_HW_PROFILE_IN_TESTS=1;SF_NO_CALIBRATION=1;SF_HW_SIMULATE=high")
      if(SCULPTFORGE_STORE_BILLING)
        configure_file(tests/ui/store/gate_restore.sfui.in ui-scripts/gate_restore_${screen}.sfui @ONLY)
        add_test(NAME ui_store_gate_restore_${screen} COMMAND sculptforge --ui-test ${CMAKE_CURRENT_BINARY_DIR}/ui-scripts/gate_restore_${screen}.sfui
                 --size ${screen} --ui-out ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/store_gate_restore_${screen})
        set_tests_properties(ui_store_gate_restore_${screen} PROPERTIES LABELS ui TIMEOUT 300 ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen")
      endif()
    endforeach()
    # A crash's autosave behind a closed gate (cto 12-13): the Welcome back card works (iPad and phone, by finger), and the real
    # app keeps the autosave and goes on offering it across quits (tests/store_build/check_recovery_under_gate.py).
    if(SCULPTFORGE_STORE_BILLING)
      foreach(flow recover_under_gate recover_later_then_member recover_then_lapse)
        configure_file(tests/ui/store/${flow}.sfui.in ui-scripts/${flow}.sfui @ONLY)
      endforeach()
      configure_file(tests/ui/store/recover_card_closed.sfui ui-scripts/recover_card_closed.sfui COPYONLY)
      foreach(flow recover_under_gate recover_later_then_member)
        foreach(sz 2752x2064 1640x2360 1080x2424 2424x1080)
          add_test(NAME ui_store_${flow}_${sz} COMMAND sculptforge --ui-test ${CMAKE_CURRENT_BINARY_DIR}/ui-scripts/${flow}.sfui
                   --size ${sz} --ui-out ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/store_${flow}_${sz})
          set_tests_properties(ui_store_${flow}_${sz} PROPERTIES LABELS ui TIMEOUT 300 ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen")
        endforeach()
      endforeach()
      foreach(flow recover_card_closed recover_then_lapse)
        foreach(sz 2752x2064 1080x2424)
          add_test(NAME ui_store_${flow}_${sz} COMMAND sculptforge --ui-test ${CMAKE_CURRENT_BINARY_DIR}/ui-scripts/${flow}.sfui
                   --size ${sz} --ui-out ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/store_${flow}_${sz})
          set_tests_properties(ui_store_${flow}_${sz} PROPERTIES LABELS ui TIMEOUT 300 ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen")
        endforeach()
      endforeach()
      add_test(NAME ui_store_recover_later_small_1600x720 COMMAND sculptforge --ui-test
               ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui/store/recover_later_small.sfui --size 1600x720
               --ui-out ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/store_recover_later_small_1600x720)
      set_tests_properties(ui_store_recover_later_small_1600x720 PROPERTIES LABELS ui TIMEOUT 300 ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen")
      # Nothing on the membership screen is cut off, in any language, at real phone and iPad sizes: "W H density%" (cto 12-13).
      foreach(device "720 1600 200" "720 1280 200" "1080 2340 300" "1080 2400 300" "1080 2424 262" "1600 720 200" "2424 1080 262"
                     "1488 2266 200" "2266 1488 200" "1640 2360 200" "2064 2752 200" "2752 2064 200")
        separate_arguments(device)
        list(GET device 0 w)
        list(GET device 1 h)
        list(GET device 2 density)
        add_test(NAME ui_store_gate_fit_${w}x${h} COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/store_build/check_gate_fit.py
                 $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/store_gate_fit_${w}x${h} ${w} ${h} ${density})
        set_tests_properties(ui_store_gate_fit_${w}x${h} PROPERTIES LABELS ui TIMEOUT 600)
      endforeach()
      if(UNIX AND NOT APPLE)
        add_test(NAME ui_store_recovery_survives COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/store_build/check_recovery_under_gate.py
                 $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/store_recovery_survives)
        set_tests_properties(ui_store_recovery_survives PROPERTIES LABELS ui TIMEOUT 300)
      endif()
    endif()
    # Behind a closed gate a phone or iPad still saves and exports, through the Save name sheet its own buttons ask
    # (tests/store_build/check_gate_save.py): a store build, and the members' build (sign-in, no store: the same screen).
    if(SCULPTFORGE_STORE_BILLING OR SCULPTFORGE_MEMBER_SIGNIN)
      set(_sf_kind "")
      if(NOT SCULPTFORGE_STORE_BILLING)
        set(_sf_kind signin)
      elseif(SCULPTFORGE_STORE_OWN)
        set(_sf_kind own)
      endif()
      foreach(device "1080x2424 263" "720x1600 200" "2752x2064 200" "1640x2360 200")
        string(REGEX MATCH "^([0-9]+)x([0-9]+) ([0-9]+)$" _ "${device}")
        add_test(NAME ui_store_gate_save_${CMAKE_MATCH_1}x${CMAKE_MATCH_2} COMMAND ${Python3_EXECUTABLE}
                 ${CMAKE_CURRENT_SOURCE_DIR}/tests/store_build/check_gate_save.py $<TARGET_FILE:sculptforge>
                 ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/store_gate_save_${CMAKE_MATCH_1}x${CMAKE_MATCH_2}
                 ${CMAKE_MATCH_1} ${CMAKE_MATCH_2} ${CMAKE_MATCH_3} ${_sf_kind})
        set_tests_properties(ui_store_gate_save_${CMAKE_MATCH_1}x${CMAKE_MATCH_2} PROPERTIES LABELS ui TIMEOUT 600)
      endforeach()
    endif()
    # The members' APK's gate (member sign-in alone, the desktop stand-in service), and nothing of the code or the token in the
    # log or the shots (tests/store_build/check_signin_log.py runs tests/ui/store/member_signin_gate.sfui).
    if(SCULPTFORGE_MEMBER_SIGNIN AND NOT SCULPTFORGE_STORE_BILLING)
      add_test(NAME ui_member_signin_gate COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/store_build/check_signin_log.py
               $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/member_signin_gate)
      set_tests_properties(ui_member_signin_gate PROPERTIES LABELS ui TIMEOUT 300)
    endif()
    # The member-code box stays above the on-screen keyboard, with Paste (tests/store_build/check_gate_keyboard.py): iPads and
    # phones both ways up, small screens, the review sizes.
    if(SCULPTFORGE_MEMBER_SIGNIN)
      foreach(device "2752x2064 200" "2064x2752 200" "2360x1640 200" "1640x2360 200" "1080x2424 263" "2424x1080 263"
                     "720x1280 200" "1600x720 200" "1440x900 100" "2880x1800 200")
        string(REGEX MATCH "^([0-9]+)x([0-9]+) ([0-9]+)$" _ "${device}")
        add_test(NAME ui_signin_keyboard_${CMAKE_MATCH_1}x${CMAKE_MATCH_2} COMMAND ${Python3_EXECUTABLE}
                 ${CMAKE_CURRENT_SOURCE_DIR}/tests/store_build/check_gate_keyboard.py $<TARGET_FILE:sculptforge>
                 ${CMAKE_CURRENT_BINARY_DIR}/ui-shots/signin_keyboard_${CMAKE_MATCH_1}x${CMAKE_MATCH_2}
                 ${CMAKE_MATCH_1} ${CMAKE_MATCH_2} ${CMAKE_MATCH_3} ${_sf_kind})
        set_tests_properties(ui_signin_keyboard_${CMAKE_MATCH_1}x${CMAKE_MATCH_2} PROPERTIES LABELS ui TIMEOUT 300)
      endforeach()
    endif()
    if(TEST ui_tier_card_click)
      set_tests_properties(ui_tier_card_click ui_first_run_modal_order ui_first_run_modal_order_2880 ui_touch_dismiss_ipad_landscape ui_touch_dismiss_ipad_portrait ui_touch_dismiss_phone ui_touch_phone_cards_390 ui_touch_phone_cards_360 ui_touch_phone_cards_landscape PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1;SF_NO_CALIBRATION=1;SF_HW_SIMULATE=high")
    endif()
    # One Alpha palette in the Classic and the SculptForge layout: the same controls reachable (tests/ui/alpha_layouts.sfui,
    # MasterFULL on Discord: Stencil's Adjust and Tile), at 1440 px of UI and at 200 % (2880 px).
    if(TARGET sculptforge_pyhost)
      sculptforge_ui_test(python_ui_1440 python_ui --size 1440x900) # script-made interface (sf.ui)
      sculptforge_ui_test(python_ui_2880 python_ui --size 2880x1800)
      sculptforge_ui_test(python_startup_1440 python_startup --size 1440x900)
      sculptforge_ui_test(python_script_path_1440 python_script_path --size 1440x900)
      sculptforge_ui_test(python_script_path_2880 python_script_path --size 2880x1800)
    endif()
    sculptforge_ui_test(alpha_layouts_1440 alpha_layouts --size 1440x900)
    # Adaptive Detail tiles drawn, before/after at three zooms (tests/ui/micro_tiles_closeup.sfui): the READY shots.
    sculptforge_ui_test(micro_tiles_closeup_1440 micro_tiles_closeup --size 1440x900)
    sculptforge_ui_test(micro_tiles_closeup_2880 micro_tiles_closeup --size 2880x1800)
    sculptforge_ui_test(alpha_layouts_2880 alpha_layouts --size 2880x1800)
    # Space slides a Mask / Select / Cut shape while it is dragged out (tests/ui/selection_space.sfui, #214), at the review sizes.
    sculptforge_ui_test(whats_new_since_1440 whats_new_since --size 1440x900)
    sculptforge_ui_test(whats_new_since_2880 whats_new_since --size 2880x1800)
    sculptforge_ui_test(whats_new_since_phone whats_new_since --size 800x1280)
    sculptforge_ui_test(whats_new_open_it_1440 whats_new_open_it --size 1440x900)
    sculptforge_ui_test(whats_new_open_it_2880 whats_new_open_it --size 2880x1800)
    # What's New on a fresh install (tests/ui/whats_new_fresh.sfui): words-only cards, a named picture that loads, the label
    # contrast on the orange, nothing past the window's edge; at the sizes of the owner's video (1366, 1920) and a phone.
    sculptforge_ui_test(whats_new_fresh_1366 whats_new_fresh --size 1366x768)
    sculptforge_ui_test(whats_new_fresh_1920 whats_new_fresh --size 1920x1080)
    sculptforge_ui_test(whats_new_fresh_2880 whats_new_fresh --size 2880x1800)
    sculptforge_ui_test(whats_new_fresh_phone whats_new_fresh --size 800x1280)
    # The panel's body is opaque from its first frame (tests/ui/whats_new_no_see_through.sfui), at the sizes of the owner's PC.
    sculptforge_ui_test(whats_new_no_see_through_1366 whats_new_no_see_through --size 1366x768)
    sculptforge_ui_test(whats_new_no_see_through_1920 whats_new_no_see_through --size 1920x1080)
    # No frame without the card, even when ImGui hides its pop-up for one (tests/ui/whats_new_no_dropped_frame.sfui).
    sculptforge_ui_test(whats_new_no_dropped_frame_1366 whats_new_no_dropped_frame --size 1366x768)
    sculptforge_ui_test(whats_new_no_dropped_frame_1920 whats_new_no_dropped_frame --size 1920x1080)
    # Tool > Morph > Switch, at the review sizes (tests/ui/morph_switch.sfui).
    sculptforge_ui_test(morph_switch_1440 morph_switch --size 1440x900)
    sculptforge_ui_test(morph_switch_2880 morph_switch --size 2880x1800)
    sculptforge_ui_test(selection_space_1440 selection_space --size 1440x900)
    sculptforge_ui_test(selection_space_2880 selection_space --size 2880x1800)
    # The Boolean blend slider and the rounded seam it previews and makes (tests/ui/boolean_blend.sfui), at the review sizes.
    sculptforge_ui_test(boolean_blend_1440 boolean_blend --size 1440x900)
    sculptforge_ui_test(boolean_blend_2880 boolean_blend --size 2880x1800)
    sculptforge_ui_test(boolean_voxel_outside_1440 boolean_voxel_outside --size 1440x900)
    sculptforge_ui_test(boolean_voxel_outside_2880 boolean_voxel_outside --size 2880x1800)
    # The Boolean's cutters out of the base's view: not drawn, not in the Frame bounds (tests/ui/boolean_cutters_view.sfui), at the review sizes.
    sculptforge_ui_test(boolean_cutters_view_1440 boolean_cutters_view --size 1440x900)
    sculptforge_ui_test(boolean_cutters_view_2880 boolean_cutters_view --size 2880x1800)
    # A piece inserted into the base where a cutter meets it: the preview stays exact (tests/ui/boolean_insert_at_cutter.sfui).
    sculptforge_ui_test(boolean_insert_at_cutter_1440 boolean_insert_at_cutter --size 1440x900)
    sculptforge_ui_test(boolean_insert_at_cutter_2880 boolean_insert_at_cutter --size 2880x1800)
    # Cutter presets: Add cutter... on the Boolean row, a drag on the model places a Subtract Part (tests/ui/cutter_presets.sfui).
    sculptforge_ui_test(cutter_presets_1440 cutter_presets --size 1440x900)
    sculptforge_ui_test(cutter_presets_2880 cutter_presets --size 2880x1800)
    # The active Part's mask drawn on the Boolean preview's result (tests/ui/boolean_preview_mask.sfui), at the review sizes.
    sculptforge_ui_test(boolean_preview_mask_1440 boolean_preview_mask --size 1440x900)
    sculptforge_ui_test(boolean_preview_mask_2880 boolean_preview_mask --size 2880x1800)
    # The held base stroke with the cuts still shown (tests/ui/part_boolean_slow_base_stroke.sfui), at the review sizes.
    sculptforge_ui_test(part_boolean_slow_base_stroke_1440 part_boolean_slow_base_stroke --size 1440x900)
    sculptforge_ui_test(part_boolean_slow_base_stroke_2880 part_boolean_slow_base_stroke --size 2880x1800)
    # Preferences > Navigation: hold keys, drag gestures, pen buttons, warnings (tests/ui/nav_bindings.sfui), at the review sizes.
    sculptforge_ui_test(nav_bindings_1440 nav_bindings --size 1440x900)
    sculptforge_ui_test(nav_bindings_2880 nav_bindings --size 2880x1800)
    # The Remesh palette's Voxel Resolution slider dropped on a shelf (tests/ui/shelf_value_drop.sfui, #191), at the review sizes.
    sculptforge_ui_test(shelf_value_drop_1440 shelf_value_drop --size 1440x900)
    sculptforge_ui_test(shelf_value_drop_2880 shelf_value_drop --size 2880x1800)
    # Guide Strength, Target Quads and Level dropped on a shelf (tests/ui/shelf_slider_drop.sfui), and plain slider drags (slider_drag).
    sculptforge_ui_test(shelf_slider_drop_1440 shelf_slider_drop --size 1440x900)
    sculptforge_ui_test(shelf_slider_drop_2880 shelf_slider_drop --size 2880x1800)
    # A double-click types an exact value on every slider and drag number (tests/ui/slider_exact.sfui), at the review sizes.
    sculptforge_ui_test(slider_exact_1440 slider_exact --size 1440x900)
    sculptforge_ui_test(slider_exact_2880 slider_exact --size 2880x1800)
    # Forge Deck prototype (tests/ui/deck.sfui), at 1440 px of UI and at 200 % (2880 px).
    sculptforge_ui_test(deck_1440 deck --size 1440x900)
    sculptforge_ui_test(deck_2880 deck --size 2880x1800)
    # The alpha pool and Scale / Position jitter (tests/ui/alpha_pool.sfui), at 1440 px of UI and at 200 % (2880 px).
    sculptforge_ui_test(alpha_pool_1440 alpha_pool --size 1440x900)
    sculptforge_ui_test(alpha_pool_2880 alpha_pool --size 2880x1800)
    # Roll stroke (tests/ui/roll_stroke.sfui), at 1440 px of UI and at 200 % (2880 px).
    sculptforge_ui_test(roll_stroke_1440 roll_stroke --size 1440x900)
    sculptforge_ui_test(roll_stroke_2880 roll_stroke --size 2880x1800)
    # Smooth group borders in Tool > Face Groups and Tool > Reshape (tests/ui/group_borders_smooth.sfui), at 1440 and 2880 px.
    sculptforge_ui_test(group_borders_smooth_1440 group_borders_smooth --size 1440x900)
    sculptforge_ui_test(group_borders_smooth_2880 group_borders_smooth --size 2880x1800)
    # The command line in the F3 search (tests/ui/command_bar.sfui).
    sculptforge_ui_test(command_bar_1440 command_bar --size 1440x900)
    sculptforge_ui_test(command_bar_2880 command_bar --size 2880x1800)
    # Two-key shortcuts: the Two-key window preference and the Hotkeys boxes (tests/ui/two_key_window.sfui), at 1440 px and 200 %.
    sculptforge_ui_test(two_key_window_1440 two_key_window --size 1440x900)
    sculptforge_ui_test(two_key_window_2880 two_key_window --size 2880x1800)
    # The undo budget in Preferences > Performance and the status line when steps are dropped (tests/ui/undo_budget.sfui), at 1440 px and 2880 px.
    sculptforge_ui_test(undo_budget_1440 undo_budget --size 1440x900)
    sculptforge_ui_test(undo_budget_2880 undo_budget --size 2880x1800)
    # The Orbit around the pointer preference (tests/ui/orbit_at_pointer.sfui), at 1440 px and at 200 % (2880 px).
    sculptforge_ui_test(orbit_at_pointer_1440 orbit_at_pointer --size 1440x900)
    sculptforge_ui_test(orbit_at_pointer_2880 orbit_at_pointer --size 2880x1800)
    # C picks the colour of the Part under the pointer, active or not, and the status bar says when nothing can be picked
    # (tests/ui/pick_colour_parts.sfui), at 1440 px and 2880 px.
    sculptforge_ui_test(pick_colour_parts_1440 pick_colour_parts --size 1440x900)
    sculptforge_ui_test(pick_colour_parts_2880 pick_colour_parts --size 2880x1800)
    # View > Reference images (tests/ui/reference_images.sfui), at 1440 px and at 200 % (2880 px).
    sculptforge_ui_test(reference_images_1440 reference_images --size 1440x900)
    sculptforge_ui_test(reference_images_2880 reference_images --size 2880x1800)
    # View > Frozen views: stamp, turn, stamp, the cap, Clear all (tests/ui/frozen_views.sfui), at 1440 px and at 200 % (2880 px).
    sculptforge_ui_test(frozen_views_1440 frozen_views --size 1440x900)
    sculptforge_ui_test(frozen_views_2880 frozen_views --size 2880x1800)
    # Mouse orbit speed (tests/ui/mouse_orbit_speed.sfui), at 1440 px and at 200 % (2880 px).
    sculptforge_ui_test(mouse_orbit_speed_1440 mouse_orbit_speed --size 1440x900)
    sculptforge_ui_test(mouse_orbit_speed_2880 mouse_orbit_speed --size 2880x1800)
    # A shelf slot whose brush is missing (tests/ui/shelf_missing_brush.sfui), at 1440 px and at 200 % (2880 px).
    sculptforge_ui_test(shelf_missing_brush_1440 shelf_missing_brush --size 1440x900)
    sculptforge_ui_test(shelf_missing_brush_2880 shelf_missing_brush --size 2880x1800)
    # A brush's thumbnail shows its alpha in its stroke type (tests/ui/brush_alpha_thumbnail.sfui, #208), at 1440 px and 2880 px.
    sculptforge_ui_test(brush_alpha_thumbnail_1440 brush_alpha_thumbnail --size 1440x900)
    sculptforge_ui_test(brush_alpha_thumbnail_2880 brush_alpha_thumbnail --size 2880x1800)
    sculptforge_ui_test(brush_thumb_stable_1440 brush_thumb_stable --size 1440x900)
    sculptforge_ui_test(brush_thumb_stable_2880 brush_thumb_stable --size 2880x1800)
    # A picture alpha is kept for the next start without Save Brush Settings (tests/ui/alpha_kept_restart.sfui).
    sculptforge_ui_test(alpha_kept_restart_1440 alpha_kept_restart --size 1440x900)
    sculptforge_ui_test(alpha_kept_restart_2880 alpha_kept_restart --size 2880x1800)
    # A custom brush that took over the alpha on keeps the clay ball as its tile (tests/ui/brush_thumb_inherited_alpha.sfui).
    sculptforge_ui_test(brush_thumb_inherited_alpha_1440 brush_thumb_inherited_alpha --size 1440x900)
    sculptforge_ui_test(brush_thumb_inherited_alpha_2880 brush_thumb_inherited_alpha --size 2880x1800)
    # A shelf slot follows its brush through a rename (tests/ui/shelf_slot_rename.sfui).
    sculptforge_ui_test(shelf_slot_rename_1440 shelf_slot_rename --size 1440x900)
    sculptforge_ui_test(shelf_slot_rename_2880 shelf_slot_rename --size 2880x1800)
    # Restore my saved layout / Reset panels and shelves from a layout with the colour picker dragged off (tests/ui/layout_revert.sfui),
    # at 1440 px of UI and at 200 % (2880 px).
    sculptforge_ui_test(layout_revert_1440 layout_revert --size 1440x900)
    sculptforge_ui_test(layout_revert_2880 layout_revert --size 2880x1800)
    # A menu section kept in a tray comes up although that tray is folded away (tests/ui/menu_section_in_closed_tray.sfui).
    sculptforge_ui_test(menu_section_in_closed_tray_1440 menu_section_in_closed_tray --size 1440x900)
    sculptforge_ui_test(menu_section_in_closed_tray_2880 menu_section_in_closed_tray --size 2880x1800)
    # Reset keeps a backup and asks once; Undo last reset puts it back, also after a restart (tests/ui/layout_reset_undo.sfui).
    sculptforge_ui_test(layout_reset_undo_1440 layout_reset_undo --size 1440x900)
    sculptforge_ui_test(layout_reset_undo_2880 layout_reset_undo --size 2880x1800)
    sculptforge_ui_test(layout_reset_undo_sf_1440 layout_reset_undo_sf --size 1440x900)
    sculptforge_ui_test(layout_reset_undo_sf_2880 layout_reset_undo_sf --size 2880x1800)
    # The layout saves itself; Save my layout marks what Restore my saved layout returns to (tests/ui/layout_autosave.sfui).
    sculptforge_ui_test(layout_autosave_1440 layout_autosave --size 1440x900)
    sculptforge_ui_test(layout_autosave_2880 layout_autosave --size 2880x1800)
    # Front faces only's tag by the cursor and in the Brush palette, at 1440 px and at 200 % (tests/ui/front_faces_tag.sfui).
    sculptforge_ui_test(front_faces_tag_1440 front_faces_tag --size 1440x900)
    sculptforge_ui_test(front_faces_tag_2880 front_faces_tag --size 2880x1800)
    # Crisp Flatten's chamfer, grazing views and Brush Lab options (tests/ui/crisp_flatten.sfui), at 1440 px and 2880 px.
    sculptforge_ui_test(crisp_flatten_1440 crisp_flatten --size 1440x900)
    sculptforge_ui_test(crisp_flatten_2880 crisp_flatten --size 2880x1800)
    # Smooth Peaks (tests/ui/smooth_peaks.sfui), at 1440 px and at 200 % (2880 px).
    sculptforge_ui_test(smooth_fold_band_1440 smooth_fold_band --size 1440x900)
    sculptforge_ui_test(smooth_fold_band_2880 smooth_fold_band --size 2880x1800)
    sculptforge_ui_test(smooth_seam_1440 smooth_seam --size 1440x900)
    sculptforge_ui_test(smooth_seam_2880 smooth_seam --size 2880x1800)
    # Smooth on a very dense cube after Crease (tests/ui/smooth_dense_cube.sfui), at 1440 px and at 200 % (2880 px).
    sculptforge_ui_test(smooth_dense_cube_1440 smooth_dense_cube --size 1440x900)
    sculptforge_ui_test(smooth_dense_cube_2880 smooth_dense_cube --size 2880x1800)
    sculptforge_ui_test(smooth_peaks_1440 smooth_peaks --size 1440x900)
    sculptforge_ui_test(smooth_peaks_2880 smooth_peaks --size 2880x1800)
    # Smooth with Predictive and Draft Strokes on (tests/ui/smooth_draft.sfui), at 1440 px and at 200 % (2880 px).
    sculptforge_ui_test(smooth_draft_1440 smooth_draft --size 1440x900)
    sculptforge_ui_test(smooth_draft_2880 smooth_draft --size 2880x1800)
    sculptforge_ui_test(key_sequence_1440 key_sequence --size 1440x900)
    sculptforge_ui_test(key_sequence_2880 key_sequence --size 2880x1800)
    sculptforge_ui_test(double_tap_1440 double_tap --size 1440x900)
    sculptforge_ui_test(double_tap_2880 double_tap --size 2880x1800)
    # Silhouette view, saved views and the lens at 1440 px of UI and at 200 % (tests/ui/silhouette_cameras.sfui).
    sculptforge_ui_test(silhouette_cameras_1440 silhouette_cameras --size 1440x900)
    sculptforge_ui_test(silhouette_cameras_2880 silhouette_cameras --size 2880x1800)
    # The shell layout again on a 1920x1080 window (docs/ui-design.md §2.3).
    # Studio mode: About shows the studio (tests/data/studio; core/StudioProfile.h).
    sculptforge_ui_test(studio_mode studio/studio_mode --studio ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/studio/studio.json)
    sculptforge_ui_test(shell_layout_1080 shell_layout --size 1920x1080)
    sculptforge_ui_test(menu_stable_720 menu_stable --size 1280x720)
    sculptforge_ui_test(title_version_1440 title_version --size 1440x900)
    sculptforge_ui_test(open_unicode_name_1440 open_unicode_name --size 1440x900)
    sculptforge_ui_test(open_unicode_name_2880 open_unicode_name --size 2880x1800)
    sculptforge_ui_test(title_version_1024 title_version --size 1024x768)
    sculptforge_ui_test(tablet_view_speed_1440 tablet_view_speed --size 1440x900)
    sculptforge_ui_test(paint_intensity_1440 paint_intensity --size 1440x900) # #164: the top bar's Intensity at 1440
    sculptforge_ui_test(paint_shift_smooth_1440 paint_shift_smooth --size 1440x900) # Shift smooths the colour, never the shape
    sculptforge_ui_test(paint_shift_smooth_2880 paint_shift_smooth --size 2880x1800)
    sculptforge_ui_test(paint_blend_mode_1440 paint_blend_mode --size 1440x900) # the Paint brush's Blend mode
    sculptforge_ui_test(paint_blend_mode_2880 paint_blend_mode --size 2880x1800)
    sculptforge_ui_test(rgb_sub_1440 rgb_sub --size 1440x900)  # #186: Rgb lays colour on Sub strokes
    sculptforge_ui_test(rgb_sub_2880 rgb_sub --size 2880x1800)
    sculptforge_ui_test(tablet_view_speed_1024 tablet_view_speed --size 1024x768)
    sculptforge_ui_test(tablet_troubleshooting_1440 tablet_troubleshooting --size 1440x900)
    sculptforge_ui_test(tablet_troubleshooting_1024 tablet_troubleshooting --size 1024x768)
    # Tool > Geometry's groups at 1440 and 1024 px (tests/ui/geometry_groups.sfui, 100% and 200% inside;
    # tests/ui/narrow/geometry_groups.sfui at 1024: the drop-down palettes).
    # The first-use notice for online AI services (tests/ui/ai_consent.sfui, 100% and 200% inside).
    sculptforge_ui_test(ai_consent_1440 ai_consent --size 1440x900)
    sculptforge_ui_test(ai_consent_2880 ai_consent --size 2880x1800) # its 200% shots: 1440 px of UI
    # Parametric Head also at both review sizes (tests/ui/parametric_head.sfui).
    sculptforge_ui_test(parametric_head_1440 parametric_head --size 1440x900)
    sculptforge_ui_test(parametric_head_2880 parametric_head --size 2880x1800)
    # Generate 3D's first run with a paid service: key on paste, one confirm, the Part lands, undo (tests/ui/generate_first_run*.sfui).
    sculptforge_ui_test(generate_first_run_1440 generate_first_run --size 1440x900)
    sculptforge_ui_test(generate_first_run_2880 generate_first_run --size 2880x1800)
    sculptforge_ui_test(generate_first_run_tablet_landscape generate_first_run_tablet --size 1366x1024)
    sculptforge_ui_test(generate_first_run_tablet_portrait generate_first_run_tablet --size 1024x1366)
    sculptforge_ui_test(generate_first_run_phone_390 generate_first_run_phone --size 390x844)
    sculptforge_ui_test(hint_under_window_phone_1080 hint_under_window_phone --size 1080x2400)
    # The status line after an AI tool replaced the scene fits whole (tests/ui/ai_status_line.sfui).
    sculptforge_ui_test(ai_status_line_1440 ai_status_line --size 1440x900)
    sculptforge_ui_test(ai_status_line_2880 ai_status_line --size 2880x1800)
    sculptforge_ui_test(member_sign_in_1440 member_sign_in --size 1440x900) # Preferences > Updates > Member builds' messages
    sculptforge_ui_test(member_sign_in_2880 member_sign_in --size 2880x1800)
    sculptforge_ui_test(drag_stamp_footprint_1440 drag_stamp_footprint --size 1440x900) # #174's shots at 1440 and 2880 px
    sculptforge_ui_test(drag_stamp_footprint_2880 drag_stamp_footprint --size 2880x1800)
    # Origin tools in the Gizmo panel and the Classic frame keys (tests/ui/origin_frame.sfui).
    sculptforge_ui_test(origin_frame_1440 origin_frame --size 1440x900)
    sculptforge_ui_test(origin_frame_2880 origin_frame --size 2880x1800)
    # F twice frames tighter (tests/ui/frame_twice_tighter.sfui).
    sculptforge_ui_test(frame_twice_tighter_1440 frame_twice_tighter --size 1440x900)
    sculptforge_ui_test(frame_twice_tighter_2880 frame_twice_tighter --size 2880x1800)
    # #175's Preferences row in three languages at 1440 and 2880 px (tests/ui/slide_rotate_prefs.sfui).
    sculptforge_ui_test(slide_rotate_prefs_1440 slide_rotate_prefs --size 1440x900)
    sculptforge_ui_test(slide_rotate_prefs_2880 slide_rotate_prefs --size 2880x1800)
    # A free Space that returns no model / switched Text to 3D off (tests/ui/generate_space_refused.sfui).
    sculptforge_ui_test(generate_space_refused_1440 generate_space_refused --size 1440x900)
    sculptforge_ui_test(generate_space_refused_2880 generate_space_refused --size 2880x1800)
    # TRELLIS.2 without a PRO token stops and asks for another model, never switches (tests/ui/generate_trellis_no_token.sfui).
    sculptforge_ui_test(generate_trellis_no_token_1440 generate_trellis_no_token --size 1440x900)
    sculptforge_ui_test(generate_trellis_no_token_2880 generate_trellis_no_token --size 2880x1800)
    # image_to_3d / text_to_3d from a command run on a worker (tests/ui/generate_command_background.sfui).
    sculptforge_ui_test(generate_command_background_1440 generate_command_background --size 1440x900)
    sculptforge_ui_test(generate_command_background_2880 generate_command_background --size 2880x1800)
    # Recommended models, Tripo and a free Space the feed reports switched off (tests/ui/generate_recommended.sfui).
    sculptforge_ui_test(generate_recommended_1440 generate_recommended --size 1440x900)
    sculptforge_ui_test(generate_recommended_2880 generate_recommended --size 2880x1800)
    sculptforge_ui_test(modifier_brush_1440 modifier_brush --size 1440x900) # the Shift / Ctrl badges at 1440 and 2880 px
    sculptforge_ui_test(modifier_brush_2880 modifier_brush --size 2880x1800)
    sculptforge_ui_test(geometry_groups_1440 geometry_groups --size 1440x900)
    sculptforge_ui_test(geometry_groups_2880 geometry_groups --size 2880x1800) # its 200% shot: 1440 px of UI
    sculptforge_ui_test(facegroup_visible_fresh_id_1440 facegroup_visible_fresh_id --size 1440x900) # Ctrl+W on a partly hidden, ungrouped mesh
    sculptforge_ui_test(facegroup_visible_fresh_id_2880 facegroup_visible_fresh_id --size 2880x1800)
    sculptforge_ui_test(facegroup_grow_shrink_1440 facegroup_grow_shrink --size 1440x900) # Grow / Shrink by groups
    sculptforge_ui_test(click_scrolls_into_view_1440 click_scrolls_into_view --size 1440x900) # click/drag steps wheel a hidden target into view
    sculptforge_ui_test(click_scrolls_into_view_2880 click_scrolls_into_view --size 2880x1800)
    sculptforge_ui_test(visibility_grow_shrink_ring_1440 visibility_grow_shrink_ring --size 1440x900) # Grow / Shrink visible (one ring of faces)
    sculptforge_ui_test(visibility_grow_shrink_ring_2880 visibility_grow_shrink_ring --size 2880x1800)
    sculptforge_ui_test(visibility_edge_loop_1440 visibility_edge_loop --size 1440x900) # Hide / Show edge loop
    sculptforge_ui_test(visibility_edge_loop_2880 visibility_edge_loop --size 2880x1800)
    sculptforge_ui_test(facegroup_grow_shrink_2880 facegroup_grow_shrink --size 2880x1800)
    sculptforge_ui_test(facegroup_by_normals_smooth_1440 facegroup_by_normals_smooth --size 1440x900) # By normals: smooth stays one group
    sculptforge_ui_test(facegroup_by_normals_smooth_2880 facegroup_by_normals_smooth --size 2880x1800)
    sculptforge_ui_test(facegroup_reroll_colour_1440 facegroup_reroll_colour --size 1440x900) # Ctrl+W again re-rolls the group's colour
    sculptforge_ui_test(facegroup_reroll_colour_2880 facegroup_reroll_colour --size 2880x1800)
    sculptforge_ui_test(gizmo_copy_drag_1440 gizmo_copy_drag --size 1440x900) # Ctrl+drag a Gizmo handle copies the unmasked part inside the Part
    sculptforge_ui_test(gizmo_copy_drag_2880 gizmo_copy_drag --size 2880x1800)
    sculptforge_ui_test(parts_duplicate_several_1440 parts_duplicate_several --size 1440x900) # Duplicate several Parts and a folder
    sculptforge_ui_test(parts_duplicate_several_2880 parts_duplicate_several --size 2880x1800)
    # From Mask preview (tests/ui/from_mask_preview.sfui): hover the button, the faces it takes are outlined.
    sculptforge_ui_test(from_mask_preview_1440 from_mask_preview --size 1440x900)
    sculptforge_ui_test(from_mask_preview_2880 from_mask_preview --size 2880x1800)
    sculptforge_ui_test(popup_click_outside_1440 popup_click_outside --size 1440x900) # #210: context menus and combo lists close on a press outside
    sculptforge_ui_test(popup_click_outside_2880 popup_click_outside --size 2880x1800)
    # #182: the high-resolution and may-use-swap remesh dialogs at the review sizes (tests/ui/voxel_highres.sfui).
    sculptforge_ui_test(voxel_highres_1440 voxel_highres --size 1440x900)
    sculptforge_ui_test(voxel_highres_2880 voxel_highres --size 2880x1800)
    sculptforge_ui_test(voxel_presets_1440 voxel_presets --size 1440x900) # Resolution 4-4096: presets, drag, type, double-click reset
    sculptforge_ui_test(voxel_presets_2880 voxel_presets --size 2880x1800)
    sculptforge_ui_test(unlit_view_1440 unlit_view --size 1440x1300) # #168: the Unlit button and the unlit colours at 1440 and 2880 px
    sculptforge_ui_test(unlit_view_2880 unlit_view --size 2880x3200)
    sculptforge_ui_test(geometry_groups_1024 narrow/geometry_groups --size 1024x768)
    # Curves and the Tube modifiers at 1440 and 2880 px (tests/ui/curve.sfui; its 200% shots inside).
    sculptforge_ui_test(curve_1440 curve --size 1440x900)
    sculptforge_ui_test(curve_2880 curve --size 2880x1800)
    # Garments draped on the Full Body at 1440 and 2880 px (tests/ui/garments_drape.sfui).
    sculptforge_ui_test(garments_drape_1440 garments_drape --size 1440x900)
    sculptforge_ui_test(garments_drape_2880 garments_drape --size 2880x1800)
    # Drape on the Full Body (centimetres) at its default Units per metre: comes to rest (tests/ui/cloth_drape_units.sfui).
    sculptforge_ui_test(cloth_drape_units_1440 cloth_drape_units --size 1440x900)
    sculptforge_ui_test(cloth_drape_units_2880 cloth_drape_units --size 2880x1800)
    # Tube strands (a spring) and Repeat along curve at 1440 and 2880 px (tests/ui/tube_modifiers.sfui).
    sculptforge_ui_test(tube_modifiers_1440 tube_modifiers --size 1440x900)
    sculptforge_ui_test(tube_modifiers_2880 tube_modifiers --size 2880x1800)
    # Bridge two curves: sheet, thickness, a curve edited, Bake (tests/ui/curve_bridge.sfui).
    sculptforge_ui_test(curve_bridge_1440 curve_bridge --size 1440x900)
    sculptforge_ui_test(curve_bridge_2880 curve_bridge --size 2880x1800)
    # Repeat along curve follows its curve, tapers and twists (tests/ui/tube_repeat_follow.sfui).
    sculptforge_ui_test(tube_repeat_follow_1440 tube_repeat_follow --size 1440x900)
    sculptforge_ui_test(tube_repeat_follow_2880 tube_repeat_follow --size 2880x1800)
    # Repeat along curve with Symmetry X: both curves carry the copies (tests/ui/tube_repeat_symmetry.sfui).
    sculptforge_ui_test(tube_repeat_symmetry_1440 tube_repeat_symmetry --size 1440x900)
    sculptforge_ui_test(tube_repeat_symmetry_2880 tube_repeat_symmetry --size 2880x1800)
    # Brush along curve: Crease along a curve, then again after a point moved (tests/ui/curve_brush.sfui).
    sculptforge_ui_test(curve_brush_1440 curve_brush --size 1440x900)
    sculptforge_ui_test(curve_brush_2880 curve_brush --size 2880x1800)
    # The History strip has a word, and hovering Size says what its mm is (tests/ui/history_label_size_mm.sfui).
    sculptforge_ui_test(history_label_size_mm_1440 history_label_size_mm --size 1440x900)
    sculptforge_ui_test(history_label_size_mm_2880 history_label_size_mm --size 2880x1800)
    # ... Spacing: Rivets alpha along a curve, the brush's own spacing (a blurred band) against Spacing 2 (tests/ui/curve_brush_spacing.sfui).
    sculptforge_ui_test(curve_brush_spacing_1440 curve_brush_spacing --size 1440x900)
    sculptforge_ui_test(curve_brush_spacing_2880 curve_brush_spacing --size 2880x1800)
    # ... Hide curve after apply up close, and the crease following a dragged dot when let go (tests/ui/curve_follow.sfui).
    sculptforge_ui_test(curve_follow_1440 curve_follow --size 1440x900)
    sculptforge_ui_test(curve_follow_2880 curve_follow --size 2880x1800)
    # Tube Braid: round woven strands, loose to tight, and the Twist / Spin / Spread / Strands order (tests/ui/tube_braid.sfui).
    sculptforge_ui_test(tube_braid_1440 tube_braid --size 1440x900)
    sculptforge_ui_test(tube_braid_2880 tube_braid --size 2880x1800)
    # Tube Subtract: a stroke carved out of the Part with the Boolean, one undo step, closed result (tests/ui/tube_subtract.sfui).
    sculptforge_ui_test(tube_subtract_1440 tube_subtract --size 1440x900)
    sculptforge_ui_test(tube_subtract_2880 tube_subtract --size 2880x1800)
    # Cut with tube: a Tube Part as a Boolean Subtract cutter, the cut following a dragged point (tests/ui/tube_cut.sfui).
    sculptforge_ui_test(tube_cut_1440 tube_cut --size 1440x900)
    sculptforge_ui_test(tube_cut_2880 tube_cut --size 2880x1800)
    # #215: dragging and resizing points of a long tube (full mesh over 60,000 triangles), undo, drag again (tests/ui/tube_long_drag.sfui).
    sculptforge_ui_test(tube_long_drag_1440 tube_long_drag --size 1440x900)
    sculptforge_ui_test(tube_long_drag_2880 tube_long_drag --size 2880x1800)
    # #163's unhide prompt at 1440 and 2880 px (tests/ui/unhide_prompt.sfui).
    sculptforge_ui_test(unhide_prompt_1440 unhide_prompt --size 1440x900)
    sculptforge_ui_test(unhide_prompt_2880 unhide_prompt --size 2880x1800)
    # #173's levels prompt before a remesh or decimate (tests/ui/levels_confirm.sfui).
    sculptforge_ui_test(levels_confirm_1440 levels_confirm --size 1440x900)
    sculptforge_ui_test(levels_confirm_2880 levels_confirm --size 2880x1800)
    # Freeze Levels / Unfreeze Levels and the prompt's Freeze Levels and Proceed (tests/ui/levels_freeze.sfui).
    sculptforge_ui_test(levels_freeze_1440 levels_freeze --size 1440x900)
    sculptforge_ui_test(levels_freeze_2880 levels_freeze --size 2880x1800)
    # The same prompt before Mirror, Make Symmetric, Delete Masked, Split and Merge by Distance, and its Preferences switch.
    sculptforge_ui_test(levels_confirm_ops_1440 levels_confirm_ops --size 1440x900)
    sculptforge_ui_test(levels_confirm_ops_2880 levels_confirm_ops --size 2880x1800)
    sculptforge_ui_test(levels_confirm_prefs_1440 levels_confirm_prefs --size 1440x900)
    sculptforge_ui_test(levels_confirm_prefs_2880 levels_confirm_prefs --size 2880x1800)
    # Console: Copy all / Copy selection; Delete and Merge pop-ups: Don't ask again until I quit + the Preferences switches.
    sculptforge_ui_test(console_copy_1440 console_copy --size 1440x900)
    sculptforge_ui_test(console_copy_2880 console_copy --size 2880x1800)
    sculptforge_ui_test(part_confirm_session_1440 part_confirm_session --size 1440x900)
    sculptforge_ui_test(part_confirm_session_2880 part_confirm_session --size 2880x1800)
    # The Tool sub-palettes named and ordered by task (tests/ui/tool_palettes.sfui; narrow/ at 1024).
    sculptforge_ui_test(tool_palettes_1440 tool_palettes --size 1440x900)
    sculptforge_ui_test(tool_palettes_2880 tool_palettes --size 2880x1800)
    sculptforge_ui_test(tool_palettes_1024 narrow/tool_palettes --size 1024x768)
    # Tool > Cloth (tests/ui/cloth_panel.sfui) at 1440 and 2880 px.
    sculptforge_ui_test(cloth_panel_1440 cloth_panel --size 1440x900)
    sculptforge_ui_test(cloth_panel_2880 cloth_panel --size 2880x1800)
    # Sculpt > Brush > Auto-masking (tests/ui/brush_auto_mask.sfui) at 1440 and 2880 px.
    sculptforge_ui_test(brush_auto_mask_1440 brush_auto_mask --size 1440x900)
    sculptforge_ui_test(brush_auto_mask_2880 brush_auto_mask --size 2880x1800)
    # A Mask stroke from the top view with View angle on leaves the steep sides (tests/ui/brush_auto_mask_top_view.sfui).
    sculptforge_ui_test(brush_auto_mask_top_view_1440 brush_auto_mask_top_view --size 1440x900)
    # Fold guides (tests/ui/cloth_fold_guides.sfui): the Fold Guides brush, Delete Last / Clear, strength and width, Classic and SculptForge.
    sculptforge_ui_test(cloth_fold_guides_1440 cloth_fold_guides --size 1440x900)
    sculptforge_ui_test(cloth_fold_guides_2880 cloth_fold_guides --size 2880x1800)
    # Drape with wind (tests/ui/cloth_drape_wind.sfui): blown downwind, changed while it runs, Keep in gusts.
    sculptforge_ui_test(cloth_drape_wind_1440 cloth_drape_wind --size 1440x900)
    # Edges mode and creases (tests/ui/edge_select.sfui) at 1440 px of UI, 100% and 200% (#108).
    sculptforge_ui_test(edge_select_1440 edge_select --size 1440x900)
    sculptforge_ui_test(edge_select_2880 edge_select --size 2880x1800) # its 200% shots: 1440 px of UI
    # Polygon mode (tests/ui/polygon_mode.sfui) at 1440 px of UI, 100% and 200%.
    sculptforge_ui_test(polygon_mode_1440 polygon_mode --size 1440x900)
    sculptforge_ui_test(polygon_mode_2880 polygon_mode --size 2880x1800)
    # Polygon mode follows the symmetry: the mirrored selection, Extrude and Gizmo moves mirror, the others say so
    # (tests/ui/poly_symmetry_hint.sfui; it began as the greyed-toggle hint, hence the name).
    sculptforge_ui_test(poly_symmetry_hint_1440 poly_symmetry_hint --size 1440x900)
    sculptforge_ui_test(poly_symmetry_hint_2880 poly_symmetry_hint --size 2880x1800)
    # Polygon mode orbits from empty space like sculpt mode; Shift / Ctrl / Box select / Lock camera box (tests/ui/poly_orbit.sfui).
    sculptforge_ui_test(material_library_1440 material_library --size 1440x900)
    sculptforge_ui_test(material_library_2880 material_library --size 2880x1800)
    sculptforge_ui_test(poly_orbit_1440 poly_orbit --size 1440x900)
    sculptforge_ui_test(poly_orbit_2880 poly_orbit --size 2880x1800)
    # Extrude in Polygon mode (tests/ui/polygon_extrude.sfui): faces as a region, individual, undo, then open border edges.
    sculptforge_ui_test(polygon_extrude_1440 polygon_extrude --size 1440x900)
    sculptforge_ui_test(polygon_extrude_2880 polygon_extrude --size 2880x1800)
    # Dissolve, Collapse, Auto Face group and the gizmo axes in Polygon mode (tests/ui/polygon_dissolve.sfui).
    sculptforge_ui_test(polygon_dissolve_1440 polygon_dissolve --size 1440x900)
    sculptforge_ui_test(polygon_dissolve_2880 polygon_dissolve --size 2880x1800)
    # Span (tests/ui/polygon_span.sfui): the same two sizes.
    sculptforge_ui_test(polygon_span_1440 polygon_span --size 1440x900)
    sculptforge_ui_test(polygon_span_2880 polygon_span --size 2880x1800)
    # Bevel (tests/ui/polygon_bevel.sfui): the op's panel entry, preview and result at 100% and 200%.
    sculptforge_ui_test(polygon_bevel_1440 polygon_bevel --size 1440x900)
    sculptforge_ui_test(polygon_bevel_2880 polygon_bevel --size 2880x1800)
    # Hidden selection (tests/ui/polygon_hidden_selection.sfui): the far side of the selection drawn dim, on and off.
    sculptforge_ui_test(polygon_hidden_selection_1440 polygon_hidden_selection --size 1440x900)
    sculptforge_ui_test(polygon_hidden_selection_2880 polygon_hidden_selection --size 2880x1800)
    # The Transform gizmo's look, each mode front and 3/4, 100% and 200% (tests/ui/gizmo/look.sfui).
    sculptforge_ui_test(gizmo_look_1440 gizmo/look --size 1440x900)
    sculptforge_ui_test(gizmo_look_2880 gizmo/look --size 2880x1800)
    # Forge Spheres in one mode (#167): the hover hint and drags at 1440 and 2880 px (tests/ui/forge_spheres_one_mode.sfui).
    sculptforge_ui_test(forge_spheres_one_mode_1440 forge_spheres_one_mode --size 1440x900)
    sculptforge_ui_test(forge_spheres_one_mode_2880 forge_spheres_one_mode --size 2880x1800)
    # Moving Forge Spheres (tests/ui/forge_spheres_move.sfui): depth, Shift, Snap to Surface on a long chain, at 1440 and 2880 px.
    sculptforge_ui_test(forge_spheres_move_1440 forge_spheres_move --size 1440x900)
    sculptforge_ui_test(forge_spheres_move_2880 forge_spheres_move --size 2880x1800)
    sculptforge_ui_test(timeline_narrow_1024 timeline_narrow --size 1024x768)
    sculptforge_ui_test(extract_labels_1024 extract_labels --size 1024x768)
    sculptforge_ui_test(extract_labels_1440 extract_labels --size 1440x900)
    # Make Shell on irregular plates of a dense curved surface: the rim is a smooth outline (tests/ui/extract_rim_plates.sfui).
    sculptforge_ui_test(extract_rim_plates_1440 extract_rim_plates --size 1440x900)
    sculptforge_ui_test(extract_rim_plates_2880 extract_rim_plates --size 2880x1800)
    # Tool > Reshape: Size, then the Stack, no duplicate sliders (tests/ui/deformation_ops.sfui, foirgairwolf on Discord).
    sculptforge_ui_test(deformation_ops_1024 deformation_ops --size 1024x768)
    sculptforge_ui_test(deformation_ops_1440 deformation_ops --size 1440x900)
    # Stack buttons stay put as steps are added (tests/ui/stack_buttons_fixed.sfui, _wacom on Discord; narrow/ at 1024).
    sculptforge_ui_test(stack_buttons_fixed_1440 stack_buttons_fixed --size 1440x900)
    sculptforge_ui_test(stack_buttons_fixed_2880 stack_buttons_fixed --size 2880x1800)
    sculptforge_ui_test(stack_buttons_fixed_1024 narrow/stack_buttons_fixed --size 1024x768)
    # Tool > Reshape > Noise (tests/ui/noise_panel.sfui): the window, its preview, Apply, Mask / Unmask by noise, presets.
    sculptforge_ui_test(noise_panel_1440 noise_panel --size 1440x900)
    sculptforge_ui_test(noise_panel_2880 noise_panel --size 2880x1800)
    # Tool > Reshape > Apply Displacement Map (tests/ui/displace_panel.sfui): the window, Apply as one undo step.
    sculptforge_ui_test(displace_panel_1440 displace_panel --size 1440x900)
    sculptforge_ui_test(displace_panel_2880 displace_panel --size 2880x1800)
    # The membership moments' card and the top bar's heart at 1440 and 1024 px (tests/ui/support/support_shots.sfui).
    sculptforge_ui_test(support_shots_1440 support/support_shots --size 1440x900)
    # Help > Support (the welcome screen) and the full membership card at 1440 px: the perk lines fit (100 % and 200 %).
    sculptforge_ui_test(support_1440 support --size 1440x900)
    sculptforge_ui_test(support_2880 support --size 2880x1620) # the welcome and About at 200 %: the icon rows keep their line
    # The appeal card at 1440 and 2880 px (the READY shots).
    sculptforge_ui_test(appeal_card_1440 appeal_card --size 1440x900)
    sculptforge_ui_test(appeal_card_2880 appeal_card --size 2880x1620)
    # What's New's one membership line (shot at 1440 and 2880; the READY shots).
    sculptforge_ui_test(whats_new_member_note_1440 whats_new_member_note --size 1440x900)
    sculptforge_ui_test(whats_new_member_note_2880 whats_new_member_note --size 2880x1620)
    sculptforge_ui_test(whats_new_member_note_cjk_1440 whats_new_member_note_cjk --size 1440x900)
    sculptforge_ui_test(whats_new_member_note_cjk_2880 whats_new_member_note_cjk --size 2880x1620)
    sculptforge_ui_test(support_card_1440 support_card --size 1440x900)
    # Member betas are paused: the Help text and the Quick Tour last page name early builds (READY shots at 1440 + 2880).
    sculptforge_ui_test(betas_wording_1440 betas_wording --size 1440x900)
    sculptforge_ui_test(betas_wording_2880 betas_wording --size 2880x1620)
    sculptforge_ui_test(member_card_1440 member_card --size 1440x900) # the Updated member card's wording (shot "updated")
    sculptforge_ui_test(member_card_2880 member_card --size 2880x1620)
    sculptforge_ui_test(support_card_2880 support_card --size 2880x1620)
    sculptforge_ui_test(support_card_yearly_1440 support_card_yearly --size 1440x900) # the yearly-first card, Streamlined
    sculptforge_ui_test(support_card_yearly_2880 support_card_yearly --size 2880x1620)
    sculptforge_ui_test(support_shots_1024 support/support_shots --size 1024x768)
    # The welcome window's Featured creator card at 1440 and 2880 px (tests/ui/featured_creator.sfui).
    sculptforge_ui_test(featured_creator_1440 featured_creator --size 1440x900)
    sculptforge_ui_test(featured_creator_2880 featured_creator --size 2880x1800)
    # The first start's language: the OS-language decision, the welcome's language row and the "SculptForge is in..." bar (1440 + 2880).
    # The first-load pop-ups, one at a time in one place (FirstLoad.h); the tier card needs the simulated hardware profile.
    sculptforge_ui_test(first_load_desktop_1440 first_load_desktop --size 1440x900)
    sculptforge_ui_test(first_load_desktop_2880 first_load_desktop --size 2880x1800)
    # iPad Brush Lab (owner 12-12): Paste on the prompt, the on-screen keyboard flips no panel (app/SoftKeyboard.h), both ways up + review sizes.
    sculptforge_ui_test(brush_lab_touch_keyboard_ipad_landscape brush_lab_touch_keyboard --size 2752x2064)
    sculptforge_ui_test(brush_lab_touch_keyboard_ipad_portrait brush_lab_touch_keyboard --size 2064x2752)
    sculptforge_ui_test(brush_lab_touch_keyboard_1440 brush_lab_touch_keyboard --size 1440x900)
    sculptforge_ui_test(brush_lab_touch_keyboard_2880 brush_lab_touch_keyboard --size 2880x1800)
    # A build with no HTTP transport (the iPad and Android apps) shows nothing AI (ai/AiPolicy.h aiAvailable): phone, tablet, review.
    sculptforge_ui_test(ai_no_transport_phone_390 ai_no_transport_phone --size 390x844)
    sculptforge_ui_test(ai_no_transport_tablet ai_no_transport --size 1366x1024)
    sculptforge_ui_test(ai_no_transport_1440 ai_no_transport --size 1440x900)
    sculptforge_ui_test(ai_no_transport_2880 ai_no_transport --size 2880x1800)
    # The first five minutes of a stranger (first_five.sfui: first screen to first stroke, undo, turn, zoom, save, export; the iPad flow
    # with fingers), READY shots at 1440, 2880 and an iPad landscape. tools/ci/first_five_budget.py fails when the steps grow.
    sculptforge_ui_test(first_five_1440 first_five --size 1440x900)
    sculptforge_ui_test(first_five_2880 first_five --size 2880x1800)
    sculptforge_ui_test(first_five_ipad first_five_ipad --size 1366x1024)
    # The calm first start's question bar, its keys offer, the hint chip and the machine note that waits for the first moves.
    sculptforge_ui_test(first_launch_calm_1440 first_launch_calm --size 1440x900)
    sculptforge_ui_test(first_launch_calm_2880 first_launch_calm --size 2880x1800)
    sculptforge_ui_test(first_launch_calm_esc_1440 first_launch_calm_esc --size 1440x900)
    set_tests_properties(ui_first_launch_calm_1440 ui_first_launch_calm_2880 ui_first_launch_calm_esc_1440 PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1;SF_NO_CALIBRATION=1;SF_HW_SIMULATE=high")
    set_tests_properties(ui_first_five_1440 ui_first_five_2880 ui_first_five_ipad PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1;SF_NO_CALIBRATION=1;SF_HW_SIMULATE=high")
    add_test(NAME first_five_budget COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/first_five_budget.py)
    sculptforge_ui_test(first_load_tablet_landscape first_load_tablet --size 1366x1024)
    sculptforge_ui_test(first_load_tablet_portrait first_load_tablet --size 1024x1366)
    sculptforge_ui_test(first_load_phone_390 first_load_phone --size 390x844)
    sculptforge_ui_test(first_load_phone_360 first_load_phone --size 360x780)
    sculptforge_ui_test(first_load_phone_landscape first_load_phone --size 844x390)
    set_tests_properties(ui_first_load_desktop ui_first_load_tablet ui_first_load_phone ui_first_load_desktop_1440 ui_first_load_desktop_2880 ui_first_load_tablet_landscape ui_first_load_tablet_portrait ui_first_load_phone_390 ui_first_load_phone_360 ui_first_load_phone_landscape PROPERTIES ENVIRONMENT "SF_HW_PROFILE_IN_TESTS=1;SF_NO_CALIBRATION=1;SF_HW_SIMULATE=high")
    sculptforge_ui_test(first_run_language_1440 first_run_language --size 1440x900)
    sculptforge_ui_test(first_run_language_2880 first_run_language --size 2880x1800)
    # Japanese (日本語): the picker, the kana and kanji from the JP font subset, menus and panels at 1440 and 2880 px.
    sculptforge_ui_test(language_ja_1440 language_ja --size 1440x900)
    sculptforge_ui_test(language_ja_2880 language_ja --size 2880x1800)
    # French and German: the picker, the accents and umlauts, menus and panels at 1440 and 2880 px.
    sculptforge_ui_test(language_fr_de_1440 language_fr_de --size 1440x900)
    sculptforge_ui_test(language_fr_de_2880 language_fr_de --size 2880x1800)
    # Italian and Brazilian Portuguese (wave 1): the picker, accents from the UI font, panels at 1440 and 2880 px.
    sculptforge_ui_test(language_it_1440 language_it --size 1440x900)
    sculptforge_ui_test(language_it_2880 language_it --size 2880x1800)
    sculptforge_ui_test(language_pt_1440 language_pt --size 1440x900)
    sculptforge_ui_test(language_pt_2880 language_pt --size 2880x1800)
    # Russian and Korean (wave 1): the picker, Cyrillic from the UI font, Hangul from the KR subset, panels at 1440 and 2880 px.
    sculptforge_ui_test(language_ru_1440 language_ru --size 1440x900)
    sculptforge_ui_test(language_ru_2880 language_ru --size 2880x1800)
    sculptforge_ui_test(language_ko_1440 language_ko --size 1440x900)
    sculptforge_ui_test(language_ko_2880 language_ko --size 2880x1800)
    sculptforge_ui_test(save_visible_parts_1440 sizes/save_visible_parts --size 1440x900)
    sculptforge_ui_test(save_visible_parts_2880 sizes/save_visible_parts --size 2880x1800)
    sculptforge_ui_test(save_not_replaced_1440 sizes/save_not_replaced --size 1440x900)
    sculptforge_ui_test(save_not_replaced_2880 sizes/save_not_replaced --size 2880x1800)
    sculptforge_ui_test(help_console_1080 help_console --size 1920x1080)
    # The S / U / I / O slider on a UI scaled 1.5x (Windows at 150%, #9): it must still open under the cursor.
    sculptforge_ui_test(size_popup_scaled size_popup --size 2400x1350)
    # The follow-the-mouse pop-up at the review sizes (1440 and 1440@200%): ring and readout in both.
    sculptforge_ui_test(size_follow_1440 size_follow --size 1440x810)
    sculptforge_ui_test(size_follow_2880 size_follow --size 2880x1620)
    # The pop-up beside a small ring, never over it (_wacom): ring 10 / 20 / 40 / 120 px, Classic and Streamlined.
    sculptforge_ui_test(size_popup_small_ring_1440 size_popup_small_ring --size 1440x900)
    sculptforge_ui_test(size_popup_small_ring_2880 size_popup_small_ring --size 2880x1800)
    # The Parts / Geometry tools (foirgairwolf on Discord) at a laptop's and a small window's width: rows fit.
    sculptforge_ui_test(parts_split_selection_1440 parts_split_selection --size 1440x900)
    sculptforge_ui_test(mesh_check_1440 mesh_check --size 1440x900)
    sculptforge_ui_test(weld_preview_200 sizes/weld_preview_200 --size 2880x1800) # Merge by Distance's dots at 200%
    sculptforge_ui_test(mesh_check_messy_1440 mesh_check_messy --size 1440x900)
    sculptforge_ui_test(mesh_check_messy_2880 mesh_check_messy --size 2880x1800) # (200%: the "Not fixed:" line wraps)
    sculptforge_ui_test(mesh_check_import_1440 mesh_check_import --size 1440x900) # Holes > Fix on an import-style mesh; Quad Remesh > Fill Holes First
    sculptforge_ui_test(mesh_check_import_2880 mesh_check_import --size 2880x1800)
    sculptforge_ui_test(holes_fix_non_manifold_1440 holes_fix_non_manifold --size 1440x900) # Holes > Fix loosens the extra triangles on an edge first, says what stays open
    sculptforge_ui_test(holes_fix_non_manifold_2880 holes_fix_non_manifold --size 2880x1800)
    sculptforge_ui_test(parts_tools_1024 sizes/parts_tools_1024 --size 1024x768) # (palettes are drop-downs there)
    # The stroke popup on a UI scaled 1.5x: it opens under the cursor and its items are where they're drawn.
    sculptforge_ui_test(stroke_popup_scaled stroke_popup --size 2400x1350)
    # The popup's key labels per input style (gh#233) at 100% and 200%: the 1440 and 2880 shots.
    sculptforge_ui_test(stroke_popup_style_keys_1440 stroke_popup_style_keys --size 1440x810)
    sculptforge_ui_test(stroke_popup_style_keys_2880 stroke_popup_style_keys --size 2880x1620)
    sculptforge_ui_test(stroke_latch_off_1440 stroke_latch_off --size 1440x810)
    sculptforge_ui_test(stroke_latch_off_2880 stroke_latch_off --size 2880x1620)
    # Library single click (#142) on a UI scaled 1.5x: tiles still take one click.
    sculptforge_ui_test(library_click_scaled library_click --size 2400x1350)
    # UI scale (#87) at 1600x900, where Automatic in a test is exactly 100 %; label "dpi": release.sh step check runs them before the tag.
    sculptforge_ui_test(ui_scale_900 ui_scale --size 1600x900)
    set_tests_properties(ui_ui_scale_900 PROPERTIES LABELS "ui;dpi" TIMEOUT 300)
    # The iPad's top bar (no window buttons; the tool row fits): 13-inch both ways up (1032 / 1376 pt wide) and 11-inch (834 / 1194 pt).
    sculptforge_ui_test(ipad_top_bar_13_portrait ipad_top_bar --size 2064x2752)
    sculptforge_ui_test(ipad_top_bar_13_landscape ipad_top_bar --size 2752x2064)
    sculptforge_ui_test(ipad_top_bar_11_portrait ipad_top_bar --size 1668x2388)
    sculptforge_ui_test(ipad_top_bar_11_landscape ipad_top_bar --size 2388x1668)
    # ... and its Save chip (state, arrow menu, long press): tests/ui/ipad_save_chip.sfui.
    sculptforge_ui_test(ipad_save_chip_13_portrait ipad_save_chip --size 2064x2752)
    sculptforge_ui_test(ipad_save_chip_13_landscape ipad_save_chip --size 2752x2064)
    sculptforge_ui_test(ipad_save_chip_11_landscape ipad_save_chip --size 2388x1668)
    # Android at its own densities (touch_display): a 20:9 phone both ways up and a 10-inch tablet; the More pop-over stays on screen.
    sculptforge_ui_test(android_top_bar_phone android_top_bar_phone --size 1080x2400)
    sculptforge_ui_test(android_top_bar_phone_landscape android_top_bar_phone_landscape --size 2400x1080)
    sculptforge_ui_test(android_top_bar_tablet android_top_bar_tablet --size 1600x2560)
    sculptforge_ui_test(touch_file_menu touch_file_menu --size 1344x2992)
    sculptforge_ui_test(file_menu_desktop_1440 file_menu_desktop --size 1440x900)
    sculptforge_ui_test(file_menu_desktop_2880 file_menu_desktop --size 2880x1800)
    # Android screens (touch_display): a 12.1in tablet in landscape and upright, and a phone; Automatic fits, the size row works.
    sculptforge_ui_test(android_ui_scale_2560 android_ui_scale --size 2560x1600)
    sculptforge_ui_test(android_ui_scale_portrait_1600 android_ui_scale_portrait --size 1600x2560)
    sculptforge_ui_test(android_ui_scale_phone_1080 android_ui_scale_phone --size 1080x2400)
    sculptforge_ui_test(android_ui_scale_shots_1440 android_ui_scale_shots --size 1440x900)
    sculptforge_ui_test(android_ui_scale_shots_2880 android_ui_scale_shots --size 2880x1800)
    set_tests_properties(ui_android_ui_scale_2560 ui_android_ui_scale_portrait_1600 ui_android_ui_scale_phone_1080 ui_android_ui_scale_shots_1440 ui_android_ui_scale_shots_2880 PROPERTIES LABELS "ui;dpi" TIMEOUT 300)
    # Benches (tests/ui/benches.sfui): the tab strip, each Bench's trays and shelves, at the widths reviewers shoot.
    sculptforge_ui_test(benches_classic_1440 benches_classic --size 1440x900)
    sculptforge_ui_test(benches_classic_2880 benches_classic --size 2880x1800)
    sculptforge_ui_test(benches_1440 benches --size 1440x900)
    sculptforge_ui_test(benches_2880 benches --size 2880x1800)
    sculptforge_ui_test(benches_phone_1080 benches_phone --size 1080x2400)
    # The UI scale slider (70-300 %, Automatic tick) at 1440 and 2880 px (Automatic = 100 / 200 % there).
    sculptforge_ui_test(ui_scale_prefs_1440 ui_scale_prefs --size 1440x900)
    sculptforge_ui_test(ui_scale_prefs_2880 ui_scale_prefs --size 2880x1800)
    set_tests_properties(ui_ui_scale_prefs_1440 ui_ui_scale_prefs_2880 PROPERTIES LABELS "ui;dpi" TIMEOUT 300)
    if(TEST ui_ui_scale)
      set_tests_properties(ui_ui_scale PROPERTIES LABELS "ui;dpi")
    endif()
    # A 5K monitor at 200, 250 and 300 % and on a 2x display (fonts at the pixel density; fenix 11-08).
    sculptforge_ui_test(hidpi_5k sizes/hidpi_5k --size 5120x2880)
    set_tests_properties(ui_hidpi_5k PROPERTIES LABELS "ui;dpi" TIMEOUT 300)
    # The UV Editor toolbar on a 4K screen (scales 1.0, 1.5 and 2.4): wrapped, nothing cut off, each control its own click.
    sculptforge_ui_test(uv_editor_scales_4k uv_editor_scales --size 3840x2160)
    # The Library on a 1280x720 screen (#80): its close button stays on screen.
    sculptforge_ui_test(library_small_screen_720 library_small_screen --size 1280x720)
    # Framing fits the model into the canvas the Library and the Sculpt Timeline leave free; the left shelf fits its
    # column (1080p at 100 / 150 / 200 %; tests/ui/hidpi/: only at that size).
    sculptforge_ui_test(frame_free_area_1080 hidpi/frame_free_area --size 1920x1080)
    # #107: every look's right tray on a 1280x720 screen; #105: a Windows laptop at 150-200 % (2560x1600 at 200 % is
    # 1280x800 logical px), nothing past the window's edges.
    sculptforge_ui_test(right_tray_looks_720 right_tray_looks --size 1280x720)
    sculptforge_ui_test(windows_dpi_2560 windows_dpi --size 2560x1600)
    sculptforge_ui_test(windows_dpi_2160 windows_dpi --size 2160x1350)
    # Part folders (#96) at 200 % on a 3200x1800 screen (tests/ui/hidpi/: scripts only run at their HiDPI size).
    sculptforge_ui_test(part_folders_hidpi hidpi/part_folders --size 3200x1800)
    # Trays and columns never scroll sideways at auto scale on a 1920x1200 screen (dm4nd on Discord).
    sculptforge_ui_test(tray_hscroll_hidpi hidpi/tray_hscroll --size 1920x1200)
    # The welcome window on a 1080x2400 phone at 300 %: inside the view, its X and Close reachable (Hameron, Pixel).
    sculptforge_ui_test(welcome_phone hidpi/welcome_phone --size 1080x2400)
    # The quick tour on a phone, upright and sideways at 300 %, then at a desktop scale: its window stays on the screen with Show me,
    # Back and Next reachable, on the tallest slide too.
    sculptforge_ui_test(quick_tour_phone_portrait hidpi/quick_tour_phone --size 1080x2400)
    sculptforge_ui_test(quick_tour_phone_landscape hidpi/quick_tour_phone --size 2400x1080)
    sculptforge_ui_test(quick_tour_touch hidpi/quick_tour_touch --size 390x844)
    # The quick tour's look (ring, dots, closing panel) at the shot sizes and on an upright 390x844 phone with the trays beside the view:
    # the window takes the screen's width and stays on it (artist-qa 12-08).
    sculptforge_ui_test(quick_tour_look_1440 quick_tour_look --size 1440x900)
    sculptforge_ui_test(quick_tour_look_2880 quick_tour_look --size 2880x1800)
    sculptforge_ui_test(quick_tour_look_phone quick_tour_look --size 390x844)
    # The welcome with a finger only (touch taps, Android's Back, safe-area insets), both ways up, two phone densities, and a
    # swipe that scrolls it in landscape: its X and Close whole and one tap closes (Hameron, Pixel, 11-13).
    sculptforge_ui_test(welcome_touch_portrait hidpi/welcome_touch --size 1080x2400)
    sculptforge_ui_test(welcome_touch_landscape hidpi/welcome_touch --size 2400x1080)
    sculptforge_ui_test(welcome_touch_350_portrait hidpi/welcome_touch_350 --size 1440x3120)
    sculptforge_ui_test(welcome_touch_350_landscape hidpi/welcome_touch_350 --size 3120x1440)
    sculptforge_ui_test(welcome_touch_scroll hidpi/welcome_touch_scroll --size 2400x1080)
    set_tests_properties(ui_right_tray_looks_720 ui_windows_dpi_2560 ui_windows_dpi_2160 PROPERTIES LABELS "ui;dpi" TIMEOUT 300)
    # Android tablets (Mali-G72): each tray opens and closes with one finger tap, wide, landscape and upright.
    sculptforge_ui_test(android_trays_wide_1920 hidpi/android_trays_wide --size 1920x1200)
    sculptforge_ui_test(android_trays_wide_2560 hidpi/android_trays_wide --size 2560x1600)
    sculptforge_ui_test(android_trays_narrow_1920 hidpi/android_trays_narrow --size 1920x1200)
    sculptforge_ui_test(android_trays_narrow_2000 hidpi/android_trays_narrow --size 2000x1200)
    sculptforge_ui_test(android_trays_narrow_2560 hidpi/android_trays_narrow --size 2560x1600)
    sculptforge_ui_test(android_trays_portrait_1200 hidpi/android_trays_portrait --size 1200x1920)
    sculptforge_ui_test(android_trays_portrait_1600 hidpi/android_trays_portrait --size 1600x2560)
    # The iPad turned (docs/ipad.md; the sizes are the iPads' points): upright, a tray is a sheet along the bottom and the 3D view
    # keeps 55 % of the height; sideways, columns; the window turns mid-script (window_size) without losing the model, the undo
    # history, a tray or a menu, and ends a stroke in flight.
    sculptforge_ui_test(ipad_portrait_820 hidpi/ipad_portrait --size 820x1180)
    sculptforge_ui_test(ipad_sizes_portrait_810 hidpi/ipad_sizes_portrait --size 810x1080)
    sculptforge_ui_test(ipad_sizes_portrait_820 hidpi/ipad_sizes_portrait --size 820x1180)
    sculptforge_ui_test(ipad_sizes_portrait_1032 hidpi/ipad_sizes_portrait --size 1032x1376)
    sculptforge_ui_test(ipad_sizes_portrait_1640 hidpi/ipad_sizes_portrait --size 1640x2360)
    sculptforge_ui_test(ipad_sizes_landscape_1080 hidpi/ipad_sizes_landscape --size 1080x810)
    sculptforge_ui_test(ipad_sizes_landscape_1180 hidpi/ipad_sizes_landscape --size 1180x820)
    sculptforge_ui_test(ipad_sizes_landscape_1376 hidpi/ipad_sizes_landscape --size 1376x1032)
    set_tests_properties(ui_ipad_portrait_820 ui_ipad_sizes_portrait_810 ui_ipad_sizes_portrait_820 ui_ipad_sizes_portrait_1032 ui_ipad_sizes_portrait_1640 ui_ipad_sizes_landscape_1080 ui_ipad_sizes_landscape_1180 ui_ipad_sizes_landscape_1376 PROPERTIES LABELS "ui;dpi" TIMEOUT 300)
    # A phone held upright (an Android phone 1080x2400 at 300 %, an iPhone-shaped 390x844 at 150 %): a tray is a bottom sheet too.
    sculptforge_ui_test(phone_sheet_portrait_1080 hidpi/phone_sheet_portrait --size 1080x2400)
    sculptforge_ui_test(phone_sheet_portrait_390 hidpi/phone_sheet_portrait_small --size 390x844)
    set_tests_properties(ui_phone_sheet_portrait_1080 ui_phone_sheet_portrait_390 PROPERTIES LABELS "ui;dpi" TIMEOUT 300)
    sculptforge_ui_test(user_guide_1080 user_guide --size 1920x1080)
    sculptforge_ui_test(timeline_under_windows_1080 timeline_under_windows --size 1920x1080) # the Timeline strip never over a floating window
    sculptforge_ui_test(timeline_under_windows_720 timeline_under_windows --size 1280x720)
    sculptforge_ui_test(timeline_under_windows_1440 timeline_under_windows --size 1440x900)
    sculptforge_ui_test(timeline_under_windows_2880 timeline_under_windows --size 2880x1800)
    sculptforge_ui_test(guide_spacemouse_probe_1440 guide_spacemouse_probe --size 1440x900) # the guide's macOS probe section
    sculptforge_ui_test(guide_spacemouse_probe_2880 guide_spacemouse_probe --size 2880x1800)
    # The mode matrix probes every registry action (tests/ui/mode_matrix.sfui): 3-10 min on a loaded CI runner in one
    # process, the longest test of every app T0, so it runs as eight shards side by side (SF_MODE_MATRIX_SHARD), first.
    # (Eight, not four: a mode costs nine cases, so a shard with ten of them took twice a shard with five.)
    foreach(k RANGE 7)
      sculptforge_ui_test(mode_matrix_${k}of8 mode_matrix)
      set_tests_properties(ui_mode_matrix_${k}of8 PROPERTIES TIMEOUT 600 COST 500)
      set_property(TEST ui_mode_matrix_${k}of8 APPEND PROPERTY ENVIRONMENT SF_UI_TIMEOUT=590 SF_MODE_MATRIX_SHARD=${k}/8)
    endforeach()
    # Seeded user-action fuzz, many seeds (tests/ui/monkey.sfui runs a few in T0): nightly only (T3).
    sculptforge_ui_test(monkey_many nightly/monkey_many)
    set_tests_properties(ui_monkey_many PROPERTIES LABELS "ui;nightly" TIMEOUT 1800)
    # The human-like stroke sweep (tests/ui/stroke_synth_sweep.sfui; T0 runs 3 seeds per brush) for 200 seeds (~2-4 min).
    sculptforge_ui_test(stroke_synth_sweep_night stroke_synth_sweep)
    set_tests_properties(ui_stroke_synth_sweep_night PROPERTIES LABELS "ui;nightly" TIMEOUT 1800)
    set_property(TEST ui_stroke_synth_sweep_night APPEND PROPERTY ENVIRONMENT SF_SWEEP_SEEDS=200 SF_UI_TIMEOUT=1790)
    # The Deform panel for the look review (tests/ui/sizes/: scripts only run at their own sizes).
    sculptforge_ui_test(deform_panel_1440 sizes/deform_panel --size 1440x900)
    sculptforge_ui_test(deform_panel_1024 sizes/deform_panel_1024 --size 1024x768)
    sculptforge_ui_test(deform_panel_1024_200 sizes/deform_panel_1024 --size 2048x1536)
    # Cut with X symmetry and its caps, for the look review at 1440 px, 100 % and 200 % (tests/ui/sizes/cut_symmetry.sfui).
    sculptforge_ui_test(cut_symmetry_1440 sizes/cut_symmetry --size 1440x900)
    sculptforge_ui_test(cut_symmetry_1440_200 sizes/cut_symmetry --size 2880x1800)
    # The right shelf's view toggles and the Size slider's ring at 1440 px, 100 % and 200 % (tests/ui/sizes/view_toggles.sfui).
    sculptforge_ui_test(view_toggles_1440 sizes/view_toggles --size 1440x900)
    sculptforge_ui_test(view_toggles_1440_200 sizes/view_toggles --size 2880x1800)
    # Preferences > Interface > Mask colour and the mask in it (tests/ui/sizes/mask_colour.sfui).
    sculptforge_ui_test(mask_colour_1440 sizes/mask_colour --size 1440x900)
    sculptforge_ui_test(mask_colour_1440_200 sizes/mask_colour --size 2880x1800)
    # The monkey's seeds start from one input style and Size (the Blender style's F once left a 1 px brush for every later seed).
    sculptforge_ui_test(monkey_state_reset_1440 sizes/monkey_state_reset --size 1440x900)
    sculptforge_ui_test(monkey_state_reset_1440_200 sizes/monkey_state_reset --size 2880x1800)
    # A shorter window: the view toggles fold into one View button (tests/ui/sizes/view_toggles_short.sfui).
    sculptforge_ui_test(view_toggles_1024 sizes/view_toggles_short --size 1024x768)
    sculptforge_ui_test(view_toggles_1024_200 sizes/view_toggles_short --size 2048x1536)
    # The right shelf with the console open holds still at every window height (tests/ui/sizes/shelf_console_*.sfui; the member's Retina: 982 logical px).
    sculptforge_ui_test(shelf_console_classic sizes/shelf_console_classic --size 1512x982)
    sculptforge_ui_test(shelf_console_forge sizes/shelf_console_forge --size 1512x982)
    # Cut caps, Wire on, low-poly and 20k spheres, for the look review at 1440 px, 100 % and 200 % (tests/ui/sizes/cut_cap_quality.sfui).
    sculptforge_ui_test(cut_cap_quality_1440 sizes/cut_cap_quality --size 1440x900)
    sculptforge_ui_test(cut_cap_quality_1440_200 sizes/cut_cap_quality --size 2880x1800)
    # Panels in windows of their own (Founding Member #1's request), for the look review at 1440 px, 100 % and 200 %.
    sculptforge_ui_test(detach_panels_1440 sizes/detach_panels --size 1440x900)
    sculptforge_ui_test(detach_panels_1440_200 sizes/detach_panels --size 2880x1800)
    # No two items share an ID (tpqz.draw, 0.14.5): the recipe editor beside the brush panel, and every palette and floating panel.
    sculptforge_ui_test(brush_recipe_ids_1440 sizes/brush_recipe_ids --size 1440x900)
    sculptforge_ui_test(brush_recipe_ids_1440_200 sizes/brush_recipe_ids --size 2880x1800)
    sculptforge_ui_test(sweep_ids_1440 sweep_ids --size 1440x900)
    sculptforge_ui_test(sweep_ids_languages_1440 sweep_ids_languages --size 1440x900) # (every palette and panel in each of the 10 languages)
    # My Panel (Member Request), for the look review at 1440 px, 100 % and 200 %.
    sculptforge_ui_test(my_panel_1440 sizes/my_panel --size 1440x900)
    sculptforge_ui_test(my_panel_1440_200 sizes/my_panel --size 2880x1800)
    sculptforge_ui_test(my_panel_controls_1440 sizes/my_panel_controls --size 1440x900)
    sculptforge_ui_test(my_panel_controls_1440_200 sizes/my_panel_controls --size 2880x1800)
    sculptforge_ui_test(shelves_anything_1440 sizes/shelves_anything --size 1440x900)
    sculptforge_ui_test(shelves_anything_1440_200 sizes/shelves_anything --size 2880x1800)
    sculptforge_ui_test(touch_add_to_shelf_1440 sizes/touch_add_to_shelf --size 1440x900)
    sculptforge_ui_test(touch_add_to_shelf_1440_200 sizes/touch_add_to_shelf --size 2880x1800)
    sculptforge_ui_test(touch_gestures_1440 sizes/touch_gestures --size 1440x900)
    sculptforge_ui_test(touch_gestures_1440_200 sizes/touch_gestures --size 2880x1800)
    sculptforge_ui_test(touch_finger_nav_1440 sizes/touch_finger_nav --size 1440x900)
    sculptforge_ui_test(touch_finger_nav_1440_200 sizes/touch_finger_nav --size 2880x1800)
    sculptforge_ui_test(my_panel_paths_1440 sizes/my_panel_paths --size 1440x900)
    sculptforge_ui_test(my_panel_paths_1440_200 sizes/my_panel_paths --size 2880x1800)
    sculptforge_ui_test(my_panel_layout_1440 sizes/my_panel_layout --size 1440x900)
    sculptforge_ui_test(my_panel_layout_1440_200 sizes/my_panel_layout --size 2880x1800)
    # My Panel must not flicker: the same stability scripts at 200 % (the free grid's columns and the window's fit are measured in scaled px).
    sculptforge_ui_test(my_panel_stable_200 my_panel_stable --size 2880x1800)
    sculptforge_ui_test(my_panel_stable_many_200 my_panel_stable_many --size 2880x1800)
    sculptforge_ui_test(my_panel_fit_1440 my_panel_fit --size 1440x900)
    sculptforge_ui_test(my_panel_fit_1440_200 my_panel_fit --size 2880x1800)
    # A crash leaves a note in the log file (#16). Needs no window.
    add_test(NAME crash_log COMMAND ${CMAKE_COMMAND} -DAPP=$<TARGET_FILE:sculptforge>
             -DDIR=${CMAKE_CURRENT_BINARY_DIR}/crash-log-test -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/crash_log.cmake)
    # The benchmark with all four experimental Performance settings on (12-20 crash on the owner's laptop): it ends normally.
    add_test(NAME bench_all_flags COMMAND ${CMAKE_COMMAND} -DAPP=$<TARGET_FILE:sculptforge>
             -DDIR=${CMAKE_CURRENT_BINARY_DIR}/bench-all-flags -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/bench_all_flags.cmake)
    set_tests_properties(bench_all_flags PROPERTIES LABELS ui TIMEOUT 320 RUN_SERIAL TRUE)
    # A portable copy keeps its data beside the program (src/core/DataDir.h): the real program, copied to a folder with
    # spaces with portable.txt, saves a value and the crash log there and nothing under the machine's own folders; the
    # folder moved, it finds the value; without the marker it is per-user again. Needs no window.
    add_test(NAME portable_data COMMAND ${CMAKE_COMMAND} -DAPP=$<TARGET_FILE:sculptforge>
             -DDIR=${CMAKE_CURRENT_BINARY_DIR}/portable-data-test -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/portable_data.cmake)
    # The Welcome back card stays unanswered until restored or declined, across quits, kills and autosaves (the real app and
    # UI test runs on one settings folder: tests/recovery/check_recovery_card.py; each part well under the 20 s budget).
    if(UNIX AND NOT APPLE AND Python3_Interpreter_FOUND)
      foreach(half answer answered held copies background closed stroke stuck)
        add_test(NAME ui_recovery_unanswered_${half} COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/recovery/check_recovery_card.py
                 $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_BINARY_DIR}/recovery-card-test-${half} ${half})
        set_tests_properties(ui_recovery_unanswered_${half} PROPERTIES LABELS ui TIMEOUT 300)
      endforeach()
    endif()
    # A Threads value saved in Preferences reaches the shared pool at the next start (#184; the 0.12.5 fix never ran in the
    # real app, the App's Document started the pool at 16 first). Starts the app twice, offscreen.
    if(NOT WIN32 AND Python3_Interpreter_FOUND)
      add_test(NAME threads_restart COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/threads_restart.py
               $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_BINARY_DIR}/threads-restart-test)
      set_tests_properties(threads_restart PROPERTIES LABELS ui TIMEOUT 300)
    endif()
    # Idle, the app draws nothing (#14) and uses next to no CPU: --measure-idle fails when it keeps drawing frames or
    # its process CPU is over SF_IDLE_CPU_MAX % of one core (4 s here: a spinning loop's 100 % fails it; the 30 s
    # nightly holds it to 2 %).
    add_test(NAME ui_idle_redraw COMMAND sculptforge --measure-idle 4)
    set_tests_properties(ui_idle_redraw PROPERTIES LABELS ui TIMEOUT 60 ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_IDLE_CPU_MAX=10")
    add_test(NAME ui_idle_cpu_30s COMMAND sculptforge --measure-idle 30)
    set_tests_properties(ui_idle_cpu_30s PROPERTIES LABELS "ui;nightly" TIMEOUT 120 RUN_SERIAL TRUE ENVIRONMENT "SF_NO_UPDATE_CHECK=1")
    # sculptforge --calibrate on this machine's GPU: the JSON it prints passes the schema check (it exits 1 if not).
    add_test(NAME ui_calibrate_json COMMAND sculptforge --calibrate-quick --calibrate-no-save)
    set_tests_properties(ui_calibrate_json PROPERTIES LABELS ui TIMEOUT 60)
    # A fast stroke in the interactive loop (dabs queued, placed a few milliseconds a frame): every dab lands on the
    # pointer's circle (#19).
    # (SF_STROKE_BACKLOG=0, here and in the ui_stroke_background tests: a machine that falls behind the pointer leaves dabs out on purpose, on a slow
    # runner maybe more than the tenth this check allows then. With none left out it wants 98 of 100, and a missing one is a lost one.)
    add_test(NAME ui_stroke_path COMMAND sculptforge --run "new_sphere" --measure-stroke 1.5)
    # (and a throwaway profile never asks the public feed: the guard ends the run if it does, core/UpdateCheck.h)
    set_tests_properties(ui_stroke_path PROPERTIES LABELS ui TIMEOUT 60 ENVIRONMENT "SF_NETWORK_GUARD=1;SF_STROKE_BACKLOG=0")
    # The pan and zoom keys in the interactive loop (0.12.5: updateKeyNav was only in the UI test loop, no key worked): tap and
    # hold of each action on its default key and rebound (tests/ui/key_nav.sfui covers the logic in the test runner's loop).
    add_test(NAME ui_key_nav_loop COMMAND sculptforge --run "new_sphere" --measure-key-nav)
    set_tests_properties(ui_key_nav_loop PROPERTIES LABELS ui TIMEOUT 90 ENVIRONMENT "SF_NO_UPDATE_CHECK=1")
    # A benchmark take (--benchmark-script, src/app/BenchTake.cpp) on a sphere: played in real time, a CSV row per
    # frame with the strokes' lag, and a video as long as the take (within 5%).
    if(Python3_Interpreter_FOUND)
      add_test(NAME bench_take_sphere COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_take.py
                                            $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/sphere.sfui
                                            ${CMAKE_CURRENT_BINARY_DIR}/bench-take --min-seconds 5)
      set_tests_properties(bench_take_sphere PROPERTIES LABELS ui TIMEOUT 240 RUN_SERIAL TRUE)
    endif()
    # A painted stroke's way to the graphics card in shares (render/AfterLift.h), in the app's own frame loop: only there is the view drawn, and so a
    # picture to paint on. Once for each step at which the card may refuse (SF_SPREAD_REFUSE), and with something else happening in the middle.
    function(sculptforge_after_lift_take name script share refuse)
      add_test(NAME ui_after_lift_${name} COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/${script}.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/after-lift-${name}.csv --size 1280x720)
      set_tests_properties(ui_after_lift_${name} PROPERTIES LABELS ui TIMEOUT 400 RUN_SERIAL TRUE ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST_VERTICES=1000;SF_SPREAD_SHARE_KB=${share};SF_SPREAD_REFUSE=${refuse};SF_TAKE_CHECKS=1")
    endfunction()
    sculptforge_after_lift_take(plain after_lift_spread 64 "-2")
    sculptforge_after_lift_take(plain_storage after_lift_spread 64 "-2") # (the pieces without fixed storage, as macOS and OpenGL 3.3 send them)
    sculptforge_after_lift_take(plain_storage_levels after_lift_levels 12 "-2")
    set_property(TEST ui_after_lift_plain_storage ui_after_lift_plain_storage_levels APPEND PROPERTY ENVIRONMENT "SF_SPREAD_PLAIN=1")
    set_property(TEST ui_after_lift_plain_storage_levels APPEND PROPERTY ENVIRONMENT "SF_TRIANGLE_BUDGET=100000")
    sculptforge_after_lift_take(first after_lift_spread 64 "0")
    sculptforge_after_lift_take(later after_lift_spread 64 "2")
    sculptforge_after_lift_take(swap after_lift_spread 64 "-1")
    sculptforge_after_lift_take(first_go after_lift_spread 64 "0 go")
    sculptforge_after_lift_take(later_go after_lift_spread 64 "2 go")
    sculptforge_after_lift_take(swap_go after_lift_spread 64 "-1 go")
    sculptforge_after_lift_take(middle after_lift_middle 12 "-2") # (a turned view gets a third of it a frame: 4 KB took a slow machine over 30 s)
    sculptforge_after_lift_take(levels after_lift_levels 12 "-2") # (the coarse levels come with the stroke; and, the card refusing, by a quiet sync)
    sculptforge_after_lift_take(levels_go after_lift_levels 64 "0")
    sculptforge_after_lift_take(levels_beside after_lift_levels_beside 1024 "-2") # (big shares: a new grid sends every point, on a slow machine too in a few frames)
    sculptforge_after_lift_take(turned after_lift_turned 64 "-2")
    sculptforge_after_lift_take(outline after_lift_outline 64 "-2")
    set_property(TEST ui_after_lift_turned ui_after_lift_outline APPEND PROPERTY ENVIRONMENT "SF_TRIANGLE_BUDGET=100000;SF_PICTURE_LAY_DELAY_MS=400;SF_AFTER_LIFT_FRAMES=1")
    sculptforge_after_lift_take(coarse after_lift_coarse 64 "-2") # (... on a machine that never draws it in full detail)
    set_property(TEST ui_after_lift_coarse APPEND PROPERTY ENVIRONMENT "SF_TAKE_TESTS=1;SF_TRIANGLE_BUDGET=100000;SF_STILL_FRAME_MS=0.001;SF_PICTURE_LAY_DELAY_MS=400;SF_AFTER_LIFT_FRAMES=1")
    sculptforge_after_lift_take(targets after_lift_targets 64 "-2") # (a turn makes no new target for the view)
    set_property(TEST ui_after_lift_targets APPEND PROPERTY ENVIRONMENT "SF_FAST_NAVIGATION_TRIANGLES=100000;SF_PICTURE_LAY_DELAY_MS=400")
    sculptforge_after_lift_take(tuning after_lift_tuning 64 "-2") # (frames of the picture measure no mesh)
    # (a view with a coarse level in it never stands: a budget that a very slow machine draws whole too)
    sculptforge_after_lift_take(stands after_lift_stands 12 "-2") # (at rest with a stroke on its way the view is drawn once: until something in it changes)
    sculptforge_after_lift_take(stands_part after_lift_stands_part 12 "-2") # (... a Part hidden and shown)
    sculptforge_after_lift_take(stands_capture after_lift_stands_capture 12 "-2") # (... a capture beside the model, and taken away)
    set_property(TEST ui_after_lift_stands ui_after_lift_stands_part ui_after_lift_stands_capture APPEND PROPERTY ENVIRONMENT "SF_TAKE_TESTS=1;SF_VIEW_STANDS=check;SF_SPREAD_HOLD_MS=8000;SF_SPREAD_LAST_MS=40000;SF_TRIANGLE_BUDGET=100000000")
    sculptforge_after_lift_take(stands_dropped after_lift_stands_dropped 64 "-2") # (... and a stroke among those it is drawn with is taken back)
    set_property(TEST ui_after_lift_stands_dropped APPEND PROPERTY ENVIRONMENT "SF_TAKE_TESTS=1;SF_VIEW_STANDS=check;SF_MOVE_LAY_MS=held;SF_TRIANGLE_BUDGET=100000000")
    sculptforge_after_lift_take(levels_given_up after_lift_levels_given_up 64 "-2")
    # (a drag the card draws, landing the same way; the card refusing the swap too)
    sculptforge_after_lift_take(move after_lift_move 12 "-2")
    sculptforge_after_lift_take(move_swap after_lift_move 12 "-1")
    sculptforge_after_lift_take(move_steps after_lift_move_steps 12 "-2")
    sculptforge_after_lift_take(move_rounds after_lift_move_rounds 12 "-2")
    sculptforge_after_lift_take(move_levels after_lift_move_levels 1024 "-2")
    sculptforge_after_lift_take(move_given_up after_lift_move_given_up 64 "-2")
    set_property(TEST ui_after_lift_move ui_after_lift_move_swap ui_after_lift_move_steps ui_after_lift_move_rounds ui_after_lift_move_levels ui_after_lift_move_given_up APPEND PROPERTY ENVIRONMENT
                 "SF_MOVE_SPREAD_FROM=0;SF_SPREAD_LAST_MS=5000")
    set_property(TEST ui_after_lift_move ui_after_lift_move_swap ui_after_lift_move_steps ui_after_lift_move_rounds APPEND PROPERTY ENVIRONMENT "SF_SPREAD_HOLD_MS=800")
    set_property(TEST ui_after_lift_move_rounds APPEND PROPERTY ENVIRONMENT "SF_CARD_LAY_FROM=4")
    set_property(TEST ui_after_lift_move_levels ui_after_lift_move_given_up APPEND PROPERTY ENVIRONMENT "SF_TRIANGLE_BUDGET=100000")
    set_property(TEST ui_after_lift_move_given_up APPEND PROPERTY ENVIRONMENT "SF_SPREAD_GIVE_UP=1")
    sculptforge_after_lift_take(pictures after_lift_pictures 12 "-2") # (the little pictures of the Parts and the silhouette wait for a stroke on its way)
    sculptforge_after_lift_take(still after_lift_still 12 "-2") # (a Still Render under way: with the stroke, not without it)
    sculptforge_after_lift_take(autosave after_lift_autosave 12 "-2") # (strokes without a rest: saved all the same, 10 s late at most)
    set_property(TEST ui_after_lift_still APPEND PROPERTY ENVIRONMENT "SF_STILL_PASS_MS=100")
    set_property(TEST ui_after_lift_autosave APPEND PROPERTY ENVIRONMENT "SF_AUTOSAVE_S=1")
    set_property(TEST ui_after_lift_middle ui_after_lift_pictures ui_after_lift_still ui_after_lift_autosave APPEND PROPERTY ENVIRONMENT "SF_SPREAD_HOLD_MS=800;SF_SPREAD_LAST_MS=5000")
    # (by the clock a software renderer has no time for the levels beside: one frame takes longer than all of a landing may)
    set_property(TEST ui_after_lift_levels_beside ui_after_lift_levels_given_up APPEND PROPERTY ENVIRONMENT "SF_SPREAD_LAST_MS=5000")
    set_property(TEST ui_after_lift_levels_given_up APPEND PROPERTY ENVIRONMENT "SF_SPREAD_GIVE_UP=1")
    set_property(TEST ui_after_lift_levels ui_after_lift_levels_go ui_after_lift_levels_beside ui_after_lift_levels_given_up APPEND PROPERTY ENVIRONMENT "SF_TRIANGLE_BUDGET=100000")
    if(Python3_Interpreter_FOUND)
      # A take that would save a file is refused, and can't lift that itself.
      add_test(NAME bench_take_refuses_files COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_take_refuses.py
                                                     $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_BINARY_DIR}/take-refuses)
      set_tests_properties(bench_take_refuses_files PROPERTIES LABELS ui TIMEOUT 240 RUN_SERIAL TRUE)
      # Strokes on the picture in the unlit view, a split view and at another view resolution (only the app's own loop paints there).
      add_test(NAME ui_picture_stroke_views COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_views_take.py
                                                    $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes
                                                    ${CMAKE_CURRENT_BINARY_DIR}/views-take)
      set_tests_properties(ui_picture_stroke_views PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE)
      # Level steps and a save pressed while a stroke on the picture is still being laid (only the app's own loop paints there).
      add_test(NAME ui_picture_stroke_levels COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_levels_take.py
                                                     $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/levels_stroke.sfui
                                                     ${CMAKE_CURRENT_BINARY_DIR}/levels-take)
      set_tests_properties(ui_picture_stroke_levels PROPERTIES LABELS ui TIMEOUT 300 RUN_SERIAL TRUE)
      # A quick second stroke is done again without the measuring that holds up the mesh; a card that can't move the picture by the dabs leaves its
      # strokes to the mesh.
      add_test(NAME ui_picture_stroke_quick COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_quick_take.py
                                                    $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes
                                                    ${CMAKE_CURRENT_BINARY_DIR}/quick-take)
      add_test(NAME ui_picture_stroke_quick_parts COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_quick_take.py
                                                          $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes
                                                          ${CMAKE_CURRENT_BINARY_DIR}/quick-parts-take quick_parts)
      set_tests_properties(ui_picture_stroke_quick ui_picture_stroke_quick_parts PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE)
      # Undo of a stroke that waits for the mesh: what every frame after it shows.
      add_test(NAME ui_picture_stroke_undo COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_undo_take.py
                                                   $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes
                                                   ${CMAKE_CURRENT_BINARY_DIR}/undo-take)
      set_tests_properties(ui_picture_stroke_undo PROPERTIES LABELS "ui;nightly" TIMEOUT 900 RUN_SERIAL TRUE)
      # Undo while a stroke goes from the mesh to the graphics card, held in each stage of it: the mesh is what it was, to the bit.
      add_test(NAME ui_undo_while_landing COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/undo_while_landing.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/undo-while-landing.csv --size 1280x720)
      set_tests_properties(ui_undo_while_landing PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_TAKE_TESTS=1;SF_TAKE_CHECKS=1")
      add_test(NAME ui_undo_while_landing_mirror COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/undo_while_landing_mirror.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/undo-while-landing_mirror.csv --size 1280x720)
      set_tests_properties(ui_undo_while_landing_mirror PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_TAKE_TESTS=1;SF_TAKE_CHECKS=1;SF_PICTURE_SYMMETRY=1")
      add_test(NAME ui_undo_while_landing_mirror_clay COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/undo_while_landing_mirror_clay.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/undo-while-landing_mirror_clay.csv --size 1280x720)
      set_tests_properties(ui_undo_while_landing_mirror_clay PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_TAKE_TESTS=1;SF_TAKE_CHECKS=1;SF_PICTURE_SYMMETRY=1")
      add_test(NAME ui_undo_while_landing_opened COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/undo_while_landing_opened.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/undo-while-landing_opened.csv --size 1280x720)
      set_tests_properties(ui_undo_while_landing_opened PROPERTIES LABELS ui TIMEOUT 400 RUN_SERIAL TRUE ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_TAKE_TESTS=1;SF_TAKE_CHECKS=1")
      # ... and with that switched off the first check after Undo says so (else the test above would prove nothing).
      add_test(NAME ui_undo_while_landing_sees COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/undo_while_landing.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/undo-while-landing_sees.csv --size 1280x720)
      set_tests_properties(ui_undo_while_landing_sees PROPERTIES LABELS ui TIMEOUT 200 RUN_SERIAL TRUE PASS_REGULAR_EXPRESSION "picture_backs is 0, expected == 1" ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_TAKE_TESTS=1;SF_TAKE_CHECKS=1;SF_UNDO_BROKEN=3")
      # The mesh is right before the graphics card has it: read there, nobody writes meanwhile, and a word that comes after Undo is not heard.
      add_test(NAME ui_mesh_right COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/mesh_right.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/ui_mesh_right.csv --size 1280x720)
      set_tests_properties(ui_mesh_right PROPERTIES LABELS ui TIMEOUT 400 RUN_SERIAL TRUE ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_TAKE_TESTS=1;SF_TAKE_CHECKS=1")
      # ... and with a plain store for that word the last check says so.
      add_test(NAME ui_mesh_right_sees COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/mesh_right.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/ui_mesh_right_sees.csv --size 1280x720)
      set_tests_properties(ui_mesh_right_sees PROPERTIES LABELS ui TIMEOUT 400 RUN_SERIAL TRUE PASS_REGULAR_EXPRESSION "mesh_right_said is 1, expected == 0" ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_TAKE_TESTS=1;SF_TAKE_CHECKS=1;SF_UNDO_BROKEN=5")
      # Undo right after the lift, seven ways: the model is that of the strokes left, to the bit.
      add_test(NAME ui_undo_at_once COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/undo_at_once.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/undo-at-once.csv --size 1280x720)
      set_tests_properties(ui_undo_at_once PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_TAKE_TESTS=1;SF_TAKE_CHECKS=1")
      add_test(NAME ui_undo_at_once_clay COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/undo_at_once_clay.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/undo-at-once_clay.csv --size 1280x720)
      set_tests_properties(ui_undo_at_once_clay PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_TAKE_TESTS=1;SF_TAKE_CHECKS=1")
      add_test(NAME ui_undo_at_once_mirror COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/undo_at_once_mirror.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/undo-at-once_mirror.csv --size 1280x720)
      set_tests_properties(ui_undo_at_once_mirror PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_TAKE_TESTS=1;SF_TAKE_CHECKS=1;SF_PICTURE_SYMMETRY=1")
      add_test(NAME ui_undo_at_once_mirror_clay COMMAND sculptforge --benchmark-script ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/undo_at_once_mirror_clay.sfui --benchmark-no-video
               --benchmark-out ${CMAKE_CURRENT_BINARY_DIR}/undo-at-once_mirror_clay.csv --size 1280x720)
      set_tests_properties(ui_undo_at_once_mirror_clay PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE ENVIRONMENT
        "SF_NO_UPDATE_CHECK=1;SF_ISOLATE=1;SF_STROKE_LOG=1;SF_PICTURE_SOFTWARE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000;SF_TAKE_TESTS=1;SF_TAKE_CHECKS=1;SF_PICTURE_SYMMETRY=1")
      # The picture taken while the pen rests: the same as at the press, once a rest; thrown away as soon as anything it shows has changed.
      add_test(NAME ui_picture_stroke_ahead COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_quick_take.py
                                                    $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes
                                                    ${CMAKE_CURRENT_BINARY_DIR}/ahead-take ahead)
      set_tests_properties(ui_picture_stroke_ahead PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE)
      add_test(NAME ui_picture_stroke_ahead_changes COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_quick_take.py
                                                            $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes
                                                            ${CMAKE_CURRENT_BINARY_DIR}/ahead-changes-take changes)
      set_tests_properties(ui_picture_stroke_ahead_changes PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE)
      # What a stroke's start leaves on the card is made before the press too: the same to the bit, never an old one, and a press without it works.
      foreach(part card card_changes card_old)
        add_test(NAME ui_picture_stroke_${part} COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_quick_take.py
                                                        $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes
                                                        ${CMAKE_CURRENT_BINARY_DIR}/${part}-take ${part})
        set_tests_properties(ui_picture_stroke_${part} PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE)
      endforeach()
      # (its control, the same take once more: a test of its own, since the two together took 176 s of the 150 on a slow Windows runner)
      add_test(NAME ui_picture_stroke_ahead_changes_seen COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_quick_take.py
                                                                 $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes
                                                                 ${CMAKE_CURRENT_BINARY_DIR}/ahead-changes-seen-take blind)
      set_tests_properties(ui_picture_stroke_ahead_changes_seen PROPERTIES LABELS ui TIMEOUT 600 RUN_SERIAL TRUE)
      # Presses on a turned view, and where a waiting stroke has carved the outline in, also with an undo between.
      foreach(part turned turned_more outline outline_behind outline_seen undone undone_mirror second_try_places second_try second_try_lift second_try_seen)
        add_test(NAME ui_picture_stroke_${part} COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_quick_take.py
                                                        $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes
                                                        ${CMAKE_CURRENT_BINARY_DIR}/${part}-take ${part})
        set_tests_properties(ui_picture_stroke_${part} PROPERTIES LABELS ui TIMEOUT 1200 RUN_SERIAL TRUE)
      endforeach()
      # (the three second_try takes press at the same places: measured once, by a test ctest runs before whichever of them it picks)
      set_tests_properties(ui_picture_stroke_second_try_places PROPERTIES FIXTURES_SETUP second_try_places)
      set_tests_properties(ui_picture_stroke_second_try ui_picture_stroke_second_try_lift ui_picture_stroke_second_try_seen PROPERTIES FIXTURES_REQUIRED second_try_places)
      # ... in every material: what the pen left on the picture against the mesh's own frame of the same stroke.
      add_test(NAME ui_picture_stroke_materials COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_materials_take.py
                                                        $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_BINARY_DIR}/materials-take)
      set_tests_properties(ui_picture_stroke_materials PROPERTIES LABELS ui TIMEOUT 900 RUN_SERIAL TRUE)
      # ... with Spray and the two stamps, also pressed while the stroke before is being laid.
      add_test(NAME ui_picture_stroke_types COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_types_take.py
                                                    $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_BINARY_DIR}/types-take spray drag_outline)
      add_test(NAME ui_picture_stroke_types_2 COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_types_take.py
                                                      $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_BINARY_DIR}/types-take-2 slide_stamp)
      add_test(NAME ui_picture_stroke_types_3 COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/takes/check_types_take.py
                                                      $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_BINARY_DIR}/types-take-3 drag_stamp)
      set_tests_properties(ui_picture_stroke_types ui_picture_stroke_types_2 ui_picture_stroke_types_3 PROPERTIES LABELS ui TIMEOUT 900 RUN_SERIAL TRUE)
      add_test(NAME bench_pack_run COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bench_pack_run.py $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_BINARY_DIR}/bench-pack-run)
      set_tests_properties(bench_pack_run PROPERTIES LABELS ui TIMEOUT 900 RUN_SERIAL TRUE)
      add_test(NAME bench_scene_names COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/bench_scene_names.py $<TARGET_FILE:sculptforge> ${CMAKE_CURRENT_BINARY_DIR}/bench-scene-names)
      set_tests_properties(bench_scene_names PROPERTIES LABELS "ui;nightly" TIMEOUT 900 RUN_SERIAL TRUE)
    endif()
    # Background dabs (a heavy mesh's stroke on the solver thread, no preview), forced on a light sphere: replaying
    # the stroke in the frame loop gives the same mesh, bit for bit, and its undo the mesh it started from.
    add_test(NAME ui_stroke_background COMMAND sculptforge --run "new_sphere" --measure-stroke 1.5)
    set_tests_properties(ui_stroke_background PROPERTIES LABELS ui TIMEOUT 60
                         ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_VERIFY=1;SF_BACKGROUND_DABS=1;SF_STROKE_BACKLOG=0")
    # The same with Background Preview (experimental): the preview never changes the mesh and the frame no longer waits
    # for a batch; the stroke still replays bit for bit.
    add_test(NAME ui_stroke_background_preview COMMAND sculptforge --run "new_sphere" --measure-stroke 1.5)
    set_tests_properties(ui_stroke_background_preview PROPERTIES LABELS ui TIMEOUT 60
                         ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_VERIFY=1;SF_BACKGROUND_DABS=1;SF_STROKE_BACKLOG=0;SF_BG_GHOST=1")
    # And with the persistent upload (experimental, SF_PERSISTENT_UPLOAD): staging buffers instead of glBufferSubData.
    add_test(NAME ui_stroke_persistent_upload COMMAND sculptforge --run "new_sphere" --measure-stroke 1.5)
    set_tests_properties(ui_stroke_persistent_upload PROPERTIES LABELS ui TIMEOUT 60
                         ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_VERIFY=1;SF_BACKGROUND_DABS=1;SF_STROKE_BACKLOG=0;SF_BG_GHOST=1;SF_PERSISTENT_UPLOAD=1")
    # A stroke on the picture over a mask, over hidden faces and into a layer, in the interactive loop: what is held keeps its place to the bit,
    # Undo and Redo are exact (ScreenFirstHeld.cpp).
    set(held_mask "mask_rect x0=-1 x1=0")
    set(held_hidden "hide_rect x0=0 x1=1")
    set(held_layer "layer_add")
    set(held_all "mask_rect y0=0 y1=1; hide_rect x0=0 x1=1; layer_add")
    foreach(held mask hidden layer all)
      add_test(NAME ui_stroke_picture_${held} COMMAND sculptforge --run "new_sphere; ${held_${held}}" --measure-stroke 1.5)
      set_tests_properties(ui_stroke_picture_${held} PROPERTIES LABELS ui TIMEOUT 90
                           ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_HELD=1;SF_MEASURE_BRUSH=Standard;SF_BENCH_ONE_SIDE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000")
    endforeach()
    # (the layer for a brush with a plane too: the lay's moves go into it whatever the brush)
    add_test(NAME ui_stroke_picture_layer_clay COMMAND sculptforge --run "new_sphere; ${held_layer}" --measure-stroke 1.5)
    set_tests_properties(ui_stroke_picture_layer_clay PROPERTIES LABELS ui TIMEOUT 90
                         ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_HELD=1;SF_MEASURE_BRUSH=Clay;SF_BENCH_ONE_SIDE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000")
    # With symmetry on: a mask, or hidden faces, on one side only. Each side holds what is held there.
    set(held_mask_low "mask_rect x0=-1 x1=0 y0=-1 y1=0")
    foreach(held mask mask_low all)
      add_test(NAME ui_stroke_picture_mirrored_${held} COMMAND sculptforge --run "new_sphere; ${held_${held}}" --measure-stroke 1.5)
      set_tests_properties(ui_stroke_picture_mirrored_${held} PROPERTIES LABELS ui TIMEOUT 90
                           PASS_REGULAR_EXPRESSION "held, both sides: on the picture.*: ok"
                           ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_HELD=1;SF_PICTURE_SYMMETRY=1;SF_BENCH_ONE_SIDE=0;SF_MEASURE_BRUSH=Standard;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000")
    endforeach()
    # The mask is cleared, inverted or painted while two strokes still wait: they keep the mask of their press.
    foreach(then mask_clear mask_invert paint)
      add_test(NAME ui_stroke_picture_then_${then} COMMAND sculptforge --run "new_sphere; ${held_mask}" --measure-stroke 1.5)
      set_tests_properties(ui_stroke_picture_then_${then} PROPERTIES LABELS ui TIMEOUT 90
                           ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_HELD=1;SF_MEASURE_HELD_THEN=${then};SF_MEASURE_BRUSH=Standard;SF_BENCH_ONE_SIDE=1;SF_SCREEN_FIRST=1;SF_SCREEN_FIRST_VERTICES=1000")
    endforeach()
    # Predictive strokes with the brush size changing every frame mid-stroke: each batch of dabs keeps the size it
    # was handed (no data race with the solver thread), replaying the stroke without the thread gives the same
    # mesh, bit for bit, and its undo the mesh it started from.
    add_test(NAME ui_stroke_resize COMMAND sculptforge --run "new_sphere" --measure-stroke 1.5)
    set_tests_properties(ui_stroke_resize PROPERTIES LABELS ui TIMEOUT 60 DISABLED TRUE # predictive strokes: not yet identical in every run
                         # (20/20 on a laptop; a loaded CI runner gave different positions, the replay identical to itself)
                         ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_RESIZE=1;SF_MEASURE_VERIFY=1;SF_PREDICTIVE_STROKE=1")
    # Ctrl+Z, or a click on the model, while a released stroke's dabs are still being placed: it waits for them (the
    # window keeps drawing) and then runs: the undo restores the mesh from before the stroke, the click is a stroke after it.
    add_test(NAME ui_stroke_drain_undo COMMAND sculptforge --run "new_sphere" --measure-stroke 1.5)
    set_tests_properties(ui_stroke_drain_undo PROPERTIES LABELS ui TIMEOUT 60
                         ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_VERIFY=1;SF_MEASURE_DRAIN=undo;SF_PREDICTIVE_STROKE=1")
    # And Ctrl+S: the file, opened again, is the finished stroke, bit for bit, and no frame waits on the stroke meanwhile.
    add_test(NAME ui_stroke_drain_save COMMAND sculptforge --run "new_sphere" --measure-stroke 1.5)
    set_tests_properties(ui_stroke_drain_save PROPERTIES LABELS ui TIMEOUT 60
                         ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_VERIFY=1;SF_MEASURE_DRAIN=save;SF_PREDICTIVE_STROKE=1")
    # And Esc while the Ctrl+Z waits: it is dropped, the stroke stays.
    add_test(NAME ui_stroke_drain_esc COMMAND sculptforge --run "new_sphere" --measure-stroke 1.5)
    set_tests_properties(ui_stroke_drain_esc PROPERTIES LABELS ui TIMEOUT 60
                         ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_VERIFY=1;SF_MEASURE_DRAIN=esc;SF_PREDICTIVE_STROKE=1")
    add_test(NAME ui_stroke_drain_click COMMAND sculptforge --run "new_sphere" --measure-stroke 1.5)
    set_tests_properties(ui_stroke_drain_click PROPERTIES LABELS ui TIMEOUT 60
                         ENVIRONMENT "SF_NO_UPDATE_CHECK=1;SF_MEASURE_VERIFY=1;SF_MEASURE_DRAIN=stroke;SF_PREDICTIVE_STROKE=1")
    # The system clipboard is one per desktop (one X server under CI's xvfb-run), and on X11 every SDL program asks a
    # new clipboard owner what it holds: a program that quits meanwhile makes the owner's answer fail (BadWindow).
    # Scripts that set, read or paste it (or click a Copy / Paste button) run alone under ctest -j.
    foreach(t ${SCULPTFORGE_UI_TESTS} shell_layout_1080 help_console_1080 size_popup_scaled stroke_popup_scaled user_guide_1080 ui_scale_900)
      string(REGEX REPLACE "_1080$|_scaled$|_900$" "" base ${t})
      get_filename_component(base ${base} NAME_WE)
      set(script ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui/${base}.sfui)
      get_filename_component(name ${t} NAME_WE)
      if(EXISTS ${script} AND TEST ui_${name})
        file(READ ${script} body)
        if(body MATCHES "(^|\n)(clipboard|expect_clipboard) |\"[^\"\n]*(Copy|Paste)[^\"\n]*\"|ctrl\\+[cvx]")
          set_tests_properties(ui_${name} PROPERTIES RUN_SERIAL TRUE)
        endif()
      endif()
    endforeach()
    # The longest UI tests start first under ctest -j (COST orders a parallel run; without it they may start last).
    foreach(t ui_make_sculptable ui_texture_transfer ui_bake)
      if(TEST ${t})
        set_tests_properties(${t} PROPERTIES COST 500)
      endif()
    endforeach()
    # Timed measurements run alone when ctest runs tests in parallel (CI: ctest -j): other tests' load must not
    # change what they measure.
    foreach(t ui_idle_redraw ui_calibrate_json ui_stroke_path ui_hardware_profile)
      if(TEST ${t})
        set_tests_properties(${t} PROPERTIES RUN_SERIAL TRUE)
      endif()
    endforeach()
    # The guide's keyboard table must match the app's default shortcuts (tools/guide/update_shortcuts.py).
    if(Python3_Interpreter_FOUND)
      sculptforge_runner(SCULPTFORGE_APP_RUNNER sculptforge)
      add_test(NAME ui_guide_shortcuts COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/guide/update_shortcuts.py
               --app ${SCULPTFORGE_APP_RUNNER} --check)
      set_tests_properties(ui_guide_shortcuts PROPERTIES LABELS ui TIMEOUT 300)
    endif()
  endif()
endif()
# Every ctest entry has a time limit (11-07: a sculptforge_tests shard spun for 4.5 h on the PC, holding it): a hang
# fails as "Timeout" with the test's name. 300 s unless the test sets its own; the shards get 600 s (about 45 s each on
# the PC, so room for sanitizer and debug builds), and the shard's last "[ RUN] name" line names the hung test.
if(SCULPTFORGE_BUILD_TESTS)
  get_directory_property(sf_all_tests TESTS)
  foreach(t ${sf_all_tests})
    get_test_property(${t} TIMEOUT sf_timeout)
    if(NOT sf_timeout)
      if(t MATCHES "^sculptforge_tests_[0-9]+of")
        set_tests_properties(${t} PROPERTIES TIMEOUT 600)
      else()
        set_tests_properties(${t} PROPERTIES TIMEOUT 300)
      endif()
    endif()
  endforeach()
  # One area label per entry, a smoke label on the quick cross-area set (tests/areas.map, docs/testing-flow.md).
  include(cmake/TestAreas.cmake)
  sculptforge_label_test_areas()
endif()
