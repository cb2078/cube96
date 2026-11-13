#pragma once

#include "main.hh"

class Table {
    struct Free {
        void operator()(unsigned *p) const
        {
            ALIGNED_FREE(p);
        }
    };

    static const int align = 16;

public:
    long long size;

private:
    std::unique_ptr<unsigned[], Free> a;

public:
    Table(long long entries, int bits) :
        size(((entries * bits + 7) / 8 + align - 1) / align * align),
        a(static_cast<unsigned *>(ALIGNED_ALLOC(align, size)))
    {
        ASSERT(_mm_popcnt_u32((unsigned)bits) == 1);
        memset(a.get(), 0xff, size);
    }

    void read(FILE *fp)
    {
        fread(a.get(), size, 1, fp);
    }

    void write(FILE *fp)
    {
        fwrite(a.get(), size, 1, fp);
    }

    int get(int bits, long long i) const
    {
        ASSERT(std::popcount((unsigned)bits) == 1);
        int divisor = sizeof(unsigned) * 8 / bits;
        int shift = (i & divisor - 1) * bits;
        int mask = (1 << bits) - 1;
        return a[i / divisor] >> shift & mask;
    }

    void set(int bits, long long i, int x)
    {
        ASSERT(std::popcount((unsigned)bits) == 1);
        int divisor = sizeof(unsigned) * 8 / bits;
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

    void prefetch(int bits, long long i) const
    {
        int divisor = sizeof(unsigned) * 8 / bits;
        const void *p = &a[i / divisor];
        // Non-temporal, matching nissy: the prune tables are much larger than
        // the cache, so there is no point evicting hotter lines for them.
#if defined(__GNUC__) || defined(__clang__)
        __builtin_prefetch(p, 0, 0);
#else
        _mm_prefetch(static_cast<const char *>(p), _MM_HINT_NTA);
#endif
    }
};
