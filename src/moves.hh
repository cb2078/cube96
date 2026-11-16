#pragma once

#include "main.hh"
#include <utility>

// clang-format off
enum move {
    U,  R,  F,  D,  L,  B,
    U2, R2, F2, D2, L2, B2,
    U3, R3, F3, D3, L3, B3,
    NUM_MOVES,
    EMPTY_MOVE = NUM_MOVES,
};

constexpr const char *move_str[NUM_MOVES] = {
    "U",  "R",  "F",  "D",  "L",  "B",
    "U2", "R2", "F2", "D2", "L2", "B2",
    "U'", "R'", "F'", "D'", "L'", "B'",
};
// clang-format on

using move_t = char;

static void print_moves(move_t *moves, int length)
{
    for (int i = 0; i < length; ++i)
        printf("%s%s", i ? " " : "", move_str[moves[i]]);
}

static constexpr move_t move_axis(move_t x)
{
    return x % 3;
}

static constexpr move_t move_face(move_t x)
{
    return x % 6;
}

static constexpr move_t move_opposite_face(move_t x)
{
    return move_face(x + 3);
}

static constexpr move_t move_side(move_t x)
{
    return move_face(x) / 3;
}

static constexpr move_t move_amount(move_t x)
{
    return x / 6 + 1;
}

static constexpr move_t make_move(int face, int amount)
{
    return face + U2 * (amount - 1);
}

static constexpr move_t prune_move(move_t x, move_t y)
{
    return move_axis(x) == move_axis(y) && move_face(x) >= move_face(y);
}

static constexpr unsigned move_mask(move_t prev)
{
    ASSERT(0 <= prev && prev < NUM_MOVES);
    unsigned mask = 0;
    for (int m = 0; m < NUM_MOVES; m++)
        mask |= !prune_move(prev, m) << m;
    return mask;
}

static constexpr unsigned half_turns_mask = (1u << 6) - 1 << U2;

static constexpr unsigned next_moves[NUM_MOVES + 1] = {
    move_mask(U),
    move_mask(R),
    move_mask(F),
    move_mask(D),
    move_mask(L),
    move_mask(B),
    move_mask(U2),
    move_mask(R2),
    move_mask(F2),
    move_mask(D2),
    move_mask(L2),
    move_mask(B2),
    move_mask(U3),
    move_mask(R3),
    move_mask(F3),
    move_mask(D3),
    move_mask(L3),
    move_mask(B3),
    (1 << NUM_MOVES) - 1,
};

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
        moves[i] = rand() % NUM_MOVES;
}

static void read_moves(char *s, move_t *moves, int *length)
{
    auto read_move = [&](char *m) -> int {
        for (int i = 0; i < 6; ++i)
            if (0 == strncmp(m, move_str[i], strlen(move_str[i])))
                return i;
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

static constexpr move_t inverse_move(move_t x)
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
