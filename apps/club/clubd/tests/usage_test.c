#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"

enum { LONG_VALUE = 4097 };

static char long_value[LONG_VALUE + 1];

static void check_usage(ctest_t *test, char *const *options, uint32_t count) {
    CHECK(test, kit_ready(NULL));
    CHECK_EQ_I64(test, kit_run_serve(options, count), ROOT_EXIT_USAGE);
    CHECK_EQ_U64(test, kit_said(kit_usage), 1);
    CHECK(test, kit_said_error(kit_usage));
    CHECK_EQ_U64(test, hostsim_line_count(&clubd_kit_sim), 1);
    CHECK(test, !kit_data_has("events.raw"));
}

static void check_words(ctest_t *test, char *const *words, uint32_t count) {
    CHECK(test, kit_ready(NULL));
    CHECK_EQ_I64(test, clubd_kit_run(words, count), ROOT_EXIT_USAGE);
    CHECK_EQ_U64(test, kit_said(kit_usage), 1);
    CHECK(test, !kit_data_has("events.raw"));
}

static void t_a_missing_command_is_usage(ctest_t *test) {
    static char *words[] = {"clubd"};
    check_words(test, words, 1);
}

static void t_an_unknown_command_is_usage(ctest_t *test) {
    static char *words[] = {"clubd", "run", "--dir", "/srv/clubd", "--port", "8080"};
    check_words(test, words, 6);
}

static void t_import_is_no_command_of_the_new_binary(ctest_t *test) {
    static char *words[] = {"clubd", "import", "--dir", "/srv/clubd", "file"};
    check_words(test, words, 5);
}

static void t_serve_without_a_dir_is_usage(ctest_t *test) {
    static char *options[] = {"--port", "8080"};
    check_usage(test, options, 2);
}

static void t_serve_without_a_port_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd"};
    check_usage(test, options, 2);
}

static void t_a_port_of_zero_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "0"};
    check_usage(test, options, 4);
}

static void t_a_port_above_65535_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "65536"};
    check_usage(test, options, 4);
}

static void t_a_port_with_a_non_digit_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "80x0"};
    check_usage(test, options, 4);
}

static void t_a_port_of_six_digits_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "008080"};
    check_usage(test, options, 4);
}

static void t_a_port_given_twice_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "8080", "--port", "8081"};
    check_usage(test, options, 6);
}

static void t_a_dir_given_twice_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--dir", "/srv/other", "--port", "8080"};
    check_usage(test, options, 6);
}

static void t_credentials_given_twice_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "8080", "--credentials", "/a/b", "--credentials", "/a/c"};
    check_usage(test, options, 8);
}

static void t_an_unknown_option_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "8080", "--color", "red"};
    check_usage(test, options, 6);
}

static void t_an_option_without_a_value_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "8080", "--origin"};
    check_usage(test, options, 5);
}

static void t_a_positional_word_is_usage(ctest_t *test) {
    static char *options[] = {"extra", "--dir", "/srv/clubd", "--port", "8080"};
    check_usage(test, options, 5);
}

static void t_an_empty_value_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "", "--port", "8080"};
    check_usage(test, options, 4);
}

static void t_an_overlong_value_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", long_value, "--port", "8080"};
    memset(long_value, 'a', LONG_VALUE);
    check_usage(test, options, 4);
}

static void t_a_ninth_origin_is_usage(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "8080", "--origin", "https://a.example", "--origin",
                              "https://b.example", "--origin", "https://c.example", "--origin", "https://d.example",
                              "--origin", "https://e.example", "--origin", "https://f.example", "--origin",
                              "https://g.example", "--origin", "https://h.example", "--origin", "https://i.example"};
    check_usage(test, options, 22);
}

CTEST_SUITE("clubd_usage",
            {"a_missing_command_is_usage", t_a_missing_command_is_usage},
            {"an_unknown_command_is_usage", t_an_unknown_command_is_usage},
            {"import_is_no_command_of_the_new_binary", t_import_is_no_command_of_the_new_binary},
            {"serve_without_a_dir_is_usage", t_serve_without_a_dir_is_usage},
            {"serve_without_a_port_is_usage", t_serve_without_a_port_is_usage},
            {"a_port_of_zero_is_usage", t_a_port_of_zero_is_usage},
            {"a_port_above_65535_is_usage", t_a_port_above_65535_is_usage},
            {"a_port_with_a_non_digit_is_usage", t_a_port_with_a_non_digit_is_usage},
            {"a_port_of_six_digits_is_usage", t_a_port_of_six_digits_is_usage},
            {"a_port_given_twice_is_usage", t_a_port_given_twice_is_usage},
            {"a_dir_given_twice_is_usage", t_a_dir_given_twice_is_usage},
            {"credentials_given_twice_is_usage", t_credentials_given_twice_is_usage},
            {"an_unknown_option_is_usage", t_an_unknown_option_is_usage},
            {"an_option_without_a_value_is_usage", t_an_option_without_a_value_is_usage},
            {"a_positional_word_is_usage", t_a_positional_word_is_usage},
            {"an_empty_value_is_usage", t_an_empty_value_is_usage},
            {"an_overlong_value_is_usage", t_an_overlong_value_is_usage},
            {"a_ninth_origin_is_usage", t_a_ninth_origin_is_usage})
