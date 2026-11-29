#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/icash/joint/tests/icjoint.h"

enum {
    MINUTE_S = 60,
    HOUR_S = 3600,
    COMPLETE_PER_NIGHT = 135,
    OPEN_PER_NIGHT = 7,
    WEEK_COMPLETE = IJ_WEEK_NIGHTS * COMPLETE_PER_NIGHT,
    WEEK_OPEN = IJ_WEEK_NIGHTS * OPEN_PER_NIGHT,
    ONE_PERIOD_LATER = IJ_WEEK_NOW + 20 * MINUTE_S,
    HALF_WAY = IJ_WEEK_NOW + 5 * MINUTE_S,
    LAST_NIGHT = IJ_FIRST_DAY + IJ_WEEK_NIGHTS - 1,
    TONIGHT = LAST_NIGHT + 1,
    NEW_RECEIPT = 7001,
    SALE_EVERY_S = 300,
    RUNNING_LAG_S = 1200,
    FOREVER_OPEN = 7900,
    LATE_VOID = 7901,
    LATE_OPEN = IJ_WEEK_FIRST_RECEIPT + 7,
    BACKDATED_OPEN = IJ_WEEK_FIRST_RECEIPT + 142 + 27,
    BACKDATED_NIGHT = IJ_FIRST_DAY + 1,
    SAMPLE_S = 30
};

static bool cold_start_until(int64_t until_utc) {
    if (!ij_open(IJ_CONFIG_FULL)) return false;
    ij_seed_week();
    (void)ij_ticks(IJ_WEEK_NOW, until_utc);
    return true;
}

static size_t final_nights(int32_t from_night, int32_t to_night) {
    size_t count = 0;
    for (int32_t night = from_night; night <= to_night; night++) count += sales_night_final(ij_sales(), night);
    return count;
}

static size_t open_in_sales(void) {
    uint32_t open[64];
    return sales_open_receipts(ij_sales(), open, sizeof open / sizeof open[0]);
}

static void check_week_counts(ctest_t *t) {
    for (int32_t night = IJ_FIRST_DAY; night <= LAST_NIGHT; night++) {
        const sales_night_t *record = sales_night(ij_sales(), night);
        CHECK(t, record != NULL);
        if (record == NULL) continue;
        CHECK_EQ_U64(t, record->receipts, COMPLETE_PER_NIGHT);
        CHECK_EQ_U64(t, record->open, OPEN_PER_NIGHT);
        CHECK(t, record->open_cents > 0);
    }
}

static void t_a_cold_start_bigger_than_the_queue_is_final_one_period_later(ctest_t *t) {
    CHECK(t, cold_start_until(ONE_PERIOD_LATER));
    CHECK(t, ij_receipts_with(IJ_OP_NORMAL) > ICASH_QUEUE_CAP);
    CHECK_EQ_U64(t, final_nights(IJ_FIRST_DAY, LAST_NIGHT - 1), IJ_WEEK_NIGHTS - 1);
    CHECK(t, !sales_night_final(ij_sales(), LAST_NIGHT));
    CHECK(t, sales_taken_up_to(ij_sales()) >= ij_night_end(LAST_NIGHT - 1));
    CHECK(t, sales_taken_up_to(ij_sales()) < IJ_WEEK_NOW);
    CHECK_EQ_U64(t, ij_sync()->pass_overflow, 0);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_RECEIPT], WEEK_COMPLETE);
    CHECK_EQ_U64(t, icash_queue_len(ij_sync()), 0);
    CHECK_EQ_U64(t, ij_receipt_mismatches(), 0);
    check_week_counts(t);
    CHECK(t, ij_quiet());
}

static void t_receipts_open_for_ever_do_not_hold_back_the_nights(ctest_t *t) {
    const sales_night_t *last;
    CHECK(t, cold_start_until(ij_night_end(LAST_NIGHT) + HOUR_S));
    CHECK_EQ_U64(t, final_nights(IJ_FIRST_DAY, LAST_NIGHT), IJ_WEEK_NIGHTS);
    CHECK_EQ_U64(t, open_in_sales(), WEEK_OPEN);
    CHECK_EQ_U64(t, ij_receipts_with(IJ_OP_OPEN), WEEK_OPEN);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_RECEIPT], WEEK_COMPLETE);
    last = sales_night(ij_sales(), LAST_NIGHT);
    CHECK(t, last != NULL);
    if (last != NULL) CHECK_EQ_U64(t, last->voided, IJ_WEEK_VOIDS);
    CHECK_EQ_U64(t, ij_receipt_mismatches(), 0);
    check_week_counts(t);
    CHECK(t, ij_quiet());
}

static int64_t tonight_at(int64_t local_second) {
    if (local_second >= IJ_DAY_S) {
        return eutime_local_to_utc(TONIGHT + 1, (int32_t)(local_second - IJ_DAY_S), CLUB_UTC_OFFSET_S);
    }
    return eutime_local_to_utc(TONIGHT, (int32_t)local_second, CLUB_UTC_OFFSET_S);
}

static void sell_pair(uint32_t *ident, int64_t now) {
    (void)ij_add_receipt(*ident + 1u, IJ_OP_NORMAL, now - 600, now - 60);
    (void)ij_add_receipt(*ident, IJ_OP_NORMAL, now - 900, now - 5);
    *ident += 2u;
}

static void late_events(int64_t now) {
    if (now == tonight_at(22 * HOUR_S)) (void)ij_add_receipt(FOREVER_OPEN, IJ_OP_OPEN, now - 300, 0);
    if (now == tonight_at(23 * HOUR_S)) {
        ij_receipt_of(LATE_OPEN)->status = IJ_OP_NORMAL;
        ij_receipt_of(LATE_OPEN)->complete_utc = now - 30;
    }
    if (now == tonight_at(23 * HOUR_S + 30 * MINUTE_S)) {
        ij_receipt_t *receipt = ij_receipt_of(BACKDATED_OPEN);
        receipt->status = IJ_OP_NORMAL;
        receipt->complete_utc = receipt->create_utc + 600;
    }
    if (now == tonight_at(25 * HOUR_S)) (void)ij_add_receipt(LATE_VOID, IJ_OP_DELETED, now - 600, 0);
}

static void t_a_running_night_keeps_the_mark_close_and_counts_late_receipts(ctest_t *t) {
    uint32_t ident = NEW_RECEIPT;
    int64_t backdated_before = 0, taken = 0;
    bool behind = false, backwards = false;
    const sales_night_t *record;
    CHECK(t, cold_start_until(ONE_PERIOD_LATER));
    record = sales_night(ij_sales(), BACKDATED_NIGHT);
    if (record != NULL) backdated_before = record->bar_cents + record->door_cents;
    for (int64_t now = tonight_at(20 * HOUR_S + 30 * MINUTE_S); now < tonight_at(27 * HOUR_S); now += SALE_EVERY_S) {
        late_events(now);
        if (now < tonight_at(26 * HOUR_S)) sell_pair(&ident, now);
        (void)ij_ticks(now, now + SALE_EVERY_S);
        if (sales_taken_up_to(ij_sales()) < taken) backwards = true;
        taken = sales_taken_up_to(ij_sales());
        if (now >= tonight_at(21 * HOUR_S) && now < tonight_at(26 * HOUR_S) &&
            taken < now + SALE_EVERY_S - RUNNING_LAG_S) {
            behind = true;
        }
    }
    CHECK(t, !behind);
    CHECK(t, !backwards);
    (void)ij_ticks(ij_night_end(TONIGHT), ij_night_end(TONIGHT) + 40 * MINUTE_S);
    CHECK_EQ_U64(t, final_nights(IJ_FIRST_DAY, TONIGHT), IJ_WEEK_NIGHTS + 1);
    CHECK_EQ_U64(t, sales_receipt(ij_sales(), LATE_OPEN)->night, TONIGHT);
    CHECK_EQ_U64(t, sales_receipt(ij_sales(), BACKDATED_OPEN)->status, SALES_STATUS_COMPLETE);
    CHECK_EQ_U64(t, sales_receipt(ij_sales(), FOREVER_OPEN)->status, SALES_STATUS_OPEN);
    record = sales_night(ij_sales(), BACKDATED_NIGHT);
    CHECK(t, record != NULL && record->bar_cents + record->door_cents > backdated_before);
    CHECK_EQ_U64(t, sales_night(ij_sales(), TONIGHT)->receipts, ident - NEW_RECEIPT + 1u);
    CHECK_EQ_U64(t, sales_night(ij_sales(), TONIGHT)->voided, 1);
    CHECK_EQ_U64(t, sales_night(ij_sales(), IJ_FIRST_DAY)->open, OPEN_PER_NIGHT - 1);
    CHECK_EQ_U64(t, ij_receipt_mismatches(), 0);
    CHECK(t, ij_quiet());
}

static bool sync_slice_is_zero(void) {
    const unsigned char *bytes = (const unsigned char *)ij_sync();
    for (size_t index = 0; index < sizeof(icash_slice_t); index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static bool watch_after_restart(int64_t from_utc, int64_t to_utc, int64_t floor_utc) {
    bool steady = true;
    for (int64_t now = from_utc; now < to_utc; now += SAMPLE_S) {
        (void)ij_ticks(now, now + SAMPLE_S);
        if (sales_taken_up_to(ij_sales()) < floor_utc) steady = false;
        if (final_nights(IJ_FIRST_DAY, LAST_NIGHT - 1) != IJ_WEEK_NIGHTS - 1) steady = false;
        floor_utc = sales_taken_up_to(ij_sales());
    }
    return steady;
}

static void t_after_a_restart_the_mark_neither_jumps_back_nor_sticks(ctest_t *t) {
    int64_t before;
    uint32_t details;
    CHECK(t, cold_start_until(ONE_PERIOD_LATER));
    before = sales_taken_up_to(ij_sales());
    details = ij_pos.served[IJ_M_RECEIPT];
    CHECK(t, before > 0);
    CHECK(t, ij_restart());
    CHECK(t, sync_slice_is_zero());
    CHECK_EQ_I64(t, sales_taken_up_to(ij_sales()), before);
    CHECK_EQ_U64(t, final_nights(IJ_FIRST_DAY, LAST_NIGHT - 1), IJ_WEEK_NIGHTS - 1);
    CHECK(t, watch_after_restart(ONE_PERIOD_LATER, ONE_PERIOD_LATER + HOUR_S, before));
    CHECK(t, sales_taken_up_to(ij_sales()) >= before + HOUR_S - 2 * ICASH_RECEIPTS_IDLE_S);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_RECEIPT], details);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_LOGIN], 2);
    CHECK_EQ_U64(t, ij_receipt_mismatches(), 0);
    CHECK(t, ij_quiet());
}

static void t_a_restart_in_the_middle_of_the_first_pull_still_ends_final(ctest_t *t) {
    CHECK(t, cold_start_until(HALF_WAY));
    CHECK_EQ_I64(t, sales_taken_up_to(ij_sales()), 0);
    CHECK(t, ij_pos.served[IJ_M_RECEIPT] < WEEK_COMPLETE);
    CHECK(t, ij_restart());
    (void)ij_ticks(HALF_WAY, HALF_WAY + 20 * MINUTE_S);
    CHECK_EQ_U64(t, final_nights(IJ_FIRST_DAY, LAST_NIGHT - 1), IJ_WEEK_NIGHTS - 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_RECEIPT], WEEK_COMPLETE);
    CHECK_EQ_U64(t, ij_receipt_mismatches(), 0);
    check_week_counts(t);
    CHECK(t, ij_quiet());
}

CTEST_SUITE("icjoint_week",
            {"a_cold_start_bigger_than_the_queue_is_final_one_period_later",
             t_a_cold_start_bigger_than_the_queue_is_final_one_period_later},
            {"receipts_open_for_ever_do_not_hold_back_the_nights", t_receipts_open_for_ever_do_not_hold_back_the_nights},
            {"a_running_night_keeps_the_mark_close_and_counts_late_receipts",
             t_a_running_night_keeps_the_mark_close_and_counts_late_receipts},
            {"after_a_restart_the_mark_neither_jumps_back_nor_sticks",
             t_after_a_restart_the_mark_neither_jumps_back_nor_sticks},
            {"a_restart_in_the_middle_of_the_first_pull_still_ends_final",
             t_a_restart_in_the_middle_of_the_first_pull_still_ends_final})
