#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

static void t_the_issuer_is_pushed_into_the_front_system(ctest_t *test) {
    root_fx_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_front.book.issuers, 1);
    CHECK_EQ_U64(test, fx_front.book.starts, 1);
    CHECK(test, fx_said_error("issuer pushed"));
}

static void t_at_most_four_exchanges_run_before_the_listen(ctest_t *test) {
    root_fx_reset();
    fx_requests = 8;
    CHECK_EQ_I64(test, fx_serve(64), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_exchanges_at_listen, ROOT_START_EXCHANGES);
    CHECK_EQ_U64(test, fx_exchanges, 8);
    CHECK_EQ_U64(test, fx_front.book.answers, 8);
    CHECK_EQ_U64(test, fx_said_count("answered"), 8);
}

static void t_a_quiet_start_listens_once_the_loop_would_wait(ctest_t *test) {
    root_fx_reset();
    fx_requests = 2;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_exchanges_at_listen, 2);
    CHECK(test, fx_said("serving http://127.0.0.1:8080/mcp, events replayed 0, torn bytes cut 0"));
}

static void t_the_serving_line_goes_to_standard_output(ctest_t *test) {
    const fx_line *line;
    root_fx_reset();
    CHECK_EQ_I64(test, fx_serve(2), ROOT_EXIT_OK);
    line = fx_line_at(fx_line_count() - 1u);
    CHECK(test, line != NULL && !line->error);
    CHECK_EQ_STR(test, line->text, "serving http://127.0.0.1:8080/mcp, events replayed 0, torn bytes cut 0");
}

static void t_a_restart_replays_the_log(ctest_t *test) {
    root_fx_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    fx_lines_reset();
    memset(&fx_front, 0, sizeof fx_front);
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_front.book.starts, 2);
    CHECK_EQ_U64(test, fx_front.book.issuers, 2);
    CHECK(test, fx_memory.report.records > 0);
    CHECK(test, !fx_said("events replayed 0,"));
}

static void t_no_accepted_endpoint_is_a_start_failure(ctest_t *test) {
    root_fx_reset();
    fx_set_endpoint("/mcp", false);
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the tool table is invalid: no endpoint"));
    CHECK(test, !fx_said("serving"));
    CHECK(test, !fx_memory.listening);
    root_fx_reset();
    fx_set_endpoint(NULL, false);
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the tool table is invalid: no endpoint"));
}

static void t_an_unreadable_endpoint_table_is_a_start_failure(ctest_t *test) {
    root_fx_reset();
    fx_initial.table.rows.endpoint_count = ENDPOINTS_ROWS_MAX + 1u;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the tool table is invalid: the endpoint table cannot be read"));
    root_fx_reset();
    fx_config.endpoints_selector = "desk.book";
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the tool table is invalid: the endpoint table cannot be read"));
    root_fx_reset();
    fx_config.endpoints_selector = "desk.none";
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the tool table is invalid: the endpoint table cannot be read"));
}

static void t_the_first_accepted_endpoint_names_the_path(ctest_t *test) {
    endpoints_endpoint *second = &fx_initial.table.rows.endpoints[1];
    root_fx_reset();
    fx_set_endpoint("/old", false);
    fx_initial.table.rows.endpoint_count = 2;
    second->path_bytes = 4;
    memcpy(second->path, "/api", 4);
    second->accepted = 1;
    CHECK_EQ_I64(test, fx_serve(2), ROOT_EXIT_OK);
    CHECK(test, fx_said("serving http://127.0.0.1:8080/api, events replayed 0"));
}

static void t_a_table_of_sixty_rows_starts_on_a_new_file(ctest_t *test) {
    root_fx_reset();
    fx_use_rows(true);
    fx_config.endpoints_selector = "endpoints.table";
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK(test, fx_said("serving http://127.0.0.1:8080/mcp, events replayed 0"));
    CHECK(test, !fx_said_error("the tool table is invalid"));
}

static void t_a_port_in_use_is_a_start_failure(ctest_t *test) {
    root_fx_reset();
    fx_port_in_use = true;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: cannot listen on 127.0.0.1: the port is in use"));
    CHECK(test, !fx_said("serving"));
    CHECK(test, !fx_lock_held);
}

static void t_the_port_given_is_the_port_bound(ctest_t *test) {
    static const char *const words[] = {"demo", "serve", "--port", "18081", "--dir", "/srv/demo",
                                        "--credentials", "/etc/demo/credentials"};
    root_fx_reset();
    fx_turns_left = 2;
    CHECK_EQ_I64(test, fx_run_words(words, 8), ROOT_EXIT_OK);
    CHECK(test, fx_said("serving http://127.0.0.1:18081/mcp"));
}

CTEST_SUITE("root_start",
            {"the_issuer_is_pushed_into_the_front_system", t_the_issuer_is_pushed_into_the_front_system},
            {"at_most_four_exchanges_run_before_the_listen", t_at_most_four_exchanges_run_before_the_listen},
            {"a_quiet_start_listens_once_the_loop_would_wait", t_a_quiet_start_listens_once_the_loop_would_wait},
            {"the_serving_line_goes_to_standard_output", t_the_serving_line_goes_to_standard_output},
            {"a_restart_replays_the_log", t_a_restart_replays_the_log},
            {"no_accepted_endpoint_is_a_start_failure", t_no_accepted_endpoint_is_a_start_failure},
            {"an_unreadable_endpoint_table_is_a_start_failure", t_an_unreadable_endpoint_table_is_a_start_failure},
            {"the_first_accepted_endpoint_names_the_path", t_the_first_accepted_endpoint_names_the_path},
            {"a_table_of_sixty_rows_starts_on_a_new_file", t_a_table_of_sixty_rows_starts_on_a_new_file},
            {"a_port_in_use_is_a_start_failure", t_a_port_in_use_is_a_start_failure},
            {"the_port_given_is_the_port_bound", t_the_port_given_is_the_port_bound})
