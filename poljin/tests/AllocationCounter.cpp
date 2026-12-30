#include "AllocationCounter.h"
#include <cstdlib>
#include <new>
#if defined(_MSC_VER)
 #include <malloc.h>
#endif

static thread_local bool armed = false;
static thread_local int counted = 0;
static void note() noexcept { if (armed) ++counted; }

AllocationCounter::AllocationCounter() noexcept { counted = 0; armed = true; }
AllocationCounter::~AllocationCounter() { armed = false; }
int AllocationCounter::count() const noexcept { return counted; }

#if defined(__GLIBC__) && ! defined(__SANITIZE_THREAD__) && ! defined(__SANITIZE_ADDRESS__) // which bring a malloc of their own
extern "C"
{
    void* __libc_malloc (std::size_t);
    void* __libc_calloc (std::size_t, std::size_t);
    void* __libc_realloc (void*, std::size_t);
    void __libc_free (void*);

    void* malloc (std::size_t n) noexcept { note(); return __libc_malloc (n); }
    void* calloc (std::size_t a, std::size_t b) noexcept { note(); return __libc_calloc (a, b); }
    void* realloc (void* p, std::size_t n) noexcept { note(); return __libc_realloc (p, n); }
    void free (void* p) noexcept { if (p != nullptr) note(); __libc_free (p); }
}
#endif

// The array and sized forms of the standard library all end up in these.
void* operator new (std::size_t n)
{
    note();
    if (void* p = std::malloc (n > 0 ? n : 1)) return p;
    throw std::bad_alloc();
}

/** Would reach the one above by itself, but for the address sanitizer, which has its own. */
void* operator new (std::size_t n, const std::nothrow_t&) noexcept
{
    note();
    return std::malloc (n > 0 ? n : 1);
}

void operator delete (void* p) noexcept { if (p != nullptr) note(); std::free (p); }
void operator delete (void* p, std::size_t) noexcept { operator delete (p); }

void* operator new (std::size_t n, std::align_val_t alignment)
{
    note();
    const auto a = static_cast<std::size_t> (alignment);
   #if defined(_MSC_VER)
    void* p = _aligned_malloc (n > 0 ? n : 1, a);
   #else
    void* p = std::aligned_alloc (a, (n + a - 1) / a * a);
   #endif
    if (p == nullptr) throw std::bad_alloc();
    return p;
}

void operator delete (void* p, std::align_val_t) noexcept
{
    if (p != nullptr) note();
   #if defined(_MSC_VER)
    _aligned_free (p);
   #else
    std::free (p);
   #endif
}
void operator delete (void* p, std::size_t, std::align_val_t a) noexcept { operator delete (p, a); }
