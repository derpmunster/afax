# The manual's numbers and pictures, from the real plugin:  cmake --build <build> --target poljin_manual_dump
# After ÄfÄX's afax_manual_dump. Not part of a usual build.
add_executable(poljin_manual_dump EXCLUDE_FROM_ALL Dump.cpp
    ${PROJECT_SOURCE_DIR}/src/app/Session.cpp ${PROJECT_SOURCE_DIR}/src/app/Sound.cpp ${PROJECT_SOURCE_DIR}/src/app/Tempo.cpp ${PROJECT_SOURCE_DIR}/src/app/View.cpp)
target_link_libraries(poljin_manual_dump PRIVATE Poljin poljin_flags)
target_include_directories(poljin_manual_dump PRIVATE $<TARGET_PROPERTY:Poljin,INCLUDE_DIRECTORIES>)
target_compile_definitions(poljin_manual_dump PRIVATE $<TARGET_PROPERTY:Poljin,COMPILE_DEFINITIONS>)
