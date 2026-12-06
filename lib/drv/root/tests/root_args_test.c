#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

enum { LONG_WORD = ROOT_WORD_MAX + 2 };

static root_args args;
static char long_word[LONG_WORD];

static bool parses(const char *const *words, int count) {
    root_words given = {.count = count, .words = (char **)(uintptr_t)words};
    return root_args_parse(&given, &args);
}

static bool args_zero(void) {
    const unsigned char *bytes = (const unsigned char *)&args;
    for (size_t index = 0; index < sizeof args; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static void t_serve_with_a_dir_and_a_port_parses(ctest_t *test) {
    static const char *const words[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "65535"};
    CHECK(test, parses(words, 6));
    CHECK_EQ_STR(test, args.dir, "/srv/demo");
    CHECK_EQ_U64(test, args.port, 65535);
    CHECK(test, args.credentials.ptr == NULL);
    CHECK_EQ_U64(test, args.origin_count, 0);
}

static void t_options_come_in_any_order(ctest_t *test) {
    static const char *const words[] = {"demo", "serve", "--origin", "https://one.example", "--port", "1",
                                        "--credentials", "/etc/demo/credentials", "--origin", "https://two.example",
                                        "--dir", "/srv/demo"};
    CHECK(test, parses(words, 12));
    CHECK_EQ_U64(test, args.port, 1);
    CHECK_EQ_U64(test, args.origin_count, 2);
    CHECK(test, core_str_eq(args.origins[1], core_str_from_cstr("https://two.example")));
    CHECK(test, core_str_eq(args.credentials, core_str_from_cstr("/etc/demo/credentials")));
}

static void t_eight_origins_fit_and_a_ninth_does_not(ctest_t *test) {
    const char *words[4 + 2 * (ROOT_ORIGINS + 1) + 2] = {"demo", "serve", "--dir", "/srv/demo"};
    int count = 4;
    for (int index = 0; index < ROOT_ORIGINS; index++) {
        words[count++] = "--origin";
        words[count++] = "https://app.example";
    }
    words[count++] = "--port";
    words[count++] = "8080";
    CHECK(test, parses(words, count));
    CHECK_EQ_U64(test, args.origin_count, ROOT_ORIGINS);
    words[count++] = "--origin";
    words[count++] = "https://app.example";
    CHECK(test, !parses(words, count));
    CHECK(test, args_zero());
}

static void refused(ctest_t *test, const char *const *words, int count) {
    memset(&args, 0x5A, sizeof args);
    CHECK(test, !parses(words, count));
    CHECK(test, args_zero());
}

static void t_a_bad_port_is_refused(ctest_t *test) {
    static const char *const ports[] = {"0", "65536", "123456", "8o80", "-1", "", "99999"};
    const char *words[] = {"demo", "serve", "--dir", "/srv/demo", "--port", NULL};
    for (uint32_t index = 0; index < sizeof ports / sizeof ports[0]; index++) {
        words[5] = ports[index];
        refused(test, words, 6);
    }
    words[5] = "00080";
    CHECK(test, parses(words, 6));
    CHECK_EQ_U64(test, args.port, 80);
}

static void t_odd_words_are_refused(ctest_t *test) {
    static const char *const missing_serve[] = {"demo", "run", "--dir", "/srv/demo", "--port", "8080"};
    static const char *const no_dir[] = {"demo", "serve", "--port", "8080"};
    static const char *const no_port[] = {"demo", "serve", "--dir", "/srv/demo"};
    static const char *const twice[] = {"demo", "serve", "--dir", "/a", "--dir", "/b", "--port", "8080"};
    static const char *const port_twice[] = {"demo", "serve", "--dir", "/a", "--port", "1", "--port", "2"};
    static const char *const credentials_twice[] = {"demo", "serve", "--dir", "/a", "--port", "1",
                                                    "--credentials", "/c", "--credentials", "/d"};
    static const char *const unknown[] = {"demo", "serve", "--dir", "/a", "--port", "1", "--color", "red"};
    static const char *const positional[] = {"demo", "serve", "extra", "--dir", "/a", "--port", "1"};
    static const char *const dangling[] = {"demo", "serve", "--dir", "/a", "--port", "1", "--origin"};
    static const char *const empty_value[] = {"demo", "serve", "--dir", "", "--port", "1"};
    refused(test, missing_serve, 6);
    refused(test, no_dir, 4);
    refused(test, no_port, 4);
    refused(test, twice, 8);
    refused(test, port_twice, 8);
    refused(test, credentials_twice, 10);
    refused(test, unknown, 8);
    refused(test, positional, 7);
    refused(test, dangling, 7);
    refused(test, empty_value, 6);
    refused(test, missing_serve, 1);
}

static void t_null_and_overlong_words_are_refused(ctest_t *test) {
    const char *words[] = {"demo", "serve", "--dir", NULL, "--port", "8080"};
    refused(test, words, 6);
    words[1] = NULL;
    refused(test, words, 6);
    CHECK(test, !root_args_parse(NULL, &args));
    memset(long_word, 'd', sizeof long_word - 1u);
    words[1] = "serve";
    words[3] = long_word;
    refused(test, words, 6);
    long_word[ROOT_WORD_MAX] = '\0';
    CHECK(test, parses(words, 6));
}

static void t_bad_words_print_the_usage_and_exit_2(ctest_t *test) {
    static const char *const words[] = {"demo", "serve", "--port", "8080"};
    root_fx_reset();
    CHECK_EQ_I64(test, fx_run_words(words, 4), ROOT_EXIT_USAGE);
    CHECK_EQ_U64(test, fx_line_count(), 1);
    CHECK(test, fx_line_at(0)->error);
    CHECK_EQ_STR(test, fx_line_at(0)->text,
                 "usage: demo serve --dir D --port P [--origin O]... [--credentials PATH]");
    CHECK_EQ_U64(test, fx_opens, 0);
    CHECK(test, fx_store_zero());
}

CTEST_SUITE("root_args",
            {"serve_with_a_dir_and_a_port_parses", t_serve_with_a_dir_and_a_port_parses},
            {"options_come_in_any_order", t_options_come_in_any_order},
            {"eight_origins_fit_and_a_ninth_does_not", t_eight_origins_fit_and_a_ninth_does_not},
            {"a_bad_port_is_refused", t_a_bad_port_is_refused},
            {"odd_words_are_refused", t_odd_words_are_refused},
            {"null_and_overlong_words_are_refused", t_null_and_overlong_words_are_refused},
            {"bad_words_print_the_usage_and_exit_2", t_bad_words_print_the_usage_and_exit_2})
