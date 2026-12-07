#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"
#include "systems/venue/staff/shifts/tests/shifts_direct.h"

static direct_sink sink;

static bool answered(uint32_t index, unsigned series, uint8_t outcome, uint8_t reason) {
    bench_answer answer = {.tool = STAFF_TOOL_SET_DEFAULT_SHIFTS, .outcome = outcome, .reason = reason,
                           .series = series};
    return bench_is_answered(index, &answer);
}

static uint8_t put(unsigned series, const shifts_line *lines, unsigned count) {
    if (bench_put_defaults(series, lines, count, true) != EVTEST_OK) return 0xFF;
    if (shifts_bench_count() == 1 && shifts_bench_kind(0) == STAFF_ANSWERED_SHIFTS) return 0;
    if (shifts_bench_count() == 2 && shifts_bench_kind(0) == STAFF_SHIFTS_DEFAULTS_SET) return 0;
    if (shifts_bench_count() != 2 || shifts_bench_kind(0) != STAFF_SHIFTS_REJECTED) return 0xFE;
    for (uint8_t reason = 1; reason <= STAFF_SHIFT_REASON_LAST; reason++) {
        if (bench_is_rejected(0, STAFF_SHIFT_COMMAND_PUT_DEFAULTS, reason)) return reason;
    }
    return 0xFD;
}

static bool prepared(void) {
    return shifts_bench_open() && bench_positions() && bench_series(3) && bench_commit_calendar();
}

static void t_defaults_set_in_one_request(ctest_t *test) {
    shifts_line lines[2] = {{BENCH_BARMAN, 2, -60, 60}, {BENCH_HOST, 1, -30, 0}};
    uint8_t series[STAFF_ID_BYTES];
    CHECK(test, prepared());
    CHECK_EQ_U64(test, put(3, lines, 2), 0);
    CHECK_EQ_U64(test, shifts_bench_count(), 2);
    CHECK(test, bench_is_defaults_set(0, 3, lines, 2));
    CHECK(test, answered(1, 3, STAFF_OUTCOME_CHANGED, 0));
    shifts_bench_series_id(series, 3);
    CHECK_EQ_U64(test, shifts_defaults_of(bench_roster(), series)->n_heads, 3);
    CHECK_EQ_I64(test, shifts_defaults_of(bench_roster(), series)->since_utc, BENCH_NOW);
}

static void t_a_set_of_twelve_lines_is_one_request(ctest_t *test) {
    shifts_line lines[SHIFTS_LINES_CAP];
    CHECK(test, prepared());
    for (unsigned index = 0; index < SHIFTS_LINES_CAP; index++) {
        lines[index] = (shifts_line){index % 2 == 0 ? BENCH_BARMAN : BENCH_HOST, 1, (int16_t)(-10 * (int)index), 0};
    }
    CHECK_EQ_U64(test, put(3, lines, SHIFTS_LINES_CAP), 0);
    CHECK(test, bench_is_defaults_set(0, 3, lines, SHIFTS_LINES_CAP));
    CHECK_EQ_U64(test, bench_roster()->series[0].n_lines, SHIFTS_LINES_CAP);
    CHECK_EQ_I64(test, bench_roster()->series[0].line[11].start_offset, -110);
}

static void t_put_defaults_sets_and_then_changes_nothing(ctest_t *test) {
    shifts_line lines[1] = {{BENCH_BARMAN, 2, -60, 60}};
    uint8_t series[STAFF_ID_BYTES];
    CHECK(test, prepared());
    shifts_bench_series_id(series, 3);
    CHECK_EQ_U64(test, put(3, lines, 1), 0);
    CHECK_EQ_U64(test, shifts_defaults_of(bench_roster(), series)->n_heads, 2);
    CHECK_EQ_U64(test, put(3, lines, 1), 0);
    CHECK_EQ_U64(test, shifts_bench_count(), 1);
    CHECK(test, answered(0, 3, STAFF_OUTCOME_UNCHANGED, 0));
    CHECK_EQ_U64(test, put(3, NULL, 0), 0);
    CHECK_EQ_U64(test, shifts_bench_count(), 2);
    CHECK(test, bench_is_defaults_set(0, 3, NULL, 0));
    CHECK(test, shifts_defaults_of(bench_roster(), series) == NULL);
    CHECK_EQ_U64(test, put(3, NULL, 0), 0);
    CHECK_EQ_U64(test, shifts_bench_count(), 1);
    CHECK(test, answered(0, 3, STAFF_OUTCOME_UNCHANGED, 0));
}

static void t_a_changed_set_keeps_the_first_since(ctest_t *test) {
    shifts_line lines[1] = {{BENCH_BARMAN, 2, -60, 60}};
    shifts_line other[1] = {{BENCH_DOOR, 1, 0, 0}};
    uint8_t series[STAFF_ID_BYTES];
    CHECK(test, prepared());
    shifts_bench_series_id(series, 3);
    CHECK_EQ_U64(test, put(3, lines, 1), 0);
    CHECK_EQ_I64(test, bench_tick_us(shifts_bench_seconds(BENCH_NOW + 99)), EVTEST_OK);
    CHECK_EQ_U64(test, put(3, other, 1), 0);
    CHECK_EQ_I64(test, shifts_defaults_of(bench_roster(), series)->since_utc, BENCH_NOW);
    CHECK_EQ_U64(test, shifts_defaults_of(bench_roster(), series)->line[0].position, BENCH_DOOR);
}

static void t_put_defaults_rejects_lines_in_check_order(ctest_t *test) {
    shifts_line lines[3] = {{BENCH_BARMAN, 13, 0, 1441}, {9, 0, 0, 0}, {BENCH_HOST, 1, 0, 0}};
    CHECK(test, prepared());
    CHECK_EQ_U64(test, put(3, lines, 3), STAFF_SHIFT_REASON_NO_POSITION);
    CHECK(test, bench_is_answered(1, &(bench_answer){.tool = STAFF_TOOL_SET_DEFAULT_SHIFTS,
                                                      .outcome = STAFF_OUTCOME_REFUSED,
                                                      .reason = STAFF_SHIFT_REASON_NO_POSITION, .position = 9,
                                                      .series = 3}));
    lines[1].position = BENCH_HOST;
    CHECK_EQ_U64(test, put(3, lines, 3), STAFF_SHIFT_REASON_BAD_DEFAULTS);
    lines[0].count = 1;
    CHECK_EQ_U64(test, put(3, lines, 3), STAFF_SHIFT_REASON_BAD_DEFAULTS);
    lines[1].count = 1;
    CHECK_EQ_U64(test, put(3, lines, 3), STAFF_SHIFT_REASON_BAD_TIME);
    lines[0].end_offset = 1440;
    lines[2].start_offset = -1441;
    CHECK_EQ_U64(test, put(3, lines, 3), STAFF_SHIFT_REASON_BAD_TIME);
    lines[2].start_offset = -1440;
    CHECK_EQ_U64(test, put(3, lines, 3), 0);
}

static void t_a_rejection_of_a_line_names_the_series_and_the_position(ctest_t *test) {
    shifts_line lines[1] = {{9, 1, 0, 0}};
    staff_shift_refusal refusal;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t series[STAFF_ID_BYTES];
    CHECK(test, prepared());
    CHECK_EQ_U64(test, put(3, lines, 1), STAFF_SHIFT_REASON_NO_POSITION);
    CHECK(test, evtest_output(&shifts_bench_kit()->bench, 0, &head, &payload));
    memcpy(&refusal, payload, sizeof refusal);
    shifts_bench_series_id(series, 3);
    CHECK_EQ_MEM(test, refusal.subject, STAFF_ID_BYTES, series, STAFF_ID_BYTES);
    CHECK_EQ_U64(test, refusal.position, 9);
    CHECK_EQ_U64(test, refusal.command, STAFF_SHIFT_COMMAND_PUT_DEFAULTS);
}

static void t_put_defaults_rejects_in_check_order(ctest_t *test) {
    shifts_line lines[2] = {{BENCH_BARMAN, 7, 0, 0}, {BENCH_HOST, 6, 0, 0}};
    CHECK(test, prepared());
    CHECK_EQ_U64(test, put(3, lines, 2), STAFF_SHIFT_REASON_BAD_DEFAULTS);
    lines[1].count = 5;
    CHECK_EQ_U64(test, put(4, lines, 2), STAFF_SHIFT_REASON_NO_SERIES);
    CHECK(test, bench_series(4));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_U64(test, put(4, lines, 2), 0);
    CHECK_EQ_U64(test, bench_roster()->series[0].n_heads, 12);
}

static void t_clearing_a_series_the_calendar_does_not_know_is_unchanged(ctest_t *test) {
    CHECK(test, prepared());
    CHECK_EQ_U64(test, put(8, NULL, 0), 0);
    CHECK_EQ_U64(test, shifts_bench_count(), 1);
    CHECK(test, answered(0, 8, STAFF_OUTCOME_UNCHANGED, 0));
}

static void t_a_request_whose_tail_is_not_its_lines_is_refused_malformed(ctest_t *test) {
    shifts_line lines[2] = {{BENCH_BARMAN, 1, 0, 0}, {BENCH_HOST, 1, 0, 0}};
    staff_put_defaults request = {.call = shifts_bench_call(STAFF_TOOL_SET_DEFAULT_SHIFTS), .line_count = 2};
    direct_call call = {.kind = STAFF_SHIFTS_PUT_DEFAULTS, .payload = &request, .payload_bytes = sizeof request,
                        .tail = (const unsigned char *)lines, .tail_bytes = sizeof lines[0],
                        .roster = bench_roster(), .calendar = shifts_bench_calendar()};
    CHECK(test, prepared());
    shifts_bench_series_id(request.series, 3);
    shifts_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.commits, 2);
    CHECK_EQ_U64(test, sink.kinds[0], STAFF_SHIFTS_REJECTED);
    CHECK_EQ_U64(test, sink.bytes[0][offsetof(staff_shift_refusal, reason)], STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, sink.kinds[1], STAFF_ANSWERED_SHIFTS);
    request.line_count = SHIFTS_LINES_CAP + 1;
    call.tail_bytes = (SHIFTS_LINES_CAP + 1) * sizeof lines[0];
    shifts_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.bytes[0][offsetof(staff_shift_refusal, reason)], STAFF_SHIFT_REASON_MALFORMED);
}

static void t_a_defaults_request_with_a_call_out_of_range_is_dropped(ctest_t *test) {
    shifts_line lines[1] = {{BENCH_BARMAN, 1, 0, 0}};
    staff_put_defaults request = {.call = shifts_bench_call(STAFF_TOOL_SET_DEFAULT_SHIFTS), .line_count = 1};
    CHECK(test, prepared());
    shifts_bench_series_id(request.series, 3);
    request.call.ticket.caller = 0;
    CHECK_EQ_I64(test, shifts_bench_send(STAFF_SHIFTS_PUT_DEFAULTS, &(bench_payload){&request, sizeof request, lines, sizeof lines}), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
}

CTEST_SUITE("shifts_defaults",
    {"defaults_set_in_one_request", t_defaults_set_in_one_request},
    {"a_set_of_twelve_lines_is_one_request", t_a_set_of_twelve_lines_is_one_request},
    {"put_defaults_sets_and_then_changes_nothing", t_put_defaults_sets_and_then_changes_nothing},
    {"a_changed_set_keeps_the_first_since", t_a_changed_set_keeps_the_first_since},
    {"put_defaults_rejects_lines_in_check_order", t_put_defaults_rejects_lines_in_check_order},
    {"a_rejection_of_a_line_names_the_series_and_the_position",
     t_a_rejection_of_a_line_names_the_series_and_the_position},
    {"put_defaults_rejects_in_check_order", t_put_defaults_rejects_in_check_order},
    {"clearing_a_series_the_calendar_does_not_know_is_unchanged",
     t_clearing_a_series_the_calendar_does_not_know_is_unchanged},
    {"a_request_whose_tail_is_not_its_lines_is_refused_malformed",
     t_a_request_whose_tail_is_not_its_lines_is_refused_malformed},
    {"a_defaults_request_with_a_call_out_of_range_is_dropped", t_a_defaults_request_with_a_call_out_of_range_is_dropped})
