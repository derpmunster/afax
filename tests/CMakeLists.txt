FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(Catch2)

add_executable(afax_tests
    RegistryTests.cpp
    ProcessorTests.cpp
    EffectHostTests.cpp
    EffectDspTests.cpp
    WorkflowTests.cpp
    FlParamOrderTests.cpp
    MaisteriTests.cpp
    V050Tests.cpp
    V060Tests.cpp
    V070MovementTests.cpp
    V070FeatureTests.cpp
    V080Tests.cpp
    FourTests.cpp
    V100Tests.cpp
    V110Tests.cpp
    ClassicCompressorTests.cpp
    EveryRateTests.cpp
    PeikkoTests.cpp
    RepeatTests.cpp
    EchoMachineTests.cpp
    PortsariTests.cpp
    HanuriTests.cpp
    MajakkaTests.cpp
    HellaTests.cpp
    TakakonttiTests.cpp
    ViritysTests.cpp
    TuiskeTests.cpp
    OldHallTests.cpp
    LampTests.cpp
    V060SpaceTests.cpp
    V060MixTests.cpp
    V060PresetTests.cpp
    LookTests.cpp
    StackTests.cpp
    SpeedTrickTests.cpp
    SpellingTests.cpp
    RestTests.cpp
    SilenceTests.cpp
    StressTests.cpp)
target_link_libraries(afax_tests PRIVATE AFAX Catch2::Catch2WithMain)
target_compile_definitions(afax_tests PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1)

include(${Catch2_SOURCE_DIR}/extras/Catch.cmake)
catch_discover_tests(afax_tests)

# Reuse the plugin's JUCE include paths and module definitions without
# compiling the JUCE modules a second time.
target_include_directories(afax_tests PRIVATE $<TARGET_PROPERTY:AFAX,INCLUDE_DIRECTORIES>)
target_compile_definitions(afax_tests PRIVATE $<TARGET_PROPERTY:AFAX,COMPILE_DEFINITIONS>)
