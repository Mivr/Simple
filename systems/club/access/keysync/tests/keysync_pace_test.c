#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keysync/keysync.h"
#include "systems/club/access/keysync/tests/ksfx.h"

enum { CANARY = 0x6B };

static keysync_slice_t fresh_keys(int64_t ok_utc) {
    keysync_slice_t s;
    memset(&s, 0, sizeof s);
    s.started_utc = ok_utc;
    s.last_ok_utc = ok_utc;
    return s;
}

static keysync_slice_t failing(uint8_t failures, int64_t started_utc, uint16_t retry_after_s) {
    keysync_slice_t s = fresh_keys(started_utc - 5000);
    s.failures = failures;
    s.started_utc = started_utc;
    s.last_failure_utc = started_utc;
    s.retry_after_s = retry_after_s;
    return s;
}

static void t_backoff_doubles_from_60_to_900(ctest_t *t) {
    CHECK_EQ_I64(t, keysync_backoff_s(0), 0);
    CHECK_EQ_I64(t, keysync_backoff_s(1), 60);
    CHECK_EQ_I64(t, keysync_backoff_s(2), 120);
    CHECK_EQ_I64(t, keysync_backoff_s(3), 240);
    CHECK_EQ_I64(t, keysync_backoff_s(4), 480);
    CHECK_EQ_I64(t, keysync_backoff_s(5), 900);
    CHECK_EQ_I64(t, keysync_backoff_s(6), 900);
    CHECK_EQ_I64(t, keysync_backoff_s(64), 900);
    CHECK_EQ_I64(t, keysync_backoff_s(255), 900);
}

static void t_wait_honours_retry_after_up_to_an_hour(ctest_t *t) {
    keysync_slice_t ok = fresh_keys(KSFX_T0);
    keysync_slice_t short_retry = failing(1, KSFX_T0, 30);
    keysync_slice_t limited = failing(1, KSFX_T0, 1800);
    keysync_slice_t long_retry = failing(1, KSFX_T0, 7200);
    keysync_slice_t many = failing(9, KSFX_T0, 0);
    ok.retry_after_s = 1800;
    CHECK_EQ_I64(t, keysync_wait_s(&ok), 0);
    CHECK_EQ_I64(t, keysync_wait_s(&short_retry), 60);
    CHECK_EQ_I64(t, keysync_wait_s(&limited), 1800);
    CHECK_EQ_I64(t, keysync_wait_s(&long_retry), 3600);
    CHECK_EQ_I64(t, keysync_wait_s(&many), 900);
    CHECK_EQ_I64(t, keysync_wait_s(NULL), 0);
}

static void t_never_fetched_is_due_once_the_clock_is_set(ctest_t *t) {
    keysync_slice_t zero;
    memset(&zero, 0, sizeof zero);
    CHECK(t, keysync_due(&zero, 1));
    CHECK(t, keysync_due(&zero, KSFX_T0));
    CHECK(t, !keysync_due(&zero, 0));
    CHECK(t, !keysync_due(&zero, -1));
    CHECK(t, !keysync_due(NULL, KSFX_T0));
}

static void t_keys_are_due_again_after_an_hour(ctest_t *t) {
    keysync_slice_t s = fresh_keys(KSFX_T0);
    CHECK(t, !keysync_due(&s, KSFX_T0));
    CHECK(t, !keysync_due(&s, KSFX_T0 + 3599));
    CHECK(t, keysync_due(&s, KSFX_T0 + 3600));
}

static void t_clock_moved_back_makes_a_fetch_due(ctest_t *t) {
    keysync_slice_t ok = fresh_keys(KSFX_T0);
    keysync_slice_t failed = failing(4, KSFX_T0, 0);
    CHECK(t, keysync_due(&ok, KSFX_T0 - 1));
    CHECK(t, keysync_due(&failed, KSFX_T0 - 1));
    CHECK(t, keysync_may_trigger(&ok, KSFX_T0 - 1));
}

static void t_after_failures_the_fetch_waits_for_the_backoff(ctest_t *t) {
    keysync_slice_t once = failing(1, KSFX_T0, 0);
    keysync_slice_t thrice = failing(3, KSFX_T0, 0);
    CHECK(t, !keysync_due(&once, KSFX_T0 + 59));
    CHECK(t, keysync_due(&once, KSFX_T0 + 60));
    CHECK(t, !keysync_due(&thrice, KSFX_T0 + 239));
    CHECK(t, keysync_due(&thrice, KSFX_T0 + 240));
}

static void t_asked_is_due_at_once(ctest_t *t) {
    keysync_slice_t s = fresh_keys(KSFX_T0);
    keysync_slice_t failed = failing(5, KSFX_T0, 3600);
    s.asked = 1;
    failed.asked = 1;
    CHECK(t, keysync_due(&s, KSFX_T0 + 1));
    CHECK(t, keysync_due(&failed, KSFX_T0 + 1));
    CHECK(t, !keysync_due(&s, 0));
}

static void t_trigger_waits_a_minute_after_the_last_start(ctest_t *t) {
    keysync_slice_t zero;
    keysync_slice_t s = fresh_keys(KSFX_T0);
    memset(&zero, 0, sizeof zero);
    CHECK(t, keysync_may_trigger(&zero, KSFX_T0));
    CHECK(t, !keysync_may_trigger(&s, KSFX_T0 + 59));
    CHECK(t, keysync_may_trigger(&s, KSFX_T0 + 60));
    CHECK(t, !keysync_may_trigger(&s, 0));
    CHECK(t, !keysync_may_trigger(NULL, KSFX_T0));
}

static void t_trigger_waits_for_the_backoff_when_it_is_longer(ctest_t *t) {
    keysync_slice_t twice = failing(2, KSFX_T0, 0);
    keysync_slice_t limited = failing(1, KSFX_T0, 1800);
    CHECK(t, !keysync_may_trigger(&twice, KSFX_T0 + 119));
    CHECK(t, keysync_may_trigger(&twice, KSFX_T0 + 120));
    CHECK(t, !keysync_may_trigger(&limited, KSFX_T0 + 1799));
    CHECK(t, keysync_may_trigger(&limited, KSFX_T0 + 1800));
}

static void t_make_wanted_builds_the_command(ctest_t *t) {
    ev_t e;
    keysync_wanted_t w;
    memset(&e, CANARY, sizeof e);
    CHECK(t, keysync_make_wanted(&e, KSFX_T0, KEYSYNC_REASON_UNKNOWN_KEY));
    CHECK_EQ_U64(t, e.h.type, KEYSYNC_WANTED);
    CHECK_EQ_U64(t, e.h.ver, KEYSYNC_TYPE_VERSION);
    CHECK(t, ev_get(&e, keysync_type(KEYSYNC_WANTED), &w, sizeof w));
    CHECK_EQ_I64(t, w.now_utc, KSFX_T0);
    CHECK_EQ_U64(t, w.reason, KEYSYNC_REASON_UNKNOWN_KEY);
    for (size_t at = 0; at < sizeof w.reserved; at++) {
        CHECK_EQ_U64(t, w.reserved[at], 0);
    }
    CHECK(t, keysync_make_wanted(&e, 1, KEYSYNC_REASON_START));
    CHECK(t, keysync_make_wanted(&e, KSFX_T0, KEYSYNC_REASON_NO_KEYS));
}

static void expect_refused(ctest_t *t, int64_t now_utc, keysync_reason_t reason) {
    ev_t e;
    ev_t before;
    memset(&e, CANARY, sizeof e);
    before = e;
    CHECK(t, !keysync_make_wanted(&e, now_utc, reason));
    CHECK_EQ_MEM(t, &e, sizeof e, &before, sizeof before);
}

static void t_make_wanted_refuses_bad_time_and_reason(ctest_t *t) {
    expect_refused(t, 0, KEYSYNC_REASON_START);
    expect_refused(t, -1, KEYSYNC_REASON_UNKNOWN_KEY);
    expect_refused(t, KSFX_T0, KEYSYNC_REASON_SCHEDULE);
    expect_refused(t, KSFX_T0, KEYSYNC_REASON_MANUAL);
    expect_refused(t, KSFX_T0, (keysync_reason_t)0);
    expect_refused(t, KSFX_T0, (keysync_reason_t)6);
    CHECK(t, !keysync_make_wanted(NULL, KSFX_T0, KEYSYNC_REASON_START));
}

static void t_status_reports_times_outcome_and_call(ctest_t *t) {
    keysync_slice_t s = failing(2, KSFX_T0, 0);
    club_sync_status_t out;
    memset(&out, CANARY, sizeof out);
    s.last_outcome = CLUB_NET_NOT_CONFIGURED;
    s.in_flight = 7;
    s.n_skipped = 4;
    CHECK(t, keysync_status(&s, &out));
    CHECK_EQ_I64(t, out.last_ok_utc, KSFX_T0 - 5000);
    CHECK_EQ_I64(t, out.last_failure_utc, KSFX_T0);
    CHECK_EQ_U64(t, out.waiting_changes, 0);
    CHECK_EQ_U64(t, out.failed_changes, 0);
    CHECK_EQ_U64(t, out.last_outcome, CLUB_NET_NOT_CONFIGURED);
    CHECK_EQ_U64(t, out.in_flight, 1);
    CHECK_EQ_U64(t, out.skipped_records, 0);
    for (size_t at = 0; at < sizeof out.reserved; at++) {
        CHECK_EQ_U64(t, out.reserved[at], 0);
    }
    s.in_flight = 0;
    CHECK(t, keysync_status(&s, &out));
    CHECK_EQ_U64(t, out.in_flight, 0);
}

static void t_status_refuses_null(ctest_t *t) {
    keysync_slice_t s;
    club_sync_status_t out;
    memset(&s, 0, sizeof s);
    CHECK(t, !keysync_status(NULL, &out));
    CHECK(t, !keysync_status(&s, NULL));
}

CTEST_SUITE("keysync_pace", {"backoff_doubles_from_60_to_900", t_backoff_doubles_from_60_to_900},
            {"wait_honours_retry_after_up_to_an_hour", t_wait_honours_retry_after_up_to_an_hour},
            {"never_fetched_is_due_once_the_clock_is_set", t_never_fetched_is_due_once_the_clock_is_set},
            {"keys_are_due_again_after_an_hour", t_keys_are_due_again_after_an_hour},
            {"clock_moved_back_makes_a_fetch_due", t_clock_moved_back_makes_a_fetch_due},
            {"after_failures_the_fetch_waits_for_the_backoff", t_after_failures_the_fetch_waits_for_the_backoff},
            {"asked_is_due_at_once", t_asked_is_due_at_once},
            {"trigger_waits_a_minute_after_the_last_start", t_trigger_waits_a_minute_after_the_last_start},
            {"trigger_waits_for_the_backoff_when_it_is_longer", t_trigger_waits_for_the_backoff_when_it_is_longer},
            {"make_wanted_builds_the_command", t_make_wanted_builds_the_command},
            {"make_wanted_refuses_bad_time_and_reason", t_make_wanted_refuses_bad_time_and_reason},
            {"status_reports_times_outcome_and_call", t_status_reports_times_outcome_and_call},
            {"status_refuses_null", t_status_refuses_null})
