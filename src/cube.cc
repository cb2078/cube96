#include "cube.hh"
#include "data.hh"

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
    // TODO make this a no-op when s==0
    ASSERT(0 <= s && s < 96);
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
