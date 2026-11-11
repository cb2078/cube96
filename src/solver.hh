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
    std::unique_ptr<QueueNode[]> entries;

public:
    SearchQueue(Cube c) : entries(new QueueNode[length])
    {
        int count = 0;
        unsigned path = 0;
        [&](this auto &&self, Cube c, int move, int depth) -> void {
            if (depth == SearchQueue::depth) {
                entries[count++] = { c, path };
                return;
            }
            int shift = 8 * depth;
            FOREACH_MOVE(move, {
                path = path & ~(0xffu << shift) | (unsigned)m << shift;
                self(c.move(m), m, depth + 1);
            });
        }(c, EMPTY_MOVE, 0);
    }

    const QueueNode &operator[](int i) const
    {
        return entries[i];
    }
};

class SolverBase {
public:
    virtual ~SolverBase() = default;
    virtual void solve(Cube c, move_t *moves, int &length) = 0;
    virtual long long table_bytes() const = 0;
};

template<CSymCompCoord Coord, int Base, int Shift = 0>
class Solver : public SolverBase {
    using Prune = PruneTable<Coord, Base, Shift>;

    int search(move_t *moves, Cube c, int move, int depth, int max_depth)
    {
        int min_f = INT_MAX;
        // TODO is parent->child pathmax better than parent<->child pathmax?
        int h = [&](this auto &&self, Cube c, Cube d, int move, int depth,
                        int carry) -> int {
            if (c == Cube())
                return 0;
            int h = std::max(Prune::get(c), Prune::get(d));
            if (!h)
                h = 1;
            h = std::max(h, carry);
            if (int f = h + depth; f > max_depth) {
                min_f = std::min(min_f, f);
                return h;
            }
            FOREACH_MOVE(move, {
                moves[depth] = m;
                int ch = self(c.move(m), d.pre_move(m), m, depth + 1, h - 1);
                if (!ch)
                    return 0;
                h = std::max(h, ch - 1);
            });
            if (h + depth > max_depth)
                min_f = std::min(min_f, h + depth);
            return h;
        }(c, ~c, move, depth, 0);
        return h ? min_f - max_depth : 0;
    }

public:
    Solver()
    {
        Prune::init();
    }

    ~Solver() override = default;

    long long table_bytes() const override
    {
        return Prune::table_bytes();
    }

    void solve(Cube c, move_t *moves, int &length) override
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
