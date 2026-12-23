# Native Linux platform; no Windows import libraries or resource compiler.
find_package(Vulkan REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(SDL2_MIXER REQUIRED IMPORTED_TARGET SDL2_mixer)
pkg_check_modules(SDL2_TTF REQUIRED IMPORTED_TARGET SDL2_ttf)
find_program(GLSLC glslc REQUIRED)
find_package(Threads REQUIRED)
set(SHADER_SOURCES level/level.vert level/level.frag fxaa.vert fxaa.frag smaa.frag)
set(SHADERS)
foreach(shader IN LISTS SHADER_SOURCES)
  get_filename_component(name "${shader}" NAME)
  set(output "${CMAKE_CURRENT_BINARY_DIR}/shaders/${name}.spv")
  add_custom_command(OUTPUT "${output}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
    COMMAND "${GLSLC}" "${CMAKE_CURRENT_SOURCE_DIR}/${shader}" -o "${output}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${shader}"
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/smaa/SMAA.hlsl"
    VERBATIM)
  list(APPEND SHADERS "${output}")
endforeach()
add_custom_target(magebros_linux_shaders ALL DEPENDS ${SHADERS})
add_executable(MageBros_Launcher
  menu/vulkan_menu.cpp menu/menu_compat.cpp linux/platform.cpp linux/launcher.cpp linux/music.cpp linux/import_assets.cpp
  vulkan_renderer.cpp vulkan_model_pipeline.cpp fxaa_pipeline.cpp smaa_pipeline.cpp x_model.cpp
  level/level_pipeline.cpp level/level_data.cpp level/scene_data.cpp
  ../src/XTitle.cpp ../src/XGame.cpp ../src/JSprite.cpp ../src/JAscii.cpp
  ../src/JStandard_Round.cpp ../src/XStatus_Reset.cpp)
target_compile_features(MageBros_Launcher PRIVATE cxx_std_17)
target_compile_definitions(MageBros_Launcher PRIVATE MAGEBROS_VULKAN_MENU_ONLY MAGEBROS_LINUX NOMINMAX)
target_include_directories(MageBros_Launcher BEFORE PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/menu/compat")
target_link_libraries(MageBros_Launcher PRIVATE magebros_vulkan_gameplay Vulkan::Vulkan
  PkgConfig::SDL2 PkgConfig::SDL2_MIXER PkgConfig::SDL2_TTF Threads::Threads)
add_dependencies(MageBros_Launcher magebros_linux_shaders)
# Defaults are kept separate from the writable user directory.
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../../assets/Enhanced/"
        DESTINATION linux-data/enhanced-defaults)
set_target_properties(MageBros_Launcher PROPERTIES OUTPUT_NAME "MB-decomp")
install(TARGETS MageBros_Launcher RUNTIME DESTINATION .)
install(FILES ${SHADERS} DESTINATION linux-data/shaders)
install(FILES menu/pause_text.rgba menu/ui_font_text.rgba DESTINATION linux-data)
install(FILES third_party/GENERALUSER-GS-LICENSE.txt DESTINATION linux-data)
install(PROGRAMS linux/MageBros.sh DESTINATION . RENAME MB-decomp.sh)
install(PROGRAMS linux/convert_music.sh DESTINATION .)
# Use a supplied bank or download the pinned GeneralUser GS release into the
# build directory. Keep game assets outside the source repository.
set(MAGEBROS_SOUNDFONT "" CACHE FILEPATH "Existing GeneralUser GS soundfont")
if(NOT MAGEBROS_SOUNDFONT)
  set(MAGEBROS_SOUNDFONT "${CMAKE_CURRENT_BINARY_DIR}/GeneralUser-GS.sf2")
  set(sf_sha "9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe")
  if(NOT EXISTS "${MAGEBROS_SOUNDFONT}")
    file(DOWNLOAD
      "https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/684543d/GeneralUser-GS.sf2"
      "${MAGEBROS_SOUNDFONT}" EXPECTED_HASH "SHA256=${sf_sha}"
      TLS_VERIFY ON STATUS sf_status TIMEOUT 300)
    list(GET sf_status 0 sf_code)
    if(NOT sf_code EQUAL 0)
      file(REMOVE "${MAGEBROS_SOUNDFONT}")
      message(FATAL_ERROR "GeneralUser GS download failed: ${sf_status}. Set MAGEBROS_SOUNDFONT to a local SF2 file.")
    endif()
  endif()
endif()
if(NOT EXISTS "${MAGEBROS_SOUNDFONT}")
  message(FATAL_ERROR "GeneralUser GS not found. Set MAGEBROS_SOUNDFONT to an existing SF2 file.")
endif()
file(READ "${MAGEBROS_SOUNDFONT}" sf_header LIMIT 12 HEX)
string(LENGTH "${sf_header}" sf_header_len)
if(sf_header_len LESS 24)
  message(FATAL_ERROR "Soundfont is too short.")
endif()
string(SUBSTRING "${sf_header}" 0 8 sf_riff)
string(SUBSTRING "${sf_header}" 16 8 sf_kind)
if(NOT sf_riff STREQUAL "52494646" OR NOT sf_kind STREQUAL "7366626b")
  message(FATAL_ERROR "MAGEBROS_SOUNDFONT must point to a SoundFont SF2 file.")
endif()
install(FILES "${MAGEBROS_SOUNDFONT}" DESTINATION linux-data RENAME GeneralUser-GS.sf2)
