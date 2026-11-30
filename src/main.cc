#include "main.hh"

#include "args.hh"
#include "coord.hh"
#include "cube.hh"
#include "moves.hh"
#include "pool.hh"
#include "prune.hh"
#include "solver.hh"
#include "test.hh"

static const Option options[] = {
    // clang-format off
    { "bench",    'b', false, "benchmark solver" },
    { "eo",       'e', true,  "edge orientation variant" },
    { "help",     'h', false, "print this help message and exit" },
    { "jobs",     'j', true,  "use NUM threads" },
    { "no-input", 'n', false, "ignore input, just generate the prune table" },
    { "random",   'r', true,  "solve a NUM random move scramble" },
    { "test",     't', false, "run the test suite" },
    { "verbose",  'v', false, "" },
    // clang-format on
};

int main(int argc, char **argv)
{
#ifdef NDEBUG
    srand(time(0));
#endif

    move_t moves[256];
    Cube c;
    int bench = 0, length = 0, threads = 4, tests = 0, variant = 0;
    double bench_time = 0;
    int bench_cubes = 0;
    long long bench_nodes = 0;

    auto parse_int = [](const char *s) -> int {
        char *end;
        int value = strtoul(s, &end, 10);
        if (end == s || *end)
            ERROR("invalid arg value '%s'\n", s);
        return value;
    };

    auto help = [&]() -> void {
        static const char *value_str[] = { "", "=NUM" };

        auto width = [&](int k) -> int {
            return strlen(options[k].long_name)
                    + strlen(value_str[options[k].value_required]);
        };

        fprintf(stderr,
                "Usage: cube [OPTION]...\n"
                "Read scrambles from standard input and write solution to standard "
                "output.\n"
                "\n"
                "Options:\n");
        int n = 0;
        for (int k = 0; k < LENGTH(options); ++k)
            n = std::max(n, width(k));
        for (int k = 0; k < LENGTH(options); ++k)
            fprintf(stderr, "  -%c, --%s%s%.*s\t%s\n", options[k].short_name,
                    options[k].long_name, value_str[options[k].value_required],
                    n - width(k), "                    ", options[k].doc);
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

    ArgParser arg_parser(options, LENGTH(options), argc, argv);
    Arg arg;
    while (arg_parser.parse(arg))
        switch (arg.name) {
            case 'b':
                bench = 1;
                break;
            case 'e':
                variant = parse_int(arg.value);
                if (variant < 0 || 20 < variant)
                    ERROR("invalid EO variant '%d'\n", variant);
                break;
            case 'h':
                help();
                return 0;
            case 'n':
                NO_INPUT = 1;
                break;
            case 'r':
                length = parse_int(arg.value);
                if (length < 0)
                    ERROR("invalid scramble length '%d'\n", length);
                break;
            case 't':
                tests = 1;
                break;
            case 'v':
                VERBOSE = 1;
                break;
            case 'j':
                threads = parse_int(arg.value);
                if (threads < 1)
                    ERROR("invalid thread count '%d'\n", threads);
                break;
            default:
                std::unreachable();
        }

    if (length) {
        make_scramble(moves, length);
        for (int i = 0; i < length; i++)
            c = c.move(moves[i]);
    }

#ifdef NDEBUG
    LOG("build mode: RELEASE\n");
#else
    LOG("build mode: DEBUG\n");
#endif
    Pool pool(threads);
    gpool = &pool;

    // don't create a solver if running tests
    if (tests) {
        run_tests();
        return 0;
    }

    auto make_solver = [&]() -> std::unique_ptr<SolverBase> {
        switch (variant) {
            case 0:
                return std::make_unique<Solver<H48H0, 8>>();
            case 1:
                return std::make_unique<Solver<ShiftCoord<H48H11, 10>, 8>>();
            case 2:
                return std::make_unique<Solver<ShiftCoord<H48H11, 9>, 8>>();
            case 3:
                return std::make_unique<Solver<ShiftCoord<H48H11, 8>, 8>>();
            case 4:
                return std::make_unique<Solver<ShiftCoord<H48H11, 7>, 9>>();
            case 5:
                return std::make_unique<Solver<ShiftCoord<H48H11, 6>, 9>>();
            case 6:
                return std::make_unique<Solver<ShiftCoord<H48H11, 5>, 9>>();
            case 7:
                return std::make_unique<Solver<ShiftCoord<H48H11, 4>, 9>>();
            case 8:
                return std::make_unique<Solver<ShiftCoord<H48H11, 3>, 10>>();
            case 9:
                return std::make_unique<Solver<ShiftCoord<H48H11, 2>, 10>>();
            case 10:
                return std::make_unique<Solver<ShiftCoord<H48H11, 1>, 10>>();
            case 11:
                return std::make_unique<Solver<H48H11, 10>>();
            case 12:
                return std::make_unique<Solver<CoCsepSymEo, 7>>();
            case 13:
                // NOTE this should might be better with base=9
                return std::make_unique<Solver<CoCpSymEo, 8>>();
            case 14:
                return std::make_unique<Solver<CoCp, 7>>();
            default:
                std::unreachable();
        }
    };

    auto solver = make_solver();

    auto solve_timed = [&](Cube cube) -> void {
        if (bench) {
            using Clock = std::chrono::steady_clock;
            auto start = Clock::now();
            long long nodes = 0;
            solver->solve(cube, moves, length, &nodes);
            std::chrono::duration<double> elapsed = Clock::now() - start;
            bench_time += elapsed.count();
            bench_cubes++;
            bench_nodes += nodes;
        } else
            solver->solve(cube, moves, length);
    };

    if (NO_INPUT)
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
    double GBs = solver->table_bytes() / 1e9;
    if (bench && bench_cubes)
        fprintf(stderr,
                "bench: %d cubes, %fs, %d threads\n"
                "bench: %f cubes/s/thread\n"
                "bench: %f cubes/s/thread/GB\n"
                "bench: %f nodes/cube\n"
                "bench: %f nodes/cube/GB\n",
                bench_cubes, bench_time, threads,
                bench_cubes / bench_time / threads,
                bench_cubes / bench_time / threads / GBs,
                (double)bench_nodes / bench_cubes,
                (double)bench_nodes / bench_cubes / GBs);
    return 0;
}
