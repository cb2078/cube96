#pragma once

#include "cube.hh"
#include "main.hh"
#include "moves.hh"

enum class CoordType {
    RAW,
    SYM,
    SYM_COMP,
};

template<typename T>
concept CCoord = requires(Cube c, long long r) {
    { T::type } -> std::convertible_to<CoordType>;
    { T::name } -> std::convertible_to<const char *>;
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

template<typename T>
concept CPartialCoord = CSymCompCoord<T> && requires { typename T::Full; };

struct StubCoord {
    static constexpr auto type = CoordType::RAW;
    static constexpr const char *name = [] {
        static constexpr char buf[1] = { };
        return buf;
    }();
    static constexpr long long max = 1;

    static long long get(const Cube)
    {
        return 0;
    }

    static void set(Cube &, long long)
    {
    }
};

template<string_literal _name, long long _max, auto _get, auto _set>
struct RawCoord {
    static constexpr auto type = CoordType::RAW;
    static constexpr const char *name = _name;
    static constexpr long long max = _max;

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

template<CRawCoord _Head, CRawCoord... Tails>
struct CompCoord<_Head, Tails...> {
    using Head = _Head;
    using Tail = CompCoord<Tails...>;

    static constexpr auto type = CoordType::RAW;
    static constexpr const char *name = string_concat<Head::name, Tail::name>();
    static constexpr long long max = Head::max * Tail::max;

    static long long get(Cube c)
    {
        return Head::get(c) * Tail::max + Tail::get(c);
    }

    static void set(Cube &c, long long r)
    {
        Head::set(c, r / Tail::max);
        Tail::set(c, r % Tail::max);
    }
};

struct StabiliserRange {
    uint64_t mask;
    bool antisymmetric;

    struct Iterator {
        uint64_t mask;
        bool antisymmetric;
        int value;

        Iterator(uint64_t mask, bool antisymmetric) :
            mask(mask), antisymmetric(antisymmetric)
        {
            set_val();
        }

        int operator*() const
        {
            return value;
        }

        Iterator &operator++()
        {
            if (antisymmetric && value < NUM_SYMS)
                value += NUM_SYMS;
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
        return { mask, antisymmetric };
    }

    Iterator end() const
    {
        return { 0, antisymmetric };
    }
};

static uint64_t conjugate_stabiliser_mask(uint64_t mask, int sym)
{
    uint64_t m = 0;
    for (; mask; mask &= mask - 1) {
        int s = std::countr_zero(mask);
        m |= uint64_t(1) << sym_conjugate[s][inv_sym[sym]];
    }
    return m;
}

template<int _orbits, CRawCoord _Raw, int _num_syms>
struct SymCoord {
    // NOTE this wont be needed when each coord gets a name
    using Raw = _Raw;

    static constexpr auto type = CoordType::SYM;
    static constexpr const char *name = string_concat<Raw::name, "sym">();
    static constexpr long long max = _orbits;
    static constexpr auto orbits = _orbits;
    static constexpr int num_syms = _num_syms;

    static long long get(Cube c)
    {
        return info[Raw::get(c)].eqv_class;
    }

    static void set(Cube &c, long long r)
    {
        Raw::set(c, to_rep[r]);
    }

    static int canon_sym(Cube c)
    {
        return info[Raw::get(c)].canon_sym;
    }

    static StabiliserRange stabiliser(Cube c)
    {
        uint64_t mask = conjugate_stabiliser_mask(
                stabilisers[get(c)], canon_sym(c) % NUM_SYMS);
        return { mask, num_syms == 96 };
    }

    static void init()
    {
        static bool initialised = 0;
        if (initialised)
            return;
        initialised = 1;
        FILE *fp;
        char filename[256];
        sprintf(filename, "data/%s.sym.bin", name);
        info = (decltype(info))malloc(sizeof(*info) * Raw::max);
        to_rep = (decltype(to_rep))malloc(sizeof(*to_rep) * orbits);
        stabilisers
                = (decltype(stabilisers))malloc(sizeof(*stabilisers) * orbits);
        if (!NO_INPUT && (fp = fopen(filename, "rb"))) {
            fread(info, sizeof(*info), Raw::max, fp);
            fread(to_rep, sizeof(int), orbits, fp);
            fread(stabilisers, sizeof(*stabilisers), orbits, fp);
            LOG("read '%s'\n", filename);
        } else if ((fp = fopen(filename, "wb"))) {
            fill_sym_table();
            fwrite(info, sizeof(*info), Raw::max, fp);
            fwrite(to_rep, sizeof(int), orbits, fp);
            fwrite(stabilisers, sizeof(*stabilisers), orbits, fp);
            LOG("wrote '%s'\n", filename);
        } else
            ERROR("couldn't write '%s'\n", filename);
        fclose(fp);
    }

private:
    // TODO sym coord deduplication for non antisymmetric coordinates
    static inline struct SymInfo {
        using T = uint32_t;
        T eqv_class : std::bit_width((unsigned)orbits);
        T canon_sym : std::bit_width((unsigned)num_syms);
        T depth : sizeof(T) * 8 - std::bit_width((unsigned)orbits)
                - std::bit_width((unsigned)num_syms);
    } *info = nullptr;
    static_assert(sizeof(*info) == sizeof(typename SymInfo::T));
    static inline int *to_rep = nullptr;
    static inline uint64_t *stabilisers = nullptr;

    static void fill_sym_table()
    {
        if constexpr (num_syms == 48)
            fill_sym_table_bfs();
        else
            // TODO is it possible to not use the for 96 syms?
            fill_sym_table_scan();
    }

    static void fill_sym_table_bfs()
    {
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
            uint64_t stabiliser_mask = 0;
            for (int s = 0; s < num_syms; s++) {
                int j = Raw::get(c.sym(s));
                if (i == j)
                    stabiliser_mask |= uint64_t(1) << s % NUM_SYMS;
                if (s != 0 && i == j)
                    continue;
                info[j].eqv_class = eqv_class;
                info[j].canon_sym = inv_sym[s];
                info[j].depth = depth;
            }
            stabilisers[eqv_class] = stabiliser_mask;
            print_completion(eqv_class, orbits);
            to_rep[eqv_class++] = i;
            for (int m = 0; m < NUM_MOVES; m++)
                q.emplace(Raw::get(c.move(m)), depth + 1);
        }
        clear_stderr();
        LOG("%s orbits=%d\n", name, eqv_class);
        ASSERT(eqv_class == orbits);
    }

    static void fill_sym_table_scan()
    {
        memset(info, 0xff, sizeof(*info) * Raw::max);
        int eqv_class = 0;
        for (long long i = 0; i < Raw::max; i++) {
            if (std::bit_cast<typename SymInfo::T>(info[i])
                    == static_cast<typename SymInfo::T>(-1))
                continue;
            Cube c;
            Raw::set(c, i);
            uint64_t stabiliser_mask = 0;
            for (int s = 0; s < num_syms; s++) {
                int j = Raw::get(c.sym(s));
                if (i == j)
                    stabiliser_mask |= uint64_t(1) << s % NUM_SYMS;
                if (s == 0 || i != j) {
                    info[j].eqv_class = eqv_class;
                    info[j].canon_sym = inv_sym[s];
                    // TODO find a way to set the depth
                    info[j].depth = 0;
                }
            }
            stabilisers[eqv_class] = stabiliser_mask;
            to_rep[eqv_class++] = i;
            print_completion(i, Raw::max);
        }
        clear_stderr();
        LOG("%s orbits=%d\n", name, eqv_class);
        ASSERT(eqv_class == orbits);
    }
};

template<int _orbits, CRawCoord Comp, int _num_syms, int unique_entry_rows>
struct SymCoordDedup {
    static constexpr auto type = CoordType::SYM;
    static constexpr const char *name = string_concat<Comp::name, "sym">();
    static constexpr long long max = _orbits;
    static constexpr auto orbits = _orbits;
    static constexpr auto num_syms = _num_syms;

    static long long get(Cube c)
    {
        auto [idx, s, entry] = info(c);
        return idx.base + entry.offset;
    }

    static void set(Cube &c, long long r)
    {
        Comp::set(c, to_rep[r]);
    }

    static int canon_sym(Cube c)
    {
        auto [idx, s, entry] = info(c);
        int t = entry.sym;
        // TODO function for doing s % NUM_SYMS quickly
        return sym_table[s % NUM_SYMS][t % NUM_SYMS]
                + NUM_SYMS * ((s >= NUM_SYMS) ^ (t >= NUM_SYMS));
    }

    static StabiliserRange stabiliser(Cube c)
    {
        uint64_t mask = conjugate_stabiliser_mask(
                stabilisers[get(c)], canon_sym(c) % NUM_SYMS);
        return { mask, num_syms == 96 };
    }

    static void init()
    {
        static bool initialised = 0;
        if (initialised)
            return;
        initialised = 1;
        entry_table = (decltype(entry_table))malloc(
                sizeof(*entry_table) * unique_entry_rows);
        to_rep = (decltype(to_rep))malloc(sizeof(*to_rep) * orbits);
        stabilisers
                = (decltype(stabilisers))malloc(sizeof(*stabilisers) * orbits);
        FILE *fp;
        char filename[256];
        sprintf(filename, "data/%s.sym.bin", name);
        if (!NO_INPUT && (fp = fopen(filename, "rb"))) {
            fread(index, sizeof(*index), Comp::Head::max, fp);
            fread(entry_table[0].data(), sizeof(Entry),
                    unique_entry_rows * Comp::Tail::max, fp);
            fread(to_rep, sizeof(*to_rep), orbits, fp);
            fread(stabilisers, sizeof(*stabilisers), orbits, fp);
            LOG("read '%s'\n", filename);
        } else if ((fp = fopen(filename, "wb"))) {
            fill();
            fwrite(index, sizeof(*index), Comp::Head::max, fp);
            fwrite(entry_table[0].data(), sizeof(Entry),
                    unique_entry_rows * Comp::Tail::max, fp);
            fwrite(to_rep, sizeof(*to_rep), orbits, fp);
            fwrite(stabilisers, sizeof(*stabilisers), orbits, fp);
            LOG("wrote '%s'\n", filename);
        } else
            ERROR("couldn't write '%s'\n", filename);
        fclose(fp);
    }

private:
    static inline struct Idx {
        using T = uint64_t;
        T base : std::bit_width((unsigned)orbits);
        T row : std::bit_width((unsigned)unique_entry_rows);
        T sym : std::bit_width((unsigned)num_syms);
    } index[Comp::Head::max];
    static_assert(sizeof(Idx) == sizeof(typename Idx::T));

    struct Entry {
        using T = uint32_t;
        T offset : std::bit_width((unsigned)Comp::Tail::max);
        T sym : std::bit_width((unsigned)num_syms);
        bool operator==(const Entry &) const = default;
    };
    static_assert(sizeof(Entry) == sizeof(typename Entry::T));
    using EntryRow = std::array<Entry, Comp::Tail::max>;
    static inline EntryRow *entry_table = nullptr;

    static inline uint32_t *to_rep = nullptr;
    static inline uint64_t *stabilisers = nullptr;

    static std::tuple<Idx &, int, Entry &> info(Cube c)
    {
        auto &idx = index[Comp::Head::get(c)];
        int s = idx.sym;
        auto &entry = entry_table[idx.row][Comp::Tail::get(c.sym(s))];
        return { idx, s, entry };
    }

    static void fill()
    {
        int base = 0, rows = 0;
        for (int64_t i = 0; i < Comp::Head::max; i++) {
            // find the representitive of the head coordinate
            Cube c;
            Comp::Head::set(c, i);
            auto [c_c, s_c, i_c]
                    = c.canonicalise_coord(num_syms, Comp::Head::get);
            auto &idx = index[i];
            idx.sym = s_c;
            // if our coordintae is not equal to its representitive, use its
            // representitives base and row values
            if (i_c < i) {
                idx.base = index[i_c].base;
                idx.row = index[i_c].row;
                // TODO message in print_completion
                print_completion(i, Comp::Head::max);
                continue;
            }
            // otherwise set the base to a new coordinate and fill the offsets
            // and symmetries
            idx.base = base;
            EntryRow row;
            int offset = 0;
            for (int64_t j = 0; j < Comp::Tail::max; j++) {
                // find the representive of the tail coordinate
                Comp::Tail::set(c, j);
                auto [c_c, s_c, k_c]
                        = c.canonicalise_coord(num_syms, Comp::get);
                row[j].sym = s_c;
                int64_t j_c = Comp::Tail::get(c_c);
                // if the tail coordinate is not equal to its representive, use
                // its representitives offset
                if (j_c < j)
                    row[j].offset = row[j_c].offset;
                // otherwise increment the current offset
                else {
                    int64_t r = Comp::get(c);
                    uint64_t mask = 0;
                    for (int s = 0; s < NUM_SYMS; s++)
                        if (Comp::get(c.sym(s)) == r)
                            mask |= uint64_t(1) << s;
                    stabilisers[base + offset] = mask;
                    to_rep[base + offset] = r;
                    row[j].offset = offset++;
                }
            }
            base += offset;
            // if our row of entries is equal to an existing one, use that
            // instead
            EntryRow *row_end = entry_table + rows;
            EntryRow *row_id = std::find(entry_table, row_end, row);
            if (row_id == row_end) {
                ASSERT(rows < unique_entry_rows);
                *row_id = row;
                rows++;
            }
            idx.row = row_id - entry_table;
            print_completion(i, Comp::Head::max);
        }
        clear_stderr();
        LOG("%s orbits=%d rows=%d\n", name, base, rows);
        ASSERT(base == orbits);
        ASSERT(rows == unique_entry_rows);
    }
};

template<CSymCoord _Sym, CRawCoord _Raw>
struct SymCompCoord {
    using Raw = _Raw;
    using Sym = _Sym;

    static constexpr auto type = CoordType::SYM_COMP;
    static constexpr const char *name = string_concat<Sym::name, Raw::name>();
    static constexpr long long max = Sym::orbits * Raw::max;

    static long long get(Cube c)
    {
        c = c.sym(Sym::canon_sym(c));
        return Sym::get(c) * Raw::max + Raw::get(c);
    }

    static void set(Cube &c, long long r)
    {
        Sym::set(c, r / Raw::max);
        Raw::set(c, r % Raw::max);
    }
};

template<CSymCompCoord _Full, int _shift>
struct ShiftCoord {
    using Full = _Full;
    using Sym = Full::Sym;

    static constexpr int shift = _shift;
    static constexpr auto type = CoordType::SYM_COMP;
    static constexpr const char *name = string_concat<Full::name, shift>();
    static constexpr long long max = Full::max >> shift;

    static long long get(Cube c)
    {
        return Full::get(c) >> shift;
    }

    static void set(Cube &c, long long r)
    {
        Full::set(c, r << shift);
    }
};

template<CSymCompCoord _Full, CSymCompCoord Coord>
struct PartialCoord : Coord {
    using Full = _Full;
};

///////////////////////////////////////////////////////////////////////////////

using Co = RawCoord<"co", pow3[NUM_CORNERS - 1], &Cube::get_co, &Cube::set_co>;
using Eo = RawCoord<"eo", pow2[NUM_EDGES - 1], &Cube::get_eo, &Cube::set_eo>;
using CSep = RawCoord<"csep", choose[8][4], &Cube::get_csep, &Cube::set_csep>;
using ESep = RawCoord<"esep", choose[12][4] * choose[8][4], &Cube::get_esep,
        &Cube::set_esep>;
using Cp = RawCoord<"cp", fact[NUM_CORNERS], &Cube::get_cp, &Cube::set_cp>;
using Ep = RawCoord<"ep", fact[NUM_EDGES], &Cube::get_ep, &Cube::set_ep>;

using CoCsepSym = SymCoord<3393, CompCoord<Co, CSep>, 48>;
using EoEsep = CompCoord<Eo, ESep>;
using H48H0 = SymCompCoord<CoCsepSym, ESep>;
using H48H11 = SymCompCoord<CoCsepSym, EoEsep>;

using CoCpSym = SymCoordDedup<934778, CompCoord<Cp, Co>, 96, 338>;
using CoCp = SymCompCoord<CoCpSym, StubCoord>;

using CoCsepSymEo = PartialCoord<H48H11, SymCompCoord<CoCsepSym, Eo>>;
using CoCpSymEoEp = SymCompCoord<CoCpSym, CompCoord<Eo, Ep>>;
using CoCpSymEo = PartialCoord<CoCpSymEoEp, SymCompCoord<CoCpSym, Eo>>;
