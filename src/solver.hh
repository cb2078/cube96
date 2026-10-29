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
        struct SearchNode {
            Cube cube;
            int move, depth;
        };
        SearchNode stack[256];
        SearchNode *top = stack;
        int count = 0;
        unsigned path = 0;
        auto push = [&](Cube c, int move, int depth) -> void {
            if (depth <= SearchQueue::depth)
                *top++ = SearchNode { c, move, depth };
        };
        push(c, EMPTY_MOVE, 0);
        while (top > stack) {
            SearchNode cur = *--top;
            if (cur.depth) {
                int shift = 8 * (cur.depth - 1);
                unsigned mask = ~(0xffu << shift);
                path = path & mask | cur.move << shift;
                if (cur.depth == SearchQueue::depth) {
                    entries[count++] = { cur.cube, path };
                    continue;
                }
            }
            FOREACH_MOVE(cur.move)
            push(cur.cube.move(m), m, cur.depth + 1);
        }
    }

    const QueueNode &operator[](int i) const
    {
        return entries[i];
    }
};

template <CSymCompCoord Coord>
class Solver {
    PruneTable<Coord> prune_table;

    struct SearchNode {
        Cube cube, inverse;
        int move, depth;
    };

    int search(Cube c, move_t *moves, int move, int start_depth, int max_depth,
            SearchNode *stack)
    {
        int min = 20;
        SearchNode *top = stack;
        auto push = [&](Cube c, Cube d, int move, int depth) -> void {
            int f = std::max(prune_table.get(c), prune_table.get(d)) + depth;
            if (f > max_depth)
                min = std::min(min, f);
            else
                *top++ = SearchNode { c, d, move, depth };
        };
        push(c, ~c, move, start_depth);
        while (top > stack) {
            SearchNode cur = *--top;
            if (cur.depth - start_depth > 0)
                moves[cur.depth - 1] = cur.move;
            if (cur.cube == Cube())
                return 0;
            if (cur.depth == max_depth)
                continue;
            FOREACH_MOVE(cur.move)
            push(cur.cube.move(m), cur.inverse.pre_move(m), m, cur.depth + 1);
        }
        return min - max_depth;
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
        SearchNode stack[256];
        while (length < SearchQueue::depth) {
            int diff = search(c, moves, EMPTY_MOVE, 0, length, stack);
            if (!diff)
                return;
            length += diff;
        }
        SearchQueue queue(c);
        for (;;) {
            std::atomic<int> start = 0, done = 0;
            gpool->dispatch([&]() -> void {
                move_t thread_moves[20];
                SearchNode stack[256];
                int i;
                while (!done
                        && (i = std::atomic_fetch_add(&start, 1))
                                < SearchQueue::length)
                    if (!search(queue[i].cube, thread_moves,
                                queue[i].path >> (SearchQueue::depth - 1) * 8,
                                SearchQueue::depth, length, stack)) {
                        // check if another thread got here
                        if (std::atomic_exchange(&done, 1) != 0)
                            break;
                        for (int j = 0; j < SearchQueue::depth; j++)
                            moves[j] = queue[i].path >> 8 * j & 0xff;
                        memcpy(moves + SearchQueue::depth,
                                thread_moves + SearchQueue::depth,
                                sizeof(int) * length - SearchQueue::depth);
                    }
            });
            if (done)
                break;
            length++;
        }
    }
};
