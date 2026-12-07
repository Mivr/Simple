#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

enum { CLOSE_TOOL = 7, CLOSE_SYSTEM = 2, CLOSE_SLOT = 1, FIRST_YEAR_MONTH = 10957 };

static books_answered answered;
static books_monthend_rejected rejected;
static books_monthend_closed closed;
static books_month_figures figures;

static books_monthend_close request_of(const char *month) {
    books_monthend_close request;
    memset(&request, 0, sizeof request);
    request.call.ticket = (call_ticket){.conn = 3, .person = WORLD_PERSON, .tool = CLOSE_TOOL,
                                        .caller = CALL_CALLER_PERSON};
    request.call.address = (call_address){.system = CLOSE_SYSTEM, .slot = CLOSE_SLOT};
    request.month_day = world_day(month);
    return request;
}

static uint32_t send_on(const books_monthend_close *request, const char *day) {
    world_time(world_utc(day, WORLD_NOON));
    return world_send(BOOKS_MONTHEND_CLOSE, request, sizeof *request);
}

static bool output_as(uint32_t index, uint16_t kind, void *bytes, uint32_t length) {
    const world_output *output = world_output_at(index);
    if (output == NULL || output->kind != kind || output->length != length) return false;
    memcpy(bytes, output->bytes, length);
    return true;
}

static bool refused_on(const char *month, const char *day, uint8_t reason) {
    books_monthend_close request = request_of(month);
    if (send_on(&request, day) != 2) return false;
    if (!output_as(0, BOOKS_MONTHEND_REJECTED, &rejected, sizeof rejected)) return false;
    if (!output_as(1, BOOKS_ANSWERED_STATUS, &answered, sizeof answered)) return false;
    if (rejected.request != BOOKS_REQUEST_MONTHEND_CLOSE || rejected.reason != reason) return false;
    if (rejected.month_day != request.month_day || answered.month_day != request.month_day) return false;
    return answered.outcome == BOOKS_OUTCOME_REFUSED && answered.reason == reason;
}

static bool fill_months(void) {
    monthend_months *months = &world_now()->monthend.months;
    int32_t month_day = FIRST_YEAR_MONTH;
    for (uint32_t row = 0; row < MONTHEND_MONTHS_CAP; row++) {
        months->months[row] = (monthend_month_row){.month_day = month_day, .state = MONTHEND_STATE_OPEN};
        month_day = eutime_month_next(month_day);
    }
    months->n_months = MONTHEND_MONTHS_CAP;
    return !monthend_month_closed(months, world_day("2026-11-01"));
}

static void t_a_ready_month_closes_with_its_figures(ctest_t *test) {
    books_monthend_close request = request_of("2026-11-01");
    CHECK(test, world_clean_month());
    CHECK(test, world_figures("2026-11-01", &figures));
    CHECK_EQ_U64(test, send_on(&request, "2026-12-08"), 2);
    CHECK(test, output_as(0, BOOKS_MONTHEND_CLOSED, &closed, sizeof closed));
    CHECK(test, output_as(1, BOOKS_ANSWERED_STATUS, &answered, sizeof answered));
    CHECK_EQ_I64(test, closed.month_day, world_day("2026-11-01"));
    CHECK_EQ_U64(test, closed.person, WORLD_PERSON);
    CHECK(test, memcmp(&closed.figures, &figures, sizeof figures) == 0);
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, answered.call.ticket.conn, 3);
    CHECK_EQ_U64(test, answered.not_ready, 0);
    CHECK_EQ_I64(test, answered.ready_day, world_day("2026-12-08"));
}

static void t_a_closed_month_is_refused_as_already_closed(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, world_close("2026-11-01", world_utc("2026-12-08", WORLD_NOON)));
    CHECK(test, refused_on("2026-11-01", "2026-12-09", BOOKS_MONTHEND_REJECT_ALREADY));
}

static void t_a_month_before_the_books_is_refused_as_a_bad_month(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, refused_on("2026-09-01", "2026-12-08", BOOKS_MONTHEND_REJECT_BAD_MONTH));
    CHECK(test, refused_on("2027-01-01", "2026-12-08", BOOKS_MONTHEND_REJECT_BAD_MONTH));
    CHECK(test, refused_on("2026-11-02", "2026-12-08", BOOKS_MONTHEND_REJECT_BAD_MONTH));
}

static void t_a_month_with_open_items_lists_them(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, monthcheck_world_cash("2026-11-20", LEDGER_SHARED_OUT, 300) > 0);
    CHECK(test, refused_on("2026-11-01", "2026-12-20", BOOKS_MONTHEND_REJECT_NOT_MARKED));
    CHECK_EQ_U64(test, answered.not_ready, 1u << (BOOKS_ITEM_CASH - 1u));
    CHECK_EQ_I64(test, answered.ready_day, world_day("2026-12-08"));
    world_reset();
    CHECK(test, world_account("2026-10-01", NULL) == 1);
    CHECK(test, refused_on("2026-11-01", "2026-12-20", BOOKS_MONTHEND_REJECT_NOT_MARKED));
    CHECK(test, (answered.not_ready & (1u << (BOOKS_ITEM_STATEMENTS - 1u))) != 0u);
    CHECK(test, (answered.not_ready & (1u << (BOOKS_ITEM_PACKAGE_SENT - 1u))) == 0u);
}

static void t_a_ready_month_before_the_eighth_is_too_early(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, refused_on("2026-11-01", "2026-12-07", BOOKS_MONTHEND_REJECT_TOO_EARLY));
    CHECK_EQ_U64(test, answered.not_ready, 0);
    CHECK_EQ_I64(test, answered.ready_day, world_day("2026-12-08"));
}

static void t_a_ready_month_past_the_month_rows_is_refused_as_full(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, fill_months());
    CHECK(test, refused_on("2026-11-01", "2026-12-08", BOOKS_MONTHEND_REJECT_FULL));
}

static void t_a_set_reserved_field_is_refused_as_a_bad_field(ctest_t *test) {
    books_monthend_close request = request_of("2026-11-01");
    CHECK(test, world_clean_month());
    request.reserved = 1;
    CHECK_EQ_U64(test, send_on(&request, "2026-12-08"), 2);
    CHECK(test, output_as(1, BOOKS_ANSWERED_STATUS, &answered, sizeof answered));
    CHECK_EQ_U64(test, answered.reason, BOOKS_MONTHEND_REJECT_BAD_FIELD);
    request = request_of("2026-11-01");
    request.call.ticket.person = 0;
    CHECK_EQ_U64(test, send_on(&request, "2026-12-08"), 2);
    CHECK(test, output_as(1, BOOKS_ANSWERED_STATUS, &answered, sizeof answered));
    CHECK_EQ_U64(test, answered.reason, BOOKS_MONTHEND_REJECT_BAD_FIELD);
}

static void t_a_broken_call_gets_no_answer(ctest_t *test) {
    books_monthend_close request;
    CHECK(test, world_clean_month());
    request = request_of("2026-11-01");
    request.call.address.system = 0;
    CHECK_EQ_U64(test, send_on(&request, "2026-12-08"), 0);
    request = request_of("2026-11-01");
    request.call.ticket.caller = CALL_CALLER_LOGGED + 1u;
    CHECK_EQ_U64(test, send_on(&request, "2026-12-08"), 0);
    request = request_of("2026-11-01");
    request.call.ticket.reserved = 1;
    CHECK_EQ_U64(test, send_on(&request, "2026-12-08"), 0);
    request = request_of("2026-11-01");
    request.call.args_bytes = CALL_ARGS_MAX + 1u;
    CHECK_EQ_U64(test, send_on(&request, "2026-12-08"), 0);
}

static void t_a_close_at_an_unknown_time_is_refused(ctest_t *test) {
    books_monthend_close request = request_of("2026-11-01");
    CHECK(test, world_clean_month());
    world_time(0);
    CHECK_EQ_U64(test, world_send(BOOKS_MONTHEND_CLOSE, &request, sizeof request), 2);
    CHECK(test, output_as(1, BOOKS_ANSWERED_STATUS, &answered, sizeof answered));
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, answered.reason, BOOKS_MONTHEND_REJECT_BAD_FIELD);
}

CTEST_SUITE("monthcheck_close",
            {"a_ready_month_closes_with_its_figures", t_a_ready_month_closes_with_its_figures},
            {"a_closed_month_is_refused_as_already_closed", t_a_closed_month_is_refused_as_already_closed},
            {"a_month_before_the_books_is_refused_as_a_bad_month",
             t_a_month_before_the_books_is_refused_as_a_bad_month},
            {"a_month_with_open_items_lists_them", t_a_month_with_open_items_lists_them},
            {"a_ready_month_before_the_eighth_is_too_early", t_a_ready_month_before_the_eighth_is_too_early},
            {"a_ready_month_past_the_month_rows_is_refused_as_full",
             t_a_ready_month_past_the_month_rows_is_refused_as_full},
            {"a_set_reserved_field_is_refused_as_a_bad_field", t_a_set_reserved_field_is_refused_as_a_bad_field},
            {"a_broken_call_gets_no_answer", t_a_broken_call_gets_no_answer},
            {"a_close_at_an_unknown_time_is_refused", t_a_close_at_an_unknown_time_is_refused})
