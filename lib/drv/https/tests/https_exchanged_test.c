#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

static bool served_as(https_outcome outcome, uint8_t exchanged, uint8_t *pushed, uint8_t *marked) {
    fx_call call = fx_get("alpha.example", 70);
    fx_script script = {.outcome = outcome, .exchanged = exchanged, .status = 200};
    uint64_t before = fx_books[FIRST].answered;
    if (!https_fx_serve(&call, &script) || fx_books[FIRST].answered != before + 1u) return false;
    *pushed = https_fx_answer(FIRST)->outcome;
    *marked = https_fx_answer(FIRST)->exchanged;
    return https_fx_answer(FIRST)->go_seq == 70;
}

static void t_a_failed_connect_is_not_exchanged(ctest_t *test) {
    uint8_t pushed = 0;
    uint8_t marked = 1;
    CHECK(test, https_fx_start());
    CHECK(test, served_as(HTTPS_UNREACHABLE, 0, &pushed, &marked));
    CHECK_EQ_U64(test, pushed, HTTPS_UNREACHABLE);
    CHECK_EQ_U64(test, marked, 0);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->status, 0);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->body_bytes, 0);
}

static void t_a_failed_handshake_is_not_exchanged(ctest_t *test) {
    uint8_t pushed = 0;
    uint8_t marked = 1;
    CHECK(test, https_fx_start());
    CHECK(test, served_as(HTTPS_TLS, 0, &pushed, &marked));
    CHECK_EQ_U64(test, pushed, HTTPS_TLS);
    CHECK_EQ_U64(test, marked, 0);
}

static void t_a_write_failing_after_one_byte_is_exchanged(ctest_t *test) {
    uint8_t pushed = 0;
    uint8_t marked = 0;
    CHECK(test, https_fx_start());
    CHECK(test, served_as(HTTPS_UNREACHABLE, 1, &pushed, &marked));
    CHECK_EQ_U64(test, pushed, HTTPS_UNREACHABLE);
    CHECK_EQ_U64(test, marked, 1);
    CHECK(test, served_as(HTTPS_TIMEOUT, 1, &pushed, &marked));
    CHECK_EQ_U64(test, marked, 1);
    CHECK(test, served_as(HTTPS_TIMEOUT, 0, &pushed, &marked));
    CHECK_EQ_U64(test, pushed, HTTPS_TIMEOUT);
    CHECK_EQ_U64(test, marked, 0);
}

static void t_any_doubt_is_exchanged(ctest_t *test) {
    static const https_outcome answered_kinds[] = {HTTPS_ANSWERED, HTTPS_TOO_LARGE, HTTPS_BAD_ANSWER};
    uint8_t pushed = 0;
    uint8_t marked = 0;
    CHECK(test, https_fx_start());
    for (uint32_t index = 0; index < 3; index++) {
        CHECK(test, served_as(answered_kinds[index], 0, &pushed, &marked));
        CHECK_EQ_U64(test, pushed, answered_kinds[index]);
        CHECK_EQ_U64(test, marked, 1);
    }
    CHECK(test, served_as(HTTPS_UNREACHABLE, 2, &pushed, &marked));
    CHECK_EQ_U64(test, marked, 1);
    CHECK(test, served_as(HTTPS_TLS, 255, &pushed, &marked));
    CHECK_EQ_U64(test, marked, 1);
}

static void t_a_transport_outcome_it_may_not_give_is_a_bad_answer(ctest_t *test) {
    static const https_outcome foreign[] = {HTTPS_NO_SECRET, HTTPS_BUSY, HTTPS_NO_ROOM, HTTPS_AGAIN, (https_outcome)77};
    uint8_t pushed = 0;
    uint8_t marked = 0;
    CHECK(test, https_fx_start());
    for (uint32_t index = 0; index < 5; index++) {
        CHECK(test, served_as(foreign[index], 0, &pushed, &marked));
        CHECK_EQ_U64(test, pushed, HTTPS_BAD_ANSWER);
        CHECK_EQ_U64(test, marked, 1);
        CHECK_EQ_U64(test, https_fx_answer(FIRST)->status, 0);
    }
}

static void t_a_status_above_599_is_a_bad_answer(ctest_t *test) {
    fx_call call;
    fx_script script = fx_ok(600, "{}");
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 71);
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->status, 0);
    script = fx_ok(599, "{}");
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->status, 599);
}

static void t_a_body_claimed_longer_than_its_room_is_too_large(ctest_t *test) {
    fx_call call;
    fx_script script = fx_ok(200, "{\"a\":1}");
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 72);
    script.claimed_len = HTTPS_INLINE_MAX + 1u;
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_TOO_LARGE, 1));
    CHECK_EQ_U64(test, fx_wire.capacity, HTTPS_INLINE_MAX);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->body_bytes, 0);
    CHECK_EQ_U64(test, fx_books[FIRST].last.len, OUTCALL_ANSWERED_BYTES);
}

static void t_a_request_delivered_again_is_never_sent(ctest_t *test) {
    fx_call call;
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 73);
    fx_next = fx_ok(200, "{}");
    CHECK(test, fx_take(FIRST_REQUEST, &call, true));
    CHECK(test, https_fx_run());
    CHECK(test, fx_answer_is(FIRST, HTTPS_AGAIN, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->go_seq, 73);
    https_fx_turn();
    CHECK(test, https_fx_run());
    CHECK_EQ_U64(test, fx_wire.exchanges, 0);
    CHECK_EQ_U64(test, fx_books[FIRST].answered, 1);
    CHECK(test, !https_fx_port().busy(&fx_driver));
}

static void t_a_full_queue_answers_busy_at_once_with_nothing_sent(ctest_t *test) {
    drv port;
    CHECK(test, https_fx_start());
    port = https_fx_port();
    for (uint32_t index = 0; index < HTTPS_QUEUE + 1u; index++) {
        fx_call call = fx_get("alpha.example", 100 + index);
        CHECK(test, fx_take(FIRST_REQUEST, &call, false));
    }
    CHECK(test, port.busy(port.self));
    CHECK_EQ_U64(test, port.idle_ms(port.self), 0);
    CHECK(test, https_fx_run());
    CHECK(test, fx_answer_is(FIRST, HTTPS_BUSY, 0));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->go_seq, 100 + HTTPS_QUEUE);
    fx_next = fx_ok(204, "");
    for (uint32_t index = 0; index < HTTPS_QUEUE; index++) {
        https_fx_turn();
        CHECK(test, https_fx_run());
        CHECK_EQ_U64(test, https_fx_answer(FIRST)->go_seq, 100 + index);
    }
    CHECK_EQ_U64(test, fx_wire.exchanges, HTTPS_QUEUE);
    CHECK(test, !port.busy(port.self));
    CHECK_EQ_U64(test, port.idle_ms(port.self), UINT32_MAX);
}

static void t_a_held_answer_goes_first_and_holds_every_exchange(ctest_t *test) {
    CHECK(test, https_fx_start());
    fx_next = fx_ok(204, "");
    for (uint32_t index = 0; index < FX_INBOX_INPUTS + 2u; index++) {
        fx_call call = fx_get("alpha.example", 200 + index);
        CHECK(test, fx_take(FIRST_REQUEST, &call, false));
    }
    for (uint32_t index = 0; index < FX_INBOX_INPUTS + 2u; index++) https_fx_turn();
    CHECK_EQ_U64(test, fx_wire.exchanges, FX_INBOX_INPUTS + 1u);
    CHECK(test, drv_inlet_holding(&fx_driver.inlet));
    CHECK(test, https_fx_port().busy(&fx_driver));
    CHECK(test, https_fx_run());
    CHECK_EQ_U64(test, fx_books[FIRST].answered, FX_INBOX_INPUTS);
    https_fx_turn();
    CHECK(test, !drv_inlet_holding(&fx_driver.inlet));
    CHECK(test, https_fx_run());
    CHECK_EQ_U64(test, fx_wire.exchanges, FX_INBOX_INPUTS + 2u);
    CHECK_EQ_U64(test, fx_books[FIRST].answered, FX_INBOX_INPUTS + 2u);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->go_seq, 200 + FX_INBOX_INPUTS + 1u);
}

CTEST_SUITE("https_exchanged",
            {"a_failed_connect_is_not_exchanged", t_a_failed_connect_is_not_exchanged},
            {"a_failed_handshake_is_not_exchanged", t_a_failed_handshake_is_not_exchanged},
            {"a_write_failing_after_one_byte_is_exchanged", t_a_write_failing_after_one_byte_is_exchanged},
            {"any_doubt_is_exchanged", t_any_doubt_is_exchanged},
            {"a_transport_outcome_it_may_not_give_is_a_bad_answer", t_a_transport_outcome_it_may_not_give_is_a_bad_answer},
            {"a_status_above_599_is_a_bad_answer", t_a_status_above_599_is_a_bad_answer},
            {"a_body_claimed_longer_than_its_room_is_too_large", t_a_body_claimed_longer_than_its_room_is_too_large},
            {"a_request_delivered_again_is_never_sent", t_a_request_delivered_again_is_never_sent},
            {"a_full_queue_answers_busy_at_once_with_nothing_sent", t_a_full_queue_answers_busy_at_once_with_nothing_sent},
            {"a_held_answer_goes_first_and_holds_every_exchange", t_a_held_answer_goes_first_and_holds_every_exchange})
