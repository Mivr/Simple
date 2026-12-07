#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/payreq/tests/payreq_bench.h"

enum { LATER_S = BENCH_NOW_S + 2 * BENCH_DAY_S, PACKED_BYTES = 256, STRAY_SEQ = 777 };

static payreq_state kept_state;
static payreq_raises world_raises;
static payreq_reasons world_reasons;

static void keep_state(void) {
    memcpy(&kept_state.raises, payreq_bench_raises(), sizeof kept_state.raises);
    memcpy(&kept_state.reasons, bench_reasons(), sizeof kept_state.reasons);
}

static bool state_kept(void) {
    return memcmp(&kept_state.raises, payreq_bench_raises(), sizeof kept_state.raises) == 0 &&
           memcmp(&kept_state.reasons, bench_reasons(), sizeof kept_state.reasons) == 0;
}

static evtest_rc fold_reason(uint32_t request, const char *text) {
    static _Alignas(8) unsigned char packed[PACKED_BYTES];
    bank_payreq_reason_set reason = {.request = request, .text_bytes = (uint16_t)strlen(text), .reserved = 0};
    memcpy(packed, &reason, sizeof reason);
    memcpy(packed + sizeof reason, text, reason.text_bytes);
    return payreq_bench_fold(BANK_PAYREQ_REASON_SET, packed, (uint32_t)sizeof reason + reason.text_bytes, true);
}

static bool preset_night(int32_t night, int64_t viva_cents, int64_t card_cents) {
    money_bank_bank *bank = bench_world_bank();
    bench_put_viva(bank, night, viva_cents);
    bench_put_fiscal(payreq_bench_sales(), night, card_cents);
    bench_take_up_to(bank, payreq_bench_sales(), bench_night_start(bench_tonight(BENCH_NOW_S)));
    return bench_preset_bank() == EVTEST_OK && bench_preset_sales() == EVTEST_OK;
}

static bool quiet_tick(int64_t now_s) {
    return payreq_bench_tick(now_s) == EVTEST_OK && evtest_output_count(&payreq_bench_kit()->bench) == 0;
}

static evtest_rc deliver_refusal(uint64_t origin_seq) {
    ev_step_refused refusal = {.at_seq = 40, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .kind = 9, .emit_kind = 9, .origin_system = BENCH_SYSTEM};
    evtest_event event = {.kind = EV_KIND_STEP_REFUSED, .len = sizeof refusal, .payload = &refusal,
                          .time_us = bench_us(LATER_S), .stored = true};
    return evtest_kit_deliver(payreq_bench_kit(), &event);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 2);
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + 60), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_rejected(BANK_NOTIFY_PAYMENT_OVERDUE, 2), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_fold_raise(BANK_NOTIFY_CARD_GAP, PAYREQ_NIGHT_FIRST + 9u), EVTEST_OK);
    CHECK_EQ_I64(test, fold_reason(2, "Changed reason"), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_cancel(2, false), EVTEST_OK);
    keep_state();
    CHECK_EQ_I64(test, evtest_kit_refold(payreq_bench_kit()), EVTEST_OK);
    CHECK(test, state_kept());
    CHECK(test, payreq_raised(payreq_bench_raises(), BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK(test, payreq_waiting(payreq_bench_raises(), BANK_NOTIFY_CARD_GAP, PAYREQ_NIGHT_FIRST + 9u));
    CHECK(test, payreq_bench_is(payreq_reason_of(bench_reasons(), bench_bank(), 2), "Changed reason"));
}

static bool fill_pending(void) {
    for (uint32_t subject = 1; subject <= PAYREQ_PENDING_CAP; subject++) {
        if (payreq_bench_fold_raise(BANK_NOTIFY_PAYMENT_OVERDUE, subject) != EVTEST_OK) return false;
    }
    memset(&world_reasons, 0, sizeof world_reasons);
    world_reasons.used = PAYREQ_REASON_POOL_BYTES;
    return evtest_kit_preset(payreq_bench_kit(), "bank.payreq_reasons", &world_reasons, sizeof world_reasons) == EVTEST_OK;
}

static bool fold_strays(void) {
    bool folded = payreq_bench_fold_raise(BANK_NOTIFY_PAYMENT_OVERDUE, 0) == EVTEST_OK;
    folded = payreq_bench_fold_raise(BANK_NOTIFY_PAYMENT_OVERDUE, PAYREQ_REQUESTS_CAP + 1u) == EVTEST_OK && folded;
    folded = payreq_bench_fold_raise(BANK_NOTIFY_CARD_GAP, PAYREQ_NIGHT_LAST + 1u) == EVTEST_OK && folded;
    folded = bench_opened(BANK_NOTIFY_CARD_GAP, UINT32_MAX) == EVTEST_OK && folded;
    folded = payreq_bench_rejected(BANK_NOTIFY_CARD_GAP, PAYREQ_NIGHT_FIRST - 1u) == EVTEST_OK && folded;
    return fold_reason(PAYREQ_REQUESTS_CAP + 1u, "Stray") == EVTEST_OK && folded;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK(test, fill_pending());
    keep_state();
    CHECK(test, fold_strays());
    CHECK_EQ_U64(test, payreq_bench_raises()->n_ignored, 5);
    CHECK_EQ_U64(test, bench_reasons()->n_refused, 1);
    kept_state.raises.n_ignored = 5;
    kept_state.reasons.n_refused = 1;
    CHECK(test, state_kept());
    CHECK_EQ_I64(test, fold_reason(1, "No room"), EVTEST_OK);
    CHECK(test, payreq_reason_missing(bench_reasons(), bench_bank(), 1));
    CHECK_EQ_U64(test, bench_reasons()->used, PAYREQ_REASON_POOL_BYTES);
}

static bool saturated_gap_raised(int32_t night) {
    notify_raise raise;
    core_str_t title;
    if (payreq_bench_tick(BENCH_NOW_S) != EVTEST_OK || !bench_raised(&raise, &title)) return false;
    if (!payreq_bench_raised_about(BANK_NOTIFY_CARD_GAP, (uint32_t)night) || raise.amount_cents != INT64_MAX) return false;
    return bench_opened(BANK_NOTIFY_CARD_GAP, (uint32_t)night) == EVTEST_OK && quiet_tick(BENCH_NOW_S + 60);
}

static void t_gap_on_a_stored_viva_amount_past_the_limit_is_refused(ctest_t *test) {
    int32_t night = bench_tonight(BENCH_NOW_S) - 5;
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_night(night, INT64_MAX, -1));
    CHECK(test, preset_night(night + 1, INT64_MIN, 1));
    CHECK(test, saturated_gap_raised(night));
}

static void t_gap_on_a_stored_card_total_past_the_limit_is_refused(ctest_t *test) {
    int32_t night = bench_tonight(BENCH_NOW_S) - 5;
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_night(night, 1, INT64_MIN));
    CHECK(test, preset_night(night + 1, -2, INT64_MAX));
    CHECK(test, saturated_gap_raised(night));
}

static void t_a_stored_pending_of_a_bad_pair_answers_no_refusal(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    memset(&world_raises, 0, sizeof world_raises);
    world_raises.pending[3] = (payreq_pending){.seq = STRAY_SEQ, .subject = 0, .kind = BANK_NOTIFY_PAYMENT_OVERDUE,
                                               .used = 1};
    world_raises.pending[4] = (payreq_pending){.seq = STRAY_SEQ + 1u, .subject = 5, .kind = 0x0D01, .used = 1};
    CHECK_EQ_I64(test, evtest_kit_preset(payreq_bench_kit(), "bank.payreq_raises", &world_raises, sizeof world_raises),
                 EVTEST_OK);
    CHECK_EQ_I64(test, deliver_refusal(STRAY_SEQ), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, deliver_refusal(STRAY_SEQ + 1u), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
}

static void t_a_stored_reason_slot_past_the_pool_shows_no_text(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    memset(&world_reasons, 0, sizeof world_reasons);
    world_reasons.slot[0] = (payreq_reason_slot){.offset = PAYREQ_REASON_POOL_BYTES - 2u, .len = 9, .held = 1};
    world_reasons.slot[1] = (payreq_reason_slot){.offset = UINT32_MAX, .len = 9, .held = 1};
    world_reasons.slot[2] = (payreq_reason_slot){.offset = 0, .len = UINT16_MAX, .held = 1};
    world_reasons.slot[3] = (payreq_reason_slot){.offset = 0, .len = 4, .held = 0xFF};
    CHECK_EQ_I64(test, evtest_kit_preset(payreq_bench_kit(), "bank.payreq_reasons", &world_reasons, sizeof world_reasons),
                 EVTEST_OK);
    for (uint32_t request = 1; request <= 3; request++) {
        CHECK_EQ_U64(test, payreq_reason_of(bench_reasons(), bench_bank(), request).len, 0);
        CHECK(test, payreq_reason_missing(bench_reasons(), bench_bank(), request));
    }
    CHECK_EQ_U64(test, payreq_reason_of(bench_reasons(), bench_bank(), 4).len, 0);
}

static void t_a_stored_request_count_past_the_cap_keeps_the_walk_inside(ctest_t *test) {
    money_bank_bank *bank;
    CHECK(test, payreq_bench_open());
    bank = bench_world_bank();
    bench_put_request(bank, PAYREQ_REQUESTS_CAP, MONEY_BANK_REQUESTED);
    bank->request[PAYREQ_REQUESTS_CAP - 1u].amount_cents = INT32_MIN;
    bank->n_requests = UINT32_MAX;
    CHECK_EQ_I64(test, bench_preset_bank(), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, PAYREQ_REQUESTS_CAP));
}

CTEST_SUITE("payreq_stored",
            {"refold_gives_the_same_state", t_refold_gives_the_same_state},
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"gap_on_a_stored_viva_amount_past_the_limit_is_refused",
             t_gap_on_a_stored_viva_amount_past_the_limit_is_refused},
            {"gap_on_a_stored_card_total_past_the_limit_is_refused",
             t_gap_on_a_stored_card_total_past_the_limit_is_refused},
            {"a_stored_pending_of_a_bad_pair_answers_no_refusal", t_a_stored_pending_of_a_bad_pair_answers_no_refusal},
            {"a_stored_reason_slot_past_the_pool_shows_no_text", t_a_stored_reason_slot_past_the_pool_shows_no_text},
            {"a_stored_request_count_past_the_cap_keeps_the_walk_inside",
             t_a_stored_request_count_past_the_cap_keeps_the_walk_inside})
