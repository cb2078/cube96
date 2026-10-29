#pragma once

#include "main.hh"

#define NUM_FACE_TURNS 18

#define FOREACH_MOVE(prev)                                                     \
    for (move_t m = 0; m < 18; ++m)                                            \
        if (prev != EMPTY_MOVE && prune_move(prev, m))                         \
            ;                                                                  \
        else

enum move_type {
    FACE_TURN,
    WIDE_MOVE,
    ROTATION,
    SLICE_MOVE,
};

// clang-format off
enum move {
    U,  R,  F,  D,  L,  B,
    U2, R2, F2, D2, L2, B2,
    U3, R3, F3, D3, L3, B3,

    UW,  RW,  FW,  DW,  LW,  BW,
    UW2, RW2, FW2, DW2, LW2, BW2,
    UW3, RW3, FW3, DW3, LW3, BW3,
    Y,  X,  Z,  E,  M,  S,
    Y2, X2, Z2, E2, M2, S2,
    Y3, X3, Z3, E3, M3, S3,

    NUM_MOVES,
    EMPTY_MOVE = 0xff,
};

constexpr const char *move_str[NUM_MOVES] = {
    "U",  "R",  "F",  "D",  "L",  "B",
    "U2", "R2", "F2", "D2", "L2", "B2",
    "U'", "R'", "F'", "D'", "L'", "B'",

    "UW",  "RW",  "FW",  "DW",  "LW",  "BW",
    "UW2", "RW2", "FW2", "DW2", "LW2", "BW2",
    "UW'", "RW'", "FW'", "DW'", "LW'", "BW'",

    "Y",  "X",  "Z",  "E",  "M",  "S",
    "Y2", "X2", "Z2", "E2", "M2", "S2",
    "Y'", "X'", "Z'", "E'", "M'", "S'",
};
// clang-format on

using move_t = char;

static void print_moves(move_t *moves, int length)
{
    for (int i = 0; i < length; ++i)
        printf("%s%s", i ? " " : "", move_str[moves[i]]);
}

static inline move_t move_axis(move_t x)
{
    return x % 3;
}

static inline move_t move_face(move_t x)
{
    return x % 6;
}

static inline move_t move_opposite_face(move_t x)
{
    return move_face(x + 3);
}

static inline move_t move_side(move_t x)
{
    return move_face(x) / 3;
}

static inline move_t move_amount(move_t x)
{
    return x % UW / 6 + 1;
}

static inline int move_type(move_t x)
{
    switch (x / UW) {
        case 0:
            return FACE_TURN;
        case 1:
            return WIDE_MOVE;
        case 2:
            return move_face(x) < 3 ? ROTATION : SLICE_MOVE;
        default:
            std::unreachable();
    }
}

static inline move_t make_move(int face, int amount)
{
    return face + U2 * (amount - 1);
}

static inline move_t prune_move(move_t x, move_t y)
{
    return move_axis(x) == move_axis(y) && move_face(x) >= move_face(y);
}

static int apply_cancellations(move_t *moves, int *length)
{
    int cancelled, any = 0;
    do {
        cancelled = 0;
        for (int i = *length - 2; i >= 0; --i) {
            if (!prune_move(moves[i], moves[i + 1]))
                continue;
            if (move_face(moves[i]) == move_face(moves[i + 1])) {
                int amount = (move_amount(moves[i]) + move_amount(moves[i + 1]))
                        % 4;
                if (amount) {
                    moves[i] = move_face(moves[i]) + U2 * (amount - 1);
                    memmove(&moves[i + 1], &moves[i + 2],
                            sizeof(int) * (*length - (i + 2)));
                    *length -= 1;
                } else {
                    memmove(&moves[i], &moves[i + 2],
                            sizeof(int) * (*length - (i + 2)));
                    *length -= 2;
                }
            } else
                std::swap(moves[i], moves[i + 1]);
            any = cancelled = 1;
        }
    } while (cancelled);
    return any;
}

static void make_scramble(move_t *moves, int length)
{
    for (int i = 0; i < length;
            i += i == 0 || !prune_move(moves[i - 1], moves[i]))
        moves[i] = rand() % NUM_FACE_TURNS;
}

static void read_moves(char *s, move_t *moves, int *length)
{
    auto read_move = [&](char *m) -> int {
        for (int i = 0; i < NUM_MOVES; i += UW)
            for (int j = 0; j < 6; ++j)
                if (0 == strncmp(m, move_str[i + j], strlen(move_str[i + j])))
                    return i + j;
        if (s[strlen(s) - 1] == '\n')
            s[strlen(s) - 1] = '\0';
        ERROR("invalid input '%s'\n", s);
    };
    *length = 0;
    for (int i = 0; i < (long long)strlen(s);) {
        if (s[i] == ' ' || s[i] == '\n') {
            i++;
            continue;
        }
        int m = read_move(s + i);
        i += strlen(move_str[m]);
        switch (s[i]) {
            case '1':
                i++;
                break;
            case '2':
                m += U2;
                i++;
                break;
            case '3':
            case '\'':
                m += U3;
                i++;
                break;
        }
        moves[(*length)++] = m;
    }
}

static inline move_t inverse_move(move_t x)
{
    return make_move(move_face(x), 4 - move_amount(x));
}

static void inverse_moves(move_t *moves, int length)
{
    for (int i = 0; i < length; ++i)
        moves[i] = inverse_move(moves[i]);
    for (int i = 0, j = length - 1; i < j; ++i, --j)
        std::swap(moves[i], moves[j]);
}
