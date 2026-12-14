cmake_minimum_required(VERSION 3.25)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if ("${CMAKE_SYSTEM_NAME}" STREQUAL "iOS" OR IOS)
    set(CMAKE_OSX_ARCHITECTURES "arm64")
elseif (NOT DEFINED CMAKE_OSX_ARCHITECTURES OR "${CMAKE_OSX_ARCHITECTURES}" STREQUAL "")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
endif()
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(Incluse VERSION 1.0.0)

# Pin expected versions for runtime version-mismatch warning popup.
# Automatically reads sibling upstream mod.json files if present, with pinned defaults for standalone builds.
set(INCLUSE_EXPECTED_GEODE_VERSION "6.1.0")
set(INCLUSE_EXPECTED_AP_VERSION "v1.6.0-beta.12")
set(INCLUSE_EXPECTED_DT_VERSION "v3.1.5")

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/mod.json")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/mod.json" _incluse_mod_json)
    string(JSON _geode_ver ERROR_VARIABLE _geode_err GET "${_incluse_mod_json}" "geode")
    if (NOT _geode_err AND _geode_ver)
        set(INCLUSE_EXPECTED_GEODE_VERSION "${_geode_ver}")
    endif()
endif()

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../AttemptPlaybackMod/mod.json")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../AttemptPlaybackMod/mod.json" _ap_mod_json)
    string(JSON _ap_ver ERROR_VARIABLE _ap_err GET "${_ap_mod_json}" "version")
    if (NOT _ap_err AND _ap_ver)
        set(INCLUSE_EXPECTED_AP_VERSION "${_ap_ver}")
    endif()
endif()

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../death-tracker/mod.json")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../death-tracker/mod.json" _dt_mod_json)
    string(JSON _dt_ver ERROR_VARIABLE _dt_err GET "${_dt_mod_json}" "version")
    if (NOT _dt_err AND _dt_ver)
        set(INCLUSE_EXPECTED_DT_VERSION "${_dt_ver}")
    endif()
endif()

set(INCLUSE_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${INCLUSE_GENERATED_DIR}/incluse")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/incluse/build_versions.hpp.in"
    "${INCLUSE_GENERATED_DIR}/incluse/build_versions.hpp"
    @ONLY
)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
list(REMOVE_ITEM SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ap/ui/playback_mod_menu_popup.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ap/ui/ghost_settings_popup.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ap/ui/tabbed_settings_popup.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ap/ui/animated_switch.cpp"
)
add_library(${PROJECT_NAME} SHARED ${SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/dt"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ap"
    "${INCLUSE_GENERATED_DIR}"
)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK environment variable to point to Geode")
else()
    message(STATUS "Found Geode: $ENV{GEODE_SDK}")
endif()

set(GEODE_DISABLE_PRECOMPILED_HEADERS OFF CACHE BOOL "" FORCE)
add_subdirectory("$ENV{GEODE_SDK}" "${CMAKE_CURRENT_BINARY_DIR}/geode")

if (MSVC)
    get_filename_component(INCLUSE_GEODE_BINDINGS_HEADER
        "$ENV{GEODE_SDK}/loader/include/Geode/Bindings.hpp" ABSOLUTE)
    if (NOT EXISTS "${INCLUSE_GEODE_BINDINGS_HEADER}")
        message(FATAL_ERROR "Missing Geode header: ${INCLUSE_GEODE_BINDINGS_HEADER}")
    endif()
    target_compile_options(GeodeBindings PRIVATE "/FI${INCLUSE_GEODE_BINDINGS_HEADER}")
endif()

CPMAddPackage("gh:camila314/UIBuilder#2ab80ad")
target_link_libraries(${PROJECT_NAME} UIBuilder)
CPMAddPackage("gh:dankmeme01/cue#main")
target_link_libraries(${PROJECT_NAME} cue)

setup_geode_mod(${PROJECT_NAME})
