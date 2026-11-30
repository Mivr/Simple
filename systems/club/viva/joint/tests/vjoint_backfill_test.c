#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/joint/tests/vjoint.h"

enum { NIGHT_NUMBERS = 100, OPENING_CALLS = 9, WEEK_SALES_CALLS = 7, SETTLED_AT = VJ_NOW + 4 * VJ_HOUR };

static int32_t first_night(void) { return eutime_night(VJ_FIRST_NIGHT_NOON, CLUB_UTC_OFFSET_S); }

static int32_t last_night(void) { return first_night() + VJ_WEEK_NIGHTS - 1; }

static int64_t night_start(int32_t night) { return eutime_night_start_utc(night, CLUB_UTC_OFFSET_S); }

static uint32_t sale_number(int32_t night_offset, uint32_t position) {
    return VJ_FIRST_SALE + (uint32_t)night_offset * NIGHT_NUMBERS + position;
}

static bool cold_start(void) {
    if (!vj_open()) return false;
    vj_seed_week();
    vj_seed_wallets();
    vj_seed_payees();
    (void)vj_ticks(VJ_NOW, VJ_NOW + 2 * VJ_MINUTE);
    return true;
}

static size_t passes_between(int64_t from_utc, int64_t to_utc, int64_t window_from_utc) {
    size_t passes = 0;
    for (size_t index = 0; index < vj_n_calls(); index++) {
        const vj_call_t *call = vj_call(index);
        if (call->built && call->path == VJ_PATH_SALES && call->from_utc == window_from_utc &&
            call->at_utc >= from_utc && call->at_utc < to_utc) {
            passes++;
        }
    }
    return passes;
}

static void t_a_cold_start_backfills_the_week_from_the_configured_start(ctest_t *test) {
    const vj_call_t *opening;
    CHECK(test, cold_start());
    opening = vj_call(2);
    CHECK(test, vj_call(0) != NULL && vj_call(0)->path == VJ_PATH_WALLETS);
    CHECK(test, vj_call(1) != NULL && vj_call(1)->path == VJ_PATH_PAYEES);
    CHECK(test, opening != NULL && opening->path == VJ_PATH_SALES);
    CHECK_EQ_I64(test, opening->from_utc, VJ_FIRST_NIGHT_NOON);
    CHECK_EQ_I64(test, opening->to_utc, VJ_FIRST_NIGHT_NOON + VIVA_WINDOW_MIN_S);
    CHECK_EQ_U64(test, vj_exchanges_between(VJ_PATH_SALES, VJ_NOW, VJ_NOW + VJ_HOUR), WEEK_SALES_CALLS);
    CHECK_EQ_U64(test, vj_exchanges_between(VJ_PATH_OTHER, VJ_NOW, VJ_NOW + VJ_HOUR), OPENING_CALLS);
    CHECK_EQ_U64(test, vj_refused_between(VIVA_OP_ACCOUNT_TXNS, VJ_NOW, VJ_NOW + VJ_HOUR), 1);
    CHECK_EQ_I64(test, cardpay_taken_up_to(vj_cardpay()), night_start(last_night()));
    for (int32_t night = first_night(); night < last_night(); night++) {
        CHECK(test, cardpay_night_final(vj_cardpay(), night));
    }
    CHECK(test, !cardpay_night_final(vj_cardpay(), last_night()));
    CHECK(test, cardpay_night(vj_cardpay(), last_night()) == NULL);
    CHECK_EQ_U64(test, vj_sale_mismatches(first_night(), last_night() - 1), 0);
    CHECK_EQ_U64(test, vj_night_mismatches(first_night(), last_night() - 1), 0);
    CHECK_EQ_U64(test, vj_sync()->skipped, 1);
    CHECK(test, vj_quiet());
}

static size_t config_windows(void) {
    size_t windows = 0;
    for (size_t index = 0; index < vj_n_calls(); index++) {
        const vj_call_t *call = vj_call(index);
        if (call->built && call->path == VJ_PATH_SALES && call->to_utc - call->from_utc == VIVA_WINDOW_MIN_S) {
            windows++;
        }
    }
    return windows;
}

static void t_the_config_start_is_put_first_and_only_once(ctest_t *test) {
    CHECK(test, cold_start());
    CHECK_EQ_U64(test, vj_facts_of(CARDPAY_TAKEN_UP_TO), 3);
    CHECK(test, vj_fact_index(CARDPAY_TAKEN_UP_TO) < vj_fact_index(CARDPAY_SALE_SET));
    (void)vj_ticks(VJ_NOW + 2 * VJ_MINUTE, VJ_NOW + 3 * VJ_HOUR);
    CHECK_EQ_U64(test, vj_facts_of(CARDPAY_TAKEN_UP_TO), 3);
    CHECK_EQ_U64(test, config_windows(), 1);
    CHECK(test, vj_quiet());
}

static void t_a_restart_reads_on_from_the_stored_mark(ctest_t *test) {
    size_t calls;
    size_t marks;
    const vj_call_t *sales;
    CHECK(test, cold_start());
    calls = vj_n_calls();
    marks = vj_facts_of(CARDPAY_TAKEN_UP_TO);
    CHECK(test, vj_restart());
    CHECK_EQ_I64(test, cardpay_taken_up_to(vj_cardpay()), night_start(last_night()));
    CHECK_EQ_U64(test, vj_sync()->op, VIVA_OP_NONE);
    (void)vj_ticks(VJ_NOW + 3 * VJ_MINUTE, VJ_NOW + 4 * VJ_MINUTE);
    sales = vj_call(calls + 2u);
    CHECK(test, vj_call(calls) != NULL && vj_call(calls)->path == VJ_PATH_WALLETS);
    CHECK(test, vj_call(calls + 1u) != NULL && vj_call(calls + 1u)->path == VJ_PATH_PAYEES);
    CHECK(test, sales != NULL && sales->path == VJ_PATH_SALES);
    CHECK_EQ_I64(test, sales->from_utc, night_start(last_night()));
    CHECK_EQ_U64(test, vj_refused_between(VIVA_OP_ACCOUNT_TXNS, VJ_NOW + 3 * VJ_MINUTE, VJ_NOW + 4 * VJ_MINUTE), 1);
    CHECK_EQ_U64(test, vj_facts_of(CARDPAY_TAKEN_UP_TO), marks);
    CHECK_EQ_U64(test, vj_sale_mismatches(first_night(), last_night()), 0);
    CHECK_EQ_U64(test, vj_night_mismatches(first_night(), last_night()), 0);
    CHECK(test, vj_quiet());
}

static void t_the_open_night_is_re_read_every_half_hour_until_it_settles(ctest_t *test) {
    uint32_t late = sale_number(VJ_WEEK_NIGHTS - 1, 2);
    uint32_t settled = sale_number(VJ_WEEK_NIGHTS - 2, 1);
    CHECK(test, cold_start());
    vj_sale_of(late)->status = 'X';
    (void)vj_ticks(VJ_NOW + 2 * VJ_MINUTE, VJ_NOW + 32 * VJ_MINUTE);
    CHECK_EQ_U64(test, vj_mirrored(late)->status, CARDPAY_STATUS_CANCELLED);
    (void)vj_ticks(VJ_NOW + 32 * VJ_MINUTE, SETTLED_AT - 2 * VJ_MINUTE);
    CHECK_EQ_U64(test, passes_between(VJ_NOW + VJ_HOUR, VJ_NOW + 3 * VJ_HOUR, night_start(last_night())), 4);
    CHECK(test, !cardpay_night_final(vj_cardpay(), last_night()));
    (void)vj_ticks(SETTLED_AT - 2 * VJ_MINUTE, SETTLED_AT + VJ_MINUTE);
    CHECK(test, cardpay_night_final(vj_cardpay(), last_night()));
    CHECK_EQ_I64(test, cardpay_taken_up_to(vj_cardpay()), night_start(last_night() + 1));
    vj_sale_of(settled)->status = 'R';
    (void)vj_ticks(SETTLED_AT + VJ_MINUTE, SETTLED_AT + 2 * VJ_HOUR);
    CHECK_EQ_U64(test, vj_mirrored(settled)->status, CARDPAY_STATUS_FINISHED);
    CHECK_EQ_I64(test, vj_last_exchange(VJ_PATH_SALES)->from_utc, night_start(last_night() + 1));
    CHECK_EQ_U64(test, vj_sale_mismatches(last_night(), last_night()), 0);
    CHECK_EQ_U64(test, vj_night_mismatches(last_night(), last_night()), 0);
    CHECK(test, vj_quiet());
}

CTEST_SUITE("vjoint_backfill",
            {"a_cold_start_backfills_the_week_from_the_configured_start",
             t_a_cold_start_backfills_the_week_from_the_configured_start},
            {"the_config_start_is_put_first_and_only_once", t_the_config_start_is_put_first_and_only_once},
            {"a_restart_reads_on_from_the_stored_mark", t_a_restart_reads_on_from_the_stored_mark},
            {"the_open_night_is_re_read_every_half_hour_until_it_settles",
             t_the_open_night_is_re_read_every_half_hour_until_it_settles})
