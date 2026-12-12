#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum {
    NOON = BENCH_NOON,
    HOUR = BENCH_HOUR,
    DAY = BENCH_DAY,
    MINUTE = BENCH_MINUTE,
    EVENING = BENCH_EVENING,
    SEVEN = NOON + 7 * HOUR,
    LARGE = 6 * HOUR,
    RETRY_AFTER = 120
};

static int64_t sales_from;
static int64_t sale_at;
static bool configured;
static bool account_keys;

static void module_keys(uint8_t keys) {
    viva_account_set account = {.keys = keys};
    viva_sync_scene_fold(&viva_account_set_entry, &account, 0);
}

static bool open_scene(int64_t from_utc, bool keys) {
    sales_from = from_utc;
    sale_at = 0;
    configured = true;
    account_keys = keys;
    if (!viva_sync_scene_open()) return false;
    module_keys(keys ? 1u : 0u);
    return true;
}

static void mark_after(const scene_call *call, const viva_ended *ended) {
    if (call->operation != VIVA_OP_SALES || ended->outcome != OUTCALL_OUTCOME_OK) return;
    if (call->arg.from_utc == 0 && sales_from > 0) (void)bench_mark(sales_from);
    if (call->arg.mark_utc > 0) (void)bench_mark(call->arg.mark_utc);
    if (sale_at > 0 && call->arg.from_utc <= sale_at && call->arg.to_utc > sale_at) (void)viva_sync_bench_sale(7, sale_at);
}

static void refuse_account(scene_call *call, viva_ended *ended) {
    if (call->operation < VIVA_OP_ACCOUNT_TXNS || account_keys) return;
    ended->note = VIVA_NOTE_ACCOUNT_OFF;
    ended->outcome = OUTCALL_OUTCOME_REFUSED;
}

static void viva_answers(scene_call *call, viva_ended *ended) {
    refuse_account(call, ended);
    if (!configured) {
        ended->note = call->operation < VIVA_OP_ACCOUNT_TXNS ? VIVA_NOTE_NOT_CONFIGURED : VIVA_NOTE_ACCOUNT_OFF;
        ended->outcome = OUTCALL_OUTCOME_REFUSED;
    }
    mark_after(call, ended);
}

static void too_large_answers(scene_call *call, viva_ended *ended) {
    viva_done done = viva_sync_bench_done(VIVA_ANSWER_DATA, 0, 0);
    if (call->operation == VIVA_OP_SALES && call->arg.from_utc > 0) {
        bool large = call->arg.to_utc - call->arg.from_utc > LARGE;
        done.to_utc = call->arg.to_utc;
        memcpy(ended->done, &done, sizeof done);
        ended->outcome = large ? (uint8_t)OUTCALL_OUTCOME_TOO_LARGE : (uint8_t)OUTCALL_OUTCOME_OK;
    }
    viva_answers(call, ended);
}

static uint32_t halvings(void) {
    uint32_t count = 0;
    for (uint32_t index = 1; index < viva_sync_scene_count(); index++) {
        const scene_call *earlier = scene_nth(index - 1u);
        const scene_call *later = scene_nth(index);
        if (earlier->outcome != OUTCALL_OUTCOME_TOO_LARGE || later->operation != VIVA_OP_SALES) continue;
        if (later->arg.from_utc != earlier->arg.from_utc) continue;
        if (2 * (later->arg.to_utc - later->arg.from_utc) <= earlier->arg.to_utc - earlier->arg.from_utc) count++;
    }
    return count;
}

static uint32_t growths(int64_t limit) {
    uint32_t count = 0;
    for (uint32_t index = 1; index < viva_sync_scene_count(); index++) {
        const scene_call *earlier = scene_nth(index - 1u);
        const scene_call *later = scene_nth(index);
        if (earlier->operation != VIVA_OP_SALES || earlier->outcome != OUTCALL_OUTCOME_OK) continue;
        if (later->operation != VIVA_OP_SALES || earlier->arg.to_utc - earlier->arg.from_utc != limit) continue;
        if (later->arg.to_utc - later->arg.from_utc > limit) count++;
    }
    return count;
}

static bool windows_within_a_day(void) {
    for (uint32_t index = 0; index < viva_sync_scene_count(); index++) {
        const scene_call *call = scene_nth(index);
        if (call->operation != VIVA_OP_SALES || call->arg.from_utc == 0) continue;
        if (call->arg.to_utc <= call->arg.from_utc || call->arg.to_utc - call->arg.from_utc > DAY) return false;
    }
    return true;
}

static bool marks_settled_before_their_call(void) {
    for (uint32_t index = 0; index < viva_sync_scene_count(); index++) {
        const scene_call *call = scene_nth(index);
        if (call->operation != VIVA_OP_SALES || call->arg.mark_utc <= 0) continue;
        if (call->arg.mark_utc + VIVA_SYNC_SETTLE_S > call->at_utc) return false;
    }
    return true;
}

static int64_t mark(void) {
    return outside_money_card_taken_up_to(viva_sync_bench_money());
}

static void t_the_first_start_reads_from_viva_sales_from_with_the_mark_first(ctest_t *test) {
    CHECK(test, open_scene(NOON - 10 * DAY, false));
    viva_sync_scene_run(EVENING, EVENING + 6, 2, viva_answers);
    CHECK_EQ_U64(test, viva_sync_scene_count(), 3);
    CHECK_EQ_U64(test, scene_nth(0)->operation, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, scene_nth(1)->operation, VIVA_OP_BENEFICIARIES);
    CHECK_EQ_U64(test, scene_nth(2)->operation, VIVA_OP_SALES);
    CHECK_EQ_U64(test, scene_nth(2)->arg.flags, VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW);
    CHECK_EQ_I64(test, scene_nth(2)->arg.from_utc, 0);
    CHECK_EQ_I64(test, mark(), NOON - 10 * DAY);
    CHECK_EQ_U64(test, viva_sync_scene_state()->pass_active, 0);
}

static void t_a_backfill_of_ten_nights_runs_pass_after_pass_without_waiting(ctest_t *test) {
    CHECK(test, open_scene(NOON - 10 * DAY, false));
    viva_sync_scene_run(EVENING, EVENING + 2 * MINUTE, 2, viva_answers);
    CHECK_EQ_I64(test, mark(), NOON);
    CHECK_EQ_U64(test, viva_sync_scene_between(VIVA_OP_SALES, 0, INT64_MAX), 12);
    CHECK_EQ_U64(test, scene_passes_between(EVENING, EVENING + MINUTE), 5);
    CHECK_EQ_U64(test, viva_sync_scene_between(VIVA_OP_SALES, EVENING + MINUTE, EVENING + 2 * MINUTE), 0);
    CHECK(test, windows_within_a_day());
    CHECK_EQ_U64(test, viva_sync_scene_state()->failing, 0);
}

static void t_the_mark_never_passes_a_night_ended_under_six_hours_before(ctest_t *test) {
    CHECK(test, open_scene(NOON - DAY, false));
    viva_sync_scene_run(NOON + 5 * HOUR, NOON + 6 * HOUR, 10, viva_answers);
    CHECK_EQ_I64(test, mark(), NOON - DAY);
    CHECK(test, scene_passes_between(NOON + 5 * HOUR + 1, NOON + 6 * HOUR) >= 1);
    viva_sync_scene_run(NOON + 6 * HOUR, NOON + 6 * HOUR + 5 * MINUTE, 10, viva_answers);
    CHECK_EQ_I64(test, mark(), NOON);
    CHECK(test, marks_settled_before_their_call());
}

static void settle_at(int64_t now) {
    viva_sync_scene_run(now - 5 * MINUTE, now, 2, viva_answers);
}

static void t_an_idle_evening_passes_every_half_hour(ctest_t *test) {
    CHECK(test, open_scene(NOON - DAY, false));
    settle_at(SEVEN);
    CHECK_EQ_I64(test, mark(), NOON);
    viva_sync_scene_run(SEVEN, SEVEN + HOUR, 2, viva_answers);
    CHECK_EQ_U64(test, scene_passes_between(SEVEN, SEVEN + HOUR), 2);
}

static void t_a_calendar_night_passes_every_five_minutes(ctest_t *test) {
    uint32_t passes;
    CHECK(test, open_scene(NOON - DAY, false) && bench_cal_event(1, NOON + 8 * HOUR, NOON + 16 * HOUR, 1));
    settle_at(SEVEN);
    viva_sync_scene_run(SEVEN, SEVEN + HOUR, 2, viva_answers);
    passes = scene_passes_between(SEVEN, SEVEN + HOUR);
    CHECK(test, passes >= 11 && passes <= 12);
    CHECK(test, windows_within_a_day());
}

static void t_a_recent_sale_passes_every_five_minutes_for_half_an_hour(ctest_t *test) {
    CHECK(test, open_scene(NOON - DAY, false));
    settle_at(SEVEN);
    sale_at = SEVEN + 10 * MINUTE;
    viva_sync_scene_run(SEVEN, SEVEN + HOUR, 2, viva_answers);
    CHECK_EQ_I64(test, outside_money_card_newest_utc(viva_sync_bench_money()), SEVEN + 10 * MINUTE);
    CHECK_EQ_U64(test, scene_passes_between(SEVEN + 26 * MINUTE, SEVEN + 40 * MINUTE), 2);
    CHECK_EQ_U64(test, scene_passes_between(SEVEN + 41 * MINUTE, SEVEN + HOUR), 0);
}

static void t_too_large_halves_the_window_and_small_answers_grow_it(ctest_t *test) {
    CHECK(test, open_scene(NOON - 3 * DAY, false));
    viva_sync_scene_run(EVENING, EVENING + 5 * MINUTE, 2, too_large_answers);
    CHECK(test, halvings() >= 4);
    CHECK(test, growths(LARGE) >= 3);
    CHECK_EQ_I64(test, mark(), NOON);
    CHECK_EQ_U64(test, viva_sync_scene_state()->failing, 0);
    CHECK_EQ_U64(test, viva_sync_scene_state()->fail_streak, 0);
    CHECK(test, windows_within_a_day());
}

static void t_a_restart_asks_wallets_payees_a_pass_then_transactions(ctest_t *test) {
    ev_started restart = {0};
    CHECK(test, open_scene(0, false) && bench_mark(NOON - DAY));
    viva_sync_scene_fold(&ev_rt_started_entry, &restart, EVENING - 1);
    viva_sync_scene_run(EVENING, EVENING + 8, 2, viva_answers);
    CHECK_EQ_U64(test, viva_sync_scene_count(), 4);
    CHECK_EQ_U64(test, scene_nth(0)->operation, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, scene_nth(1)->operation, VIVA_OP_BENEFICIARIES);
    CHECK_EQ_U64(test, scene_nth(2)->operation, VIVA_OP_SALES);
    CHECK_EQ_I64(test, scene_nth(2)->arg.from_utc, NOON - DAY);
    CHECK_EQ_U64(test, scene_nth(2)->arg.flags & VIVA_ARG_FIRST_WINDOW, VIVA_ARG_FIRST_WINDOW);
    viva_sync_scene_run(EVENING + 8, EVENING + MINUTE, 2, viva_answers);
    CHECK_EQ_U64(test, viva_sync_scene_between(VIVA_OP_TOKEN, 0, INT64_MAX), 0);
    CHECK_EQ_U64(test, viva_sync_scene_between(VIVA_OP_ACCOUNT_TXNS, 0, INT64_MAX), 0);
    CHECK_EQ_U64(test, viva_sync_scene_state()->account_off, 0);
    CHECK_EQ_U64(test, viva_sync_scene_state()->failing, 0);
}

static void t_a_restart_keeps_the_account_keys(ctest_t *test) {
    ev_started restart = {0};
    CHECK(test, open_scene(0, true) && bench_mark(NOON - DAY));
    viva_sync_scene_fold(&ev_rt_started_entry, &restart, EVENING - 1);
    CHECK_EQ_U64(test, viva_sync_scene_state()->account_keys, 1);
    viva_sync_scene_run(EVENING, EVENING + MINUTE, 2, viva_answers);
    CHECK_EQ_U64(test, viva_sync_scene_between(VIVA_OP_TOKEN, 0, INT64_MAX), 1);
    CHECK_EQ_U64(test, viva_sync_scene_between(VIVA_OP_ACCOUNT_TXNS, 0, INT64_MAX), 1);
}

static void t_without_account_keys_a_day_asks_no_token(ctest_t *test) {
    CHECK(test, open_scene(NOON - DAY, false));
    viva_sync_scene_run(NOON, NOON + DAY + 2 * HOUR, MINUTE, viva_answers);
    CHECK_EQ_U64(test, viva_sync_scene_between(VIVA_OP_TOKEN, 0, INT64_MAX), 0);
    CHECK_EQ_U64(test, viva_sync_scene_between(VIVA_OP_ACCOUNT_TXNS, 0, INT64_MAX), 0);
    CHECK_EQ_U64(test, viva_sync_scene_state()->account_off, 0);
    CHECK_EQ_U64(test, viva_sync_scene_state()->last_outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, viva_sync_scene_state()->failing, 0);
}

static void t_not_configured_retries_each_quarter_hour_until_sync_now(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_VIVA};
    CHECK(test, open_scene(0, false));
    configured = false;
    viva_sync_scene_run(EVENING, EVENING + 25 * MINUTE, 10, viva_answers);
    CHECK_EQ_U64(test, viva_sync_scene_count(), 2);
    CHECK(test, scene_nth(1)->at_utc >= EVENING + VIVA_SYNC_CONFIG_RETRY_S);
    CHECK(test, scene_nth(1)->at_utc <= EVENING + VIVA_SYNC_CONFIG_RETRY_S + 10);
    CHECK_EQ_U64(test, viva_sync_scene_state()->last_outcome, OUTCALL_OUTCOME_NOT_CONFIGURED);
    configured = true;
    scene_tick(EVENING + 25 * MINUTE + 10, 9, viva_answers);
    CHECK_EQ_U64(test, viva_sync_scene_count(), 2);
    viva_sync_scene_fold(&sync_run_wanted_entry, &wanted, EVENING + 25 * MINUTE + 15);
    scene_tick(EVENING + 25 * MINUTE + 20, 9, viva_answers);
    CHECK_EQ_U64(test, viva_sync_scene_count(), 3);
    CHECK_EQ_U64(test, scene_nth(2)->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, viva_sync_scene_state()->not_configured, 0);
}

static void t_the_transaction_pull_runs_once_the_account_keys_exist(ctest_t *test) {
    CHECK(test, open_scene(0, true));
    viva_sync_scene_run(EVENING, EVENING + MINUTE, 2, viva_answers);
    CHECK_EQ_U64(test, viva_sync_scene_between(VIVA_OP_TOKEN, 0, INT64_MAX), 1);
    CHECK_EQ_U64(test, viva_sync_scene_between(VIVA_OP_ACCOUNT_TXNS, 0, INT64_MAX), 1);
    CHECK_EQ_U64(test, viva_sync_scene_state()->account_active, 0);
    CHECK_EQ_U64(test, viva_sync_scene_state()->account_off, 0);
    CHECK(test, viva_sync_scene_state()->left_s[VIVA_SYNC_COUNT_ACCOUNT] > 0);
    CHECK_EQ_U64(test, viva_sync_scene_state()->failing, 0);
}

static void limited_once(scene_call *call, viva_ended *ended) {
    if (call->call == 1) {
        ended->outcome = OUTCALL_OUTCOME_LIMITED;
        ended->retry_after_s = RETRY_AFTER;
    }
    viva_answers(call, ended);
}

static void t_a_rate_limit_waits_its_retry_after(ctest_t *test) {
    CHECK(test, open_scene(0, false));
    scene_tick(NOON, 0, limited_once);
    CHECK_EQ_U64(test, viva_sync_scene_state()->left_s[VIVA_SYNC_COUNT_RETRY], RETRY_AFTER);
    viva_sync_scene_run(NOON + 1, NOON + RETRY_AFTER + 1, 1, limited_once);
    CHECK_EQ_U64(test, viva_sync_scene_count(), 1);
    scene_tick(NOON + RETRY_AFTER + 1, 0, limited_once);
    CHECK_EQ_U64(test, viva_sync_scene_count(), 2);
    CHECK_EQ_U64(test, scene_nth(1)->operation, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, scene_nth(1)->outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, viva_sync_scene_state()->limited_streak, 0);
}

static void refuse_everything(scene_call *call, viva_ended *ended) {
    configured = false;
    viva_answers(call, ended);
}

static void t_not_configured_raises_nothing(ctest_t *test) {
    CHECK(test, open_scene(0, false));
    viva_sync_scene_run(NOON, NOON + DAY + 2 * HOUR, MINUTE, refuse_everything);
    CHECK(test, viva_sync_scene_count() >= 90);
    CHECK_EQ_U64(test, viva_sync_scene_state()->failing, 0);
    CHECK(test, !viva_sync_failing_due(viva_sync_scene_state()));
}

static void t_account_off_raises_nothing(ctest_t *test) {
    CHECK(test, open_scene(NOON - DAY, false));
    module_keys(1);
    viva_sync_scene_run(NOON, NOON + DAY + 2 * HOUR, MINUTE, viva_answers);
    CHECK(test, viva_sync_scene_between(VIVA_OP_TOKEN, 0, INT64_MAX) >= 4);
    CHECK_EQ_U64(test, viva_sync_scene_between(VIVA_OP_ACCOUNT_TXNS, 0, INT64_MAX), 0);
    CHECK_EQ_U64(test, viva_sync_scene_state()->failing, 0);
    CHECK(test, !viva_sync_failing_due(viva_sync_scene_state()));
}

CTEST_SUITE("viva_sync_scene",
            {"the_first_start_reads_from_viva_sales_from_with_the_mark_first",
             t_the_first_start_reads_from_viva_sales_from_with_the_mark_first},
            {"a_backfill_of_ten_nights_runs_pass_after_pass_without_waiting",
             t_a_backfill_of_ten_nights_runs_pass_after_pass_without_waiting},
            {"the_mark_never_passes_a_night_ended_under_six_hours_before",
             t_the_mark_never_passes_a_night_ended_under_six_hours_before},
            {"an_idle_evening_passes_every_half_hour", t_an_idle_evening_passes_every_half_hour},
            {"a_calendar_night_passes_every_five_minutes", t_a_calendar_night_passes_every_five_minutes},
            {"a_recent_sale_passes_every_five_minutes_for_half_an_hour",
             t_a_recent_sale_passes_every_five_minutes_for_half_an_hour},
            {"too_large_halves_the_window_and_small_answers_grow_it",
             t_too_large_halves_the_window_and_small_answers_grow_it},
            {"a_restart_asks_wallets_payees_a_pass_then_transactions",
             t_a_restart_asks_wallets_payees_a_pass_then_transactions},
            {"not_configured_retries_each_quarter_hour_until_sync_now",
             t_not_configured_retries_each_quarter_hour_until_sync_now},
            {"the_transaction_pull_runs_once_the_account_keys_exist",
             t_the_transaction_pull_runs_once_the_account_keys_exist},
            {"a_rate_limit_waits_its_retry_after", t_a_rate_limit_waits_its_retry_after},
            {"not_configured_raises_nothing", t_not_configured_raises_nothing},
            {"account_off_raises_nothing", t_account_off_raises_nothing},
            {"a_restart_keeps_the_account_keys", t_a_restart_keeps_the_account_keys},
            {"without_account_keys_a_day_asks_no_token", t_without_account_keys_a_day_asks_no_token})
