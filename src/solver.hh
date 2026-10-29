#pragma once

#include "coord.hh"
#include "cube.hh"
#include "moves.hh"
#include "prune.hh"

class SearchQueue {
public:
    static constexpr int depth = 4;
    static constexpr int length = 43254;

    struct QueueNode {
        Cube cube;
        unsigned path;
    };

private:
    static inline QueueNode entries[length];

public:
    SearchQueue(Cube c)
    {
        int count = 0;
        unsigned path = 0;
        // `dfs` records the cube once four moves have been applied, writing the
        // path on the way down as `search` does with its `moves` array.
        auto dfs = [&](this auto &&self, Cube c, int move, int depth) -> void {
            if (depth == SearchQueue::depth) {
                entries[count++] = { c, path };
                return;
            }
            int shift = 8 * depth;
            FOREACH_MOVE(move, {
                path = path & ~(0xffu << shift) | (unsigned)m << shift;
                self(c.move(m), m, depth + 1);
            });
        };
        dfs(c, EMPTY_MOVE, 0);
    }

    const QueueNode &operator[](int i) const
    {
        return entries[i];
    }
};

template <CSymCompCoord Coord>
class Solver {
    PruneTable<Coord> prune_table;

    int search(move_t *moves, Cube c, int move, int depth, int max_depth)
    {
        auto dfs = [&](this auto &&self, Cube c, Cube d, int move,
                           int depth) -> int {
            if (c == Cube())
                return 0;
            int h = std::max(prune_table.get(c), prune_table.get(d));
            if (!h)
                h++;
            int f = h + depth;
            if (f > max_depth)
                return f - max_depth;
            int min = 20;
            FOREACH_MOVE(move, {
                moves[depth] = m;
                int t = self(c.move(m), d.pre_move(m), m, depth + 1);
                if (!t)
                    return 0;
                min = std::min(min, t);
            });
            return min;
        };
        return dfs(c, ~c, move, depth);
    }

public:
    Solver(int variant) :
        // NOTE that this depends on the coordinate
        prune_table(11 - variant)
    {
    }

    ~Solver() = default;

    void solve(Cube c, move_t *moves, int &length)
    {
        length = 0;
        while (length < SearchQueue::depth) {
            int diff = search(moves, c, EMPTY_MOVE, 0, length);
            if (!diff)
                return;
            length += diff;
        }
        SearchQueue queue(c);
        for (;;) {
            std::atomic<int> start = 0, done = 0;
            gpool->dispatch([&]() -> void {
                move_t thread_moves[20];
                int i;
                while (!done
                        && (i = std::atomic_fetch_add(&start, 1))
                                < SearchQueue::length)
                    if (!search(thread_moves, queue[i].cube,
                                queue[i].path >> (SearchQueue::depth - 1) * 8,
                                SearchQueue::depth, length)) {
                        // check if another thread got here
                        if (std::atomic_exchange(&done, 1) != 0)
                            break;
                        for (int j = 0; j < SearchQueue::depth; j++)
                            moves[j] = queue[i].path >> 8 * j & 0xff;
                        memcpy(moves + SearchQueue::depth,
                                thread_moves + SearchQueue::depth,
                                sizeof(move_t) * (length - SearchQueue::depth));
                    }
            });
            if (done)
                break;
            length++;
        }
    }
};
