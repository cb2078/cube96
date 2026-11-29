#pragma once

#include "main.hh"
#include "moves.hh"
#include "util.h"

#define LOW_BITS 0x0706050403020100
#define HIGH_BITS 0x0f0e0d0c0b0a0908
#define LOW_MASK 0x0f0f0f0f0f0f0f0f
#define HIGH_MASK 0xf0f0f0f0f0f0f0f0

// clang-format off
#define ORIENT_CARRY _mm256_set_epi64x(0x3030303030303030, 0x3030303030303030, 0x2020202020202020, 0x2020202020202020)
#define ORIENT_MASK _mm256_set1_epi8(0xf0)
#define PERMUTE_MASK _mm256_set1_epi8(0x0f)

enum cubies {
    URF, ULB, DRB, DLF,
    URB, ULF, DRF, DLB,
    RF,  RB,  LF,  LB,
    UF,  UB,  DF,  DB,
    UR,  UL,  DR,  DL,
};

static const char *cubie_str[] = {
    "URF", "ULB", "DRB", "DLF",
    "URB", "ULF", "DRF", "DLB",
    "RF",  "RB",  "LF",  "LB",
    "UF",  "UB",  "DF",  "DB",
    "UR",  "UL",  "DR",  "DL",
};
// clang-format on

class Cube {
    __m256i v;

    void set_bits(__m256i x, __m256i m)
    {
        v = _mm256_and_si256(v, m);
        v = _mm256_or_si256(v, x);
    }

    void set_co_bits(long long a)
    {
        __m256i x = _mm256_set_epi64x(0, a, 0, 0);
        __m256i m = _mm256_set_epi64x(-1, LOW_MASK, -1, -1);
        set_bits(x, m);
    }

    void set_cp_bits(long long a)
    {
        __m256i x = _mm256_set_epi64x(0, a, 0, 0);
        __m256i m = _mm256_set_epi64x(-1, HIGH_MASK, -1, -1);
        set_bits(x, m);
    }

    void set_eo_bits(long long b, long long a)
    {
        __m256i x = _mm256_set_epi64x(0, 0, b, a);
        __m256i m = _mm256_set_epi64x(-1, -1, LOW_MASK, LOW_MASK);
        set_bits(x, m);
    }

    void set_ep_bits(long long b, long long a)
    {
        __m256i x = _mm256_set_epi64x(0, 0, b, a);
        __m256i m = _mm256_set_epi64x(-1, -1, HIGH_MASK, HIGH_MASK);
        set_bits(x, m);
    }

    static unsigned long long set_perm(
            int c, int s, unsigned long long m, int p)
    {
        unsigned long long a, b;
        a = _pdep_u64(c, m);
        m = a << 1 | a;
        a = a << s;
        b = _pdep_u64(p, m);
        b = s > 1 ? a | b : b;
        return b;
    }

    static unsigned long long set_comb(int c, int s, unsigned long long m)
    {
        return set_perm(c, s, m, 0xe4);
    }

public:
    Cube(const __m256i &v) : v(v)
    {
    }

    // clang-format off
    Cube(
            char urf, char ulb, char drb, char dlf,
            char urb, char ulf, char drf, char dlb,
            char  rf, char  rb, char  lf, char  lb,
            char  uf, char  ub, char  df, char  db,
            char  ur, char  ul, char  dr, char  dl) :
        v(_mm256_set_epi8(
                15, 14, 13, 12, 11, 10, 9, 8, dlb, drf, ulf, urb, dlf, drb, ulb, urf,
                15, 14, 13, 12, dl, dr, ul, ur, db, df, ub, uf, lb, lf, rb, rf))
    // clang-format on
    {
    }

    Cube() : v(_mm256_set_epi64x(HIGH_BITS, LOW_BITS, HIGH_BITS, LOW_BITS))
    {
    }

    void print() const
    {
        char mem[32];
        _mm256_storeu_si256((__m256i *)mem, v);
        printf("CUBE(");
        for (int i = 0; i < 8; ++i)
            printf("%s0x%02x", i ? ", " : "", mem[i + 16]);
        printf(",    ");
        for (int i = 0; i < 12; ++i)
            printf("%s0x%02x", i ? ", " : "", mem[i]);
        printf(")");
    }

    bool operator<(Cube c) const
    {
        unsigned a, b;
        __m256i x;
        x = _mm256_cmpgt_epi8(v, c.v);
        a = _mm256_movemask_epi8(x);
        x = _mm256_cmpgt_epi8(c.v, v);
        b = _mm256_movemask_epi8(x);
        return a < b;
    }

    bool operator==(Cube c) const
    {
        unsigned r;
        __m256i x;
        x = _mm256_cmpeq_epi8(v, c.v);
        r = _mm256_movemask_epi8(x);
        return r == (unsigned)-1;
    }

    int check_parity() const
    {
        char a[32];
        _mm256_storeu_si256((__m256i *)a, _mm256_and_si256(v, PERMUTE_MASK));
        return parity(a, 12) == parity(a + 16, 8);
    }

    std::tuple<Cube, int> canonicalise(int num_syms) const
    {
        Cube c_c;
        int s_c;
        for (int s = 0; s < num_syms; s++) {
            Cube c = sym(s);
            if (s == 0 || c < c_c) {
                c_c = c;
                s_c = s;
            }
        }
        return { c_c, s_c };
    }

    std::tuple<Cube, int, long long> canonicalise_coord(
            int num_syms, long long (*get)(Cube)) const
    {
        Cube c_c;
        int s_c;
        long long i_c;
        for (int s = 0; s < num_syms; s++) {
            Cube c = this->sym(s);
            long long i = get(c);
            if (s == 0 || i < i_c) {
                c_c = c;
                s_c = s;
                i_c = i;
            }
        }
        return { c_c, s_c, i_c };
    }

    unsigned long long stabiliser() const
    {
        unsigned long long mask = 0;
        for (int s = 0; s < NUM_SYMS; s++)
            mask |= (unsigned long long)(sym(s) == *this) << s;
        return mask;
    }

    static Cube compose(Cube c, Cube d, int mirror = 0)
    {
        __m256i x, o, r;
        x = _mm256_shuffle_epi8(c.v, d.v);
        o = _mm256_and_si256(d.v, ORIENT_MASK);
        if (mirror) {
            x = _mm256_sub_epi8(x, o);
            r = _mm256_add_epi8(x, ORIENT_CARRY);
        } else {
            x = _mm256_add_epi8(x, o);
            r = _mm256_sub_epi8(x, ORIENT_CARRY);
        }
        r = _mm256_min_epu8(x, r);
        return r;
    }

    static Cube compose_3(Cube c, Cube d, Cube e, int mirror = 0)
    {
        return compose(compose(c, d, mirror), e, mirror);
    };

    Cube operator*(Cube c) const
    {
        return compose(*this, c);
    }

    Cube operator~() const
    {
        // https://github.com/Voltara/vcube/blob/master/src/avx2_cube.h
        __m256i o, x = v, y, z;
        o = _mm256_and_si256(x, ORIENT_MASK);
        // http://wwwhomes.uni-bielefeld.de/achim/addition_chain.html
        y = _mm256_and_si256(x, PERMUTE_MASK);
        x = _mm256_shuffle_epi8(y, y); // 2
        z = _mm256_shuffle_epi8(x, y); // 3 (+1)
        x = _mm256_shuffle_epi8(z, z); // 6
        x = _mm256_shuffle_epi8(x, x); // 12
        x = _mm256_shuffle_epi8(x, x); // 24
        x = _mm256_shuffle_epi8(x, z); // 27 (+3)
        x = _mm256_shuffle_epi8(x, x); // 54
        x = _mm256_shuffle_epi8(x, x); // 108
        x = _mm256_shuffle_epi8(x, x); // 216
        x = _mm256_shuffle_epi8(x, x); // 432
        x = _mm256_shuffle_epi8(x, y); // 433 (+1)
        x = _mm256_shuffle_epi8(x, x); // 866
        x = _mm256_shuffle_epi8(x, x); // 1732
        x = _mm256_shuffle_epi8(x, x); // 3464
        x = _mm256_shuffle_epi8(x, x); // 6928
        x = _mm256_shuffle_epi8(x, x); // 13856
        x = _mm256_shuffle_epi8(x, z); // 13859 (+3)
        x = _mm256_shuffle_epi8(x, x); // 27718
        x = _mm256_shuffle_epi8(x, y); // 27719 (+1)
        // invert orientations
        o = _mm256_sub_epi8(ORIENT_CARRY, o);
        y = _mm256_sub_epi8(o, ORIENT_CARRY);
        o = _mm256_min_epu8(o, y);
        // permute the orientations
        o = _mm256_shuffle_epi8(o, x);
        // combine the orientations
        x = _mm256_or_si256(x, o);
        return x;
    }

    long long get_eo() const;
    void set_eo(long long r);
    long long get_co() const;
    void set_co(long long r);
    long long get_csep() const;
    void set_csep(long long r);
    long long get_esep() const;
    void set_esep(long long r);
    long long get_tetrad() const;
    long long get_cp() const;
    void set_cp(long long r);
    long long get_ep() const;
    void set_ep(long long r);
    long long get_orbit() const;
    void set_orbit(long long r);

    Cube sym(int) const;
    Cube move(move_t) const;
    Cube pre_move(move_t) const;
    Cube apply_moves(move_t *, int) const;
};

#ifndef META_CC
#include "const-cubes.hh"

inline long long Cube::get_eo() const
{
    long long r;
    __m256i x = v;
    x = _mm256_and_si256(x, ORIENT_MASK);
    // move orientation to high bit
    x = _mm256_slli_epi32(x, 3);
    // create mask from high bits
    r = _mm256_movemask_epi8(x);
    r = r & ((1 << (NUM_EDGES - 1)) - 1);
    return r;
}

inline void Cube::set_eo(long long r)
{
    unsigned long long l, h;
    r = _mm_popcnt_u64(r) % 2 << 11 | r;
    l = _pdep_u64(r, 0x1010101010101010);
    r = r >> 8;
    h = _pdep_u64(r, 0x1010101010101010);
    set_eo_bits(h, l);
}

inline long long Cube::get_co() const
{
    unsigned long long r;
    __m256i x = v;
    __m128i y, c;
    // create 8x16bit vector y of corner orientations
    x = _mm256_and_si256(x, ORIENT_MASK);
    y = _mm256_extracti128_si256(x, 1);
    y = _mm_cvtepu8_epi16(y);
    // multiply each corner orientation by its place value, then sum
    c = _mm_set_epi16(0, 729, 243, 81, 27, 9, 3, 1);
    y = _mm_madd_epi16(y, c);
    r = _mm_extract_epi64(y, 0);
    r = _mm_extract_epi64(y, 1) + r;
    r = r + (r >> 32);
    r = r >> 4;
    r = r & 0xffffffff;
    return r;
}

inline void Cube::set_co(long long r)
{
    unsigned long long b = 0;
    for (int i = 0, p = 0; i < 8; ++i, p += r % 3, r /= 3)
        b |= (i == 7 ? 3 - p % 3 : r) % 3 << (i * 8 + 4);
    set_co_bits(b);
}

inline long long Cube::get_csep() const
{
    unsigned char b;
    __m256i x = v;
    x = _mm256_slli_epi32(x, 5);
    b = _mm256_movemask_epi8(x) >> 16;
    return rank_8C4[b];
};

inline void Cube::set_csep(long long r)
{
    unsigned long long b;
    unsigned char t;
    t = unrank_8C4[r];
    b = 0;
    b = b | set_comb(t, 2, 0x0101010101010101);
    t = t ^ 0xff;
    b = b | set_comb(t, 1, 0x0101010101010101);
    set_cp_bits(b);
}

inline long long Cube::get_esep() const
{
    unsigned m, s;
    __m256i x = v;
    // mask of positions of the S-slice edges
    x = _mm256_slli_epi32(x, 4);
    s = _mm256_movemask_epi8(x);
    s = s & 0xfff;
    // mask of positions of the M-slice edges
    x = _mm256_slli_epi32(x, 1);
    m = _mm256_movemask_epi8(x);
    // "filter out" the S-slice edges from the M-slice edges
    m = _pext_u32(m, ~s);
    m = m & 0xff;
    return rank_8C4[m] * choose[12][4] + rank_12C4[s];
}

inline void Cube::set_esep(long long r)
{
    unsigned long long b, l, h;
    unsigned short e, m, s;
    s = unrank_12C4[r % choose[12][4]];
    m = unrank_8C4[r / choose[12][4]];
    m = _pdep_u32(m, ~s);
    e = 0xfff ^ m ^ s;
    b = 0xfedc000000000000;
    b = b | set_comb(s, 3, 0x111111111111);
    b = b | set_comb(m, 2, 0x111111111111);
    b = b | set_comb(e, 1, 0x111111111111);
    l = _pdep_u64(b, 0x0f0f0f0f0f0f0f0f);
    b = b >> 32;
    h = _pdep_u64(b, 0x0f0f0f0f0f0f0f0f);
    set_ep_bits(h, l);
}

inline long long Cube::get_tetrad() const
{
    long long b, m, h, l;
    b = _mm256_extract_epi64(v, 2);
    m = b & 0x0404040404040404;
    m = m >> 1 | m >> 2;
    h = _pext_u64(b, m);
    m = m ^ 0x0303030303030303;
    l = _pext_u64(b, m);
    return rank_4P4[h] * fact[4] + rank_4P4[l];
}

inline long long Cube::get_cp() const
{
    return get_csep() * fact[4] * fact[4] + get_tetrad();
}

inline void Cube::set_cp(long long r)
{
    unsigned long long b;
    unsigned char t;
    t = unrank_8C4[r / fact[4] / fact[4]];
    b = 0;
    b = b
            | set_perm(t, 2, 0x0101010101010101,
                    unrank_4P4[r / fact[4] % fact[4]]);
    t = t ^ 0xff;
    b = b | set_perm(t, 1, 0x0101010101010101, unrank_4P4[r % fact[4]]);
    set_cp_bits(b);
}

inline long long Cube::get_ep() const
{
    unsigned long long b, h, l, e, m, s;
    __m256i x = v;
    x = _mm256_and_si256(x, PERMUTE_MASK);
    h = _mm256_extract_epi64(x, 1);
    l = _mm256_extract_epi64(x, 0);
    b = _pext_u64(h, 0x0f0f0f0f0f0f0f0f) << 32;
    b = _pext_u64(l, 0x0f0f0f0f0f0f0f0f) | b;
    s = 0x0000888888888888 & b;
    s = s >> 2 | s >> 3;
    m = 0x0000444444444444 & b;
    m = m >> 1 | m >> 2;
    e = 0x0000333333333333 ^ m ^ s;
#define R(x) rank_4P4[_pext_u64(b, x)]
    return get_esep() * fact[4] * fact[4] * fact[4] + R(e) * fact[4] * fact[4]
            + R(m) * fact[4] + R(s);
#undef R
}

inline void Cube::set_ep(long long r)
{
    unsigned long long b, h, l;
    unsigned short e, m, s;
    s = unrank_12C4[r / fact[4] / fact[4] / fact[4] % choose[12][4]];
    m = unrank_8C4[r / fact[4] / fact[4] / fact[4] / choose[12][4]];
    m = _pdep_u32(m, ~s);
    e = 0xfff ^ m ^ s;
    b = 0xfedc000000000000;
    b = b | set_perm(s, 3, 0x1111111111111111, unrank_4P4[r % fact[4]]);
    b = b
            | set_perm(m, 2, 0x1111111111111111,
                    unrank_4P4[r / fact[4] % fact[4]]);
    b = b
            | set_perm(e, 1, 0x1111111111111111,
                    unrank_4P4[r / fact[4] / fact[4] % fact[4]]);
    l = _pdep_u64(b, 0x0f0f0f0f0f0f0f0f);
    b = b >> 32;
    h = _pdep_u64(b, 0x0f0f0f0f0f0f0f0f);
    set_ep_bits(h, l);
}

// assume cubies are placed in their tetrad/slice
inline long long Cube::get_orbit() const
{
    unsigned long long a[4], b;
    long long r = 0;
    _mm256_storeu_si256((__m256i *)a, v);
    for (int i = 5; i >= 0; --i) {
        if (i == 3)
            continue;
        b = _pext_u64(a[i / 2], 0x03030303ull << i % 2 * 32);
        r = r * fact[4] + rank_4P4[b] / (i == 5 ? 2 : 1);
    }
    return r;
}

inline void Cube::set_orbit(long long r)
{
    unsigned long long a[4] = { 0x0404040400000000, 0x0f0e0d0c08080808,
        0x0404040400000000, HIGH_BITS },
                       b;
    for (int i = 0, j, p = 0; i < 6; ++i) {
        if (i == 3)
            continue;
        j = r % fact[4] * (i == 5 ? 2 : 1); // index of permutation of 4 pieces
        p = p ^ j & 1;
        if (i == 5)
            j += p; // set corner parity to edge parity
        b = unrank_4P4[j];
        a[i / 2] = _pdep_u64(b, 0x03030303ull << i % 2 * 32) | a[i / 2];
        r /= fact[4];
    }
    v = _mm256_lddqu_si256((__m256i *)a);
}

inline Cube Cube::sym(int s) const
{
    ASSERT(0 <= s && s < 96);
    if (!s)
        return *this;
    Cube c = compose_3(
            sym_cube[inv_sym[s % NUM_SYMS]], v, sym_cube[s % NUM_SYMS], s & 1);
    return s < NUM_SYMS ? c : ~c;
}

inline Cube Cube::move(move_t move) const
{
    return *this * move_cube[move];
}

inline Cube Cube::pre_move(move_t move) const
{
    return move_cube[inverse_move(move)] * *this;
}

inline Cube Cube::apply_moves(move_t *moves, int length) const
{
    Cube c = *this;
    for (int i = 0; i < length; i++)
        c = c.move(moves[i]);
    return c;
}
#endif
