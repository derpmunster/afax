# Native FL Studio plugin (Windows): Poljin/Poljin_x64.dll. After ÄfÄX's fl/CMakeLists.txt.
# The FL SDK headers belong to Image-Line, so they are fetched at configure time (pinned, from
# the public "fpsdk" crate) and never committed.
FetchContent_Declare(flsdk
    URL https://static.crates.io/crates/fpsdk/fpsdk-1.0.3.crate
    URL_HASH SHA256=bddd75860dd531e0b277f1b6aa8bb0df702d45a3005f7ded675964e24804d4ee
    DOWNLOAD_NAME fpsdk-1.0.3.tar.gz)
FetchContent_MakeAvailable(flsdk)
set(FLSDK ${flsdk_SOURCE_DIR}/src/cxx)

configure_file(version.rc.in version.rc @ONLY)
add_library(PoljinFl SHARED PoljinFl.cpp ${CMAKE_CURRENT_BINARY_DIR}/version.rc ${FLSDK}/fp_plugclass.cpp)
# The SDK source expects the Windows types to be there already.
set_source_files_properties(${FLSDK}/fp_plugclass.cpp PROPERTIES
    COMPILE_OPTIONS "/FIwindows.h;/FImmsystem.h;/FImmreg.h;/W0")
target_link_libraries(PoljinFl PRIVATE Poljin)
target_include_directories(PoljinFl SYSTEM PRIVATE ${FLSDK})
target_include_directories(PoljinFl PRIVATE $<TARGET_PROPERTY:Poljin,INCLUDE_DIRECTORIES>)
target_compile_definitions(PoljinFl PRIVATE $<TARGET_PROPERTY:Poljin,COMPILE_DEFINITIONS>)
# FL looks for <Name>/<Name>_x64.dll.
set_target_properties(PoljinFl PROPERTIES
    OUTPUT_NAME Poljin_x64
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Poljin_artefacts/$<CONFIG>/FL/Poljin")

if(POLJIN_BUILD_TESTS)
    # Loads the DLL the way FL does and drives it.
    add_executable(poljin_fl_host ${PROJECT_SOURCE_DIR}/tests/plugin/FlHost.cpp)
    target_include_directories(poljin_fl_host SYSTEM PRIVATE ${FLSDK})
    target_link_libraries(poljin_fl_host PRIVATE user32 gdi32 ole32 dwmapi)
    add_dependencies(poljin_fl_host PoljinFl)
    add_test(NAME poljin_fl COMMAND poljin_fl_host $<TARGET_FILE:PoljinFl>)
endif()
