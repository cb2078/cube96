#pragma once

#include "main.hh"
#include <algorithm>

template<typename T>
constexpr T bit_reverse(T x, int n)
{
    T r = 0;
    for (int i = 0; i < n; i++) {
        r = r << 1 | x & 1;
        x >>= 1;
    }
    return r;
}

constexpr auto pow2 = [] {
    const int n = NUM_EDGES;
    std::array<long long, n> a { };
    for (int i = 0; i < n; i++)
        a[i] = 1ll << i;
    return a;
}();

constexpr auto pow3 = [] {
    const int n = NUM_CORNERS;
    std::array<long long, n> a { };
    long long x = 1;
    for (int i = 0; i < n; i++)
        a[i] = x, x *= 3;
    return a;
}();

constexpr auto fact = [] {
    const int n = NUM_EDGES + 1;
    std::array<long long, n> a { };
    long long x = 1;
    for (int i = 0; i < n; i++)
        a[i] = x, x *= i + 1;
    return a;
}();

constexpr auto pick = [] {
    const int n = NUM_EDGES + 1;
    std::array<std::array<long long, n>, n> a { };
    for (int i = 0; i < n; i++)
        a[i][0] = 1;
    for (int i = 1; i < n; i++)
        for (int j = 1; j < n; j++)
            a[i][j] = i * a[i - 1][j - 1];
    return a;
}();

constexpr auto choose = [] {
    const int n = NUM_EDGES + 1;
    std::array<std::array<long long, n>, n> a { };
    for (int i = 0; i < n; i++)
        a[i][0] = 1;
    for (int i = 1; i < n; i++)
        for (int j = 1; j < n; j++)
            a[i][j] = a[i - 1][j - 1] + a[i - 1][j];
    return a;
}();

template<std::array unrank>
constexpr auto rank = [] {
    constexpr auto max = *std::max_element(unrank.begin(), unrank.end());
    using T = std::conditional_t<(unrank.size() <= 256), uint8_t, uint16_t>;
    std::array<T, max + 1> rank { };
    for (std::size_t i = 0; i < unrank.size(); i++)
        rank[unrank[i]] = (T)i;
    return rank;
}();

template<int n, int r>
constexpr auto unrank_nCr = [] {
    using T = std::conditional_t<(n <= 8), uint8_t, uint16_t>;
    constexpr int m = choose[n][r];
    std::array<T, m> a { };
    int i = 0;
    for (T x = 0; i < m; x++)
        if (std::popcount(x) == r)
            // reversing the bits ensures the the solved cube has rank 0
            a[i++] = bit_reverse(x, n);
    return a;
}();

constexpr auto unrank_8C4 = unrank_nCr<8, 4>;
constexpr auto rank_8C4 = rank<unrank_8C4>;
constexpr auto unrank_12C4 = unrank_nCr<12, 4>;
constexpr auto rank_12C4 = rank<unrank_12C4>;

constexpr auto unrank_4P4 = [] {
    std::array<uint8_t, 24> a { };
    int perm[4] = { 0, 1, 2, 3 };
    int indices[2] = { 0, 1 };
    do {
        unsigned bits = 0;
        for (int i = 0; i < 4; i++)
            bits |= perm[i] << 2 * i;
        // make permutations with odd / even parity are stored at odd / even
        // indices respectively
        auto &i = indices[parity(perm, 4)];
        a[i] = bits;
        i += 2;
    } while (std::next_permutation(perm, perm + 4));
    return a;
}();

constexpr auto rank_4P4 = rank<unrank_4P4>;
