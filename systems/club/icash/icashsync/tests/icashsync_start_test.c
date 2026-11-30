#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/synchub.h"

enum { NOON = 1767268800, EVENING = NOON + 6 * 3600, MARK = NOON - 4 * 3600 };

static void check_invariants(ctest_t *t) {
    CHECK_EQ_U64(t, shub_stats.icash_facts, 0);
    CHECK(t, shub_stats.max_tick_events <= ICASH_MAX_EMIT);
    CHECK(t, shub_stats.max_input_events <= ICASH_MAX_EMIT);
    CHECK_EQ_U64(t, shub_stats.failed_runs, 0);
    CHECK_EQ_U64(t, shub_stats.lost_signals, 0);
    CHECK(t, shub_one_call_per_second());
}

static void menu_of_three(void) {
    shub_item(5001, 450, "Invented Lager");
    shub_item(5002, 300, "Invented Water");
    shub_item(5003, 900, "Invented Spritz");
}

static void take_up_to(int64_t mark_utc) {
    sales_taken_up_to_t taken = {mark_utc};
    (void)shub_command(SALES_PUT_TAKEN_UP_TO, &taken, sizeof taken);
}

static const shub_call_t *call_at(size_t index) {
    return index < shub_pos.n_calls ? &shub_pos.calls[index] : NULL;
}

static void t_a_cold_start_logs_in_pulls_the_catalog_then_reads_receipts_from_the_mark(ctest_t *t) {
    CHECK(t, shub_open());
    menu_of_three();
    take_up_to(MARK);
    shub_receipt(7001, MARK - 3000);
    shub_receipt(7002, MARK - 600);
    shub_receipt(7003, MARK + 600);
    CHECK_EQ_U64(t, shub_ticks(NOON, NOON + 9, 1), 8);
    CHECK(t, call_at(0)->login);
    CHECK_EQ_U64(t, call_at(0)->op, ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, call_at(1)->op, ICASH_OP_GROUPS);
    CHECK(t, !call_at(1)->login);
    CHECK_EQ_U64(t, call_at(2)->op, ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, call_at(3)->op, ICASH_OP_COMPLETED);
    CHECK_EQ_I64(t, call_at(3)->arg.from_utc, MARK - ICASH_OVERLAP_S);
    CHECK_EQ_U64(t, call_at(4)->op, ICASH_OP_RECEIPT);
    CHECK_EQ_U64(t, call_at(4)->arg.id, 7002);
    CHECK_EQ_U64(t, call_at(5)->arg.id, 7003);
    CHECK_EQ_U64(t, call_at(6)->op, ICASH_OP_DELETED);
    CHECK_EQ_U64(t, call_at(7)->op, ICASH_OP_OPEN);
    CHECK(t, pos_menu_read(shub_catalog()));
    CHECK(t, pos_key_of_pos_id(shub_catalog(), 5003) != 0);
    CHECK(t, sales_receipt(shub_sales(), 7001) == NULL);
    CHECK(t, sales_receipt(shub_sales(), 7003) != NULL);
    CHECK_EQ_U64(t, icash_queue_len(shub_sync()), 0);
    check_invariants(t);
}

static void t_a_cold_start_without_a_mark_reads_from_configuration(ctest_t *t) {
    CHECK(t, shub_open());
    CHECK_EQ_U64(t, shub_ticks(NOON, NOON + 4, 1), 4);
    CHECK_EQ_U64(t, call_at(3)->op, ICASH_OP_COMPLETED);
    CHECK_EQ_I64(t, call_at(3)->arg.from_utc, 0);
    CHECK_EQ_I64(t, call_at(3)->arg.mark_utc, 0);
    check_invariants(t);
}

static void t_the_next_pass_sends_the_mark_once_the_queue_is_empty(ctest_t *t) {
    const shub_call_t *pass = NULL;
    size_t index;
    CHECK(t, shub_open());
    take_up_to(MARK);
    shub_receipt(7002, MARK + 60);
    (void)shub_ticks(NOON, NOON + 1000, 1);
    CHECK(t, shub_calls(ICASH_OP_COMPLETED) >= 2);
    for (index = 0; index < shub_pos.n_calls; index++) {
        if (shub_pos.calls[index].op == ICASH_OP_COMPLETED && shub_pos.calls[index].arg.mark_utc > 0) {
            pass = &shub_pos.calls[index];
        }
    }
    CHECK(t, pass != NULL);
    CHECK_EQ_I64(t, pass != NULL ? pass->arg.mark_utc : 0, NOON + 3 - ICASH_COMPLETE_LAG_S);
    CHECK_EQ_I64(t, sales_taken_up_to(shub_sales()), NOON + 3 - ICASH_COMPLETE_LAG_S);
    check_invariants(t);
}

static void t_a_quiet_day_reads_receipts_every_fifteen_minutes(ctest_t *t) {
    CHECK(t, shub_open());
    (void)shub_ticks(NOON, NOON + 2 * 3600, 1);
    CHECK_EQ_U64(t, shub_calls_between(ICASH_OP_COMPLETED, NOON, NOON + 2 * 3600), 8);
    CHECK_EQ_U64(t, shub_calls_between(ICASH_OP_ITEMS, NOON, NOON + 2 * 3600), 12);
    check_invariants(t);
}

static void t_a_running_night_reads_receipts_every_two_minutes(ctest_t *t) {
    CHECK(t, shub_open());
    CHECK(t, shub_cal_night(EVENING, EVENING + 7 * 3600));
    (void)shub_ticks(EVENING, EVENING + 2 * 3600, 1);
    CHECK_EQ_U64(t, shub_calls_between(ICASH_OP_COMPLETED, EVENING, EVENING + 2 * 3600), 60);
    check_invariants(t);
}

static void t_sales_alone_make_a_night_run_without_a_calendar_event(ctest_t *t) {
    int64_t at;
    CHECK(t, shub_open());
    for (at = EVENING + 300; at < EVENING + 3600; at += 300) shub_receipt((uint32_t)(8000 + (at - EVENING) / 300), at);
    (void)shub_ticks(EVENING, EVENING + 3600, 1);
    CHECK(t, shub_calls_between(ICASH_OP_COMPLETED, EVENING + 1800, EVENING + 3600) >= 10);
    check_invariants(t);
}

static void t_a_replay_of_the_log_rebuilds_the_domain_and_leaves_sync_zeroed(ctest_t *t) {
    CHECK(t, shub_open());
    menu_of_three();
    take_up_to(MARK);
    shub_receipt(7002, MARK + 60);
    (void)shub_ticks(NOON, NOON + 1200, 1);
    CHECK(t, shub_request_add(650, "Invented Cola"));
    (void)shub_ticks(NOON + 1200, NOON + 1300, 1);
    CHECK(t, shub_facts() > 0);
    CHECK(t, shub_replay_rebuilds());
    check_invariants(t);
}

CTEST_SUITE("icashsync_start",
            {"a_cold_start_logs_in_pulls_then_reads_from_the_mark",
             t_a_cold_start_logs_in_pulls_the_catalog_then_reads_receipts_from_the_mark},
            {"a_cold_start_without_a_mark_reads_from_configuration",
             t_a_cold_start_without_a_mark_reads_from_configuration},
            {"the_next_pass_sends_the_mark_once_the_queue_is_empty",
             t_the_next_pass_sends_the_mark_once_the_queue_is_empty},
            {"a_quiet_day_reads_receipts_every_fifteen_minutes", t_a_quiet_day_reads_receipts_every_fifteen_minutes},
            {"a_running_night_reads_receipts_every_two_minutes", t_a_running_night_reads_receipts_every_two_minutes},
            {"sales_alone_make_a_night_run_without_a_calendar_event",
             t_sales_alone_make_a_night_run_without_a_calendar_event},
            {"a_replay_of_the_log_rebuilds_the_domain_and_leaves_sync_zero",
             t_a_replay_of_the_log_rebuilds_the_domain_and_leaves_sync_zeroed})
