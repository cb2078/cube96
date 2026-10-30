#pragma once

#include <memory>

#include "main.hh"

struct Map {
    int capacity_log2;
    long long capacity;
    int val_bits, key_bits, val_mask;
    std::unique_ptr<unsigned long long[]> data;

    Map(int capacity_log2, unsigned val_max) :
        capacity_log2(capacity_log2), capacity(1ll << capacity_log2),
        val_bits(std::bit_width(val_max)), key_bits(64 - val_bits),
        val_mask((1 << val_bits) - 1), data(new unsigned long long[capacity])
    {
        memset(data.get(), 0xff, sizeof(unsigned long long) * capacity);
    }

    int hash(unsigned long long k) const
    {
        unsigned long long a = 11400714819323198485ull;
        int w = 64, m = capacity_log2;
        k ^= k >> w - m;
        return a * k >> w - m;
    }

    long long key(long long i) const
    {
        return data[i] >> val_bits;
    }

    long long val(long long i) const
    {
        return data[i] & val_mask;
    }

    int index(long long k) const
    {
        ASSERT(k < 1ll << key_bits);
        int i = hash(k);
        while (val(i) != val_mask && key(i) != k)
            i = i < capacity ? i + 1 : 0;
        return i;
    }

    int get(long long k) const
    {
        auto i = index(k);
        return val(i);
    }

    void set(long long k, int v)
    {
        ASSERT(v <= val_mask);
        int i = index(k);
        data[i] = k << val_bits | v;
    }
};
