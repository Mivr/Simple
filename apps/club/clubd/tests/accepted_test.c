#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"

enum { LONG_VALUE = 4096 };

static char long_dir[LONG_VALUE + 1];

static void check_serves(ctest_t *test, char *const *options, uint32_t count, const char *line) {
    CHECK(test, kit_ready(NULL));
    CHECK_EQ_I64(test, kit_run_serve(options, count), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, kit_said(line), 1);
    CHECK_EQ_U64(test, kit_said(kit_usage), 0);
    CHECK_EQ_U64(test, kit_said("dropped"), 0);
}

static void t_options_come_in_any_order(ctest_t *test) {
    static char *options[] = {"--port", "8080", "--credentials", "/etc/hostsim/credentials", "--dir", "/srv/clubd"};
    check_serves(test, options, 6, "serving http://127.0.0.1:8080/mcp, events replayed 0, torn bytes cut 0");
}

static void t_a_port_with_leading_zeros_is_taken(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "08080", "--credentials", "/etc/hostsim/credentials"};
    check_serves(test, options, 6, "serving http://127.0.0.1:8080/mcp");
}

static void t_eight_origins_are_taken(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "8080", "--credentials", "/etc/hostsim/credentials",
                              "--origin", "https://a.example", "--origin", "https://b.example", "--origin",
                              "https://c.example", "--origin", "https://d.example", "--origin", "https://e.example",
                              "--origin", "https://f.example", "--origin", "https://g.example", "--origin",
                              "https://h.example"};
    check_serves(test, options, 22, "serving http://127.0.0.1:8080/mcp");
}

static void t_a_value_of_4096_bytes_is_taken(ctest_t *test) {
    static char *options[] = {"--dir", long_dir, "--port", "8080", "--credentials", "/etc/hostsim/credentials"};
    memset(long_dir, 'a', LONG_VALUE);
    check_serves(test, options, 6, "serving http://127.0.0.1:8080/mcp");
}

CTEST_SUITE("clubd_accepted",
            {"options_come_in_any_order", t_options_come_in_any_order},
            {"a_port_with_leading_zeros_is_taken", t_a_port_with_leading_zeros_is_taken},
            {"eight_origins_are_taken", t_eight_origins_are_taken},
            {"a_value_of_4096_bytes_is_taken", t_a_value_of_4096_bytes_is_taken})
