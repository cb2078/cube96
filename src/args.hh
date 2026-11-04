#pragma once

#include "main.hh"

struct Option {
    const char *long_name;
    char short_name;
    bool value_required;
    const char *doc;
};

struct Arg {
    char name;
    const char *value;
};

class ArgParser {
    const Option *options;
    int count;
    int argc;
    char **argv;
    int i = 1;
    int j = 0;

    [[noreturn]] void invalid_arg() const
    {
        ERROR("invalid arg '%s'\n", argv[i]);
    }

    [[noreturn]] void missing_arg_value() const
    {
        ERROR("missing arg value '%s'\n", argv[i]);
    }

    void short_arg(Arg &arg)
    {
        for (int k = 0; k < count; ++k)
            if (options[k].short_name == argv[i][j]) {
                ++j;
                arg.name = options[k].short_name;
                if (!options[k].value_required) {
                    arg.value = nullptr;
                    return;
                }
                if (!argv[i][j])
                    missing_arg_value();
                arg.value = argv[i] + j;
                j = strlen(argv[i]);
                return;
            }
        invalid_arg();
    }

    void long_arg(Arg &arg)
    {
        for (int k = 0; k < count; ++k) {
            if (!options[k].long_name
                    || strncmp(options[k].long_name, argv[i] + j,
                            strlen(options[k].long_name)))
                continue;
            j += strlen(options[k].long_name);
            arg.name = options[k].short_name;
            if (options[k].value_required) {
                if (argv[i][j] != '=')
                    missing_arg_value();
                if (!argv[i][++j])
                    missing_arg_value();
                arg.value = argv[i] + j;
            } else {
                if (argv[i][j] == '=')
                    ERROR("unexpected argument value '%s'\n", argv[i] + j + 1);
                if (argv[i][j] != '\0')
                    invalid_arg();
                arg.value = nullptr;
            }
            j = strlen(argv[i]);
            return;
        }
        invalid_arg();
    }

public:
    ArgParser(const Option *options, int count, int argc, char **argv) :
        options(options), count(count), argc(argc), argv(argv)
    {
    }

    bool parse(Arg &arg)
    {
        for (;;) {
            if (i == argc)
                return false;
            if (j != (long long)strlen(argv[i]))
                break;
            ++i, j = 0;
        }
        if (j) {
            short_arg(arg);
            return true;
        }
        if (!strncmp(argv[i], "--", 2)) {
            j += 2;
            long_arg(arg);
            return true;
        }
        if (argv[i][0] == '-') {
            ++j;
            short_arg(arg);
            return true;
        }
        invalid_arg();
    }
};
