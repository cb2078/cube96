#pragma once

#include "coord.hh"
#include "main.hh"
#include "moves.hh"
#include "solver.hh"

// TODO have test_name as a global and don't use lambdas for tests

#define TEST_CHECK(cond)                                                       \
    if (!(cond)) {                                                             \
        DEBUGBREAK();                                                          \
        return false;                                                          \
    }

// clang-format off
static move_t scrambles[][9] = {
  {B3, L3, D3, F,  D3, B2, L3, B,  L3},
  {R3, L,  D,  F2, L3, U2, R,  F,  U},
  {R,  L3, U2, F3, D2, L2, F,  L3, B3},
  {F,  R3, B2, R3, D,  B3, L2, U3, B2},
  {F3, D3, B2, U,  B3, D2, R3, L2, D2},
  {B2, R3, L2, B,  D3, L2, F2, D,  B2},
  {U2, R2, U3, B,  D3, L,  F3, R,  D},
  {R2, U,  L,  U3, D2, B,  D3, R2, D},
  {F,  D2, F3, U3, R3, F,  R2, B2, U2},
  {D,  F2, R,  L,  U,  D,  B2, R2, F2},
  {B2, R,  L,  B3, U2, F3, L2, B,  L},
  {U3, F2, R2, F,  D2, R2, F3, U3, R2},
  {B2, D2, R,  B,  U2, R2, F3, R3, U},
  {F3, U3, B2, R3, F,  L,  D,  L2, U2},
  {U2, R,  L,  D2, L3, B2, D3, R3, B2},
  {U3, B3, L2, F3, R,  F2, L3, D,  B},
  {R3, B2, R3, D2, R2, L3, U3, D3, B3},
  {L,  U2, L,  F3, B3, R3, L2, D3, L},
  {B3, L2, D2, F2, R,  D2, F,  R,  L},
  {D3, L2, D2, B,  U2, B,  D3, F,  B},
  {F2, D,  F2, L3, B,  D,  R3, F2, L},
  {D3, R,  F3, U3, L,  U2, R2, B3, D2},
  {B3, U,  L3, B2, R2, L,  F2, U3, D3},
  {B,  D2, F2, L2, U2, R,  L,  D,  R},
  {U,  B2, D3, L3, D2, L3, F,  R3, D2},
  {F3, R2, U,  L,  D2, R,  F,  L3, B},
  {F2, L,  D3, F,  B,  D2, B3, U,  R3},
  {D2, L3, U3, R,  D3, F2, B2, U3, R2},
  {U2, L2, U3, D,  R3, F,  L2, D3, B2},
  {D3, B2, D3, R3, F,  D3, B,  D3, F3},
  {L3, B,  U3, L3, D2, L,  B2, D2, B3},
  {F3, U3, L,  U2, R3, U2, B,  U3, B3},
  {F,  L2, F2, D3, B2, L3, F,  B,  R2},
  {U2, F3, D,  L,  D2, F,  R3, F3, D2},
  {D,  F,  B3, R3, L3, B2, L,  D,  B},
  {B2, D,  L2, D,  R2, F2, L2, U2, D2},
  {D,  F2, L3, B,  L,  D2, L3, U3, D3},
  {R3, L,  U3, F3, L,  B,  D,  R,  F},
  {U,  L3, F,  R,  F,  U3, L,  B3, L2},
  {D,  F2, L,  U2, B2, R,  D2, F,  L3},
  {B3, U,  L3, D2, R3, B,  R3, B2, D},
  {L3, F3, R2, B,  L2, F2, D2, B3, U3},
  {U3, L2, D2, B3, U3, R2, D,  B3, U3},
  {F3, B3, L2, U,  D,  R2, D,  F3, U3},
  {D,  L2, B2, U2, B,  L3, B3, D2, R},
  {B2, D2, L3, D2, L2, B3, D,  R,  U2},
  {L,  B2, L,  D2, B2, L3, B3, L2, B},
  {B3, U2, B2, L,  D2, F3, B,  R2, D},
  {F2, B2, R,  B,  U3, F2, R,  B3, L3},
  {R,  L,  F2, U,  B,  U,  D2, L,  F3},
  {L3, U3, R3, F3, D3, F2, B3, R2, D3},
  {D2, F3, R2, D3, F2, U2, B,  U3, F3},
  {L3, F,  L,  D2, F3, L3, F,  U,  L},
  {L2, D,  F3, R,  U3, D3, L2, F2, U2},
  {R3, L,  F3, B2, R2, F3, B,  L2, U2},
  {D3, B,  U,  R3, F2, B,  L2, D3, R},
  {L,  F3, B2, D2, L3, F2, B,  U2, L},
  {F3, L2, F3, R,  D,  R,  D,  R,  D3},
  {F2, L,  B2, U,  B,  D2, B2, L2, F2},
  {L3, F2, B,  U3, B3, D2, F2, R2, U3},
  {B,  U3, D2, B,  U3, F2, R2, F3, D3},
  {U3, R2, D3, B2, D3, B3, R,  B,  U2},
  {R2, D,  R3, F,  D,  L2, B2, U,  B},
  {B,  U3, R2, D2, F3, R3, B3, D3, F3},
};

static move_t solutions[][9] = {
  {L,  B3, L,  B2, D,  F3, D,  L,  B},
  {U3, F3, R3, U2, L,  F2, D3, R,  L3},
  {B,  L,  F3, L2, D2, F,  U2, R3, L},
  {B2, U,  L2, B,  D3, R,  B2, R,  F3},
  {D2, R,  L2, D2, B,  U3, B2, D,  F},
  {B2, D3, F2, L2, D,  B3, R,  L2, B2},
  {D3, R3, F,  L3, D,  B3, U,  R2, U2},
  {D3, R2, D,  B3, U,  D2, L3, U3, R2},
  {U2, B2, R2, F3, R,  U,  F,  D2, F3},
  {F2, R2, B2, U3, D3, R3, L3, F2, D3},
  {L3, B3, L2, F,  U2, B,  R3, L3, B2},
  {R2, U,  F,  R2, D2, F3, R2, F2, U},
  {U3, R,  F,  R2, U2, B3, R3, D2, B2},
  {U2, L2, D3, L3, F3, R,  B2, U,  F},
  {B2, R,  D,  B2, L,  D2, R3, L3, U2},
  {B3, D3, L,  F2, R3, F,  L2, B,  U},
  {B,  U,  D,  R2, L,  D2, R,  B2, R},
  {L3, D,  R,  L2, F,  B,  L3, U2, L3},
  {R3, L3, F3, D2, R3, F2, D2, L2, B},
  {F3, B3, D,  B3, U2, B3, D2, L2, D},
  {L3, F2, R,  D3, B3, L,  F2, D3, F2},
  {D2, B,  R2, U2, L3, U,  F,  R3, D},
  {U,  D,  F2, L3, R2, B2, L,  U3, B},
  {R3, D3, R3, L3, U2, L2, F2, D2, B3},
  {D2, R,  F3, L,  D2, L,  D,  B2, U3},
  {B3, L,  F3, R3, D2, L3, U3, R2, F},
  {R,  U3, B,  D2, F3, B3, D,  L3, F2},
  {R2, U,  F2, B2, D,  R3, U,  L,  D2},
  {B2, D,  L2, F3, R,  U,  D3, L2, U2},
  {F,  D,  B3, D,  F3, R,  D,  B2, D},
  {B,  D2, B2, L3, D2, L,  U,  B3, L},
  {B,  U,  B3, U2, R,  U2, L3, U,  F},
  {R2, F3, B3, L,  B2, D,  F2, L2, F3},
  {D2, F,  R,  F3, D2, L3, D3, F,  U2},
  {B3, D3, L3, B2, R,  L,  F3, B,  D3},
  {R2, B2, L2, U2, D,  L2, D3, B,  B},
  {U,  D,  L,  D2, L3, B3, L,  F2, D3},
  {F3, R3, D3, B3, L3, F,  U,  R,  L3},
  {L2, B,  L3, U,  F3, R3, F3, L,  U3},
  {L,  F3, D2, R3, B2, U2, L3, F2, D3},
  {D3, B2, R,  B3, R,  D2, L,  U3, B},
  {U,  B,  D2, F2, L2, B3, R2, F,  L},
  {U,  B,  D3, R2, U,  B,  D2, L2, U},
  {U,  F,  D3, R2, U3, D3, L2, F,  B},
  {R3, D2, B,  L,  B3, U2, B2, L2, D3},
  {U2, R3, D3, B,  L2, D2, L,  D2, B2},
  {B3, L2, B,  L,  B2, D2, L3, B2, L3},
  {D3, R2, F,  B3, D2, L3, B2, U2, B},
  {L,  B,  R3, F2, U,  B3, R3, F2, B2},
  {F,  L3, U3, D2, B3, U3, F2, R3, L3},
  {D,  R2, F2, B,  D,  F,  R,  U,  L},
  {F,  U,  B3, U2, F2, D,  R2, F,  D2},
  {L3, U3, F3, L,  F,  D2, L3, F3, L},
  {U2, F2, L2, U,  D,  R3, F,  D3, L2},
  {U2, L2, F,  B3, R2, F,  B2, R,  L3},
  {R3, D,  L2, F2, B3, R,  U3, B3, D},
  {L3, U2, F2, B3, L,  D2, F,  B2, L3},
  {D,  R3, D3, R3, D3, R3, F,  L2, F},
  {F2, L2, B2, D2, B3, U3, B2, L3, F2},
  {U,  R2, F2, D2, B,  U,  F2, B3, L},
  {D,  F,  R2, F2, U,  B3, U,  D2, B3},
  {U2, B3, R3, B,  D,  B2, D,  R2, U},
  {B3, U3, B2, L2, D3, F3, R,  D3, R2},
  {F,  D,  B,  R,  F,  D2, R2, U,  B3},
};
// clang-format on

static void test(const char *name, const std::function<bool()> &&f)
{
    fprintf(stderr, "running test '%s'\n", name);
    if (!f()) {
        fprintf(stderr, "test '%s' failed\n", name);
        DEBUGBREAK();
        exit(1);
    }
}

template <CRawCoord Coord>
static void test_coord(const char *name)
{
    test(name, []() -> bool {
        int n = std::min(Coord::max, (long long)1e5);
        auto too_big = Coord::max == n;
        for (int i = 0; i < n; i++) {
            Cube c;
            int j = too_big ? rand() % Coord::max : i;
            Coord::set(c, j);
            TEST_CHECK(Coord::get(c) == j);
        }
        return true;
    });
}

template <CSymCompCoord T>
static void run_tests(Solver<T> &solver)
{
    test("moves", []() -> bool {
        ASSERT(LENGTH(scrambles) == LENGTH(solutions));
        for (int i = 0; i < LENGTH(scrambles); ++i) {
            Cube c = Cube().apply_moves(scrambles[i], 9);
            Cube d = Cube().apply_moves(solutions[i], 9);
            Cube e = c * d;
            TEST_CHECK(e == Cube());
        }
        return true;
    });

    test("inverse", []() -> bool {
        move_t moves[256];
        for (int length = 0; length < LENGTH(moves); ++length) {
            make_scramble(moves, length);
            Cube c = Cube().apply_moves(moves, length);
            Cube d = c * ~c;
            TEST_CHECK(d == Cube());
        }
        return true;
    });

    test("syms", []() -> bool {
        move_t moves[256];
        move_t transformed_moves[LENGTH(moves)];
        for (int length = 0; length < LENGTH(moves); ++length) {
            make_scramble(moves, length);
            Cube c = Cube().apply_moves(moves, length);
            for (int s = 0; s < NUM_SYMS; ++s) {
                for (int i = 0; i < length; ++i)
                    transformed_moves[i] = sym_moves[s % 48][moves[i]];
                if (s > 47)
                    inverse_moves(transformed_moves, length);
                TEST_CHECK(c.sym(s)
                        == Cube().apply_moves(transformed_moves, length));
            }
        }
        return true;
    });

    test_coord<Eo>("eo");
    test_coord<Co>("co");
    test_coord<Csep>("csep");
    test_coord<Esep>("esep");
    test_coord<CP>("cp");
    test_coord<EP>("ep");

    test("solver", [&solver]() -> bool {
        // TODO don't take the solver as a function parameter in `run_test` and
        // instead create an object here
        for (int i = 0; i < LENGTH(scrambles); ++i) {
            move_t moves[256];
            int length;
            Cube c = Cube().apply_moves(scrambles[i], 9);
            solver.solve(c, moves, length);
            c = c.apply_moves(moves, length);
            if (c != Cube()) {
                print_moves(scrambles[i], 9);
                putchar(' ');
                print_moves(moves, length);
                putchar('\n');
            }
            TEST_CHECK(c == Cube());
            // TEST_CHECK(length <= 9);
        }
        return true;
    });

    fprintf(stderr, "all tests passed\n");
}
