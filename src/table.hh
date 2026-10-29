#pragma once

#include <bit>

#include "main.hh"

class Table {
    static const int align = 16;
    long long size;
    unsigned *a;

public:
    Table(long long entries, int bits) :
        size(((entries * bits + 7) / 8 + align - 1) / align * align),
        a((unsigned *)ALIGNED_ALLOC(align, size))
    {
        ASSERT(_mm_popcnt_u32((unsigned)bits) == 1);
        memset(a, 0xff, size);
    }

    ~Table()
    {
        ALIGNED_FREE(a);
    }

    void read(FILE *fp)
    {
        fread(a, size, 1, fp);
    }

    void write(FILE *fp)
    {
        fwrite(a, size, 1, fp);
    }

    int get(int bits, long long i) const
    {
        ASSERT(std::popcount((unsigned)bits) == 1);
        int divisor = sizeof(*a) * 8 / bits;
        int shift = (i & divisor - 1) * bits;
        int mask = (1 << bits) - 1;
        return a[i / divisor] >> shift & mask;
    }

    void set(int bits, long long i, int x)
    {
        ASSERT(std::popcount((unsigned)bits) == 1);
        int divisor = sizeof(*a) * 8 / bits;
        int shift = (i & divisor - 1) * bits;
        int mask = (1 << bits) - 1;
        ASSERT(x >= 0);
        ASSERT(x <= mask);
        a[i / divisor] = a[i / divisor] & ~(mask << shift)
                | static_cast<unsigned>(x) << shift;
    }

    void set_min(int bits, long long i, int x)
    {
        if (get(bits, i) > x)
            set(bits, i, x);
    }
};
