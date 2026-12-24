#pragma once

// No framework: each TEST registers itself, CHECK records a failure and carries on, and the
// exit code is the number of failed checks. Included by one .cpp per program.

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>
#include <string>
#include <vector>

// Counts allocations, to prove the audio path never makes any.
static bool countAllocations = false;
static int allocations = 0;

void* operator new (std::size_t size)
{
    if (countAllocations)
        ++allocations;
    if (auto* p = std::malloc (size ? size : 1))
        return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

struct Test { std::string name; std::function<void()> body; };
inline std::vector<Test>& registry() { static std::vector<Test> tests; return tests; }
inline int failures = 0;
struct Registrar { Registrar (const char* n, std::function<void()> f) { registry().push_back ({ n, std::move (f) }); } };

#define TEST(id, description) static void id(); static Registrar reg_##id (description, id); static void id()
#define CHECK(cond) do { if (! (cond)) { if (++failures < 60) std::printf ("    FAILED line %d: %s\n", __LINE__, #cond); } } while (false)

// All of them, or every so many from the given one, to share them between programs.
inline int runTests (size_t first = 0, size_t every = 1, size_t end = registry().size())
{
    int count = 0;
    for (auto i = first; i < end; i += every, ++count)
    {
        const auto& test = registry()[i];
        const auto before = failures;
        test.body();
        std::printf ("%s  %s\n", failures == before ? "ok  " : "FAIL", test.name.c_str());
    }
    std::printf ("%d tests, %d failed checks\n", count, failures);
    return failures;
}
