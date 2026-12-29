cmake_minimum_required(VERSION 3.25)

# Single source of truth for the version.
project(AFAX VERSION 1.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Windows: the C++ runtime goes inside every file, so nothing else has to be installed first.
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW) # for the libraries that ask for an old CMake
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(AFAX_BUILD_TESTS "Build unit tests" ON)
option(AFAX_BUILD_CLAP "Build the CLAP format" ON)
option(AFAX_LTO "Link-time optimization (turn off for quick test builds)" ON)

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(AFAX_FORMATS VST3)
if(APPLE)
    list(APPEND AFAX_FORMATS AU)
endif()

# The Mac's icons have air around them, the ones for Windows fill the square.
set(AFAX_ICON "${CMAKE_CURRENT_SOURCE_DIR}/installer/art/icon-win.png")
if(APPLE)
    set(AFAX_ICON "${CMAKE_CURRENT_SOURCE_DIR}/installer/art/icon-mac.png")
endif()

juce_add_plugin(AFAX
    PRODUCT_NAME "AfAX"
    COMPANY_NAME "AfAX Audio"
    BUNDLE_ID "com.afaxaudio.afax"
    PLUGIN_MANUFACTURER_CODE Afax
    PLUGIN_CODE AfX1
    FORMATS ${AFAX_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    ICON_BIG "${AFAX_ICON}"
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect)

# The AFAX target is JUCE's "shared code" static library; format wrappers
# (VST3, AU, CLAP) link to it, and so do the unit tests.
target_sources(AFAX PRIVATE
    src/effects/EffectRegistry.cpp
    src/effects/EffectFactory.cpp
    src/effects/ControlHelp.cpp
    src/EffectHost.cpp
    src/UndoHistory.cpp
    src/Stack.cpp
    src/StackPresets.cpp
    src/Lines.cpp
    src/Movement.cpp
    src/Presets.cpp
    src/StartHerePresets.cpp
    src/FinishPresets.cpp
    src/PeikkoPresets.cpp
    src/TakakonttiPresets.cpp
    src/ViritysPresets.cpp
    src/ClassicPresets.cpp
    src/HallPresets.cpp
    src/LampPresets.cpp
    src/EchoMachinePresets.cpp
    src/TuiskePresets.cpp
    src/PortsariPresets.cpp
    src/HanuriPresets.cpp
    src/MajakkaPresets.cpp
    src/HellaPresets.cpp
    src/MovementPresets.cpp
    src/PresetTags.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/ui/Theme.cpp
    src/ui/Type.cpp
    src/ui/Pictograms.cpp
    src/ui/Instrument.cpp
    src/ui/Look.cpp
    src/ui/faceplates/Book.cpp
    src/ui/faceplates/Blizzard.cpp
    src/ui/faceplates/Boot.cpp
    src/ui/faceplates/Cup.cpp
    src/ui/faceplates/Denim.cpp
    src/ui/faceplates/Door.cpp
    src/ui/faceplates/Exam.cpp
    src/ui/faceplates/Forest.cpp
    src/ui/faceplates/Garage.cpp
    src/ui/faceplates/Ledger.cpp
    src/ui/faceplates/Lighthouse.cpp
    src/ui/faceplates/Moped.cpp
    src/ui/faceplates/Office.cpp
    src/ui/faceplates/Pavilion.cpp
    src/ui/faceplates/Quiet.cpp
    src/ui/faceplates/RayGun.cpp
    src/ui/faceplates/Recycling.cpp
    src/ui/faceplates/Sauna.cpp
    src/ui/faceplates/Site.cpp
    src/ui/faceplates/Stove.cpp
    src/ui/faceplates/Sonar.cpp
    src/ui/faceplates/Tank.cpp
    src/ui/faceplates/Toy.cpp
    src/ui/faceplates/Well.cpp
    src/ui/ParamPanel.cpp
    src/ui/ChainBar.cpp
    src/ui/FocusBar.cpp
    src/ui/MotionBar.cpp
    src/ui/NoteDial.cpp
    src/ui/PresetBrowser.cpp
    src/ui/ResponseCurve.cpp
    src/ui/GainHistoryView.cpp
    src/ui/CabinetStrip.cpp
    src/ui/MaisteriStrip.cpp
    src/ui/LoudnessView.cpp)
target_include_directories(AFAX PUBLIC src)

# The editor's typeface (IBM Plex Sans Condensed, SIL Open Font License), built into the plugin.
juce_add_binary_data(AfaxFonts HEADER_NAME "FontData.h" NAMESPACE fontdata SOURCES
    assets/fonts/IBMPlexSansCondensed-Regular.ttf
    assets/fonts/IBMPlexSansCondensed-Medium.ttf
    assets/fonts/IBMPlexSansCondensed-SemiBold.ttf)
set_target_properties(AfaxFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_definitions(AFAX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    AFAX_VERSION_STRING="${PROJECT_VERSION}")
target_link_libraries(AFAX
    PRIVATE
        AfaxFonts
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        $<$<BOOL:${AFAX_LTO}>:juce::juce_recommended_lto_flags>
        juce::juce_recommended_warning_flags)

if(AFAX_BUILD_CLAP)
    FetchContent_Declare(clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG cacbc07d54a86f35c2c4430ab37cdb57b6b746da # main, Dec 2026: needed for JUCE 8.0.15
        GIT_SHALLOW FALSE
        GIT_SUBMODULES_RECURSE TRUE)
    FetchContent_MakeAvailable(clap-juce-extensions)
    clap_juce_extensions_plugin(TARGET AFAX
        CLAP_ID "com.afaxaudio.afax"
        CLAP_FEATURES audio-effect multi-effects mastering)
endif()

if(AFAX_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(WIN32)
    add_subdirectory(fl)
endif()

# Renders every effect's UI to PNG (visual review / docs gallery).
add_executable(afax_screenshots tools/Screenshots.cpp)
target_link_libraries(afax_screenshots PRIVATE AFAX)
target_include_directories(afax_screenshots PRIVATE $<TARGET_PROPERTY:AFAX,INCLUDE_DIRECTORIES>)
target_compile_definitions(afax_screenshots PRIVATE $<TARGET_PROPERTY:AFAX,COMPILE_DEFINITIONS>)

# Renders the demo reel, film and sound, from loops (--loops <dir>; tools/reel/make_standin_loops.py makes stand-ins). Needs ffmpeg; not part of "all".
add_executable(afax_demo_reel EXCLUDE_FROM_ALL tools/DemoReel.cpp)
target_link_libraries(afax_demo_reel PRIVATE AFAX)
target_include_directories(afax_demo_reel PRIVATE $<TARGET_PROPERTY:AFAX,INCLUDE_DIRECTORIES>)
target_compile_definitions(afax_demo_reel PRIVATE $<TARGET_PROPERTY:AFAX,COMPILE_DEFINITIONS>)

# Prints every parameter and factory preset as JSON for the manual (tools/manual). Not part of "all".
add_executable(afax_manual_dump EXCLUDE_FROM_ALL tools/ManualDump.cpp)
target_link_libraries(afax_manual_dump PRIVATE AFAX)
target_include_directories(afax_manual_dump PRIVATE $<TARGET_PROPERTY:AFAX,INCLUDE_DIRECTORIES>)
target_compile_definitions(afax_manual_dump PRIVATE $<TARGET_PROPERTY:AFAX,COMPILE_DEFINITIONS>)

# Measuring tool for effect audits (level, aliasing, tails, latency, CPU, presets). Not part of a normal build.
add_executable(afax_audit EXCLUDE_FROM_ALL tools/Audit.cpp)
target_link_libraries(afax_audit PRIVATE AFAX)
target_include_directories(afax_audit PRIVATE $<TARGET_PROPERTY:AFAX,INCLUDE_DIRECTORIES>)
target_compile_definitions(afax_audit PRIVATE $<TARGET_PROPERTY:AFAX,COMPILE_DEFINITIONS>)

# The preset test (docs/ROADMAP.md): every factory preset on dry sources. Not part of a normal build.
add_executable(afax_preset_check EXCLUDE_FROM_ALL tools/PresetCheck.cpp)
target_link_libraries(afax_preset_check PRIVATE AFAX)
target_include_directories(afax_preset_check PRIVATE $<TARGET_PROPERTY:AFAX,INCLUDE_DIRECTORIES>)
target_compile_definitions(afax_preset_check PRIVATE $<TARGET_PROPERTY:AFAX,COMPILE_DEFINITIONS>)
