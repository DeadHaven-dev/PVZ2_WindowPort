cmake_minimum_required(VERSION 3.21)
project(PvZ2Windows LANGUAGES CXX RC)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(VGMSTREAM_CLI NAMES vgmstream-cli REQUIRED)
set(PVZ_APK "" CACHE FILEPATH "Original PvZ2 North America APK")
set(PVZ_OBB "" CACHE FILEPATH "Original PvZ2 North America main expansion")
foreach(file IN ITEMS PVZ_APK PVZ_OBB)
  if(NOT EXISTS "${${file}}")
    message(FATAL_ERROR "Supply -D${file}=<path to original input>")
  endif()
endforeach()
set(assets "${CMAKE_CURRENT_BINARY_DIR}/assets")
add_custom_command(OUTPUT "${assets}/game_data.h" "${assets}/images.rc"
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/import_assets.py"
    "${PVZ_APK}" "${PVZ_OBB}" "${assets}" "${VGMSTREAM_CLI}"
  DEPENDS import_assets.py animation.py soundbank.py "${PVZ_APK}" "${PVZ_OBB}"
  VERBATIM)
add_custom_target(import_game DEPENDS "${assets}/game_data.h" "${assets}/images.rc")
add_custom_command(OUTPUT "${assets}/world_data.h" "${assets}/worlds.rc"
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/worlds.py"
    "${PVZ_OBB}" "${assets}" "${VGMSTREAM_CLI}"
  DEPENDS worlds.py import_assets.py animation.py soundbank.py "${PVZ_OBB}"
  VERBATIM)
add_custom_target(import_worlds DEPENDS "${assets}/world_data.h" "${assets}/worlds.rc")
foreach(part IN ITEMS egypt_art egypt mummy_art pirate_art pirate voyage_art crew_art)
  add_custom_command(OUTPUT "${assets}/${part}_data.h" "${assets}/${part}.rc"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/${part}.py"
      "${PVZ_OBB}" "${assets}" "${VGMSTREAM_CLI}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${part}.py" egypt_art.py worlds.py import_assets.py animation.py soundbank.py "${PVZ_OBB}"
    VERBATIM)
  add_custom_target(import_${part} DEPENDS "${assets}/${part}_data.h" "${assets}/${part}.rc")
endforeach()
add_custom_command(OUTPUT "${assets}/egypt_data.h" APPEND DEPENDS almanac.py pyramid.py egypt_music.py)
add_custom_command(OUTPUT "${assets}/pirate_art_data.h" APPEND DEPENDS mummy_art.py egypt.py)
add_custom_command(OUTPUT "${assets}/pirate_data.h" APPEND DEPENDS egypt.py)
add_custom_command(OUTPUT "${assets}/voyage_art_data.h" APPEND DEPENDS pirate_art.py mummy_art.py egypt.py)
add_custom_command(OUTPUT "${assets}/crew_art_data.h" APPEND DEPENDS pirate_art.py mummy_art.py egypt.py)
add_library(port_images OBJECT "${assets}/images.rc" "${assets}/worlds.rc" "${assets}/egypt_art.rc" "${assets}/egypt.rc" "${assets}/mummy_art.rc" "${assets}/pirate_art.rc" "${assets}/pirate.rc" "${assets}/voyage_art.rc" "${assets}/crew_art.rc")
add_dependencies(port_images import_game import_worlds import_egypt_art import_egypt import_mummy_art import_pirate_art import_pirate import_voyage_art import_crew_art)
function(configure_port target)
  add_dependencies(${target} import_game import_worlds import_egypt_art import_egypt import_mummy_art import_pirate_art import_pirate import_voyage_art import_crew_art)
  target_sources(${target} PRIVATE $<TARGET_OBJECTS:port_images>)
  target_include_directories(${target} PRIVATE "${assets}")
  target_compile_definitions(${target} PRIVATE UNICODE _UNICODE)
  target_link_libraries(${target} PRIVATE gdiplus shlwapi shell32 ole32 gdi32 user32 dsound advapi32 cabinet)
endfunction()
add_executable(PvZ2-Windows WIN32 window.cpp)
configure_port(PvZ2-Windows)
set_target_properties(PvZ2-Windows PROPERTIES OUTPUT_NAME "pvz2-windows")
include(CTest)
if(BUILD_TESTING)
  add_executable(port-test test.cpp)
  configure_port(port-test)
  # The integration suite hosts several complete Views in a single stack frame.
  if(MSVC)
    target_link_options(port-test PRIVATE /STACK:8388608)
  endif()
  add_test(NAME native-tutorial COMMAND port-test)
endif()
