# afrorecomp - ReXGlue Recompiled Project
#
# SDK boilerplate lives in generated/rexglue.cmake.

cmake_minimum_required(VERSION 3.25)
project(afrorecomp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(generated/rexglue.cmake)

# Sources
set(AFRORECOMP_SOURCES
    src/main.cpp
    src/language_picker.cpp
    src/frame_pacing.cpp
    src/afro_menu.cpp
    src/mesh_bounds.cpp
    src/quad_buffer.cpp
    src/spawn_guard.cpp
)

# Single version source: app/VERSION (bump per release).
file(STRINGS VERSION AFRO_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION)

# Game icon: generated privately by tools/extract_icon.py (gitignored).
if(WIN32 AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/afro_icon.ico)
    enable_language(RC)
    list(APPEND AFRORECOMP_SOURCES src/afro_icon.rc)
endif()

if(WIN32)
    add_executable(afrorecomp WIN32 ${AFRORECOMP_SOURCES})
else()
    add_executable(afrorecomp ${AFRORECOMP_SOURCES})
endif()

rexglue_setup_target(afrorecomp GPU_PLUGINS xenos)
# Proton builds use the existing D3D12 plugin. Keep this definition off the
# generated guest sources so changing the host renderer never rebuilds them.
if(WIN32 AND NOT CMAKE_CROSSCOMPILING)
    set_property(SOURCE src/main.cpp src/language_picker.cpp APPEND PROPERTY
                 COMPILE_DEFINITIONS AFRO_WINDOWS_VULKAN=1)
endif()
target_compile_definitions(afrorecomp PRIVATE AFRO_VERSION="${AFRO_VERSION}")
# region/afro_region.h: written by tools/region_config.py (tools/build_win.bat).
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/region/afro_region.h)
    message(FATAL_ERROR "app/region/afro_region.h is missing: run python tools/region_config.py app")
endif()
target_include_directories(afrorecomp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/region)

# Source snapshots shipped with setup may omit the developer checks.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../checks/test_mesh_bounds.cpp")
    add_executable(test_mesh_bounds EXCLUDE_FROM_ALL ../checks/test_mesh_bounds.cpp)
    target_include_directories(test_mesh_bounds PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} region)
    target_compile_options(test_mesh_bounds PRIVATE -msse4.1)
    target_link_libraries(test_mesh_bounds PRIVATE rex::runtime)
endif()
