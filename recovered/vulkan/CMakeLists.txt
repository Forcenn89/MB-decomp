cmake_minimum_required(VERSION 3.18)
cmake_policy(SET CMP0091 NEW)
project(MageBrosVulkan LANGUAGES CXX)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # GCC 16 defaults to a newer language mode. The game expects the C++17
  # std::filesystem UTF-8 string API, so require that mode explicitly.
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
endif()
# Ship one EXE, with no Visual C++ runtime DLLs beside it.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(magebros_vulkan_gameplay STATIC
  gameplay/legacy_runtime.cpp gameplay/legacy_hero.cpp gameplay/legacy_collidebox.cpp gameplay/legacy_map_collision.cpp
  gameplay/legacy_collision.cpp gameplay/legacy_hero_fire.cpp gameplay/legacy_bullet.cpp gameplay/legacy_genie_lamp.cpp gameplay/legacy_spline.cpp
  gameplay/legacy_boss_genie.cpp gameplay/legacy_boss_dragon_nest.cpp gameplay/legacy_boss_wizard.cpp gameplay/legacy_torch.cpp gameplay/legacy_platform.cpp gameplay/legacy_coin.cpp
  gameplay/legacy_enemy_base.cpp gameplay/legacy_enemy_creatures.cpp gameplay/legacy_enemy_traps.cpp
  gameplay/legacy_enemy_turtle_kiwi_ghost.cpp gameplay/legacy_enemy_fish_hammer_fan.cpp gameplay/legacy_environment_factory.cpp
  ../src/Geometry_CollisionCore.cpp ../src/Math3D_Matrix.cpp)
target_compile_features(magebros_vulkan_gameplay PRIVATE cxx_std_17)
target_include_directories(magebros_vulkan_gameplay BEFORE PRIVATE "${CMAKE_CURRENT_LIST_DIR}/gameplay/compat")
target_include_directories(magebros_vulkan_gameplay PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../include")
target_compile_definitions(magebros_vulkan_gameplay PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
if(NOT WIN32)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "Only Windows and Linux are supported.")
  endif()
  include(linux/build.cmake)
  return()
endif()

find_package(Vulkan REQUIRED)
enable_language(RC)

set(MAGEBROS_RES "${CMAKE_CURRENT_LIST_DIR}/../../baseline_stage1/assets/MageBros.resources.res")
if(EXISTS "${MAGEBROS_RES}")
  set_source_files_properties("${MAGEBROS_RES}" PROPERTIES EXTERNAL_OBJECT TRUE)
endif()

function(magebros_vulkan_target target)
  target_compile_features(${target} PRIVATE cxx_std_17)
  target_compile_definitions(${target} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX VK_USE_PLATFORM_WIN32_KHR)
  target_link_libraries(${target} PRIVATE Vulkan::Vulkan user32 gdi32)
  if(MSVC)
    target_link_options(${target} PRIVATE /MANIFEST:NO)
  endif()
endfunction()

option(MAGEBROS_BUILD_PROBE "Build the standalone Vulkan graphics probe" OFF)
if(MAGEBROS_BUILD_PROBE AND EXISTS "${MAGEBROS_RES}")
  add_executable(MageBros_Vulkan_Probe WIN32
    vulkan_probe.cpp vulkan_renderer.cpp vulkan_model_pipeline.cpp fxaa_pipeline.cpp smaa_pipeline.cpp level/level_pipeline.cpp "${MAGEBROS_RES}")
  magebros_vulkan_target(MageBros_Vulkan_Probe)
elseif(MAGEBROS_BUILD_PROBE)
  message(STATUS "Skipping the optional graphics probe because baseline resources are unavailable.")
endif()

option(MAGEBROS_BUILD_MODEL_VIEWER "Build the experimental Vulkan 3D model viewer" OFF)
if(MAGEBROS_BUILD_MODEL_VIEWER AND EXISTS "${MAGEBROS_RES}")
  find_program(MAGEBROS_GLSLC NAMES glslc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/Bin32")
  if(NOT MAGEBROS_GLSLC)
    message(FATAL_ERROR "glslc was not found. Install the shader compiler in Vulkan SDK, open a new command prompt and reconfigure.")
  endif()
  set(MODEL_VERTEX_SPV "${CMAKE_CURRENT_BINARY_DIR}/model.vert.spv")
  set(MODEL_FRAGMENT_SPV "${CMAKE_CURRENT_BINARY_DIR}/model.frag.spv")
  add_custom_command(OUTPUT "${MODEL_VERTEX_SPV}"
    COMMAND "${MAGEBROS_GLSLC}" "${CMAKE_CURRENT_LIST_DIR}/model.vert" -o "${MODEL_VERTEX_SPV}"
    DEPENDS model.vert VERBATIM)
  add_custom_command(OUTPUT "${MODEL_FRAGMENT_SPV}"
    COMMAND "${MAGEBROS_GLSLC}" "${CMAKE_CURRENT_LIST_DIR}/model.frag" -o "${MODEL_FRAGMENT_SPV}"
    DEPENDS model.frag VERBATIM)
  add_custom_target(magebros_vulkan_shaders DEPENDS "${MODEL_VERTEX_SPV}" "${MODEL_FRAGMENT_SPV}")
  add_executable(MageBros_Vulkan_ModelViewer WIN32
    vulkan_model_viewer.cpp vulkan_renderer.cpp vulkan_model_pipeline.cpp fxaa_pipeline.cpp smaa_pipeline.cpp level/level_pipeline.cpp x_model.cpp "${MAGEBROS_RES}")
  magebros_vulkan_target(MageBros_Vulkan_ModelViewer)
  add_dependencies(MageBros_Vulkan_ModelViewer magebros_vulkan_shaders)
  add_custom_command(TARGET MageBros_Vulkan_ModelViewer POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${MODEL_VERTEX_SPV}" "$<TARGET_FILE_DIR:MageBros_Vulkan_ModelViewer>/model.vert.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${MODEL_FRAGMENT_SPV}" "$<TARGET_FILE_DIR:MageBros_Vulkan_ModelViewer>/model.frag.spv"
    VERBATIM)
elseif(MAGEBROS_BUILD_MODEL_VIEWER)
  message(STATUS "Skipping the optional model viewer because baseline resources are unavailable.")
endif()

# Compile the recovered menu logic against the Vulkan menu adapter. The game
# and its DirectX target keep using their original headers and build settings.
find_program(MAGEBROS_LEVEL_GLSLC NAMES glslc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/Bin32")
if(NOT MAGEBROS_LEVEL_GLSLC)
  message(FATAL_ERROR "glslc was not found. Install the shader compiler in Vulkan SDK, then reconfigure.")
endif()
set(LEVEL_VERTEX_SPV "${CMAKE_CURRENT_BINARY_DIR}/level.vert.spv")
set(LEVEL_FRAGMENT_SPV "${CMAKE_CURRENT_BINARY_DIR}/level.frag.spv")
set(FXAA_VERTEX_SPV "${CMAKE_CURRENT_BINARY_DIR}/fxaa.vert.spv")
set(SMAA_FRAGMENT_SPV "${CMAKE_CURRENT_BINARY_DIR}/smaa.frag.spv")
set(FXAA_FRAGMENT_SPV "${CMAKE_CURRENT_BINARY_DIR}/fxaa.frag.spv")
add_custom_command(OUTPUT "${LEVEL_VERTEX_SPV}"
  COMMAND "${MAGEBROS_LEVEL_GLSLC}" "${CMAKE_CURRENT_LIST_DIR}/level/level.vert" -o "${LEVEL_VERTEX_SPV}"
  DEPENDS "${CMAKE_CURRENT_LIST_DIR}/level/level.vert" VERBATIM)
add_custom_command(OUTPUT "${LEVEL_FRAGMENT_SPV}"
  COMMAND "${MAGEBROS_LEVEL_GLSLC}" "${CMAKE_CURRENT_LIST_DIR}/level/level.frag" -o "${LEVEL_FRAGMENT_SPV}"
  DEPENDS "${CMAKE_CURRENT_LIST_DIR}/level/level.frag" VERBATIM)
add_custom_command(OUTPUT "${FXAA_VERTEX_SPV}"
  COMMAND "${MAGEBROS_LEVEL_GLSLC}" "${CMAKE_CURRENT_LIST_DIR}/fxaa.vert" -o "${FXAA_VERTEX_SPV}"
  DEPENDS "${CMAKE_CURRENT_LIST_DIR}/fxaa.vert" VERBATIM)
add_custom_command(OUTPUT "${FXAA_FRAGMENT_SPV}"
  COMMAND "${MAGEBROS_LEVEL_GLSLC}" "${CMAKE_CURRENT_LIST_DIR}/fxaa.frag" -o "${FXAA_FRAGMENT_SPV}"
  DEPENDS "${CMAKE_CURRENT_LIST_DIR}/fxaa.frag" VERBATIM)
add_custom_command(OUTPUT "${SMAA_FRAGMENT_SPV}"
  COMMAND "${MAGEBROS_LEVEL_GLSLC}" "${CMAKE_CURRENT_LIST_DIR}/smaa.frag" -o "${SMAA_FRAGMENT_SPV}"
  DEPENDS "${CMAKE_CURRENT_LIST_DIR}/smaa.frag" "${CMAKE_CURRENT_LIST_DIR}/third_party/smaa/SMAA.hlsl" VERBATIM)
add_custom_target(magebros_vulkan_level_shaders DEPENDS "${LEVEL_VERTEX_SPV}" "${LEVEL_FRAGMENT_SPV}" "${FXAA_VERTEX_SPV}" "${FXAA_FRAGMENT_SPV}" "${SMAA_FRAGMENT_SPV}")

# Our compiled shaders travel in the single EXE and are materialized into
# Extracted/shaders before Start. No original game assets are embedded.
string(REPLACE "\\" "/" MAGEBROS_LEVEL_VERTEX_SPV_RC "${LEVEL_VERTEX_SPV}")
string(REPLACE "\\" "/" MAGEBROS_LEVEL_FRAGMENT_SPV_RC "${LEVEL_FRAGMENT_SPV}")
string(REPLACE "\\" "/" MAGEBROS_FXAA_VERTEX_SPV_RC "${FXAA_VERTEX_SPV}")
string(REPLACE "\\" "/" MAGEBROS_FXAA_FRAGMENT_SPV_RC "${FXAA_FRAGMENT_SPV}")
string(REPLACE "\\" "/" MAGEBROS_SMAA_FRAGMENT_SPV_RC "${SMAA_FRAGMENT_SPV}")
configure_file(menu/level_shaders.rc.in level_shaders.rc @ONLY)
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/level_shaders.rc" PROPERTIES
  OBJECT_DEPENDS "${LEVEL_VERTEX_SPV};${LEVEL_FRAGMENT_SPV};${FXAA_VERTEX_SPV};${FXAA_FRAGMENT_SPV};${SMAA_FRAGMENT_SPV}")
set(MAGEBROS_PAUSE_ART "${CMAKE_CURRENT_LIST_DIR}/menu/pause_text.rgba")
set(MAGEBROS_UI_FONT_ART "${CMAKE_CURRENT_LIST_DIR}/menu/ui_font_text.rgba")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${MAGEBROS_PAUSE_ART}" "${MAGEBROS_UI_FONT_ART}")
file(SHA256 "${MAGEBROS_PAUSE_ART}" MAGEBROS_PAUSE_ART_SHA256)
file(SHA256 "${MAGEBROS_UI_FONT_ART}" MAGEBROS_UI_FONT_ART_SHA256)
configure_file(menu/pause_resources.rc.in pause_resources.rc @ONLY)
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/pause_resources.rc" PROPERTIES
  OBJECT_DEPENDS "${MAGEBROS_PAUSE_ART};${MAGEBROS_UI_FONT_ART}")
set(MAGEBROS_LAUNCHER_ICON "${CMAKE_CURRENT_LIST_DIR}/menu/magebros_launcher.ico")
string(REPLACE "\\" "/" MAGEBROS_LAUNCHER_ICON_RC "${MAGEBROS_LAUNCHER_ICON}")
configure_file(menu/launcher_icon.rc.in launcher_icon.rc @ONLY)
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/launcher_icon.rc" PROPERTIES
  OBJECT_DEPENDS "${MAGEBROS_LAUNCHER_ICON}")

# Build the MIDI-to-MP3 path into the same launcher EXE. TinySoundFont is
# downloaded at configure time and compiled directly into the converter; the
# GeneralUser GS bank is embedded as RCDATA, so neither is needed beside the EXE.
set(MAGEBROS_AUDIO_DEPS_DIR "${CMAKE_CURRENT_BINARY_DIR}/magebros-audio-deps")
file(MAKE_DIRECTORY "${MAGEBROS_AUDIO_DEPS_DIR}")
function(magebros_download_audio_file url destination minimum_size)
  if(NOT EXISTS "${destination}")
    file(DOWNLOAD "${url}" "${destination}" STATUS download_status
      TLS_VERIFY ON TIMEOUT 300 SHOW_PROGRESS)
    list(GET download_status 0 download_code)
    if(NOT download_code EQUAL 0)
      file(REMOVE "${destination}")
      message(FATAL_ERROR "Cannot download the built-in MIDI converter dependency: ${url}")
    endif()
  endif()
  if(NOT EXISTS "${destination}")
    message(FATAL_ERROR "The built-in MIDI converter dependency is missing: ${destination}")
  endif()
  file(SIZE "${destination}" dependency_size)
  if(dependency_size LESS minimum_size)
    file(REMOVE "${destination}")
    message(FATAL_ERROR "The downloaded MIDI converter dependency is incomplete: ${destination}")
  endif()
endfunction()
set(MAGEBROS_TSF_HEADER "${MAGEBROS_AUDIO_DEPS_DIR}/tsf.h")
set(MAGEBROS_GENERALUSER_SOUNDFONT "${MAGEBROS_AUDIO_DEPS_DIR}/GeneralUser-GS.sf2")
magebros_download_audio_file(
  "https://raw.githubusercontent.com/schellingb/TinySoundFont/853a0a171759f1ddba0de1442133a75912bbeffa/tsf.h"
  "${MAGEBROS_TSF_HEADER}" 50000)
magebros_download_audio_file(
  "https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/684543d/GeneralUser-GS.sf2"
  "${MAGEBROS_GENERALUSER_SOUNDFONT}" 30000000)
file(READ "${MAGEBROS_GENERALUSER_SOUNDFONT}" MAGEBROS_GENERALUSER_HEADER LIMIT 12 HEX)
string(SUBSTRING "${MAGEBROS_GENERALUSER_HEADER}" 0 8 MAGEBROS_GENERALUSER_RIFF)
string(SUBSTRING "${MAGEBROS_GENERALUSER_HEADER}" 16 8 MAGEBROS_GENERALUSER_KIND)
if(NOT MAGEBROS_GENERALUSER_RIFF STREQUAL "52494646" OR NOT MAGEBROS_GENERALUSER_KIND STREQUAL "7366626b")
  message(FATAL_ERROR "The downloaded GeneralUser GS bank is not a valid SF2 file.")
endif()
string(REPLACE "\\" "/" MAGEBROS_GENERALUSER_SOUNDFONT_RC "${MAGEBROS_GENERALUSER_SOUNDFONT}")
configure_file(menu/music_resources.rc.in music_resources.rc @ONLY)
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/music_resources.rc" PROPERTIES
  OBJECT_DEPENDS "${MAGEBROS_GENERALUSER_SOUNDFONT}")
set(MAGEBROS_TSF_LICENSE "${CMAKE_CURRENT_LIST_DIR}/third_party/TinySoundFont-LICENSE.txt")
set(MAGEBROS_GENERALUSER_LICENSE "${CMAKE_CURRENT_LIST_DIR}/third_party/GENERALUSER-GS-LICENSE.txt")
string(REPLACE "\\" "/" MAGEBROS_TSF_LICENSE_RC "${MAGEBROS_TSF_LICENSE}")
string(REPLACE "\\" "/" MAGEBROS_GENERALUSER_LICENSE_RC "${MAGEBROS_GENERALUSER_LICENSE}")
configure_file(menu/third_party_licenses.rc.in third_party_licenses.rc @ONLY)
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/third_party_licenses.rc" PROPERTIES
  OBJECT_DEPENDS "${MAGEBROS_TSF_LICENSE};${MAGEBROS_GENERALUSER_LICENSE}")
add_executable(MageBros_Launcher WIN32
  menu/vulkan_menu.cpp menu/menu_compat.cpp
  menu/startup_launcher.cpp menu/asset_launcher.cpp menu/resource_extractor.cpp menu/music_converter.cpp
  "${CMAKE_CURRENT_BINARY_DIR}/pause_resources.rc"
  "${CMAKE_CURRENT_BINARY_DIR}/level_shaders.rc"
  "${CMAKE_CURRENT_BINARY_DIR}/music_resources.rc"
  "${CMAKE_CURRENT_BINARY_DIR}/third_party_licenses.rc"
  "${CMAKE_CURRENT_BINARY_DIR}/launcher_icon.rc"
  menu/startup_dialog.rc
  menu/key_mapping_dialog.cpp menu/key_mapping_dialog.rc
  vulkan_renderer.cpp vulkan_model_pipeline.cpp fxaa_pipeline.cpp smaa_pipeline.cpp x_model.cpp
  level/level_pipeline.cpp level/level_data.cpp level/scene_data.cpp
  ../src/XTitle.cpp ../src/XGame.cpp ../src/JSprite.cpp ../src/JAscii.cpp
  ../src/JStandard_Round.cpp ../src/XStatus_Reset.cpp ../src/JMidi.cpp
  menu/isolated_music.cpp)
target_include_directories(MageBros_Launcher BEFORE PRIVATE "${CMAKE_CURRENT_LIST_DIR}/menu/compat")
target_include_directories(MageBros_Launcher PRIVATE "${MAGEBROS_AUDIO_DEPS_DIR}")
target_compile_definitions(MageBros_Launcher PRIVATE MAGEBROS_VULKAN_MENU_ONLY)
target_link_libraries(MageBros_Launcher PRIVATE magebros_vulkan_gameplay winmm advapi32 shell32 ole32 uuid strmiids mfplat mfreadwrite mfuuid)
magebros_vulkan_target(MageBros_Launcher)
add_custom_command(TARGET MageBros_Launcher POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:MageBros_Launcher>/Enhanced/textures"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:MageBros_Launcher>/Enhanced/models"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:MageBros_Launcher>/Enhanced/models/player"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:MageBros_Launcher>/Enhanced/models/wands"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:MageBros_Launcher>/Enhanced/music"
  VERBATIM)
add_dependencies(MageBros_Launcher magebros_vulkan_level_shaders)
set_property(TARGET MageBros_Launcher APPEND PROPERTY LINK_DEPENDS "${LEVEL_VERTEX_SPV}" "${LEVEL_FRAGMENT_SPV}" "${FXAA_VERTEX_SPV}" "${FXAA_FRAGMENT_SPV}" "${SMAA_FRAGMENT_SPV}")
# Original resources and MIDI are deliberately not linked or copied by this target.
# Runtime files are unpacked from our own RCDATA after an explicit asset import.
if(MINGW)
  target_link_options(MageBros_Launcher PRIVATE -static -static-libgcc -static-libstdc++)
endif()
set_target_properties(MageBros_Launcher PROPERTIES OUTPUT_NAME "MB-decomp")
install(TARGETS MageBros_Launcher RUNTIME DESTINATION .)

# Compatibility build targets produce the same single executable.
add_custom_target(MageBros_Vulkan_Game DEPENDS MageBros_Launcher)
add_custom_target(MageBros_Vulkan_MenuTest DEPENDS MageBros_Launcher)
