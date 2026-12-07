#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

static const char TOKEN[] = "alpha-token-with-some-words";

static void t_an_answer_is_pushed_inline_with_its_status_and_retry_after(ctest_t *test) {
    fx_call call;
    fx_script script = fx_ok(429, "{\"error\":\"slow down\"}");
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 41);
    script.retry_after_s = 120;
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->go_seq, 41);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->status, 429);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->retry_after_s, 120);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->body_bytes, strlen("{\"error\":\"slow down\"}"));
    CHECK(test, core_str_eq(fx_answer_tail(FIRST), https_fx_text("{\"error\":\"slow down\"}")));
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
    CHECK(test, fx_work_zero() && fx_index_zero());
}

static void t_the_wire_carries_the_request_parts_and_the_filled_secret(ctest_t *test) {
    static fx_template auth;
    fx_call call;
    fx_script script = fx_ok(200, "{}");
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 42);
    call.method = https_fx_text("POST");
    call.type = https_fx_text("application/json");
    fx_template_begin(&auth);
    cred_put_literal(&auth.writer, https_fx_text("Bearer "));
    cred_put_name(&auth.writer, CRED_SECRET, https_fx_text("ALPHA_TOKEN"));
    call.auth = fx_template_end(&auth);
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, core_str_eq(fx_wire.method, https_fx_text("POST")));
    CHECK(test, core_str_eq(fx_wire.host, https_fx_text("alpha.example")));
    CHECK(test, core_str_eq(fx_wire.path, https_fx_text("/v1/items")));
    CHECK(test, core_str_eq(fx_wire.type, https_fx_text("application/json")));
    CHECK(test, core_str_eq(fx_wire.authorization, https_fx_text("Bearer alpha-token-with-some-words")));
    CHECK_EQ_U64(test, fx_wire.body.len, 0);
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK(test, !fx_logged(https_fx_text(TOKEN)));
}

static void t_a_request_that_waited_5_s_times_out_with_no_exchange(ctest_t *test) {
    fx_call call;
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 43);
    fx_next = fx_ok(200, "{}");
    CHECK(test, fx_take(FIRST_REQUEST, &call, false));
    simclock_advance(&https_fx_clock, HTTPS_BUDGET_DEFAULT_MS / 2);
    https_fx_turn();
    CHECK(test, https_fx_run());
    CHECK_EQ_U64(test, fx_wire.exchanges, 0);
    CHECK(test, fx_answer_is(FIRST, HTTPS_TIMEOUT, 0));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->go_seq, 43);
}

static void t_a_request_that_waited_4999_ms_is_sent(ctest_t *test) {
    fx_call call;
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 44);
    fx_next = fx_ok(200, "{}");
    CHECK(test, fx_take(FIRST_REQUEST, &call, false));
    simclock_advance(&https_fx_clock, 4999);
    https_fx_turn();
    CHECK(test, https_fx_run());
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
}

static void t_a_wall_clock_set_back_does_not_change_the_start_by(ctest_t *test) {
    fx_call call;
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 45);
    fx_next = fx_ok(200, "{}");
    CHECK(test, fx_take(FIRST_REQUEST, &call, false));
    simclock_wall_set(&https_fx_clock, FX_WALL_SECONDS - 3600, 0);
    simclock_advance(&https_fx_clock, 5000);
    https_fx_turn();
    CHECK(test, https_fx_run());
    CHECK_EQ_U64(test, fx_wire.exchanges, 0);
    CHECK(test, fx_answer_is(FIRST, HTTPS_TIMEOUT, 0));
}

static void t_an_unsynced_wall_clock_times_out_with_no_exchange(ctest_t *test) {
    https_config config;
    fx_call call;
    CHECK(test, https_fx_start());
    config = https_fx_config();
    config.wall = simclock_wall_port(NULL);
    CHECK(test, https_init(&fx_driver, &config));
    call = fx_get("alpha.example", 46);
    CHECK(test, https_fx_serve(&call, &(fx_script){.outcome = HTTPS_ANSWERED, .status = 200, .exchanged = 1}));
    CHECK_EQ_U64(test, fx_wire.exchanges, 0);
    CHECK(test, fx_answer_is(FIRST, HTTPS_TIMEOUT, 0));
}

static void t_the_deadline_is_the_start_plus_the_budget_on_the_monotonic_clock(ctest_t *test) {
    static const uint32_t budgets[] = {0, 1, 2500, HTTPS_BUDGET_MAX_MS, HTTPS_BUDGET_MAX_MS + 1, UINT32_MAX};
    static const uint32_t expected[] = {HTTPS_BUDGET_DEFAULT_MS, 1, 2500, HTTPS_BUDGET_MAX_MS, HTTPS_BUDGET_MAX_MS,
                                        HTTPS_BUDGET_MAX_MS};
    CHECK(test, https_fx_start());
    for (uint32_t index = 0; index < 6; index++) {
        fx_call call = fx_get("alpha.example", 50 + index);
        call.budget_ms = budgets[index];
        simclock_advance(&https_fx_clock, 1000);
        CHECK(test, https_fx_serve(&call, &(fx_script){.outcome = HTTPS_ANSWERED, .status = 204, .exchanged = 1}));
        CHECK_EQ_U64(test, fx_wire.deadline_ms - fx_wire.started_ms, expected[index]);
        CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    }
}

static void t_each_request_makes_exactly_one_exchange(ctest_t *test) {
    CHECK(test, https_fx_start());
    for (uint32_t index = 0; index < 5; index++) {
        fx_call call = fx_get("alpha.example", 60 + index);
        CHECK(test, https_fx_serve(&call, &(fx_script){.outcome = HTTPS_UNREACHABLE}));
        CHECK_EQ_U64(test, fx_wire.exchanges, index + 1);
    }
    https_fx_turn();
    CHECK_EQ_U64(test, fx_wire.exchanges, 5);
    CHECK_EQ_U64(test, fx_books[FIRST].answered, 5);
}

CTEST_SUITE("https_turn",
            {"an_answer_is_pushed_inline_with_its_status_and_retry_after", t_an_answer_is_pushed_inline_with_its_status_and_retry_after},
            {"the_wire_carries_the_request_parts_and_the_filled_secret", t_the_wire_carries_the_request_parts_and_the_filled_secret},
            {"a_request_that_waited_5_s_times_out_with_no_exchange", t_a_request_that_waited_5_s_times_out_with_no_exchange},
            {"a_request_that_waited_4999_ms_is_sent", t_a_request_that_waited_4999_ms_is_sent},
            {"a_wall_clock_set_back_does_not_change_the_start_by", t_a_wall_clock_set_back_does_not_change_the_start_by},
            {"an_unsynced_wall_clock_times_out_with_no_exchange", t_an_unsynced_wall_clock_times_out_with_no_exchange},
            {"the_deadline_is_the_start_plus_the_budget_on_the_monotonic_clock",
             t_the_deadline_is_the_start_plus_the_budget_on_the_monotonic_clock},
            {"each_request_makes_exactly_one_exchange", t_each_request_makes_exactly_one_exchange})
