#pragma once

/** Counts every operator new and delete on this thread while it is alive. With glibc it also counts
    malloc, calloc, realloc and free, which JUCE uses directly. */
class AllocationCounter
{
public:
    AllocationCounter() noexcept;
    ~AllocationCounter();
    int count() const noexcept;
};
