#pragma once

#include "cube.hh"
#include "data.hh"
#include "main.hh"
#include "moves.hh"

template<class>
inline const char *coord_name;

enum class CoordType {
    RAW,
    SYM,
    SYM_COMP,
};

template<typename T>
concept CCoord = requires(Cube c, long long r) {
    { T::type } -> std::convertible_to<CoordType>;
    { T::max } -> std::convertible_to<long long>;
    { T::get(c) } -> std::convertible_to<long long>;
    { T::set(c, r) } -> std::same_as<void>;
};

template<typename T>
concept CRawCoord = CCoord<T> && T::type == CoordType::RAW;

template<typename T>
concept CSymCoord = CCoord<T> && T::type == CoordType::SYM;

template<typename T>
concept CSymCompCoord = CCoord<T> && T::type == CoordType::SYM_COMP;

template<long long _max, auto _get, auto _set>
struct RawCoord {
    static constexpr auto type = CoordType::RAW;
    static constexpr auto max = _max;

    static long long get(const Cube c)
    {
        return (c.*_get)();
    }

    static void set(Cube &c, long long r)
    {
        (c.*_set)(r);
    }
};

template<CRawCoord... Coords>
struct CompCoord;

template<CRawCoord Raw>
struct CompCoord<Raw> : Raw { };

template<CRawCoord Head, CRawCoord... Tails>
struct CompCoord<Head, Tails...> {
    using Tail = CompCoord<Tails...>;
    static constexpr auto type = CoordType::RAW;
    static constexpr auto max = Head::max * Tail::max;

    static long long get(Cube c)
    {
        return Tail::get(c) * Head::max + Head::get(c);
    }

    static void set(Cube &c, long long r)
    {
        Tail::set(c, r / Head::max);
        Head::set(c, r % Head::max);
    }
};

template<int _orbits, CRawCoord _Raw, int _num_syms>
struct SymCoord {
    using Raw = _Raw;

    static constexpr auto type = CoordType::SYM;
    static constexpr auto max = _orbits;
    static constexpr int num_syms = _num_syms;

    static long long get(Cube c)
    {
        return info[Raw::get(c)].eqv_class;
    }

    static void set(Cube &c, long long r)
    {
        Raw::set(c, to_rep[r]);
    }

    // TODO sym coord deduplication
    static constexpr auto orbits = _orbits;
    static inline struct SymInfo {
        using T = unsigned;
        // TODO can this be made as small as possible by
        T eqv_class : std::bit_width((unsigned)orbits);
        T canon_sym : std::bit_width((unsigned)num_syms);
        T depth : sizeof(T) * 8 - std::bit_width((unsigned)orbits)
                - std::bit_width((unsigned)num_syms);
    } *info = nullptr;
    static_assert(sizeof(*info) == sizeof(typename SymInfo::T));
    static inline int *to_rep = nullptr;
    static inline unsigned long long *stabilisers = nullptr;

    // also do a move range
    struct StabiliserRange {
        unsigned long long mask;

        struct Iterator {
            unsigned long long mask;
            int value;

            Iterator(unsigned long long mask) : mask(mask)
            {
                set_val();
            }

            int operator*() const
            {
                return value;
            }

            Iterator &operator++()
            {
                if (num_syms == 96 && value < 48)
                    value += 48;
                else {
                    mask &= mask - 1;
                    set_val();
                }
                return *this;
            }

            bool operator!=(const Iterator &o) const
            {
                return value != o.value;
            }

        private:
            void set_val()
            {
                value = mask ? std::countr_zero(mask) : -1;
            }
        };

        Iterator begin() const
        {
            return { mask };
        }

        Iterator end() const
        {
            return { 0ull };
        }
    };

    static StabiliserRange stabiliser(Cube c)
    {
        return { stabilisers[Raw::get(c)] };
    }

    static void init()
    {
        static bool initialised = 0;
        if (initialised)
            return;
        initialised = 1;
        FILE *fp;
        char filename[256];
        sprintf(filename, "data/%s.sym.bin", coord_name<Raw>);
        info = (decltype(info))malloc(sizeof(*info) * Raw::max);
        to_rep = (decltype(to_rep))malloc(sizeof(*to_rep) * orbits);
        stabilisers = (decltype(stabilisers))malloc(
                sizeof(*stabilisers) * Raw::max);
        if (!NO_INPUT && (fp = fopen(filename, "rb"))) {
            fread(info, sizeof(*info), Raw::max, fp);
            fread(to_rep, sizeof(int), orbits, fp);
            fread(stabilisers, sizeof(*stabilisers), Raw::max, fp);
            LOG("read '%s'\n", filename);
        } else if ((fp = fopen(filename, "wb"))) {
            fill_sym_table();
            fwrite(info, sizeof(*info), Raw::max, fp);
            fwrite(to_rep, sizeof(int), orbits, fp);
            fwrite(stabilisers, sizeof(*stabilisers), Raw::max, fp);
            LOG("wrote '%s'\n", filename);
        } else
            ERROR("couldn't write '%s'\n", filename);
        fclose(fp);
    }

private:
    static void fill_sym_table()
    {
        if constexpr (num_syms == 48)
            fill_sym_table_bfs();
        else
            fill_sym_table_scan();
    }

    static void fill_sym_table_bfs()
    {
        memset(stabilisers, 0x00, sizeof(*stabilisers) * Raw::max);
        memset(info, 0xff, sizeof(*info) * Raw::max);
        int eqv_class = 0;
        std::queue<std::tuple<long long, int>> q;
        q.emplace(Raw::get(Cube()), 0);
        while (!q.empty()) {
            auto [i, depth] = q.front();
            q.pop();
            if (std::bit_cast<typename SymInfo::T>(info[i])
                    != static_cast<typename SymInfo::T>(-1))
                continue;
            Cube c;
            Raw::set(c, i);
            for (int s = 0; s < num_syms; s++)
                stabilisers[i] |= (long long)(i == Raw::get(c.sym(s))) << s;
            for (int s = 0; s < num_syms; s++) {
                int j = Raw::get(c.sym(s));
                if (s != 0 && i == j)
                    continue;
                for (unsigned long long mask = stabilisers[i]; mask;
                        mask &= mask - 1) {
                    int t = std::countr_zero(mask);
                    stabilisers[j] |= 1ll << sym_conjugate[t][s];
                }
                info[j].eqv_class = eqv_class;
                info[j].canon_sym = inv_sym[s];
                info[j].depth = depth;
            }
            print_completion(eqv_class, orbits);
            to_rep[eqv_class++] = i;
            for (int m = 0; m < NUM_MOVES; m++)
                q.emplace(Raw::get(c.move(m)), depth + 1);
        }
        clear_stderr();
        LOG("%s orbits=%d\n", coord_name<Raw>, eqv_class);
        ASSERT(eqv_class == orbits);
    }

    static void fill_sym_table_scan()
    {
        memset(stabilisers, 0x00, sizeof(*stabilisers) * Raw::max);
        memset(info, 0xff, sizeof(*info) * Raw::max);
        int eqv_class = 0;
        for (long long i = 0; i < Raw::max; i++) {
            bool skip = std::bit_cast<typename SymInfo::T>(info[i])
                    != static_cast<typename SymInfo::T>(-1);
            Cube c;
            Raw::set(c, i);
            for (int s = 0; s < num_syms; s++) {
                int j = Raw::get(c.sym(s));
                if (i == j)
                    stabilisers[i] |= 1ll << s % NUM_SYMS;
                if (!skip && (s == 0 || i != j)) {
                    info[j].eqv_class = eqv_class;
                    info[j].canon_sym = inv_sym[s];
                    // TODO find a way to set the depth
                    info[j].depth = 0;
                }
            }
            if (!skip)
                to_rep[eqv_class++] = i;
            print_completion(i, Raw::max);
        }
        clear_stderr();
        LOG("%s orbits=%d\n", coord_name<Raw>, eqv_class);
        ASSERT(eqv_class == orbits);
    }
};

template<CSymCoord _Sym, CRawCoord _Raw>
struct SymCompCoord {
    using Raw = _Raw;
    using Sym = _Sym;

    static constexpr auto type = CoordType::SYM_COMP;
    static constexpr auto max = Sym::orbits * Raw::max;

    static long long get(Cube c)
    {
        long long r = Sym::Raw::get(c);
        c = c.sym(Sym::info[r].canon_sym);
        r = Sym::info[r].eqv_class;
        return r * Raw::max + Raw::get(c);
    }

    static void set(Cube &c, long long r)
    {
        Sym::set(c, r / Raw::max);
        Raw::set(c, r % Raw::max);
    }
};

///////////////////////////////////////////////////////////////////////////////

using Co = RawCoord<pow3[NUM_CORNERS - 1], &Cube::get_co, &Cube::set_co>;
using Eo = RawCoord<pow2[NUM_EDGES - 1], &Cube::get_eo, &Cube::set_eo>;
using Csep = RawCoord<choose[8][4], &Cube::get_csep, &Cube::set_csep>;
using Esep = RawCoord<choose[12][4] * choose[8][4], &Cube::get_esep,
        &Cube::set_esep>;
using CP = RawCoord<fact[NUM_CORNERS], &Cube::get_cp, &Cube::set_cp>;
using EP = RawCoord<fact[NUM_EDGES], &Cube::get_ep, &Cube::set_ep>;

using CoCsepSym = SymCoord<3393, CompCoord<Co, Csep>, 48>;
using H48H0 = SymCompCoord<CoCsepSym, Esep>;
using H48H11 = SymCompCoord<CoCsepSym, CompCoord<Eo, Esep>>;

using CPSym = SymCoord<654, CP, 96>;
using CPxEP = SymCompCoord<CPSym, EP>;

// clang-format off
template<> inline const char *coord_name<CoCsepSym::Raw> = "co_csep";
template<> inline const char *coord_name<H48H0> = "h48h0";
template<> inline const char *coord_name<H48H11> = "h48h11";
template<> inline const char *coord_name<CP> = "cp";
template<> inline const char *coord_name<CPxEP> = "cp_ep";
// clang-format on
