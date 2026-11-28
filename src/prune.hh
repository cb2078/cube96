#pragma once

#include "coord.hh"
#include "cube.hh"
#include "data.hh"
#include "main.hh"
#include "moves.hh"
#include "pool.hh"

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

    void prefetch(int bits, long long i) const
    {
        int divisor = sizeof(unsigned) * 8 / bits;
        const void *p = &a[i / divisor];
#if defined(__GNUC__) || defined(__clang__)
        __builtin_prefetch(p, 0, 0);
#else
        _mm_prefetch(static_cast<const char *>(p), _MM_HINT_NTA);
#endif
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
};

template<CSymCompCoord Coord, int Base, int Shift>
class PruneTable : private Table {
    static constexpr long long max = Coord::max >> Shift;
    static constexpr auto max_depth = Base + 4;

    static constexpr int map_sides = Coord::Sym::num_syms == 48 ? 1 : 2;
    static constexpr int map_capacity_log2
            = Coord::Sym::num_syms == 48 ? 23 : 27;

    // For a 2-but pruning table, a line of N bits, stores the pruning value of
    // (N-4)/2 coordinates in the form b+x, for some base b. The last 4 bits
    // stores the minimum pruning value for each of those coordinates.

    static constexpr auto line_bits = 1 << 6; // TODO experiment with this
    static constexpr auto line_bytes = line_bits / 8;
    static constexpr auto coords_per_line = (line_bits - 4) / 2;
    static constexpr long long lines
            = (max + coords_per_line - 1) / coords_per_line;

    static constexpr long long line(long long i)
    {
        return i / coords_per_line;
    }

    static constexpr long long line_ext(long long i)
    {
        // 4 bits are used to store the minimum prune value across the line,
        // which is equivalent to 2 entries, which need to be skipped.
        return i + line(i) * 2;
    }

    static constexpr long long line_min(long long i)
    {
        return (line(i) + 1) * (line_bits / 2) - 2;
    }

    int get_ext(long long i) const
    {
        return get(2, line_ext(i));
    }

    void set_ext(long long i, int x)
    {
        set(2, line_ext(i), x);
    }

    int get_min(long long i) const
    {
        return get(4, line_min(i) / 2);
    }

    void set_min(long long i, int x)
    {
        Table::set_min(4, line_min(i) / 2, x);
    }

    void log_dist() const
    {
        if (!VERBOSE)
            return;
        long long dist[21] = { 0 }, sum = 0;
        for (long long i = 0; i < max; ++i)
            dist[get_ext(i)]++;
        for (int i = Base; i < max_depth; ++i) {
            LOG("%s[%d] = %lld", i < 10 ? " " : "", i, dist[i - Base]);
            if (i > Base)
                LOG("\t(%.1fx)\n", (float)dist[i - Base] / dist[i - 1 - Base]);
            else
                LOG("\n");
            sum += dist[i - Base];
        }
        LOG("skipped %lld entries (%.2f%% filled)\n", max - sum,
                100.0 * (sum) / max);
    }

    void fill_map(Map &map, move_t *moves, int map_depth)
    {
        int count = 0;
        auto mark = [&](long long i, int depth, int move) -> void {
            map.set(i, depth);
            moves[map.index(i)] = move;
            count++;
        };
        mark(Coord::get(Cube()), 0, EMPTY_MOVE);
        for (int depth = 1; depth <= map_depth; depth++)
            for (long long i = 0; i < map.capacity; i++) {
                if (map.val(i) != depth - 1)
                    continue;
                Cube c;
                Coord::set(c, map.key(i));
                // with 96 symmetries a position is reached both by moves and
                // by premoves
                for (int side = 0; side < map_sides; side++)
                    for (int m = 0; m < NUM_MOVES; m++) {
                        Cube d = side ? c.pre_move(m) : c.move(m);
                        for (int s : Coord::Sym::stabiliser(d)) {
                            Cube e = d.sym(s);
                            long long k = Coord::get(e);
                            // TODO contains function for map?
                            if (map.get(k) != map.val_mask)
                                continue;
                            // is it possible to not skip the last move
                            // optimisation for 96 syms?
                            if constexpr (Coord::Sym::num_syms != 48) {
                                mark(k, depth, EMPTY_MOVE);
                                continue;
                            }
                            // transform the move by the symmetry
                            int move = sym_moves[s][m];
                            int sym = Coord::Sym::canon_sym(e);
                            mark(k, depth, sym_moves[sym][move]);
                        }
                    }
                if ((i + map.capacity * (depth - 1))
                                % (max_depth * map.capacity / 1000)
                        == 0)
                    fprintf(stderr, "\rdepth=%d load=%.1f%% mem=%.1fMB", depth,
                            100.0 * count / map.capacity, 8.0 * count / 1e6);
            }
        clear_stderr();
    }

    void fill_bfs()
    {
        // store the depth%3 while generating the table up to Base; use 3 as the
        // unvisited value
        static_assert(Shift == 0);
        long long count = 0;
        for (int depth = 0; depth < max_depth - 1; depth++) {
            auto val = [](int depth) {
                return depth < Base ? depth % 3 : depth - Base;
            };
            auto mark = [&](long long i, int depth) {
                if (get_ext(i) != 3)
                    return;
                set_ext(i, val(depth));
                set_min(i, depth);
                count++;
            };
            switch (depth) {
                case 0:
                    mark(Coord::get(Cube()), 0);
                    break;
                case Base:
                    for (long long i = 0; i < max; i++)
                        if (get_ext(i) != 3)
                            set_ext(i, 0);
            }
            auto backsearch = Coord::Sym::num_syms == NUM_SYMS && depth >= Base
                    && 2 * count > max;
            for (long long i = 0; i < max; i++) {
                if (get_ext(i) != (backsearch ? 3 : val(depth)))
                    continue;
                Cube c;
                Coord::set(c, i);
                for (int m = 0; m < 18; m++)
                    if (!backsearch) {
                        for (int side = 0; side < map_sides; side++) {
                            Cube d = side ? c.pre_move(m) : c.move(m);
                            mark(Coord::get(d), depth + 1);
                            for (int s : Coord::Sym::stabiliser(d))
                                if (s)
                                    mark(Coord::get(d.sym(s)), depth + 1);
                        }
                    } else if (get_ext(Coord::get(c.move(m))) == val(depth)) {
                        mark(i, depth + 1);
                        break;
                    }
                // TODO use the count as progress, not the iteration index
                print_completion(depth * max + i, (max_depth - 1) * max);
            }
        }
        clear_stderr();
        if (VERBOSE)
            log_dist();
    }

    void fill_dfs()
    {
#ifdef NDEBUG
        int map_depth = 8;
#else
        int map_depth = 6;
#endif
        Map map(map_capacity_log2, map_depth);
        move_t *moves = new move_t[map.capacity];
        memset(moves, EMPTY_MOVE, sizeof(move_t) * map.capacity);
        fill_map(map, moves, map_depth);
        std::mutex mutexes[Coord::Sym::orbits];
        std::atomic<int> start = 0;
        gpool->dispatch([&]() -> void {
            auto dfs = [&](this auto &&self, Cube c, int move,
                               int depth) -> void {
                // visit the position
                int eqv_class = Coord::Sym::get(c);
                mutexes[eqv_class].lock();
                for (int s : Coord::Sym::stabiliser(c)) {
                    long long i = index(c.sym(s));
                    int v = std::max(depth - Base, 0);
                    if (get_ext(i) > v)
                        set_ext(i, v);
                    set_min(i, depth);
                }
                mutexes[eqv_class].unlock();
                // prune children
                if (auto v = map.get(Coord::get(c)); depth < map_depth
                        || depth >= Base + 2 || v != map.val_mask && depth > v)
                    return;
                // search children
                for (unsigned mask = next_moves[move]; mask; mask &= mask - 1) {
                    move_t m = std::countr_zero(mask);
                    self(c.move(m), m, depth + 1);
                }
            };
            for (int i = std::atomic_fetch_add(&start, 1); i < map.capacity;
                    i += gpool->length) {
                if (map.val(i) != map.val_mask) {
                    Cube c;
                    Coord::set(c, map.key(i));
                    int move = moves[i], depth = map.val(i);
                    if (Coord::Sym::num_syms == 48 && depth > 0
                            && move_side(move) > 0) {
                        int s = 11;
                        c = c.sym(s);
                        move = sym_moves[s][move];
                    }
                    if constexpr (Coord::Sym::num_syms != NUM_SYMS)
                        dfs(~c, EMPTY_MOVE, depth);
                    dfs(c, move, depth);
                }
                if (i % gpool->length == 0)
                    print_completion(i, map.capacity);
            }
        });
        clear_stderr();
        if (VERBOSE)
            log_dist();
        delete[] moves;
    }

public:
    PruneTable() : Table(lines * line_bits / 2, 2)
    {
        Coord::Sym::init();
        FILE *fp;
        char filename[256];
        sprintf(filename, "data/%sb%ds%d.bin", coord_name<Coord>, Base, Shift);
        // TODO this logic is used for both prune tables in sym coordinate, see
        // if there is a way to encapsulate it
        if (!NO_INPUT && (fp = fopen(filename, "rb"))) {
            read(fp);
            LOG("read '%s'\n", filename);
        } else if ((fp = fopen(filename, "wb"))) {
            if constexpr (Shift == 0)
                fill_bfs();
            else
                fill_dfs();
            write(fp);
            LOG("wrote '%s'\n", filename);
        } else
            ERROR("couldn't write '%s'\n", filename);
        fclose(fp);
    }

    long long table_bytes() const
    {
        return size;
    }

    static long long index(Cube c)
    {
        return Coord::get(c) >> Shift;
    }

    void prefetch(long long i) const
    {
        Table::prefetch(2, line_ext(i));
    }

    int lookup(long long i) const
    {
        int r = get_ext(i);
        return r ? r + Base : get_min(i);
    }
};
