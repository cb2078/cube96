#pragma once

#include "coord.hh"
#include "cube.hh"
#include "data.hh"
#include "main.hh"
#include "map.hh"
#include "moves.hh"
#include "pool.hh"
#include "table.hh"

template<CSymCompCoord Coord, int Base, int Shift>
class PruneTable {
    static constexpr long long max = Coord::max >> Shift;
    static constexpr auto max_depth = Base + 4;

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

    static int get_ext(long long i)
    {
        return table->get(2, line_ext(i));
    }

    static void set_ext(long long i, int x)
    {
        table->set(2, line_ext(i), x);
    }

    static int get_min(long long i)
    {
        return table->get(4, line_min(i) / 2);
    }

    static void set_min(long long i, int x)
    {
        table->set_min(4, line_min(i) / 2, x);
    }

    static void log_dist()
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

    static void fill_map(Map &map, move_t *moves, int map_depth)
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
                if (map.val(i) == depth - 1)
                    for (int m = 0; m < NUM_MOVES; m++) {
                        Cube c;
                        Coord::set(c, map.key(i));
                        c = c.move(m);
                        // TODO rename stabiliser to stabiliers
                        for (long long mask = Coord::Sym::stabiliser(c); mask;
                                mask &= mask - 1) {
                            int s = std::countr_zero((unsigned long long)mask);
                            Cube d = c.sym(s);
                            long long k = Coord::get(d);
                            // TODO contains function for map?
                            if (map.get(k) != map.val_mask)
                                continue;
                            // transform the move by the symmetry
                            int move = sym_moves[s][m];
                            int sym = Coord::Sym::info[Coord::Sym::Raw::get(d)]
                                              .canon_sym;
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

    static void fill_bfs()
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
            auto backsearch = depth >= Base && 2 * count > max;
            for (long long i = 0; i < max; i++) {
                if (get_ext(i) != (backsearch ? 3 : val(depth)))
                    continue;
                Cube c;
                Coord::set(c, i);
                for (int m = 0; m < 18; m++)
                    if (!backsearch) {
                        Cube d = c.move(m);
                        mark(Coord::get(d), depth + 1);
                        for (long long mask = Coord::Sym::stabiliser(d) & ~1ll;
                                mask; mask &= mask - 1) {
                            int s = std::countr_zero((unsigned long long)mask);
                            mark(Coord::get(d.sym(s)), depth + 1);
                        }
                    } else if (get_ext(Coord::get(c.move(m))) == val(depth)) {
                        mark(i, depth + 1);
                        break;
                    }
                print_completion(depth * max + i, (max_depth - 1) * max);
            }
        }
        clear_stderr();
        if (VERBOSE)
            log_dist();
    }

    static void fill_dfs()
    {
#ifdef NDEBUG
        int map_depth = 8;
#else
        int map_depth = 6;
#endif
        Map map(23, map_depth);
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
                for (unsigned long long mask = Coord::Sym::stabiliser(c); mask;
                        mask &= mask - 1) {
                    int s = std::countr_zero(mask);
                    set(c.sym(s), depth);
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
                    if (depth > 0 && move_side(move) > 0) {
                        int s = 11;
                        c = c.sym(s);
                        move = sym_moves[s][move];
                    }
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

    static inline std::optional<Table> table;

public:
    static void init()
    {
        if (table)
            return;
        Coord::Sym::init();
        table.emplace(lines * line_bits / 2, 2);
        FILE *fp;
        char filename[256];
        sprintf(filename, "data/%sb%ds%d.bin", coord_name<Coord>, Base, Shift);
        // TODO this logic is used for both prune tables in sym coordinate, see
        // if there is a way to encapsulate it
        if (!NO_INPUT && (fp = fopen(filename, "rb"))) {
            table->read(fp);
            LOG("read '%s'\n", filename);
        } else if ((fp = fopen(filename, "wb"))) {
            if constexpr (Shift == 0)
                fill_bfs();
            else
                fill_dfs();
            table->write(fp);
            LOG("wrote '%s'\n", filename);
        } else
            ERROR("couldn't write '%s'\n", filename);
        fclose(fp);
    }

    static long long table_bytes()
    {
        return table->size;
    }

    static int get(Cube c)
    {
        return lookup(index(c));
    }

    static long long index(Cube c)
    {
        return Coord::get(c) >> Shift;
    }

    static void prefetch(long long i)
    {
        // the line minimum is stored in the word next to the last entry of the
        // line, so this also pulls it into cache (both are 32-bit words, which
        // cannot straddle a 64-byte cache line)
        table->prefetch(2, line_ext(i));
    }

    static int lookup(long long i)
    {
        int r = get_ext(i);
        return r ? r + Base : get_min(i);
    }

private:
    static void set(Cube c, int depth)
    {
        long long i = Coord::get(c) >> Shift;
        int v = std::max(depth - Base, 0);
        if (get_ext(i) > v)
            set_ext(i, v);
        set_min(i, depth);
    }
};
