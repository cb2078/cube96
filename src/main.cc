#include "main.hh"

#include "coord.hh"
#include "cube.hh"
#include "data.hh"
#include "map.hh"
#include "moves.hh"
#include "pool.hh"
#include "prune.hh"
#include "solver.hh"
#include "table.hh"
#include "test.hh"

#include "cube.cc"

// #include "test.hh"
// #include "test.cc"

#include <chrono>

// TODO possible class for parsing command line arguments?

int main(int argc, char **argv)
{
    struct Arg {
        const char *long_name;
        const char short_name;
        enum {
            VALUE_NONE,
            VALUE_REQUIRED,
        } value_type;
        const char *doc;
    };

    static Arg args[] = {
        // clang-format off
        { "bench", 'b', Arg::VALUE_NONE, "benchmark solver" },
        { "eo", 'e', Arg::VALUE_REQUIRED, "edge orientation variant" },
        { "help", 'h', Arg::VALUE_NONE, "print this help message and exit" },
        { "jobs", 'j', Arg::VALUE_REQUIRED, "use NUM threads" },
        { "no-input", 'n', Arg::VALUE_NONE, "ignore input, just generate the prune table" },
        { "random", 'r', Arg::VALUE_REQUIRED, "solve a NUM random move scramble" },
        { "test", 't', Arg::VALUE_NONE, "run the test suite" },
        { "verbose", 'v', Arg::VALUE_NONE, "" },
        // clang-format on
    };

#ifdef NDEBUG
    srand(time(0));
#endif

    move_t moves[256];
    Cube c;
    int i = 1, j = 0, val = 0, variant = 3, length = 0, threads = 4, tests = 0,
        bench = 0;
    double bench_time = 0;
    int bench_cubes = 0;

    auto help = [&]() -> void {
        static const char *value_str[] = { "", "=NUM" };

        auto width = [](int i) -> int {
            return strlen(args[i].long_name)
                    + strlen(value_str[args[i].value_type]);
        };

        fprintf(stderr,
                "Usage: cube [OPTION]...\n"
                "Read scrambles from standard input and write solution to standard "
                "output.\n"
                "\n"
                "Options:\n");
        int n = 0;
        for (int i = 0; i < LENGTH(args); ++i)
            n = std::max(n, width(i));
        for (int i = 0; i < LENGTH(args); ++i)
            fprintf(stderr, "  -%c, --%s%s%.*s\t%s\n", args[i].short_name,
                    args[i].long_name, value_str[args[i].value_type],
                    n - width(i), "                    ", args[i].doc);
        fprintf(stderr,
                "\n"
                "By default, all threads are used and -e%d is set.\n"
                "\n"
                "Examples:\n"
                "  echo \"R U R' U'\" | %s -e5\n"
                "  %s -j2 -e5 < scrambles.txt\n"
                "  %s -n -e3\n",
                variant, argv[0], argv[0], argv[0]);
    };

    auto invalid_arg = [&]() -> void {
        ERROR("invalid arg '%s'\n", argv[i]);
    };

    auto missing_arg_value = [&]() -> void {
        ERROR("missing arg value '%s'\n", argv[i]);
    };

    auto set_val = [&]() -> void {
        char *end;
        if (!strlen(argv[i] + j))
            missing_arg_value();
        if (((!(val = strtoul(argv[i] + j, &end, 10))
                     && strcmp(argv[i] + j, "0"))
                    || end - argv[i] != (long long)strlen(argv[i])))
            ERROR("invalid arg value '%s'\n", argv[i] + j);
        j = strlen(argv[i]);
    };

    auto get_short_arg = [&]() -> char {
        for (int k = 0; k < LENGTH(args); ++k)
            if (args[k].short_name == argv[i][j]) {
                ++j;
                if (args[k].value_type == Arg::VALUE_REQUIRED)
                    set_val();
                return args[k].short_name;
            }
        invalid_arg();
        std::unreachable();
    };

    auto get_long_arg = [&]() -> char {
        for (int k = 0; k < LENGTH(args); ++k)
            if (!strncmp(args[k].long_name, argv[i] + j,
                        strlen(args[k].long_name))) {
                j += strlen(args[k].long_name);
                if (args[k].value_type == Arg::VALUE_REQUIRED)
                    argv[i][j] == '=' ? ++j, set_val() : missing_arg_value();
                else if (argv[k][j] == '=')
                    ERROR("unexpected argument value '%s'\n", argv[i] + j + 1);
                else if (argv[i][j] != '\0')
                    invalid_arg();
                else
                    j = strlen(argv[i]);
                return args[k].short_name;
            }
        invalid_arg();
        std::unreachable();
    };

    auto get_arg = [&](this auto self) -> char {
        if (i == argc)
            return 0;
        if (j == (long long)strlen(argv[i]))
            return ++i, j = 0, self();
        if (j)
            return get_short_arg();
        if (!j && !strncmp(argv[i], "--", 2))
            return j += 2, get_long_arg();
        if (argv[i][0] == '-')
            return ++j, get_short_arg();
        invalid_arg();
        std::unreachable();
    };

    for (char ch; (ch = get_arg());)
        switch (ch) {
            case 'b':
                bench = 1;
                break;
            case 'e':
                if (val < 0 || 11 < val)
                    ERROR("invalid EO variant '%d'\n", val);
                variant = val;
                break;
            case 'h':
                help();
                return 0;
            case 'n':
                NO_INPUT = 1;
                break;
            case 'r':
                length = val;
                make_scramble(moves, length);
                for (int i = 0; i < length; i++)
                    c = c.move(moves[i]);
                break;
            case 't':
                tests = 1;
                break;
            case 'v':
                VERBOSE = 1;
                break;
            case 'j':
                threads = val;
                break;
            default:
                std::unreachable();
        }

#ifdef NDEBUG
    LOG("build mode: RELEASE\n");
#else
    LOG("build mode: DEBUG\n");
#endif
    Pool pool(threads);
    gpool = &pool;
    Solver<H48H11> solver(variant);

    auto solve_timed = [&](Cube cube) -> void {
        if (bench) {
            using Clock = std::chrono::steady_clock;
            auto start = Clock::now();
            solver.solve(cube, moves, length);
            std::chrono::duration<double> elapsed = Clock::now() - start;
            bench_time += elapsed.count();
            bench_cubes++;
        } else
            solver.solve(cube, moves, length);
    };

    if (tests)
        run_tests(solver);
    else if (NO_INPUT)
        ;
    else if (!length) {
        char buf[256];
        while (fgets(buf, LENGTH(buf), stdin)) {
            read_moves(buf, moves, &length);
            solve_timed(c.apply_moves(moves, length));
            print_moves(moves, length), putchar('\n');
        }
    } else {
        solve_timed(c);
        print_moves(moves, length), putchar('\n');
    }
    if (bench && bench_cubes)
        fprintf(stderr,
                "bench: %d cubes, %fs, %d threads\n"
                "bench: %f cubes/s/thread\n",
                // TODO cubes/s/thread*GB
                bench_cubes, bench_time, threads,
                bench_cubes / bench_time / threads);
    return 0;
}
