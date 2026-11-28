#pragma once

#include "main.hh"
#include "moves.hh"

#define NUM_CORNERS 8
#define NUM_EDGES 12
#define NUM_CUBIES 20
#define NUM_SYMS 48

#define LOW_BITS 0x0706050403020100
#define HIGH_BITS 0x0f0e0d0c0b0a0908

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

    void set_co_bits(long long a)
    {
        __m256i x;
        x = _mm256_set_epi64x(0, a, 0, 0);
        v = _mm256_or_si256(v, x);
    }

    void set_cp_bits(long long a)
    {
        v = _mm256_insert_epi64(v, a, 2);
    }

    void set_eo_bits(long long b, long long a)
    {
        __m256i x;
        x = _mm256_set_epi64x(0, 0, b, a);
        v = _mm256_or_si256(v, x);
    }

    void set_ep_bits(long long b, long long a)
    {
        __m128i x;
        x = _mm_set_epi64x(b, a);
        v = _mm256_inserti128_si256(v, x, 0);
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
