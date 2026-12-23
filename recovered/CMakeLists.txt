cmake_minimum_required(VERSION 3.18)
project(MageBrosRecoveredStage58 LANGUAGES CXX)
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "This partial target requires Windows x86 and legacy DirectX 7 headers")
endif()
# Recovered source object target. All project PDB function records are accounted for,
# but this reconstructed code has not been compiled, linked, or checked at runtime.
add_library(magebros_recovered_stage58 OBJECT
  src/WinMain_recovered.cpp
  src/CD3DApplication_Run.cpp
  src/CD3DApplication_Render3DEnvironment.cpp
  src/XApplication_FrameMove.cpp
  src/XApplication_Render.cpp
  src/XApplication_Accessors.cpp
  src/CD3DApplication_Initialize.cpp
  src/CD3DApplication_Accessors.cpp
  src/XApplication_Initialize.cpp
  src/XStatus_Reset.cpp
  src/XMap_LoadMapArray.cpp
  src/XMap_Construction.cpp
  src/GetStringListFromResource.cpp
  src/CD3DApplication_Create.cpp
  src/CD3DFramework7_Storage.cpp
  src/CD3DFramework7_Present.cpp
  src/CD3DFramework7_Initialize.cpp
  src/CD3DFramework7_Buffers.cpp
  src/CD3DApplication_Messages.cpp
  src/CD3DApplication_ChangeEnvironment.cpp
  src/XApplication_Messages.cpp
  src/D3DEnum.cpp
  src/D3DEnum_Dialog.cpp
  src/JString.cpp
  src/JList.cpp
  src/JStringList.cpp
  src/JStringList_File.cpp
  src/JMidi.cpp
  src/JSound.cpp
  src/JSurface.cpp
  src/DDraw_Bitmap.cpp
  src/D3DUtil_Surface.cpp
  src/D3DTexture_Registry.cpp
  src/D3DTexture_Surface.cpp
  src/D3DUtil_Math.cpp
  src/D3DUtil_IdentityMatrix.cpp
  src/Math3D_Matrix.cpp
  src/D3DMath_Transforms.cpp
  src/D3DMath_MatrixInvert.cpp
  src/D3DMath_VectorOps.cpp
  src/D3DMath_Quaternion.cpp
  src/D3DMath_QuaternionMatrix.cpp
  src/JSpline_Spline.cpp
  src/XCollideBox.cpp
  src/JModel.cpp
  src/JObject3D.cpp
  src/JWinReg_Settings.cpp
  src/XRegister_Settings.cpp
  src/XRegister_Dialog.cpp
  src/JDInput_State.cpp)
target_sources(magebros_recovered_stage58 PRIVATE
  src/JStandard_Round.cpp
  src/JStandard.cpp
  src/JSprite.cpp
  src/JAscii.cpp
  src/XCamera.cpp
  src/XMap_Size.cpp
  src/XMap_Queries.cpp
  src/XMap_Collision.cpp
  src/XMap_Support.cpp
  src/XMapObject_Core.cpp)
target_sources(magebros_recovered_stage58 PRIVATE
  src/XMapObject_Concrete.cpp
  src/XEnemy_Foundation.cpp)
target_sources(magebros_recovered_stage58 PRIVATE
  src/XEnemy_Bee_Squid.cpp
  src/XEnemy_Turtle_Kiwi_Ghost.cpp
  src/XEnemy_Fish_Hammer_NeedleFan.cpp
  src/XEnemy_Needle_Fans.cpp)
target_include_directories(magebros_recovered_stage58 PRIVATE
  include
  "$ENV{DXSDK_DIR}/Include"
)
target_link_directories(magebros_recovered_stage58 INTERFACE
  "$ENV{DXSDK_DIR}/Lib/x86"
)
target_compile_features(magebros_recovered_stage58 PRIVATE cxx_std_17)
# DirectInput 7 creation is resolved from dinput.dll at runtime; GUID data remains linked.
target_link_libraries(magebros_recovered_stage58 INTERFACE advapi32 ddraw dinput8 dxguid d3dxof winmm dsound gdi32 user32)
if(MSVC)
target_compile_options(magebros_recovered_stage58 PRIVATE /Zc:throwingNew-)
endif()
target_sources(magebros_recovered_stage58 PRIVATE
  src/XEnemy_EnvironmentFactory.cpp
  src/XCoin.cpp
  src/XPlatform.cpp
  src/XHeroFire.cpp
  src/XHero.cpp
  src/XParticle.cpp
  src/XTorch.cpp
  src/XCandle.cpp
  src/XBullet.cpp
  src/XGame.cpp
  src/XShadow.cpp
  src/XShop.cpp
  src/XStatusDisplay.cpp
  src/XBoss_Base_Genie.cpp
  src/XBoss_Dragon_Nest.cpp)

# Block 49: Wizard boss and its weapon state machines.
target_sources(magebros_recovered_stage58 PRIVATE
  src/XBoss_Wizard.cpp)

# Block 50: application save/status routines, sticky-key handling and FPS display.
target_sources(magebros_recovered_stage58 PRIVATE
  src/XAppMain.cpp)

# Block 51: DirectX .x file loading, mesh processing, transforms and rendering.
target_sources(magebros_recovered_stage58 PRIVATE
  src/D3DFile.cpp)

# Block 52: title, registration, save-slot and ending screens.
target_sources(magebros_recovered_stage58 PRIVATE
  src/XTitle.cpp)

# Block 53: registry value methods, debug spheres and Direct3D app utilities.
target_sources(magebros_recovered_stage58 PRIVATE
  src/JDebugTool.cpp
  src/CD3DApplication_Utility.cpp)


# Block 54: collision geometry, triangle intersection and box-tree traversal.
target_sources(magebros_recovered_stage58 PRIVATE
  src/Geometry_CollisionCore.cpp)

# Block 55: collision-model construction, tree traversal and query results.
target_sources(magebros_recovered_stage58 PRIVATE
  src/CollisionModel3D_Build.cpp
  src/CollisionModel3D_Collision.cpp)

# Block 57: registration, string encoding/file routines, legacy D3D types,
# palette helpers and framework error reporting.

# Block 58: provide a Windows GUI link target and the byte-preserved original resources.
# MageBros.resources.res contains the 390 resources extracted and hash-checked in
# baseline_stage1/analysis/resources.json; it avoids a lossy .rc reconstruction.
set(MAGEBROS_RESOURCE_OBJECT
  "${CMAKE_CURRENT_LIST_DIR}/../baseline_stage1/assets/MageBros.resources.res")
if(NOT EXISTS "${MAGEBROS_RESOURCE_OBJECT}")
  message(FATAL_ERROR "Missing original resource object: ${MAGEBROS_RESOURCE_OBJECT}")
endif()
set_source_files_properties("${MAGEBROS_RESOURCE_OBJECT}" PROPERTIES EXTERNAL_OBJECT TRUE)
add_executable(magebros_recovered_stage58_exe WIN32 "${MAGEBROS_RESOURCE_OBJECT}")
target_link_libraries(magebros_recovered_stage58_exe PRIVATE magebros_recovered_stage58)
if(MSVC)
  # The preserved resource object already contains the original RT_MANIFEST (ID 1).
  target_link_options(magebros_recovered_stage58_exe PRIVATE "/MANIFEST:NO")
endif()
set_target_properties(magebros_recovered_stage58_exe PROPERTIES OUTPUT_NAME "MageBros_Reconstructed_Stage58")

set(MAGEBROS_MIDI_FILES)
foreach(track 01 02 03 04 05 06)
  list(APPEND MAGEBROS_MIDI_FILES
    "${CMAKE_CURRENT_LIST_DIR}/../baseline_stage1/original/Music${track}.mid")
endforeach()
add_custom_command(TARGET magebros_recovered_stage58_exe POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    ${MAGEBROS_MIDI_FILES} "$<TARGET_FILE_DIR:magebros_recovered_stage58_exe>"
  VERBATIM)
