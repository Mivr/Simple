#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/root/clubd/clubd.h"

enum { MAX_ARGV = 32 };

static const char *g_argv[MAX_ARGV];
static clubd_args_t g_args;
static clubd_mode_t g_returned;
static char g_long[CLUBD_ARG_MAX + 2];

static const clubd_args_t *parse(const char *line) {
    static char words[1024];
    int argc = 0;
    size_t n = strlen(line);
    memcpy(words, line, n + 1);
    for (size_t i = 0; i <= n && argc < MAX_ARGV; i++) {
        if (i == 0 || words[i - 1] == '\0') {
            g_argv[argc++] = &words[i];
        }
        if (words[i] == ' ') {
            words[i] = '\0';
        }
    }
    g_returned = clubd_parse_args(argc, g_argv, &g_args);
    return &g_args;
}

static clubd_mode_t mode_of(int argc, const char *const *argv) {
    return clubd_parse_args(argc, argv, &g_args);
}

static bool str_is(core_str_t s, const char *want) {
    return s.len == strlen(want) && memcmp(s.ptr, want, s.len) == 0;
}

static bool is_usage(const char *line) {
    return parse(line)->mode == CLUBD_USAGE && g_returned == CLUBD_USAGE;
}

static void t_serve_with_dir_and_port_parses(ctest_t *t) {
    const clubd_args_t *a = parse("clubd serve --dir /var/data --port 8080");
    CHECK_EQ_I64(t, a->mode, CLUBD_SERVE);
    CHECK_EQ_I64(t, g_returned, CLUBD_SERVE);
    CHECK_EQ_STR(t, a->dir, "/var/data");
    CHECK_EQ_U64(t, a->port, 8080);
    CHECK_EQ_U64(t, a->n_origins, 0);
    CHECK(t, a->file.ptr == NULL);
}

static void t_serve_options_come_in_any_order(ctest_t *t) {
    const clubd_args_t *a = parse("clubd serve --origin https://a.example --port 1 --dir d --origin https://b.example");
    CHECK_EQ_I64(t, a->mode, CLUBD_SERVE);
    CHECK_EQ_STR(t, a->dir, "d");
    CHECK_EQ_U64(t, a->port, 1);
    CHECK_EQ_U64(t, a->n_origins, 2);
    CHECK(t, str_is(a->origins[0], "https://a.example"));
    CHECK(t, str_is(a->origins[1], "https://b.example"));
}

static void t_eight_origins_are_accepted(ctest_t *t) {
    const clubd_args_t *a = parse("clubd serve --dir d --port 65535 --origin o1 --origin o2 --origin o3 --origin o4 "
                           "--origin o5 --origin o6 --origin o7 --origin o8");
    CHECK_EQ_I64(t, a->mode, CLUBD_SERVE);
    CHECK_EQ_U64(t, a->port, 65535);
    CHECK_EQ_U64(t, a->n_origins, 8);
    CHECK(t, str_is(a->origins[7], "o8"));
}

static void t_too_many_origins_is_usage(ctest_t *t) {
    CHECK(t, is_usage("clubd serve --dir d --port 9 --origin o1 --origin o2 --origin o3 --origin o4 "
                      "--origin o5 --origin o6 --origin o7 --origin o8 --origin o9"));
}

static void t_a_port_out_of_range_is_usage(ctest_t *t) {
    CHECK(t, is_usage("clubd serve --dir d --port 0"));
    CHECK(t, is_usage("clubd serve --dir d --port 65536"));
    CHECK(t, is_usage("clubd serve --dir d --port 123456"));
    CHECK(t, is_usage("clubd serve --dir d --port -1"));
    CHECK(t, is_usage("clubd serve --dir d --port 80x"));
    CHECK(t, is_usage("clubd serve --dir d --port +80"));
    CHECK_EQ_U64(t, parse("clubd serve --dir d --port 00080")->port, 80);
}

static void t_import_with_dir_and_file_parses(ctest_t *t) {
    const clubd_args_t *a = parse("clubd import --dir /var/data events.bin");
    CHECK_EQ_I64(t, a->mode, CLUBD_IMPORT);
    CHECK_EQ_I64(t, g_returned, CLUBD_IMPORT);
    CHECK_EQ_STR(t, a->dir, "/var/data");
    CHECK(t, str_is(a->file, "events.bin"));
    a = parse("clubd import other.bin --dir /var/other");
    CHECK_EQ_I64(t, a->mode, CLUBD_IMPORT);
    CHECK_EQ_STR(t, a->dir, "/var/other");
    CHECK(t, str_is(a->file, "other.bin"));
}

static void t_import_without_exactly_one_file_is_usage(ctest_t *t) {
    CHECK(t, is_usage("clubd import --dir d"));
    CHECK(t, is_usage("clubd import --dir d a.bin b.bin"));
}

static void t_import_with_serve_options_is_usage(ctest_t *t) {
    CHECK(t, is_usage("clubd import --dir d --port 80 a.bin"));
    CHECK(t, is_usage("clubd import --dir d --origin o a.bin"));
}

static void t_serve_without_dir_or_port_or_with_a_file_is_usage(ctest_t *t) {
    CHECK(t, is_usage("clubd serve --port 80"));
    CHECK(t, is_usage("clubd serve --dir d"));
    CHECK(t, is_usage("clubd serve --dir d --port 80 extra"));
}

static void t_repeated_or_unknown_or_valueless_options_are_usage(ctest_t *t) {
    CHECK(t, is_usage("clubd serve --dir d --dir e --port 80"));
    CHECK(t, is_usage("clubd serve --dir d --port 80 --port 81"));
    CHECK(t, is_usage("clubd serve --dir d --port 80 --verbose x"));
    CHECK(t, is_usage("clubd serve --dir d --port"));
    CHECK(t, is_usage("clubd serve --port 80 --dir"));
    CHECK(t, is_usage("clubd serve -d d --port 80"));
}

static void t_a_missing_or_unknown_command_is_usage(ctest_t *t) {
    static const char *const only[] = {"clubd"};
    CHECK(t, is_usage("clubd"));
    CHECK(t, is_usage("clubd start --dir d --port 80"));
    CHECK(t, is_usage("clubd SERVE --dir d --port 80"));
    CHECK(t, is_usage("clubd --dir d serve --port 80"));
    CHECK_EQ_I64(t, mode_of(1, only), CLUBD_USAGE);
    CHECK_EQ_I64(t, mode_of(0, NULL), CLUBD_USAGE);
    CHECK_EQ_I64(t, mode_of(3, NULL), CLUBD_USAGE);
}

static void t_empty_values_are_usage(ctest_t *t) {
    static const char *const empty_dir[] = {"clubd", "serve", "--dir", "", "--port", "80"};
    static const char *const empty_origin[] = {"clubd", "serve", "--dir", "d", "--port", "80", "--origin", ""};
    static const char *const empty_file[] = {"clubd", "import", "--dir", "d", ""};
    static const char *const null_arg[] = {"clubd", "serve", "--dir", NULL, "--port", "80"};
    CHECK_EQ_I64(t, mode_of(6, empty_dir), CLUBD_USAGE);
    CHECK_EQ_I64(t, mode_of(8, empty_origin), CLUBD_USAGE);
    CHECK_EQ_I64(t, mode_of(5, empty_file), CLUBD_USAGE);
    CHECK_EQ_I64(t, mode_of(6, null_arg), CLUBD_USAGE);
}

static void t_an_overlong_value_is_usage(ctest_t *t) {
    const char *argv[] = {"clubd", "serve", "--dir", g_long, "--port", "80"};
    memset(g_long, 'd', sizeof g_long - 1u);
    g_long[sizeof g_long - 1u] = '\0';
    CHECK_EQ_I64(t, mode_of(6, argv), CLUBD_USAGE);
    g_long[CLUBD_ARG_MAX] = '\0';
    CHECK_EQ_I64(t, mode_of(6, argv), CLUBD_SERVE);
}

static void t_serve_takes_one_credentials_path(ctest_t *t) {
    const clubd_args_t *a = parse("clubd serve --dir d --credentials /etc/club/credentials --port 9");
    CHECK_EQ_I64(t, a->mode, CLUBD_SERVE);
    CHECK(t, str_is(a->credentials, "/etc/club/credentials"));
    CHECK(t, parse("clubd serve --dir d --port 9")->credentials.ptr == NULL);
    CHECK(t, is_usage("clubd serve --dir d --port 9 --credentials a --credentials b"));
    CHECK(t, is_usage("clubd serve --dir d --port 9 --credentials"));
    CHECK(t, is_usage("clubd import --dir d --credentials a file.bin"));
}

CTEST_SUITE("clubd_args",
            {"serve_takes_one_credentials_path", t_serve_takes_one_credentials_path},
            {"serve_with_dir_and_port_parses", t_serve_with_dir_and_port_parses},
            {"serve_options_come_in_any_order", t_serve_options_come_in_any_order},
            {"eight_origins_are_accepted", t_eight_origins_are_accepted},
            {"too_many_origins_is_usage", t_too_many_origins_is_usage},
            {"a_port_out_of_range_is_usage", t_a_port_out_of_range_is_usage},
            {"import_with_dir_and_file_parses", t_import_with_dir_and_file_parses},
            {"import_without_exactly_one_file_is_usage", t_import_without_exactly_one_file_is_usage},
            {"import_with_serve_options_is_usage", t_import_with_serve_options_is_usage},
            {"serve_without_dir_or_port_or_with_a_file_is_usage",
             t_serve_without_dir_or_port_or_with_a_file_is_usage},
            {"repeated_or_unknown_or_valueless_options_are_usage",
             t_repeated_or_unknown_or_valueless_options_are_usage},
            {"a_missing_or_unknown_command_is_usage", t_a_missing_or_unknown_command_is_usage},
            {"empty_values_are_usage", t_empty_values_are_usage},
            {"an_overlong_value_is_usage", t_an_overlong_value_is_usage})
