add_library(poljin_measure STATIC ${PROJECT_SOURCE_DIR}/tools/measure/Clicks.cpp ${PROJECT_SOURCE_DIR}/tools/measure/Fft.cpp
    ${PROJECT_SOURCE_DIR}/tools/measure/Measure.cpp ${PROJECT_SOURCE_DIR}/tools/measure/Pitch.cpp ${PROJECT_SOURCE_DIR}/tools/measure/Wav.cpp)
target_include_directories(poljin_measure PUBLIC ${PROJECT_SOURCE_DIR}/tools)
target_link_libraries(poljin_measure PRIVATE poljin_flags)

find_package(Threads REQUIRED)
# One file for each lane's tests. A test's group is the start of its file's name (DriveTests.cpp: drive), and ctest runs a group at a time.
file(GLOB test_sources CONFIGURE_DEPENDS *Tests.cpp)
add_executable(poljin_tests main.cpp AllocationCounter.cpp ${test_sources})
target_link_libraries(poljin_tests PRIVATE poljin_engine poljin_measure poljin_flags Threads::Threads)
foreach(file ${test_sources})
    get_filename_component(group ${file} NAME_WE)
    string(REGEX REPLACE "Tests$" "" group ${group})
    string(TOLOWER ${group} group)
    add_test(NAME poljin_${group} COMMAND poljin_tests ${group})
endforeach()

# The offline renderer: sound for the ear and for measuring, see tools/Render.cpp.
add_executable(poljin_render ${PROJECT_SOURCE_DIR}/tools/Render.cpp)
target_link_libraries(poljin_render PRIVATE poljin_engine poljin_measure poljin_flags)

add_test(NAME poljin_originals COMMAND ${CMAKE_COMMAND} -DDIR=${PROJECT_SOURCE_DIR}/takatalvi -P ${CMAKE_CURRENT_SOURCE_DIR}/OriginalsTest.cmake)

if(POLJIN_BUILD_PLUGIN)
    file(GLOB plugin_test_sources CONFIGURE_DEPENDS plugin/*Tests.cpp)
    add_executable(poljin_plugin_tests main.cpp AllocationCounter.cpp ${plugin_test_sources})
    # Reuses the plugin's JUCE without compiling the modules again, as in ÄfÄX's tests.
    target_link_libraries(poljin_plugin_tests PRIVATE Poljin poljin_measure poljin_flags Threads::Threads)
    target_include_directories(poljin_plugin_tests PRIVATE $<TARGET_PROPERTY:Poljin,INCLUDE_DIRECTORIES>)
    target_compile_definitions(poljin_plugin_tests PRIVATE $<TARGET_PROPERTY:Poljin,COMPILE_DEFINITIONS> POLJIN_MAIN=runTests)
    add_test(NAME poljin_plugin COMMAND poljin_plugin_tests plugin)
endif()
