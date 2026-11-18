#pragma once

#include "coord.hh"
#include "cube.hh"
#include "moves.hh"
#include "prune.hh"

class SearchQueue {
public:
    struct QueueNode {
        unsigned path;
    };

    static constexpr int depth = 4;
    static constexpr int capacity = 43254;
    int length = 0;

private:
    std::unique_ptr<QueueNode[]> entries;

public:
    SearchQueue(Cube c) : entries(new QueueNode[capacity])
    {
        unsigned path = 0;
        [&](this auto &&self, Cube c, int move, int depth) -> void {
            if (depth == SearchQueue::depth) {
                entries[length++] = { path };
                return;
            }
            int shift = 8 * depth;
            // TODO use proper types
            unsigned move_mask = next_moves[move];
            unsigned long long stabiliser_mask = c.stabiliser();
            while (move_mask) {
                move_t m = std::countr_zero(move_mask);
                move_mask &= move_mask - 1;
                path = path & ~(0xffu << shift) | (unsigned)m << shift;
                self(c.move(m), m, depth + 1);
                // skip moves that leave the cube in a symmetric position
                for (unsigned long long mask = stabiliser_mask; mask;
                        mask &= mask - 1) {
                    int s = std::countr_zero(mask);
                    move_mask &= ~(1u << sym_moves[s][m]);
                }
            }
        }(c, EMPTY_MOVE, 0);
        ASSERT(length <= capacity);
    }

    const QueueNode &operator[](int i) const
    {
        return entries[i];
    }
};

class SolverBase {
public:
    virtual ~SolverBase() = default;
    virtual void solve(
            Cube c, move_t *moves, int &length, long long *nodes = nullptr) = 0;
    virtual long long table_bytes() const = 0;
};

template<CSymCompCoord Coord, int Base, int Shift = 0>
class Solver : public SolverBase {
    using Prune = PruneTable<Coord, Base, Shift>;
    Prune prune;

    int search(move_t *moves, Cube c, Cube d, int move, int target,
            long long &nodes)
    {
        int extra = INT_MAX;
        // TODO micro threading
        auto dfs = [&](this auto &&self, Cube c, Cube d, int move,
                           int remaining, int h, int h_inv, bool in_H) -> int {
            auto set_extra = [&extra](int over) -> void {
                extra = std::min(extra, over);
            };
            nodes++;
            if (c == Cube())
                return 0;
            if (!h)
                h = 1;
            if (h > remaining) {
                set_extra(h - remaining);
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
                bool skip = true, in_H = false;
            } children[NUM_MOVES] { };
            // max heuristic value for each face
            int face_max[6] { };
            // if the heuristic for the inverse is equal to the remaing moves,
            // doing a half pre move does not change the heuristic, and the
            // child will get pruned
            unsigned mask = next_moves[move];
            if (h_inv == remaining && (mask & half_turns_mask)) {
                mask &= ~half_turns_mask;
                extra = std::min(extra, 1);
            }
            for (; mask; mask &= mask - 1) {
                move_t m = std::countr_zero(mask);
                Child &child = children[m];
                // the shortest canonical sequence to exit and re-enter H is 5
                // moves: U D R2 U D
                if (in_H && move_amount(m) != 2 && remaining < 5) {
                    set_extra(5 - remaining);
                    continue;
                }
                child.skip = false;
                child.move = m;
                child.normal.cube = c.move(m);
                child.inverse.cube = d.pre_move(m);
                // pre-moving the inverse by a half turn doesn't change its
                // distance to H, meaning we can reuse the heuristic value and
                // skip a lookup
                if (move_amount(m) == 2 && h_inv > 0) {
                    child.in_H = in_H;
                    child.inverse.h = h_inv;
                }
            }
            if (remaining > Base + 3)
                goto recurse;
            // prefetch inverse; note whether the child is in H
            for (Child &child : children) {
                if (child.skip || child.inverse.h)
                    continue;
                // since touble turns are in H, we have:
                // H * x == (H * x2) * x == H * x'
                if (move_amount(child.move) == 3) {
                    Child &twin = children[child.move - 12];
                    child.inverse.i = twin.inverse.i;
                    child.in_H = twin.in_H;
                    continue;
                }
                long long k = Coord::get(child.inverse.cube);
                child.in_H = !k;
                child.inverse.i = k >> Shift;
                prune.prefetch(child.inverse.i);
            }
            // lookup inverse; prefetch normal
            for (Child &child : children) {
                if (child.skip)
                    continue;
                if (move_amount(child.move) == 3)
                    child.inverse.h = children[child.move - 12].inverse.h;
                else if (!child.inverse.h)
                    child.inverse.h = prune.lookup(child.inverse.i);
                auto &fm = face_max[move_face(child.move)];
                fm = std::max(fm, child.inverse.h);
                h = std::max(h, child.inverse.h - 1);
                if (child.inverse.h > remaining - 1) {
                    child.skip = true;
                    set_extra(child.inverse.h - remaining + 1);
                    if (h > remaining)
                        return h;
                    continue;
                }
                child.normal.i = Prune::index(child.normal.cube);
                prune.prefetch(child.normal.i);
            }
            // lookup normal
            for (Child &child : children) {
                if (child.skip)
                    continue;
                child.normal.h = prune.lookup(child.normal.i);
                auto &fm = face_max[move_face(child.move)];
                fm = std::max(fm, child.normal.h);
                h = std::max(h, child.normal.h - 1);
                if (child.normal.h > remaining - 1) {
                    child.skip = true;
                    set_extra(child.normal.h - remaining + 1);
                    if (h > remaining)
                        return h;
                    continue;
                }
            }
        recurse:
            for (const Child &child : children) {
                if (child.skip)
                    continue;
                // if a position p * x requires N moves to solve, then its
                // siblings: p * x2 == p * x * x and p * x3 == p * x * x2,
                // require at least N-1 moves to solve
                int fm = face_max[move_face(child.move)];
                if (fm > remaining) {
                    set_extra(fm - remaining);
                    continue;
                }
                moves[target - remaining] = child.move;
                int ch = self(child.normal.cube, child.inverse.cube, child.move,
                        remaining - 1,
                        std::max({ child.normal.h, child.inverse.h, h - 1 }),
                        child.inverse.h, child.in_H);
                if (!ch)
                    return 0;
                h = std::max(h, ch - 1);
            }
            if (h > remaining)
                set_extra(h - remaining);
            return h;
        };
        long long k = Coord::get(c);
        int h_inv = prune.lookup(Prune::index(d));
        int h = std::max(prune.lookup(k >> Shift), h_inv);
        h = dfs(c, d, move, target, h, h_inv, !k);
        return h ? extra : 0;
    }

public:
    ~Solver() override = default;

    long long table_bytes() const override
    {
        return prune.table_bytes();
    }

    void solve(Cube c, move_t *moves, int &length,
            long long *nodes_ptr = nullptr) override
    {
        Cube d = ~c;
        long long nodes = 0;
        length = 0;
        while (length < SearchQueue::depth) {
            int diff = search(moves, c, d, EMPTY_MOVE, length, nodes);
            if (!diff)
                return;
            length += diff;
        }
        SearchQueue queue(c);
        for (;;) {
            std::atomic<int> start = 0, done = 0;
            gpool->dispatch([&]() -> void {
                move_t thread_moves[20];
                long long thread_nodes = 0;
                int i;
                while (!done
                        && (i = std::atomic_fetch_add(&start, 1))
                                < queue.length) {
                    Cube normal = c, inverse = d;
                    for (int j = 0; j < SearchQueue::depth; j++) {
                        thread_moves[j] = queue[i].path >> 8 * j & 0xff;
                        normal = normal.move(thread_moves[j]);
                        inverse = inverse.pre_move(thread_moves[j]);
                    }
                    if (!search(thread_moves + SearchQueue::depth, normal,
                                inverse, thread_moves[SearchQueue::depth - 1],
                                length - SearchQueue::depth, thread_nodes)) {
                        // check if another thread got here
                        if (std::atomic_exchange(&done, 1) != 0)
                            break;
                        memcpy(moves, thread_moves, sizeof(move_t) * (length));
                    }
                }
                std::atomic_ref<long long>(nodes).fetch_add(thread_nodes);
            });
            if (done)
                break;
            length++;
        }
        if (nodes_ptr)
            *nodes_ptr = nodes;
    }
};
