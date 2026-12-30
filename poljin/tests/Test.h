#pragma once
#include <cmath>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

// A test framework in thirty lines, so that the core needs no third-party code.

struct TestCase { std::string group, name; std::function<void()> run; };
std::vector<TestCase>& allTests();
int& failures();

struct Registrar
{
    Registrar (const char* group, const char* name, std::function<void()> run) { allTests().push_back ({ group, name, std::move (run) }); }
};

#define POLJIN_JOIN2(a, b) a##b
#define POLJIN_JOIN(a, b) POLJIN_JOIN2 (a, b)
#define TEST(group, name) \
    static void POLJIN_JOIN (test, __LINE__)(); \
    static const Registrar POLJIN_JOIN (registrar, __LINE__) (group, name, POLJIN_JOIN (test, __LINE__)); \
    static void POLJIN_JOIN (test, __LINE__)()

#define CHECK(condition) \
    do { if (! (condition)) { ++failures(); std::cout << "    " << __FILE__ << ":" << __LINE__ << ": failed: " #condition "\n"; } } while (false)

/** Prints the value as well, so that a log holds the numbers. */
#define CHECK_NEAR(what, value, expected, tolerance) \
    do { \
        const double got = (value), want = (expected); \
        const bool ok = std::abs (got - want) <= (tolerance); \
        std::cout << "    " << (what) << ": " << got << " (expected " << want << " +- " << (tolerance) << ")" << (ok ? "" : "  FAILED") << "\n"; \
        if (! ok) ++failures(); \
    } while (false)
