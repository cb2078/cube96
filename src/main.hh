#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <concepts>
#include <functional>
#include <immintrin.h>
#include <limits.h>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <semaphore>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>
#include <utility>
#include <vector>

#define ASSERT(cond)                                                           \
    (!(cond) ? fprintf(stderr, "%s:%d: assertion '%s' failed\n", __FILE__,     \
                       __LINE__, #cond),                                       \
            DEBUGBREAK(), exit(1) : void())
#define ERROR(...) (fprintf(stderr, "cube: " __VA_ARGS__), exit(1))
#define LENGTH(x) (long long)(sizeof(x) / sizeof(x[0]))
#define LOG(...) (VERBOSE ? fprintf(stderr, __VA_ARGS__), void() : void())

#ifdef _MSC_VER
#define ALIGNED_ALLOC(ALIGN, SIZE) _aligned_malloc(SIZE, ALIGN)
#define ALIGNED_FREE(PTR) _aligned_free(PTR)
#else
#define ALIGNED_ALLOC(ALIGN, SIZE) aligned_alloc(ALIGN, SIZE)
#define ALIGNED_FREE(PTR) free(PTR)
#endif

#ifdef NDEBUG
#define DEBUGBREAK() void()
#elif defined(_MSC_VER)
#define DEBUGBREAK() __debugbreak()
#elif defined(__clang__)
#define DEBUGBREAK() __builtin_debugtrap()
#else
#define DEBUGBREAK() __builtin_trap()
#endif

#ifdef NDEBUG
static int VERBOSE = 0;
#else
static int VERBOSE = 1;
#endif

static int NO_INPUT = 0;

#define NUM_CORNERS 8
#define NUM_EDGES 12
#define NUM_CUBIES 20
#define NUM_SYMS 48

template<std::size_t n>
struct string_literal {
    char c_str[n];

    constexpr string_literal(const char (&s)[n])
    {
        std::copy_n(s, n, c_str);
    }

    constexpr operator const char *() const
    {
        return c_str;
    }
};

template<const char *s, const char *t>
constexpr const char *string_concat()
{
    auto len = [](const char *x) {
        std::size_t n = 0;
        while (x[n] != '\0')
            ++n;
        return n;
    };
    constexpr std::size_t n = len(s), m = len(t), sep = n && m;
    static constexpr auto buf = [] {
        std::array<char, n + sep + m + 1> a { };
        size_t i = 0;
        for (size_t j = 0; j < n; ++j)
            a[i++] = s[j];
        if (sep)
            a[i++] = '_';
        for (size_t j = 0; j < m; ++j)
            a[i++] = t[j];
        a[i] = '\0';
        return a;
    }();
    return buf.data();
}

template<const char *s, string_literal t>
constexpr const char *string_concat()
{
    return string_concat<s, (const char *)t>();
}

template<const char *s, int v>
constexpr const char *string_concat()
{
    static constexpr auto buf = [] {
        std::array<char, 256> a { };
        a[0] = 's';
        std::size_t i = 1, j = 1;
        auto x = v;
        do
            a[i++] = '0' + x % 10;
        while (x /= 10, x);
        for (i--; j < i; j++, i--)
            std::swap(a[i], a[j]);
        return a;
    }();
    return string_concat<s, &buf[0]>();
}

static constexpr int parity(auto *a, int n)
{
    int r = 0;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < j; i++)
            r ^= a[i] > a[j];
    return r;
};

static inline void print_completion(
        long long i, long long n, long long step = 10000)
{
    if (i % std::max(1ll, n / step) == 0)
        fprintf(stderr, "\rcompletion=%.2f%%", 100.0 * i / n);
}

static inline void clear_stderr(void)
{
    fprintf(stderr, "\r");
    for (int i = 0; i < 80; ++i)
        fprintf(stderr, " ");
    fprintf(stderr, "\r");
}
