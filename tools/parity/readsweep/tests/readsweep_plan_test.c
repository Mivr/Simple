#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/parity/case/case.h"
#include "tools/parity/readsweep/readsweep.h"

enum { LINES_BYTES = 262144, FIXED_CALLS = 37, WINDOW_CALLS = 7, NIGHT_CALLS = 4, MONTH_CALLS = 16 };

static readsweep_ids ids;
static char lines[LINES_BYTES];
static core_buf_t text;
static case_file parsed;

static bool keep(void *context, const char *form, core_str_t arguments) {
    (void)context;
    core_buf_put_str(&text, core_str_from_cstr("call token:caller01 "));
    core_buf_put_str(&text, core_str_from_cstr(form));
    core_buf_put_char(&text, ' ');
    core_buf_put_str(&text, arguments);
    core_buf_put_char(&text, '\n');
    return !core_buf_overflow(&text);
}

static readsweep_range days_of(const char *first, const char *last) {
    readsweep_range range = {0, 0};
    (void)eutime_day_from_text(core_str_from_cstr(first), &range.first_day);
    (void)eutime_day_from_text(core_str_from_cstr(last), &range.last_day);
    return range;
}

static uint32_t plan(const char *dump, const char *first, const char *last) {
    readsweep_sink sink = {keep, NULL, 0, false};
    readsweep_reset(&ids);
    readsweep_collect(&ids, core_str_from_cstr(dump));
    (void)core_buf_init(&text, lines, sizeof lines);
    core_buf_put_str(&text, core_str_from_cstr("case plan\nat 1760000000\n"));
    if (!readsweep_plan(&ids, days_of(first, last), &sink)) return 0;
    return sink.calls;
}

static bool has_line(const char *line) {
    static char wanted[512];
    snprintf(wanted, sizeof wanted, "\n%s\n", line);
    return strstr(core_buf_cstr(&text), wanted) != NULL;
}

static void t_three_nights_of_one_month_make_every_fixed_and_dated_read(ctest_t *test) {
    CHECK_EQ_U64(test, plan("", "2026-01-05", "2026-01-07"), FIXED_CALLS + WINDOW_CALLS + 3 * NIGHT_CALLS + MONTH_CALLS);
    CHECK(test, has_line("call token:caller01 people.list {}"));
    CHECK(test, has_line("call token:caller01 feedback.list {\"status\":\"withdrawn\"}"));
    CHECK(test, has_line("call token:caller01 money.list {\"from_date\":\"2026-01-05\",\"to_date\":\"2026-01-07\"}"));
    CHECK(test, has_line("call token:caller01 reservations.list {\"date\":\"2026-01-06\",\"include_cancelled\":true}"));
    CHECK(test, has_line("call token:caller01 monthend.export {\"month\":\"2026-01\",\"part\":\"cash\"}"));
}

static void t_every_found_id_gets_its_reads(ctest_t *test) {
    const char *dump = "people.person id=4 active=1\ncalendar.event id=00000100000000000000000000000000 start=1\n"
                       "reservations.record id=00010200000000000000000000000000 event=1\nfeedback.request id=2 kind=1\n";
    CHECK_EQ_U64(test, plan(dump, "2026-01-31", "2026-02-01"), FIXED_CALLS + WINDOW_CALLS + 2 * NIGHT_CALLS + 2 * MONTH_CALLS + 6);
    CHECK(test, has_line("call token:caller01 feedback.get {\"id\":\"R-2\"}"));
    CHECK(test, has_line("call token:caller01 reservations.get {\"reservation_id\":\"00010200-0000-0000-0000-000000000000\"}"));
    CHECK(test, has_line("call token:caller01 money.get {\"event_id\":\"00000100-0000-0000-0000-000000000000\"}"));
    CHECK(test, has_line("call token:caller01 shifts.list {\"person\":4,\"from_date\":\"2026-01-31\",\"to_date\":\"2026-02-01\"}"));
}

static void t_the_plan_is_a_valid_case(ctest_t *test) {
    char why_room[256];
    core_buf_t why;
    (void)core_buf_init(&why, why_room, sizeof why_room);
    CHECK(test, plan("invoices.record id=1\nbank.request id=2\npos.item key=3 pos_id=0\n", "2026-03-01", "2026-04-30") > 0);
    CHECK_EQ_I64(test, case_read(&parsed, core_buf_str(&text), &why), CASE_OK);
}

static void t_a_backward_range_plans_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, plan("", "2026-01-07", "2026-01-05"), 0);
}

CTEST_SUITE("readsweep_plan",
            {"three_nights_of_one_month_make_every_fixed_and_dated_read", t_three_nights_of_one_month_make_every_fixed_and_dated_read},
            {"every_found_id_gets_its_reads", t_every_found_id_gets_its_reads},
            {"the_plan_is_a_valid_case", t_the_plan_is_a_valid_case},
            {"a_backward_range_plans_nothing", t_a_backward_range_plans_nothing})
