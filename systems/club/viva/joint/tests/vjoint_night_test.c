#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/joint/tests/vjoint.h"

enum {
    NIGHT_FIRST_SALE = 80001,
    NIGHT_SALES = 16,
    DOORS_AFTER_NOON_S = 10 * VJ_HOUR,
    OPEN_FOR_S = 7 * VJ_HOUR,
    BEHIND_MAX_S = VIVA_RUNNING_S + 10,
    REFUNDED_POSITION = 4,
    FAILED_POSITION = 8,
    REFUND_AT = VJ_NOW + 11 * VJ_HOUR,
    MORNING = VJ_NOW + 18 * VJ_HOUR,
    LATE_CHANGE_AT = VJ_NOW + 25 * VJ_HOUR,
    SETTLED_AT = VJ_NOW + 28 * VJ_HOUR
};

static int64_t g_clock;

static int32_t the_night(void) { return eutime_night(VJ_NOW, CLUB_UTC_OFFSET_S); }

static int64_t night_start(int32_t night) { return eutime_night_start_utc(night, CLUB_UTC_OFFSET_S); }

static void run_to(int64_t until_utc) {
    while (g_clock < until_utc) {
        (void)vj_tick(g_clock);
        g_clock += VJ_STEP;
    }
}

static bool open_night(void) {
    int64_t doors = night_start(the_night()) + DOORS_AFTER_NOON_S;
    if (!vj_open()) return false;
    vj_config_set("VIVA_SALES_FROM", "2026-12-10");
    vj_seed_night(the_night(), NIGHT_FIRST_SALE, NIGHT_SALES);
    vj_seed_wallets();
    vj_seed_payees();
    g_clock = VJ_NOW;
    return vj_cal_night(doors, doors + OPEN_FOR_S);
}

static size_t passes_between(int64_t from_utc, int64_t to_utc) {
    size_t passes = 0;
    for (size_t index = 0; index < vj_n_calls(); index++) {
        const vj_call_t *call = vj_call(index);
        if (call->built && call->path == VJ_PATH_SALES && call->from_utc == night_start(the_night()) &&
            call->at_utc >= from_utc && call->at_utc < to_utc) {
            passes++;
        }
    }
    return passes;
}

static void t_a_running_night_is_mirrored_within_five_minutes(ctest_t *test) {
    size_t behind = 0;
    CHECK(test, open_night());
    for (uint32_t position = 0; position < NIGHT_SALES; position++) {
        const vj_sale_t *sale = vj_sale_of(NIGHT_FIRST_SALE + position);
        run_to(sale->ins_utc + BEHIND_MAX_S);
        if (vj_mirrored(sale->number) == NULL) behind++;
    }
    CHECK_EQ_U64(test, behind, 0);
    CHECK_EQ_I64(test, cardpay_taken_up_to(vj_cardpay()), night_start(the_night()));
    CHECK(test, passes_between(VJ_NOW + 9 * VJ_HOUR, VJ_NOW + 11 * VJ_HOUR) >= 23);
    CHECK(test, passes_between(VJ_NOW + 9 * VJ_HOUR, VJ_NOW + 11 * VJ_HOUR) <= 25);
    CHECK_EQ_U64(test, vj_sale_mismatches(the_night(), the_night()), 0);
    CHECK_EQ_U64(test, vj_night_mismatches(the_night(), the_night()), 0);
    CHECK(test, vj_quiet());
}

static void t_a_refund_appears_as_a_status_change_in_a_re_read(ctest_t *test) {
    vj_sale_t *refunded;
    int64_t before;
    size_t facts;
    CHECK(test, open_night());
    refunded = vj_sale_of(NIGHT_FIRST_SALE + REFUNDED_POSITION);
    run_to(REFUND_AT);
    CHECK_EQ_U64(test, vj_mirrored(refunded->number)->status, CARDPAY_STATUS_FINISHED);
    before = cardpay_night(vj_cardpay(), the_night())->amount_cents;
    facts = vj_facts_of(CARDPAY_SALE_SET);
    refunded->status = 'R';
    run_to(REFUND_AT + BEHIND_MAX_S);
    CHECK_EQ_U64(test, vj_mirrored(refunded->number)->status, CARDPAY_STATUS_REFUNDED);
    CHECK_EQ_I64(test, cardpay_night(vj_cardpay(), the_night())->amount_cents, before - refunded->amount_cents);
    CHECK_EQ_U64(test, vj_facts_of(CARDPAY_SALE_SET), facts + 1u);
    CHECK_EQ_U64(test, vj_night_mismatches(the_night(), the_night()), 0);
    CHECK(test, vj_quiet());
}

static void t_an_idle_morning_re_reads_every_half_hour_and_writes_nothing(ctest_t *test) {
    size_t facts;
    CHECK(test, open_night());
    run_to(MORNING);
    facts = vj_facts_of(CARDPAY_SALE_SET);
    run_to(MORNING + 2 * VJ_HOUR);
    CHECK_EQ_U64(test, passes_between(MORNING, MORNING + 2 * VJ_HOUR), 4);
    CHECK_EQ_U64(test, vj_exchanges_between(VJ_PATH_SALES, MORNING, MORNING + 2 * VJ_HOUR), 4);
    CHECK_EQ_U64(test, vj_facts_of(CARDPAY_SALE_SET), facts);
    CHECK(test, !cardpay_night_final(vj_cardpay(), the_night()));
    CHECK(test, vj_quiet());
}

static void t_a_late_failure_is_caught_before_the_night_turns_final(ctest_t *test) {
    vj_sale_t *failed;
    CHECK(test, open_night());
    failed = vj_sale_of(NIGHT_FIRST_SALE + FAILED_POSITION);
    run_to(LATE_CHANGE_AT);
    failed->status = 'E';
    run_to(LATE_CHANGE_AT + VIVA_IDLE_S + VJ_MINUTE);
    CHECK_EQ_U64(test, vj_mirrored(failed->number)->status, CARDPAY_STATUS_ERROR);
    CHECK(test, !cardpay_night_final(vj_cardpay(), the_night()));
    run_to(SETTLED_AT + 2 * VJ_MINUTE);
    CHECK(test, cardpay_night_final(vj_cardpay(), the_night()));
    CHECK_EQ_I64(test, cardpay_taken_up_to(vj_cardpay()), night_start(the_night() + 1));
    CHECK_EQ_U64(test, vj_sale_mismatches(the_night(), the_night()), 0);
    CHECK_EQ_U64(test, vj_night_mismatches(the_night(), the_night()), 0);
    CHECK(test, vj_quiet());
}

CTEST_SUITE("vjoint_night",
            {"a_running_night_is_mirrored_within_five_minutes", t_a_running_night_is_mirrored_within_five_minutes},
            {"a_refund_appears_as_a_status_change_in_a_re_read", t_a_refund_appears_as_a_status_change_in_a_re_read},
            {"an_idle_morning_re_reads_every_half_hour_and_writes_nothing",
             t_an_idle_morning_re_reads_every_half_hour_and_writes_nothing},
            {"a_late_failure_is_caught_before_the_night_turns_final",
             t_a_late_failure_is_caught_before_the_night_turns_final})
