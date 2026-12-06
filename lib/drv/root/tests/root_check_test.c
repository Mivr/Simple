#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

static uint32_t checks;
static bool loaded_at_check;

static bool failing_check(void *context, char *problem, uint32_t capacity) {
    const char *text = context;
    checks++;
    loaded_at_check = !fx_store_zero();
    if (strlen(text) < capacity) memcpy(problem, text, strlen(text) + 1u);
    return false;
}

static bool passing_check(void *context, char *problem, uint32_t capacity) {
    (void)context;
    (void)problem;
    (void)capacity;
    checks++;
    return true;
}

static void begin(void) {
    root_fx_reset();
    checks = 0;
    loaded_at_check = false;
}

static void t_a_failed_start_check_exits_1_before_the_open(ctest_t *test) {
    begin();
    fx_config.check = failing_check;
    fx_config.check_context = "the tool demo.echo has no schema";
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, checks, 1);
    CHECK(test, loaded_at_check);
    CHECK_EQ_U64(test, fx_line_count(), 1);
    CHECK(test, fx_line_at(0)->error);
    CHECK_EQ_STR(test, fx_line_at(0)->text, "demo: the tool table is invalid: the tool demo.echo has no schema");
    CHECK_EQ_U64(test, fx_opens, 1);
    CHECK(test, !fx_data_has("events.raw"));
    CHECK_EQ_U64(test, fx_lock_acquires, 0);
    CHECK(test, !fx_lock_held);
    CHECK(test, fx_store_zero());
    CHECK_EQ_U64(test, fx_turns, 0);
}

static bool unterminated_check(void *context, char *problem, uint32_t capacity) {
    (void)context;
    memset(problem, 'x', capacity);
    return false;
}

static void t_an_unterminated_problem_is_cut_at_its_room(ctest_t *test) {
    begin();
    fx_config.check = unterminated_check;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, strlen(fx_line_at(0)->text), strlen("demo: the tool table is invalid: ") + ROOT_PROBLEM_BYTES - 1u);
    CHECK(test, !fx_data_has("events.raw"));
    CHECK(test, fx_store_zero());
}

static void t_a_null_check_is_none(ctest_t *test) {
    begin();
    CHECK(test, fx_config.check == NULL);
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_OK);
    CHECK(test, fx_said("serving http://127.0.0.1:8080/mcp, events replayed 0, torn bytes cut 0"));
    CHECK(test, fx_data_has("events.raw"));
    CHECK(test, fx_store_loaded_while_running);
    CHECK(test, fx_store_zero());
    CHECK(test, !fx_lock_held);
}

static void t_a_passing_check_runs_once_and_the_start_goes_on(ctest_t *test) {
    begin();
    fx_config.check = passing_check;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, checks, 1);
    CHECK(test, fx_said("serving http://127.0.0.1:8080/mcp"));
    CHECK(test, fx_store_zero());
}

CTEST_SUITE("root_check",
            {"a_failed_start_check_exits_1_before_the_open", t_a_failed_start_check_exits_1_before_the_open},
            {"an_unterminated_problem_is_cut_at_its_room", t_an_unterminated_problem_is_cut_at_its_room},
            {"a_null_check_is_none", t_a_null_check_is_none},
            {"a_passing_check_runs_once_and_the_start_goes_on", t_a_passing_check_runs_once_and_the_start_goes_on})
