cmake_minimum_required(VERSION 3.25)

# Poljin, the guitar pedalboard. A project of its own beside ÄfÄX:  cmake -S poljin -B build-poljin
# The version below is Poljin's only one.
project(POLJIN VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Windows: the C++ runtime goes inside every file, so nothing else has to be installed first.
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(POLJIN_BUILD_PLUGIN "Build the plugin (fetches JUCE). Off: only the engine, its tools and tests, in seconds" ON)
option(POLJIN_BUILD_TESTS "Build the tests and measuring tools" ON)
option(POLJIN_LTO "Link-time optimization" ON)

# No fast-math and no fused multiply-add of the compiler's choice: a build gives the same bits every time.
add_library(poljin_flags INTERFACE)
if(MSVC)
    target_compile_options(poljin_flags INTERFACE /W4 /fp:precise /utf-8)
else()
    target_compile_options(poljin_flags INTERFACE -Wall -Wextra -ffp-contract=off)
endif()

include(cmake/OwnAmp.cmake)

# The sound, without JUCE.
file(GLOB_RECURSE poljin_from_takatalvi CONFIGURE_DEPENDS takatalvi/src/*.cpp)
file(GLOB poljin_engine_sources CONFIGURE_DEPENDS
    src/engine/*.cpp src/drive/*.cpp src/cabinet/*.cpp src/dynamics/*.cpp src/space/*.cpp src/unique/*.cpp src/ownamp/*.cpp)
add_library(poljin_engine STATIC ${poljin_from_takatalvi} ${poljin_engine_sources})
target_include_directories(poljin_engine PUBLIC src takatalvi/include takatalvi/src)
target_link_libraries(poljin_engine PRIVATE $<BUILD_INTERFACE:poljin_flags> poljin_nam)
set_target_properties(poljin_engine PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)

if(POLJIN_BUILD_TESTS)
    enable_testing()
endif()
if(POLJIN_BUILD_PLUGIN)
    include(cmake/Plugin.cmake)
    add_subdirectory(tools/manual) # poljin_manual_dump, only when it is asked for
endif()
if(POLJIN_BUILD_TESTS)
    add_subdirectory(tests)
endif()
