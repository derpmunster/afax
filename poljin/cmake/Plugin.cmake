include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
# The same JUCE as ÄfÄX.
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(POLJIN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND POLJIN_FORMATS AU)
endif()

# Drawn by tools/icon/make_icon.py. The small one has fewer things on it, for the sizes up to its own.
set(poljin_icon "${PROJECT_SOURCE_DIR}/tools/icon/icon-win.png")
if(APPLE)
    set(poljin_icon "${PROJECT_SOURCE_DIR}/tools/icon/icon-mac.png")
endif()

# PERMANENT from the first public release: the codes, the bundle ID and the CLAP ID. Hosts find the plugin of a saved
# project by them. No MIDI input (docs/DECISIONS.md, P4).
juce_add_plugin(Poljin
    PRODUCT_NAME "Poljin"
    COMPANY_NAME "AfAX Audio"
    BUNDLE_ID "com.afaxaudio.poljin"
    PLUGIN_MANUFACTURER_CODE Afax
    PLUGIN_CODE PoJ1
    FORMATS ${POLJIN_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    ICON_BIG "${poljin_icon}"
    ICON_SMALL "${PROJECT_SOURCE_DIR}/tools/icon/icon-small.png"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Poljin needs to hear your guitar. macOS calls every audio input a microphone."
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect)

file(GLOB poljin_plugin_sources CONFIGURE_DEPENDS src/plugin/*.cpp src/plugin/*.h src/ui/*.cpp src/ui/*.h)
target_sources(Poljin PRIVATE ${poljin_plugin_sources})
target_include_directories(Poljin PUBLIC src)

juce_add_binary_data(PoljinFonts NAMESPACE UiFonts HEADER_NAME UiFonts.h
    SOURCES "${PROJECT_SOURCE_DIR}/src/ui/fonts/Inter-Medium-subset.otf" "${PROJECT_SOURCE_DIR}/src/ui/fonts/Inter-SemiBold-subset.otf")
set_target_properties(PoljinFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

# The ready boards, one text file each, inside the plugin.
file(GLOB poljin_boards CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/content/boards/*.board)
juce_add_binary_data(PoljinBoards NAMESPACE BoardData HEADER_NAME BoardData.h SOURCES ${poljin_boards})
set_target_properties(PoljinBoards PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_compile_definitions(Poljin PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
if(NOT MSVC)
    target_compile_options(Poljin PRIVATE -ffp-contract=off) # what is saved has to come back as the same number
endif()
target_link_libraries(Poljin
    PRIVATE PoljinFonts PoljinBoards juce::juce_audio_utils
    PUBLIC poljin_engine juce::juce_recommended_config_flags $<$<BOOL:${POLJIN_LTO}>:juce::juce_recommended_lto_flags>)

# The app of its own. JUCE's part of it is only the start of the program; the rest is in src/app, and in no plugin.
file(GLOB poljin_app_sources CONFIGURE_DEPENDS src/app/*.cpp src/app/*.h)
target_sources(Poljin_Standalone PRIVATE ${poljin_app_sources})
target_include_directories(Poljin_Standalone PRIVATE $<TARGET_PROPERTY:Poljin,INCLUDE_DIRECTORIES>)
target_compile_definitions(Poljin_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

FetchContent_Declare(clap-juce-extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG cacbc07d54a86f35c2c4430ab37cdb57b6b746da # as in ÄfÄX
    GIT_SHALLOW FALSE
    GIT_SUBMODULES_RECURSE TRUE)
FetchContent_MakeAvailable(clap-juce-extensions)
clap_juce_extensions_plugin(TARGET Poljin CLAP_ID "com.afaxaudio.poljin" CLAP_FEATURES audio-effect distortion multi-effects)

if(WIN32)
    add_subdirectory(fl)
endif()
