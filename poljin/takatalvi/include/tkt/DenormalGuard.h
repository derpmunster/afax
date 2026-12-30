// Copied from github.com/derpmunster/takatalvi, core/include/tkt/DenormalGuard.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include <cstdint>
#if defined(__SSE2__) || defined(_M_X64)
 #include <immintrin.h>
 #define TKT_DENORMAL_X86 1
#elif defined(__aarch64__) && ! defined(_MSC_VER)
 #define TKT_DENORMAL_ARM 1
#endif

namespace tkt {

/** Very small numbers count as zero while this is alive. Restores the thread's own setting. */
class DenormalGuard
{
public:
#if TKT_DENORMAL_X86
    DenormalGuard() noexcept : saved_ (_mm_getcsr()) { _mm_setcsr (saved_ | 0x8040u); }
    ~DenormalGuard() { _mm_setcsr (saved_); }
private:
    unsigned int saved_;
#elif TKT_DENORMAL_ARM
    DenormalGuard() noexcept
    {
        asm volatile ("mrs %0, fpcr" : "=r" (saved_));
        const std::uint64_t on = saved_ | (std::uint64_t { 1 } << 24);
        asm volatile ("msr fpcr, %0" : : "r" (on));
    }
    ~DenormalGuard() { asm volatile ("msr fpcr, %0" : : "r" (saved_)); }
private:
    std::uint64_t saved_ = 0;
#else
    DenormalGuard() noexcept = default;
#endif
public:
    DenormalGuard (const DenormalGuard&) = delete;
    DenormalGuard& operator= (const DenormalGuard&) = delete;
};

} // namespace tkt
