# Native FL Studio plugin (Windows): AfAX/AfAX_x64.dll.
# The FL SDK headers belong to Image-Line, so they are fetched at configure time (pinned, from
# the public "fpsdk" crate) and never committed.
FetchContent_Declare(flsdk
    URL https://static.crates.io/crates/fpsdk/fpsdk-1.0.3.crate
    URL_HASH SHA256=bddd75860dd531e0b277f1b6aa8bb0df702d45a3005f7ded675964e24804d4ee
    DOWNLOAD_NAME fpsdk-1.0.3.tar.gz)
FetchContent_MakeAvailable(flsdk)
set(FLSDK ${flsdk_SOURCE_DIR}/src/cxx)

configure_file(version.rc.in version.rc @ONLY)
add_library(AFAX_FL SHARED AfaxFl.cpp ${CMAKE_CURRENT_BINARY_DIR}/version.rc ${FLSDK}/fp_plugclass.cpp)
# The SDK source expects the Windows types to be there already.
set_source_files_properties(${FLSDK}/fp_plugclass.cpp PROPERTIES
    COMPILE_OPTIONS "/FIwindows.h;/FImmsystem.h;/FImmreg.h;/W0")
target_link_libraries(AFAX_FL PRIVATE AFAX)
target_include_directories(AFAX_FL SYSTEM PRIVATE ${FLSDK})
# As in tests/: reuse AFAX's JUCE setup without compiling the modules again.
target_include_directories(AFAX_FL PRIVATE $<TARGET_PROPERTY:AFAX,INCLUDE_DIRECTORIES>)
target_compile_definitions(AFAX_FL PRIVATE $<TARGET_PROPERTY:AFAX,COMPILE_DEFINITIONS>)
# FL looks for <Name>/<Name>_x64.dll.
set_target_properties(AFAX_FL PROPERTIES
    OUTPUT_NAME AfAX_x64
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/AFAX_artefacts/$<CONFIG>/FL/AfAX")

if(AFAX_BUILD_TESTS)
    # Loads the DLL the way FL does and drives it.
    add_executable(afax_fl_host ${CMAKE_SOURCE_DIR}/tests/FlHost.cpp)
    target_include_directories(afax_fl_host SYSTEM PRIVATE ${FLSDK})
    target_link_libraries(afax_fl_host PRIVATE user32 gdi32 ole32 dwmapi)
    add_dependencies(afax_fl_host AFAX_FL)
    add_test(NAME fl_plugin COMMAND afax_fl_host $<TARGET_FILE:AFAX_FL>)
endif()
