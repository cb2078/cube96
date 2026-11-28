#include <climits>
#include <vector>

#define META_CC
#include "cube.hh"
#include "main.hh"

FILE *fp;

char *to_str(int x)
{
    static char buf[256];
    snprintf(buf, 256, "%d", x);
    return buf;
}

char *to_move_str(int x)
{
    static char buf[256];
    buf[0] = "URFDLB"[x % 6];
    buf[1] = x / 6 ? '1' + x / 6 : 0;
    buf[2] = 0;
    return buf;
}

void write_separator(void)
{

    fprintf(fp,
            "\n"
            "///////////////////////////////////////////////////////////////////////////////\n");
}

void write_get_cube(Cube *cubes, int n, const char *name, char *fmt(int))
{
    fprintf(fp,
            "\n"
            "const Cube %s_cube[%d] = {\n",
            name, n);
    fprintf(fp,
            "    //   URF ULB DRB DLF URB ULF DRF DLB  RF  RB  LF  LB  UF  UB  DF  DB  UR  UL  DR  DL\n");
    for (int i = 0; i < n; i++) {
        char *s = fmt(i);
        fprintf(fp, "    Cube(");
        char *mem = reinterpret_cast<char *>(&cubes[i]);
        for (int j = 0; j < 8; j++)
            fprintf(fp, "%s %2d", j ? "," : "", mem[j + 16]);
        for (int j = 0; j < 12; j++)
            fprintf(fp, ", %2d", mem[j]);
        fprintf(fp, "), // %s\n", s);
    }
    fprintf(fp, "};\n");
}

template<typename T, int n, int k>
void write_2d_array(T (&a)[n][k], const char *type, const char *name)
{
    std::vector<int> widths(k);
    for (int j = 0; j < k; j++) {
        int mx = 0;
        char buf[255];
        for (int i = 0; i < n; i++) {
            snprintf(buf, LENGTH(buf), "%lld", (long long)a[i][j]);
            mx = std::max(mx, (int)strlen(buf));
        }
        widths[j] = mx;
    }
    fprintf(fp,
            "\n"
            "constexpr %s %s[][%d] = {\n",
            type, name, k);
    for (int i = 0; i < n; i++) {
        fprintf(fp, "    {");
        for (int j = 0; j < k; j++)
            fprintf(fp, "%s%*lld", j ? ", " : "", widths[j],
                    (long long)a[i][j]);
        fprintf(fp, "},\n");
    }
    fprintf(fp, "};\n");
}

int main(void)
{
    // clang-format off
    //         0   1   2   3   4   5   6   7   0   1   2   3   4   5   6   7   8   9  10  11
    //        URF ULB DRB DLF URB ULF DRF DLB  RF  RB  LF  LB  UF  UB  DF  DB  UR  UL  DR  DL
    Cube u(     4,  5,  2,  3,  1,  0,  6,  7,  0,  1,  2,  3,  8,  9,  6,  7,  5,  4, 10, 11);
    Cube rl2(   5,  4,  7,  6,  1,  0,  3,  2,  2,  3,  0,  1,  4,  5,  6,  7,  9,  8, 11, 10);
    Cube f2(    3,  2,  1,  0,  7,  6,  5,  4,  2,  3,  0,  1,  6,  7,  4,  5, 11, 10,  9,  8);
    Cube u4(    4,  5,  7,  6,  1,  0,  2,  3, 17, 19, 16, 18,  8,  9, 10, 11,  5,  4,  7,  6);
    Cube urf3( 16, 19, 17, 18, 37, 38, 36, 39, 24, 25, 26, 27,  0,  2,  1,  3, 20, 22, 21, 23);
    Cube urf3_i = urf3 * urf3;
    // clang-format on

    fp = fopen("const-cubes.hh", "w");
    fprintf(fp,
            "#pragma once\n"
            "\n"
            "#include \"main.hh\"\n"
            "#include \"cube.hh\"\n"
            "#include \"moves.hh\"\n");

    // move cubes

    Cube move_cubes[NUM_MOVES];
    move_cubes[0] = u;
    move_cubes[3] = f2 * u * f2;
    for (int i = 1; i < 3; ++i)
        move_cubes[i] = urf3_i * move_cubes[i - 1] * urf3;
    for (int i = 4; i < 6; ++i)
        move_cubes[i] = urf3_i * move_cubes[i - 1] * urf3;
    for (int i = 6; i < 12; ++i)
        move_cubes[i] = move_cubes[i - 6] * move_cubes[i - 6];
    for (int i = 12; i < NUM_MOVES; ++i)
        move_cubes[i] = move_cubes[i - 6] * move_cubes[i - 12];
    write_get_cube(move_cubes, LENGTH(move_cubes), "move", to_move_str);

    // sym cubes

    Cube sym_cubes[NUM_SYMS];
    sym_cubes[1] = rl2;
    for (int i = 2; i < 4; ++i)
        sym_cubes[i] = f2 * sym_cubes[i - 2];
    for (int i = 4; i < 16; ++i)
        sym_cubes[i] = u4 * sym_cubes[i - 4];
    for (int i = 16; i < NUM_SYMS; ++i)
        sym_cubes[i] = urf3 * sym_cubes[i - 16];
    write_get_cube(sym_cubes, LENGTH(sym_cubes), "sym", to_str);
    write_separator();

    // sym inverses

    int inv_sym[NUM_SYMS];
    for (int i = 0; i < NUM_SYMS; ++i)
        for (int j = i; j < NUM_SYMS; j += 2)
            if (Cube::compose(sym_cubes[i], sym_cubes[j], j % 2) == Cube { }) {
                inv_sym[i] = j;
                inv_sym[j] = i;
                break;
            }
    fprintf(fp,
            "\n"
            "constexpr char inv_sym[] = {\n");
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 3; i++) {
            fprintf(fp, "    ");
            for (int j = 0; j < 16; j++)
                fprintf(fp, "%2d, ", inv_sym[i * 16 + j] + k * NUM_SYMS);
            fprintf(fp, "\n");
        }
    fprintf(fp, "};\n");

    // sym table

    int sym_table[NUM_SYMS][NUM_SYMS];
    for (int i = 0; i < NUM_SYMS; i++)
        for (int j = 0; j < NUM_SYMS; j++) {
            Cube c = Cube::compose(sym_cubes[i], sym_cubes[j], i & 1);
            for (int k = 0; k < NUM_SYMS; k++)
                if (c == sym_cubes[k]) {
                    sym_table[i][j] = k;
                    break;
                }
        }
    write_2d_array(sym_table, "char", "sym_table");

    // sym conjugates

    int sym_conjugate[NUM_SYMS][NUM_SYMS];
    for (int i = 0; i < NUM_SYMS; i++)
        for (int j = 0; j < NUM_SYMS; j++)
            // conjugate i by j: ~j * i * j
            sym_conjugate[i][j] = sym_table[inv_sym[j]][sym_table[i][j]];
    write_2d_array(sym_conjugate, "char", "sym_conjugate");

    // symmetries of moves

    fprintf(fp,
            "\n"
            "constexpr move_t sym_moves[NUM_SYMS][NUM_MOVES] = {\n");
    for (int i = 0; i < NUM_SYMS; i++) {
        fprintf(fp, "    {");
        for (int j = 0; j < NUM_MOVES; j++) {
            if (j)
                fprintf(fp, ", ");
            Cube c = Cube::compose_3(
                    sym_cubes[inv_sym[i]], move_cubes[j], sym_cubes[i], i & 1);
            for (int k = 0; k < NUM_MOVES; k++)
                if (c == move_cubes[k]) {
                    fprintf(fp, "%2s", to_move_str(k));
                    goto next;
                }
            fprintf(fp, "xx");
        next:;
        }
        fprintf(fp, "}, // %2d\n", i);
    }
    fprintf(fp, "};\n");

    fclose(fp);
    return 0;
}
