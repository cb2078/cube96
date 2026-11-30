#pragma once

#include "coord.hh"
#include "cube.hh"
#include "moves.hh"
#include "prune.hh"

class SearchQueue {
public:
    static constexpr int depth = 4;
    static constexpr int capacity = 43254;
    int length = 0;

    struct QueueNode {
        unsigned key;
        move_t moves[depth];

        void set_key(float bound_score)
        {
            // the ratio of canonical sequences starting with U/R/F to ones
            // starting with D/L/B is sqrt(3):sqrt(2); 47525:58206 approximates
            // this
            float f = bound_score
                    * (move_face(moves[depth - 1]) < 3 ? 47525.f : 58206.f);
            // store the key in a 32 bit integer so it can be used in radix sort
            key = std::bit_cast<unsigned>(f);
        }
    };
    static_assert(sizeof(QueueNode) == 8);

private:
    // tmp used for radix sort
    std::unique_ptr<QueueNode[]> entries, tmp;

public:
    SearchQueue(Cube c) : entries(new QueueNode[capacity])
    {
        move_t moves[depth];
        [&](this auto &&self, Cube c, int move, int depth) -> void {
            if (depth == SearchQueue::depth) {
                memcpy(entries[length++].moves, moves, sizeof(moves));
                return;
            }
            // TODO use proper types
            unsigned move_mask = next_moves[move];
            unsigned long long stabiliser_mask = c.stabiliser();
            while (move_mask) {
                move_t m = std::countr_zero(move_mask);
                move_mask &= move_mask - 1;
                moves[depth] = m;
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

    QueueNode &operator[](int i)
    {
        return entries[i];
    }

    const QueueNode &operator[](int i) const
    {
        return entries[i];
    }

    void sort()
    {
        if (!tmp)
            tmp = std::make_unique<QueueNode[]>(length);
        QueueNode *src = entries.get(), *dst = tmp.get();
        for (int shift = 0; shift < 32; shift += 8) {
            int histogram[256] = { };
            for (int i = 0; i < length; i++)
                // using ~src[i].key sorts in descending order
                histogram[~src[i].key >> shift & 0xff]++;
            for (int i = 0, sum = 0; i < 256; i++) {
                int count = histogram[i];
                histogram[i] = sum;
                sum += count;
            }
            for (int i = 0; i < length; i++) {
                int bucket = ~src[i].key >> shift & 0xff;
                dst[histogram[bucket]++] = src[i];
            }
            std::swap(src, dst);
        }
        ASSERT(src == entries.get());
    }
};

class SolverBase {
public:
    virtual ~SolverBase() = default;
    virtual void solve(
            Cube c, move_t *moves, int &length, long long *nodes = nullptr) = 0;
    virtual long long table_bytes() const = 0;
};

template<CSymCompCoord Coord, int Base>
class Solver : public SolverBase {
    using Prune = PruneTable<Coord, Base>;
    Prune prune;

    // minimum number of nodes explored per queue entry before it's worth
    // sorting the search queue
    static constexpr long long sort_min_nodes_per_entry = 4;

    // weighs prune-table h values to score queue entries for sorting. let p_i
    // be the probability that child i's subtree contains the solution. if the
    // node's children are independent, the probability that its subtree
    // contains the solution is P = 1 - prod(1 - p_i), so for small p_i,
    // -log(1 - P) ≈ sum(p_i). Modelling p_i ∝ 8 ** (-h_i), the score
    // sum(8 ** (16 - h_i)) ∝ sum(p_i), hence approximates -log(1 - P) up to
    // scale
    static constexpr auto bound_weight = [] {
        std::array<float, 16> t { };
        for (int h = 0; h < 16; h++) {
            float v = 1;
            for (int i = h; i < 16; i++)
                v *= 8.f;
            t[h] = v;
        }
        return t;
    }();

    static bool is_in_H(Cube c)
    {
        if constexpr (CPartialCoord<Coord>)
            return !Coord::Full::get(c);
        else
            return !Coord::get(c);
    }

    int search_48(move_t *moves, Cube c, Cube d, int move, int target,
            long long &nodes, float &bound_score)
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
            // at the last move a child is a solution if and only if it is
            // solved, making table lookups unnecessary
            if (remaining == 1) {
                unsigned mask = next_moves[move];
                if (h_inv == remaining && (mask & half_turns_mask)) {
                    mask &= ~half_turns_mask;
                    set_extra(1);
                }
                bool any = false;
                for (; mask; mask &= mask - 1) {
                    move_t m = std::countr_zero(mask);
                    if (in_H && move_amount(m) != 2) {
                        set_extra(5 - remaining);
                        continue;
                    }
                    any = true;
                    if (c.move(m) == Cube()) {
                        moves[target - remaining] = m;
                        return 0;
                    }
                }
                // a child that is not solved needs at least one more move
                if (any)
                    set_extra(1);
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
                set_extra(1);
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
                child.inverse.i = Coord::get(child.inverse.cube);
                child.in_H = is_in_H(child.inverse.cube);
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
                child.normal.i = Coord::get(child.normal.cube);
                prune.prefetch(child.normal.i);
            }
            // lookup normal
            for (Child &child : children) {
                if (child.skip)
                    continue;
                child.normal.h = prune.lookup(child.normal.i);
                bound_score += bound_weight[child.inverse.h]
                        + bound_weight[child.normal.h];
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
                if (h > remaining) {
                    set_extra(h - remaining);
                    return h;
                }
            }
            if (h > remaining)
                set_extra(h - remaining);
            return h;
        };
        long long k = Coord::get(c);
        int h_inv = prune.lookup(Coord::get(d));
        int h = std::max(prune.lookup(k), h_inv);
        h = dfs(c, d, move, target, h, h_inv, is_in_H(c));
        return h ? extra : 0;
    }

    int search_96(move_t *moves, Cube c, int move, int target, long long &nodes,
            float &bound_score)
    {
        int extra = INT_MAX;
        // TODO micro threading
        auto dfs = [&](this auto &&self, Cube c, int move, int remaining,
                           int h) -> int {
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
            // at the last move a child is a solution if and only if it is
            // solved, making table lookups unnecessary
            if (remaining == 1) {
                unsigned mask = next_moves[move];
                bool any = false;
                for (; mask; mask &= mask - 1) {
                    move_t m = std::countr_zero(mask);
                    any = true;
                    if (c.move(m) == Cube()) {
                        moves[target - remaining] = m;
                        return 0;
                    }
                }
                // a child that is not solved needs at least one more move
                if (any)
                    set_extra(1);
                return h;
            }
            // initialise child array
            struct Child {
                Cube cube;
                long long i;
                int h;
                move_t move;
                bool skip = true;
            } children[NUM_MOVES] { };
            // max heuristic value for each face
            int face_max[6] { };
            unsigned mask = next_moves[move];
            for (; mask; mask &= mask - 1) {
                move_t m = std::countr_zero(mask);
                Child &child = children[m];
                child.skip = false;
                child.move = m;
                child.cube = c.move(m);
            }
            if (remaining > Base + 3)
                goto recurse;
            for (Child &child : children) {
                if (child.skip)
                    continue;
                child.i = Coord::get(child.cube);
                prune.prefetch(child.i);
            }
            for (Child &child : children) {
                if (child.skip)
                    continue;
                child.h = prune.lookup(child.i);
                bound_score += bound_weight[child.h];
                auto &fm = face_max[move_face(child.move)];
                fm = std::max(fm, child.h);
                h = std::max(h, child.h - 1);
                if (child.h > remaining - 1) {
                    child.skip = true;
                    set_extra(child.h - remaining + 1);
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
                int ch = self(child.cube, child.move, remaining - 1,
                        std::max(child.h, h - 1));
                if (!ch)
                    return 0;
                h = std::max(h, ch - 1);
                if (h > remaining) {
                    set_extra(h - remaining);
                    return h;
                }
            }
            if (h > remaining)
                set_extra(h - remaining);
            return h;
        };
        int h = prune.lookup(Coord::get(c));
        h = dfs(c, move, target, h);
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
        constexpr bool use_inverse = Coord::Sym::num_syms == 48;
        Cube d;
        if constexpr (use_inverse)
            d = ~c;
        long long nodes = 0;
        float bound_score = 0;
        length = 0;
        while (length < SearchQueue::depth) {
            int diff;
            if constexpr (use_inverse)
                diff = search_48(
                        moves, c, d, EMPTY_MOVE, length, nodes, bound_score);
            else
                diff = search_96(
                        moves, c, EMPTY_MOVE, length, nodes, bound_score);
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
                    Cube normal = c, inverse;
                    if constexpr (use_inverse)
                        inverse = d;
                    for (int j = 0; j < SearchQueue::depth; j++) {
                        thread_moves[j] = queue[i].moves[j];
                        normal = normal.move(thread_moves[j]);
                        if constexpr (use_inverse)
                            inverse = inverse.pre_move(thread_moves[j]);
                    }
                    float thread_bound_score = 0;
                    int r;
                    if constexpr (use_inverse)
                        r = search_48(thread_moves + SearchQueue::depth, normal,
                                inverse, thread_moves[SearchQueue::depth - 1],
                                length - SearchQueue::depth, thread_nodes,
                                thread_bound_score);
                    else
                        r = search_96(thread_moves + SearchQueue::depth, normal,
                                thread_moves[SearchQueue::depth - 1],
                                length - SearchQueue::depth, thread_nodes,
                                thread_bound_score);
                    if (!r) {
                        // check if another thread got here
                        if (std::atomic_exchange(&done, 1) != 0)
                            break;
                        memcpy(moves, thread_moves, sizeof(move_t) * (length));
                    } else
                        queue[i].set_key(thread_bound_score);
                }
                std::atomic_ref<long long>(nodes).fetch_add(thread_nodes);
            });
            if (done)
                break;
            if (nodes > sort_min_nodes_per_entry * queue.length)
                queue.sort();
            length++;
        }
        if (nodes_ptr)
            *nodes_ptr = nodes;
    }
};
