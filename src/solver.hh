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
        // TODO micro threading
        // TODO why does clang format look like this?
        auto dfs = [&](this auto &&self, Cube c, Cube d, int move, int depth,
                           int h) -> int {
            if (c == Cube())
                return 0;
            if (!h)
                h = 1;
            if (int f = h + depth; f > max_depth) {
                min_f = std::min(min_f, f);
                return h;
            }
            // initialise child array
            struct Child {
                struct {
                    Cube cube;
                    long long i;
                    int h;
                } normal, inverse;
                move_t move;
                bool skip;
            } children[NUM_FACE_TURNS] { };
            for (int m = 0; m < NUM_FACE_TURNS; m++) {
                Child &child = children[m];
                // TODO use move mask here
                if (move != EMPTY_MOVE && prune_move(move, m)) {
                    child.skip = 1;
                    continue;
                }
                child.move = m;
                child.normal.cube = c.move(m);
                child.inverse.cube = d.pre_move(m);
            }
            if (depth + Base + 3 < max_depth)
                goto recurse;
            // prefetch inverse
            for (Child &child : children) {
                if (child.skip)
                    continue;
                child.inverse.i = Prune::index(child.inverse.cube);
                Prune::prefetch(child.inverse.i);
            }
            // lookup inverse; prefetch normal
            for (Child &child : children) {
                if (child.skip)
                    continue;
                child.inverse.h = Prune::lookup(child.inverse.i);
                h = std::max(h, child.inverse.h - 1);
                if (int f = depth + 1 + child.inverse.h; f > max_depth) {
                    child.skip = true;
                    min_f = std::min(min_f, f);
                    if (depth + h > max_depth)
                        return h;
                    continue;
                }
                child.normal.i = Prune::index(child.normal.cube);
                Prune::prefetch(child.normal.i);
            }
            // lookup normal
            for (Child &child : children) {
                if (child.skip)
                    continue;
                child.normal.h = Prune::lookup(child.normal.i);
                h = std::max(h, child.normal.h - 1);
                if (int f = depth + 1 + child.normal.h; f > max_depth) {
                    child.skip = true;
                    min_f = std::min(min_f, f);
                    if (depth + h > max_depth)
                        return h;
                    continue;
                }
            }
        recurse:
            for (const Child &child : children) {
                if (child.skip)
                    continue;
                moves[depth] = child.move;
                int ch = self(child.normal.cube, child.inverse.cube, child.move,
                        depth + 1,
                        std::max({ child.normal.h, child.inverse.h, h - 1 }));
                if (!ch)
                    return 0;
                h = std::max(h, ch - 1);
            }
            if (int f = h + depth; f > max_depth)
                min_f = std::min(min_f, f);
            return h;
        };
        int h = dfs(c, ~c, move, depth,
                std::max(Prune::lookup(Prune::index(c)),
                        Prune::lookup(Prune::index(~c))));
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
