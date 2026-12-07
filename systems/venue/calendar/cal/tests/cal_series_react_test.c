#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/cal/tests/cal_bench.h"
#include "systems/venue/calendar/cal/tests/cal_direct.h"

static bool reset_with_event(unsigned number) {
    calendar_put_event core = bench_core(number, 1000, 2000, 1);
    return cal_bench_open() && bench_seed_brand(1) && bench_seed_event(&core);
}

static bool series_rejected(uint8_t reason, unsigned number) {
    uint8_t identity[16];
    bench_series_id(identity, number);
    return bench_only_rejected(reason, identity);
}

static void t_put_event_series_emits_the_set_and_copies_corr_and_time(ctest_t *test) {
    calendar_put_event_series link;
    cal_bench_id(link.event_id, 1);
    bench_series_id(link.series_id, 7);
    CHECK(test, reset_with_event(1));
    cal_bench_set_time(cal_bench_seconds(9001));
    CHECK_EQ_I64(test, bench_put_event_series(1, 7), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SERIES_SET));
    CHECK_EQ_I64(test, cal_bench_time(0), cal_bench_seconds(9001));
    CHECK_EQ_MEM(test, cal_bench_payload(0), sizeof link, &link, sizeof link);
    CHECK_EQ_U64(test, bench_entry(1)->series[15], 7);
}

static void t_put_event_series_unchanged_emits_nothing(ctest_t *test) {
    static const unsigned series[] = {0, 7, 7, 0, 0};
    static const uint32_t emitted[] = {0, 1, 0, 1, 0};
    CHECK(test, reset_with_event(1));
    for (size_t index = 0; index < sizeof series / sizeof series[0]; index++) {
        CHECK_EQ_I64(test, bench_put_event_series(1, series[index]), EVTEST_OK);
        CHECK_EQ_U64(test, bench_outputs(), emitted[index]);
    }
}

static void t_put_event_series_for_an_unknown_event_with_zero_emits_nothing(ctest_t *test) {
    CHECK(test, reset_with_event(1));
    CHECK_EQ_I64(test, bench_put_event_series(2, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 1);
    CHECK_EQ_I64(test, bench_put_event_series(2, 7), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SERIES_SET));
    CHECK_EQ_U64(test, bench_calendar()->n_events, 2);
    CHECK_EQ_U64(test, bench_entry(2)->core.brand, 0);
}

static void t_put_event_series_needs_no_series_record(ctest_t *test) {
    CHECK(test, reset_with_event(1));
    CHECK_EQ_U64(test, bench_calendar()->n_series, 0);
    CHECK_EQ_I64(test, bench_put_event_series(1, 99), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SERIES_SET));
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 0);
}

static void t_put_series_emits_the_set_then_nothing_when_unchanged(ctest_t *test) {
    CHECK(test, reset_with_event(1));
    CHECK_EQ_I64(test, bench_put_series(7, "Invented Monthly"), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_SERIES_SET));
    CHECK_EQ_U64(test, cal_bench_payload(0)[offsetof(calendar_put_series, name_bytes)], strlen("Invented Monthly"));
    CHECK_EQ_I64(test, bench_put_series(7, "Invented Monthly"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_put_series(7, "Invented Weekly"), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_SERIES_SET));
    CHECK_EQ_U64(test, bench_calendar()->n_series, 1);
}

static void t_put_series_with_zero_id_is_bad_series_before_bad_text(ctest_t *test) {
    static const uint8_t broken[] = {0xFF, 'o', 'b', 'o', 'd', 'y'};
    CHECK(test, reset_with_event(1));
    CHECK_EQ_I64(test, bench_put_series_bytes(0, broken, sizeof broken), EVTEST_OK);
    CHECK(test, series_rejected(CALENDAR_REJECTED_BAD_SERIES, 0));
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 1);
    CHECK_EQ_U64(test, bench_calendar()->n_series, 0);
}

static void t_put_series_with_invalid_utf8_is_bad_text(ctest_t *test) {
    static const uint8_t bad[][4] = {{'a', 0xFF, 0, 0}, {0xC0, 0xAF, 0, 0}, {0xED, 0xA0, 0x80, 0}, {0xE2, 0x82, 0, 0}};
    CHECK(test, reset_with_event(1));
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_I64(test, bench_put_series_bytes(7, bad[index], 3), EVTEST_OK);
        CHECK(test, series_rejected(CALENDAR_REJECTED_BAD_TEXT, 7));
    }
    CHECK_EQ_U64(test, bench_calendar()->n_series, 0);
}

static void t_put_series_with_bytes_after_a_nul_is_bad_text(ctest_t *test) {
    uint8_t name[VENUE_CALENDAR_TEXT] = "Invented";
    CHECK(test, reset_with_event(1));
    name[VENUE_CALENDAR_TEXT - 1] = 'x';
    CHECK_EQ_I64(test, bench_put_series_bytes(7, name, sizeof name), EVTEST_OK);
    CHECK(test, series_rejected(CALENDAR_REJECTED_BAD_TEXT, 7));
    memset(name, 'z', sizeof name);
    CHECK_EQ_I64(test, bench_put_series_bytes(7, name, sizeof name), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_SERIES_SET));
}

static void t_drop_series_removes_a_known_series_only(ctest_t *test) {
    uint8_t identity[16];
    bench_series_id(identity, 7);
    CHECK(test, reset_with_event(1));
    CHECK_EQ_I64(test, bench_drop_series(7), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_put_series(7, "Invented Monthly"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 1);
    CHECK_EQ_I64(test, bench_drop_series(8), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_drop_series(0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_drop_series(7), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_SERIES_REMOVED));
    CHECK_EQ_MEM(test, cal_bench_payload(0), 16, identity, 16);
    CHECK_EQ_U64(test, bench_calendar()->n_series, 0);
    CHECK_EQ_I64(test, bench_drop_series(7), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
}

static void t_new_commands_of_a_wrong_version_emit_nothing(ctest_t *test) {
    calendar_put_series head = {.name_bytes = 0};
    CHECK(test, reset_with_event(1));
    bench_series_id(head.series_id, 7);
    CHECK_EQ_I64(test, bench_send_fixed(CALENDAR_SERIES_SET, &head, sizeof head), EVTEST_NOT_HANDLED);
    CHECK_EQ_U64(test, bench_calendar()->n_series, 0);
}

CTEST_SUITE("cal_series_react",
    {"put_event_series_emits_the_set_and_copies_corr_and_time",
     t_put_event_series_emits_the_set_and_copies_corr_and_time},
    {"put_event_series_unchanged_emits_nothing", t_put_event_series_unchanged_emits_nothing},
    {"put_event_series_for_an_unknown_event_with_zero_emits_nothing",
     t_put_event_series_for_an_unknown_event_with_zero_emits_nothing},
    {"put_event_series_needs_no_series_record", t_put_event_series_needs_no_series_record},
    {"put_series_emits_the_set_then_nothing_when_unchanged", t_put_series_emits_the_set_then_nothing_when_unchanged},
    {"put_series_with_zero_id_is_bad_series_before_bad_text", t_put_series_with_zero_id_is_bad_series_before_bad_text},
    {"put_series_with_invalid_utf8_is_bad_text", t_put_series_with_invalid_utf8_is_bad_text},
    {"put_series_with_bytes_after_a_nul_is_bad_text", t_put_series_with_bytes_after_a_nul_is_bad_text},
    {"drop_series_removes_a_known_series_only", t_drop_series_removes_a_known_series_only},
    {"new_commands_of_a_wrong_version_emit_nothing", t_new_commands_of_a_wrong_version_emit_nothing})
