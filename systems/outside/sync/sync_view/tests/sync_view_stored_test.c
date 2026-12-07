#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_view/tests/sync_view_bench.h"

static char text[1024];
static char words[64];

static bool status_text(char *buffer, size_t capacity) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_STATUS, SYNC_OUTCOME_STATUS, 0);
    core_str_t shown;
    bool is_error = true;
    if (view_bench_publish_status() != EVTEST_OK) return false;
    if (sync_view_bench_deliver(&answered, "", true) != EVTEST_OK || !sync_view_bench_rendered(&shown, &is_error)) return false;
    if (shown.len >= capacity || is_error) return false;
    memcpy(buffer, shown.ptr, shown.len + 1u);
    return true;
}

static void t_a_stored_outcome_is_shown_by_its_number(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    for (uint32_t outcome = OUTCALL_OUTCOME_NOT_CONFIGURED + 1u; outcome <= UINT8_MAX; outcome++) {
        view_bench_status()->adapters[OUTSIDE_STATUS_VIVA].last_failure_s = 1796500800;
        view_bench_status()->adapters[OUTSIDE_STATUS_VIVA].last_outcome = (uint8_t)outcome;
        CHECK(test, status_text(text, sizeof text));
        (void)snprintf(words, sizeof words, "2026-12-05 22:00: unknown outcome %u; waiting", (unsigned)outcome);
        CHECK(test, strstr(text, words) != NULL);
    }
}

static void t_stored_times_never_leave_the_calendar(ctest_t *test) {
    outside_status_adapter *adapter = &view_bench_status()->adapters[OUTSIDE_STATUS_ICASH];
    CHECK(test, sync_view_bench_open());
    adapter->last_ok_s = INT64_MIN;
    adapter->last_failure_s = INT64_MIN;
    adapter->last_outcome = OUTCALL_OUTCOME_REFUSED;
    CHECK(test, status_text(text, sizeof text));
    CHECK(test, strstr(text, "last successful pull 1970-01-01 02:00; last failure 1970-01-01 02:00: refused") != NULL);
    adapter->last_ok_s = INT64_MAX;
    adapter->last_failure_s = INT64_MAX - 1;
    CHECK(test, status_text(text, sizeof text));
    CHECK(test, strstr(text, "last successful pull 2199-12-31 23:59; last failure 2199-12-31 23:59: refused") != NULL);
}

static void t_the_last_minute_of_the_calendar_is_shown_as_it_is(ctest_t *test) {
    outside_status_adapter *adapter = &view_bench_status()->adapters[OUTSIDE_STATUS_D1];
    CHECK(test, sync_view_bench_open());
    adapter->last_ok_s = 7258118399LL - 7200LL;
    CHECK(test, status_text(text, sizeof text));
    CHECK(test, strstr(text, "website: last successful pull 2199-12-31 23:59;") != NULL);
    adapter->last_ok_s = 7258118399LL - 7200LL - 60LL;
    CHECK(test, status_text(text, sizeof text));
    CHECK(test, strstr(text, "website: last successful pull 2199-12-31 23:58;") != NULL);
}

static void t_a_stored_skipped_count_is_held_at_16_bits(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    view_bench_status()->adapters[OUTSIDE_STATUS_ICASH].skipped = UINT32_MAX;
    view_bench_status()->adapters[OUTSIDE_STATUS_VIVA].skipped = 65536;
    CHECK(test, status_text(text, sizeof text));
    CHECK(test, strstr(text, "failed changes 0; skipped records 65535; idle.\naccess") != NULL);
    CHECK(test, strstr(text, "viva: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                              "skipped records 65535; idle.\n") != NULL);
}

static void t_stored_counts_past_the_arrays_show_the_arrays_only(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    view_bench_money()->pos.n_changes = UINT32_MAX;
    view_bench_money()->pos.n_unapplied = UINT32_MAX;
    view_bench_venue()->reservations.n_records = UINT32_MAX;
    CHECK_EQ_I64(test, view_bench_publish_money(), EVTEST_OK);
    CHECK_EQ_I64(test, view_bench_publish_venue(), EVTEST_OK);
    CHECK(test, status_text(text, sizeof text));
    CHECK(test, strstr(text, "pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.") != NULL);
}

CTEST_SUITE("sync_view_stored",
            {"a_stored_outcome_is_shown_by_its_number", t_a_stored_outcome_is_shown_by_its_number},
            {"stored_times_never_leave_the_calendar", t_stored_times_never_leave_the_calendar},
            {"the_last_minute_of_the_calendar_is_shown_as_it_is", t_the_last_minute_of_the_calendar_is_shown_as_it_is},
            {"a_stored_skipped_count_is_held_at_16_bits", t_a_stored_skipped_count_is_held_at_16_bits},
            {"stored_counts_past_the_arrays_show_the_arrays_only", t_stored_counts_past_the_arrays_show_the_arrays_only})
