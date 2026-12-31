# Own Amp plays the user's .nam capture through Neural Amp Modeler Core 0.6.2 (MIT). That needs Eigen 5.0.1 (MPL 2.0; the very commit that its
# authors use) and brings JSON for Modern C++ 3.12.0 (MIT) along. All of it is fetched when Poljin is built, exact to the byte.
include(FetchContent)
FetchContent_Declare(nam_core
    URL https://github.com/sdatkinson/NeuralAmpModelerCore/archive/c52bc01c510fefeb466b674a6f4441719f690177.tar.gz
    URL_HASH SHA256=4acdf5db041ca4d5bc3c745b61c3026ef1a42b5ca41f2d065d747629e1e9e532
    DOWNLOAD_NO_PROGRESS TRUE SOURCE_SUBDIR nothing-to-configure)
FetchContent_Declare(nam_eigen
    URL https://gitlab.com/libeigen/eigen/-/archive/bc3b39870ecb690a623a3f49149a358b95c5781d/eigen-bc3b39870ecb690a623a3f49149a358b95c5781d.tar.gz
    URL_HASH SHA256=5f6557d1aca6e959a4b955c55f2935261fd30de59c0c79e35bc6d5cbe1de22d1
    DOWNLOAD_NO_PROGRESS TRUE SOURCE_SUBDIR nothing-to-configure)
FetchContent_MakeAvailable(nam_core nam_eigen) # only the files: what their own CMake files set would reach all of Poljin

# Only what src/ownamp uses. ConvNet allocates while it plays, and the rest reads files.
set(nam ${nam_core_SOURCE_DIR}/NAM)
add_library(poljin_nam STATIC ${nam}/activations.cpp ${nam}/conv1d.cpp ${nam}/dsp.cpp ${nam}/get_dsp.cpp ${nam}/linear.cpp ${nam}/lstm.cpp
    ${nam}/nam_file.cpp ${nam}/ring_buffer.cpp ${nam}/util.cpp ${nam}/wav.cpp
    ${nam}/wavenet/a2_fast.cpp ${nam}/wavenet/model.cpp ${nam}/wavenet/slimmable.cpp)
target_include_directories(poljin_nam SYSTEM PUBLIC ${nam_core_SOURCE_DIR} ${nam} ${nam_core_SOURCE_DIR}/Dependencies/nlohmann ${nam_eigen_SOURCE_DIR})
target_compile_definitions(poljin_nam PUBLIC EIGEN_MPL2_ONLY EIGEN_DONT_PARALLELIZE NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
if(MSVC)
    target_compile_definitions(poljin_nam PUBLIC NOMINMAX _USE_MATH_DEFINES)
    target_compile_options(poljin_nam PRIVATE /w /fp:precise /utf-8 /bigobj)
else()
    target_compile_options(poljin_nam PRIVATE -w -ffp-contract=off)
endif()
set_target_properties(poljin_nam PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
