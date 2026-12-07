#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_labour/tests/ask_labour_bench.h"

enum { WORKED = 450, SHIFT_MINUTES = 480, MANY = 257 };

static const char k_month[] = "{\"month\":\"2026-11\"}";

static staff_schedule_row november[2];

static bool shift_of(unsigned event, const char *night, uint32_t person) {
    bench_shift_spec spec = {event, night, 22, SHIFT_MINUTES, BENCH_BAR, person};
    return ask_labour_bench_shift(&spec);
}

static bool world(void) {
    staff_contract contract = bench_employed(BENCH_BAR_A, "2026-10-01", "2026-11");
    contract.contract = 1;
    if (!bench_world("2026-10-28", 18) || !ask_labour_bench_contract(&contract)) return false;
    november[0] = labour_bench_row(1, "2026-11-06", 22, SHIFT_MINUTES);
    november[1] = labour_bench_row(2, "2026-11-13", 22, SHIFT_MINUTES);
    november[0].person = BENCH_BAR_A;
    november[1].person = BENCH_BAR_A;
    return shift_of(1, "2026-11-06", BENCH_BAR_A) && shift_of(2, "2026-11-13", BENCH_BAR_A) &&
           shift_of(3, "2026-11-07", BENCH_CAI);
}

static staff_approve approve_of(uint8_t late) {
    staff_approve request = {.hash = ask_labour_bench_hash(november, 2), .month_day = ask_labour_bench_month("2026-11"), .shifts = 2,
                             .minutes = 2 * WORKED, .row_count = 2, .late = late};
    return request;
}

static void t_an_approval_carries_the_declared_rows_and_their_hash(ctest_t *test) {
    staff_approve request;
    CHECK(test, world());
    request = approve_of(0);
    CHECK(test, bench_approve_is(k_month, &request, november));
}

static void t_an_approval_after_the_month_started_is_late(ctest_t *test) {
    staff_approve request;
    CHECK(test, world());
    request = approve_of(1);
    ask_labour_bench_set_now("2026-11-03", 9);
    CHECK(test, bench_approve_is(k_month, &request, november));
    ask_labour_bench_set_now("2026-11-01", 0);
    CHECK(test, bench_approve_is(k_month, &request, november));
}

static void t_an_approval_on_the_last_evening_before_is_on_time(ctest_t *test) {
    staff_approve request;
    CHECK(test, world());
    request = approve_of(0);
    ask_labour_bench_set_now("2026-10-31", 23);
    CHECK(test, bench_approve_is(k_month, &request, november));
}

static void t_a_month_without_declared_shifts_is_refused(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, labour_bench_refused(STAFF_TOOL_APPROVE_SCHEDULE, "{\"month\":\"2026-12\"}",
                              "Refused: 2026-12 has no planned shift of a declared person; nothing approved."));
}

static void t_the_month_is_required_and_checked(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, labour_bench_refused(STAFF_TOOL_APPROVE_SCHEDULE, "{}", "month: required."));
    CHECK(test, labour_bench_refused(STAFF_TOOL_APPROVE_SCHEDULE, "{\"month\":\"2026-13\"}",
                              "month: give a month as YYYY-MM."));
    CHECK(test, labour_bench_refused(STAFF_TOOL_APPROVE_SCHEDULE, "{\"month\":\"2026-11\",\"part\":1}",
                              "unknown argument: part."));
}

static void t_an_approval_by_nobody_is_still_asked(ctest_t *test) {
    staff_approve request;
    CHECK(test, world());
    request = approve_of(0);
    bench_set_caller(0);
    CHECK(test, bench_approve_is(k_month, &request, november));
}

static void t_blocking_findings_refuse_without_text(ctest_t *test) {
    staff_contract contract = bench_employed(BENCH_DEE, "2026-10-15", "2026-12");
    staff_answered_records refused = {.outcome = STAFF_OUTCOME_REFUSED, .month_day = ask_labour_bench_month("2026-12"),
                                      .shifts = 1, .minutes = 1};
    bench_shift_spec late = {4, "2026-12-04", 22, SHIFT_MINUTES, BENCH_BAR, BENCH_DEE};
    bench_shift_spec early = {5, "2026-12-05", 14, 240, BENCH_DOOR, BENCH_DEE};
    CHECK(test, world());
    CHECK(test, bench_person(BENCH_DEE, "Dee Sample", "dee@example.test"));
    CHECK(test, ask_labour_bench_contract(&contract));
    CHECK(test, ask_labour_bench_shift(&late) && ask_labour_bench_shift(&early));
    CHECK(test, ask_labour_bench_records(STAFF_TOOL_APPROVE_SCHEDULE, "{\"month\":\"2026-12\"}", &refused));
}

static void t_a_double_booking_keeps_the_order_of_the_fingerprint(ctest_t *test) {
    staff_contract contract = bench_contract_of(BENCH_BAR_A, STAFF_KIND_OWNER, "2026-10-01", 0);
    bench_shift_spec specs[2] = {{1, "2026-11-06", 22, SHIFT_MINUTES, BENCH_BAR, BENCH_BAR_A},
                                 {256, "2026-11-06", 22, 240, BENCH_BAR, BENCH_BAR_A}};
    staff_schedule_row rows[2] = {labour_bench_row(256, "2026-11-06", 22, 240), labour_bench_row(1, "2026-11-06", 22, SHIFT_MINUTES)};
    staff_approve request = {.month_day = ask_labour_bench_month("2026-11"), .shifts = 2, .minutes = 720, .row_count = 2};
    rows[0].person = BENCH_BAR_A;
    rows[1].person = BENCH_BAR_A;
    request.hash = ask_labour_bench_hash(rows, 2);
    CHECK(test, bench_world("2026-10-28", 18) && ask_labour_bench_contract(&contract) && bench_shifts(specs, 2));
    CHECK(test, bench_approve_is(k_month, &request, rows));
}

static bench_shift_spec many[MANY];
static char many_nights[MANY][11];

static bool many_shifts(void) {
    staff_contract contract = bench_contract_of(BENCH_BAR_A, STAFF_KIND_OWNER, "2026-10-01", 0);
    if (!bench_world("2026-10-28", 18) || !ask_labour_bench_contract(&contract)) return false;
    for (unsigned index = 0; index < MANY; index++) {
        unsigned day = index % 30u + 1u;
        memcpy(many_nights[index], "2026-11-01", 11);
        many_nights[index][8] = (char)('0' + day / 10u);
        many_nights[index][9] = (char)('0' + day % 10u);
        many[index] = (bench_shift_spec){index + 1u, many_nights[index], 14 + (int)(index / 30u), 30,
                                         (uint8_t)(1u + index % 3u), BENCH_BAR_A};
    }
    return bench_shifts(many, MANY);
}

static void t_more_rows_than_one_request_holds_is_refused(ctest_t *test) {
    CHECK(test, many_shifts());
    CHECK(test, labour_bench_refused(STAFF_TOOL_APPROVE_SCHEDULE, k_month,
                              "Refused: the schedule store is full (240 approvals, 8192 rows); nothing approved."));
}

CTEST_SUITE("ask_labour_approve",
            {"an_approval_carries_the_declared_rows_and_their_hash",
             t_an_approval_carries_the_declared_rows_and_their_hash},
            {"an_approval_after_the_month_started_is_late", t_an_approval_after_the_month_started_is_late},
            {"an_approval_on_the_last_evening_before_is_on_time", t_an_approval_on_the_last_evening_before_is_on_time},
            {"a_month_without_declared_shifts_is_refused", t_a_month_without_declared_shifts_is_refused},
            {"the_month_is_required_and_checked", t_the_month_is_required_and_checked},
            {"an_approval_by_nobody_is_still_asked", t_an_approval_by_nobody_is_still_asked},
            {"blocking_findings_refuse_without_text", t_blocking_findings_refuse_without_text},
            {"more_rows_than_one_request_holds_is_refused", t_more_rows_than_one_request_holds_is_refused},
            {"a_double_booking_keeps_the_order_of_the_fingerprint",
             t_a_double_booking_keeps_the_order_of_the_fingerprint})
