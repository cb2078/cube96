#pragma once

#include "coord.hh"
#include "cube.hh"
#include "data.hh"
#include "main.hh"
#include "map.hh"
#include "pool.hh"
#include "table.hh"
#include <mutex>

template <CSymCompCoord Coord>
class PruneTable {
    // For a 2-but pruning table, a line of N bits, stores the pruning value of
    // (N-4)/2 coordinates in the form b+x, for some base b. The last 4 bits
    // stores the minimum pruning value for each of those coordinates.

    static constexpr auto line_bits = 1 << 6; // TODO experiment with this
    static constexpr auto line_bytes = line_bits / 8;
    static constexpr auto coords_per_line = (line_bits - 4) / 2;

    static long long line(long long i)
    {
        return i / coords_per_line;
    }

    static long long line_ext(long long i)
    {
        // 4 bits are used to store the minimum prune value across the line,
        // which is equivalent to 2 entries, which need to be skipped.
        return i + line(i) * 2;
    }

    static long long line_min(long long i)
    {
        return (line(i) + 1) * (line_bits / 2) - 2;
    }

    static long long total_lines(long long max)
    {
        return (max + coords_per_line - 1) / coords_per_line;
    }

    long long max;
    Table table;
    int shift, base, max_depth;

    // NOTE this is for the H48 coordinate, a different distribution is needed
    // for other ones
    static constexpr int base_table[12] = {
        8,
        8,
        8,
        8,
        9,
        9,
        9,
        9,
        10,
        10,
        10,
        10,
    };

    void log_dist()
    {
        if (!VERBOSE)
            return;
        long long dist[21] = { 0 }, sum = 0;
        for (long long i = 0; i < max; ++i)
            dist[table.get(2, i)]++;
        for (int i = base; i < max_depth; ++i) {
            LOG("%s[%d] = %lld", i < 10 ? " " : "", i, dist[i - base]);
            if (i > base)
                LOG("\t(%.1fx)\n", (float)dist[i - base] / dist[i - 1 - base]);
            else
                LOG("\n");
            sum += dist[i - base];
        }
        LOG("skipped %lld entries (%.2f%% filled)\n", max - sum,
                100.0 * (sum) / max);
    }

    void fill_map(Map &map, move_t *moves, int map_depth)
    {
        map.set(Coord::get(Cube()), 0);
        int count = 1;
        for (int depth = 1; depth <= map_depth; depth++)
            for (long long i = 0; i < map.capacity; i++) {
                if (map.val(i) == depth - 1)
                    for (int m = 0; m < 18; m++) {
                        Cube c;
                        Coord::set(c, map.key(i));
                        c = c.move(m);
                        for (int s = 0; s < NUM_SYMS; s++) {
                            if (!Coord::Sym::is_self_sym(c, s))
                                continue;
                            Cube d = c.sym(s);
                            long long k = Coord::get(d);
                            // TODO contains function for map?
                            if (map.get(k) != map.val_mask)
                                continue;
                            map.set(k, depth);
                            // transform the move by the symmetry
                            int move = sym_moves[s][m];
                            // TODO can clang format not break these?
                            int sym = Coord::Sym::info[Coord::Sym::Raw::get(d)]
                                              .sym;
                            moves[map.index(k)] = sym_moves[sym][move];
                            count++;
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
#if 0
        set(Cube(), 0);
        for (int depth=1; depth<=max_depth; depth++)
            for (int i=0; i<max; i++) {
                Cube c;
                Coord::set(c, i);
                if (get(c) == depth - 1) {
                    Cube d = c;
                    for (int s=0; s<NUM_SYMS; s++)
                        // ...
                }
            }
#else
        std::unreachable();
#endif
    }

    void fill_dfs()
    {
#ifdef NDEBUG
        int map_depth = 8;
#else
        int map_depth = 6;
#endif
        Map map(23, map_depth);
        move_t *moves = new move_t[map.capacity];
        fill_map(map, moves, map_depth);
        std::mutex mutexes[Coord::Sym::classes];
        std::atomic<int> start = 0;
        gpool->dispatch([&]() -> void {
            struct SearchNode {
                Cube cube;
                int move, depth;
            };
            auto dfs = [&](Cube c, int move, int start_depth) -> void {
                SearchNode stack[256];
                SearchNode *top = stack;
                auto push = [&](Cube c, int move, int depth) -> void {
                    int eqv_class = Coord::Sym::get(c);
                    mutexes[eqv_class].lock();
                    for (int s = 0; s < NUM_SYMS; s++) {
                        if (!Coord::Sym::is_self_sym(c, s))
                            continue;
                        set(c.sym(s), depth);
                    }
                    mutexes[eqv_class].unlock();
                    if (depth >= map_depth && depth < this->base + 2
                            && (map.get(Coord::get(c)) == map.val_mask
                                    || depth <= map.get(Coord::get(c))))
                        *top++ = SearchNode { c, move, depth };
                };
                ASSERT(!start_depth || move != EMPTY_MOVE);
                if (move_side(move) > 0) {
                    int s = 11;
                    c = c.sym(s);
                    move = sym_moves[s][move];
                }
                push(c, move, start_depth);
                while (top > stack) {
                    SearchNode cur = *--top;
                    FOREACH_MOVE(cur.move)
                    push(cur.cube.move(m), m, cur.depth + 1);
                }
            };
            for (int i = std::atomic_fetch_add(&start, 1); i < map.capacity;
                    i += gpool->length) {
                if (map.val(i) != map.val_mask) {
                    Cube c;
                    Coord::set(c, map.key(i));
                    dfs(c, moves[i], map.val(i));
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
    PruneTable(int shift) :
        shift(shift), max(total_lines(Coord::max >> shift) * line_bits / 2),
        table(max, 2), base(base_table[11 - shift]), max_depth(base + 4)
    {
        // TODO `init` is manually called here because if it were done
        // automatically, it would happen before the rest of the program is set
        // up. I think what's best is to have a config class with its own `init`
        // which would get called in Sym::init.
        Coord::Sym::init();
        static bool initialised = 0;
        if (initialised)
            return;
        initialised = 1;
        FILE *fp;
        char filename[256];
        // TODO different filename for each coordinate
        sprintf(filename, "data/e%d.bin", 11 - shift);
        // TODO this logic is used for both prune tables in sym coordinate, see
        // if there is a way to encapsulate it
        if (!NO_INPUT && (fp = fopen(filename, "rb"))) {
            table.read(fp);
            LOG("read '%s'\n", filename);
        } else if ((fp = fopen(filename, "wb"))) {
#if 0
            if (shift == 0)
                fill_bfs();
            else
                fill_dfs();
#else
            // TODO read / write tables to disk
            fill_dfs();
#endif
            table.write(fp);
            LOG("wrote '%s'\n", filename);
        } else
            ERROR("couldn't write '%s'\n", filename);
        fclose(fp);
    }

    int get(Cube c) const
    {
        long long i = Coord::get(c) >> shift;
        long long j = line_ext(i);
        long long k = line_min(i);
        int r = table.get(2, j);
        return r ? r + base : table.get(4, k / 2);
    }

private:
    void set(Cube c, int depth)
    {
        int v = std::max(depth - base, 0);
        long long i = Coord::get(c) >> shift;
        long long j = line_ext(i);
        long long k = line_min(i);
        table.set_min(2, j, v);
        table.set_min(4, k / 2, depth);
    }
};
