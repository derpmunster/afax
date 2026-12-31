# Poljin

Guitar pedals, amps and cabinets in one plugin. It starts from the 14 pedals of Takatalvi and adds ÄfÄX's sound technology.
It is a project of its own beside ÄfÄX, and not released yet.

    cmake -S poljin -B build-poljin -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build-poljin
    ctest --test-dir build-poljin --parallel 3

`-DPOLJIN_BUILD_PLUGIN=OFF` builds only the engine, the tests and the offline renderer (`poljin_render`), without JUCE.
Where things stand: `docs/STATUS.md`.
