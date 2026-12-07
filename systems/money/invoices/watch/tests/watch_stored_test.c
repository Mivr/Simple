#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/watch/tests/watch_bench.h"

enum { STRAY_SEQ = 777, ALL_BITS = 0xFF, LAST = WATCH_INVOICES_CAP };

static watch_raises kept;
static watch_raises world_raises;
static _Alignas(8) unsigned char packed[64];

static uint32_t outputs(void) {
    return evtest_output_count(&bench_kit()->bench);
}

static void keep(void) {
    memcpy(&kept, watch_bench_raises(), sizeof kept);
}

static bool same_as_kept(void) {
    return memcmp(&kept, watch_bench_raises(), sizeof kept) == 0;
}

static evtest_rc fold_refused(uint32_t invoice) {
    invoices_raise_refused refused;
    memset(&refused, 0, sizeof refused);
    refused.kind = INVOICES_NOTIFY_UNPAID;
    memcpy(refused.subject, &invoice, sizeof invoice);
    return watch_bench_fold(INVOICES_RAISE_REFUSED, &refused, sizeof refused, true);
}

static evtest_rc fold_raise_with_high_byte(void) {
    notify_raise raise = {.kind = INVOICES_NOTIFY_UNPAID, .title_bytes = 4, .night = 0, .amount_cents = 1};
    raise.subject[0] = 1;
    raise.subject[INVOICES_SUBJECT_BYTES - 1u] = 1;
    memcpy(packed, &raise, sizeof raise);
    memcpy(packed + sizeof raise, "Odd!", 4);
    return watch_bench_fold(MONEY_FOREIGN_NOTIFY_RAISE, packed, sizeof raise + 4u, true);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_U64(test, bench_overdue(), 2);
    CHECK_EQ_U64(test, bench_tick_open(BENCH_NOW_S), 1);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S + 60), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_rejected(INVOICES_NOTIFY_UNPAID, 2), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_fold_raise(INVOICES_NOTIFY_UNPAID, 9), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_fold_raise(INVOICES_NOTIFY_UNPAID, LAST + 1u), EVTEST_OK);
    CHECK_EQ_I64(test, fold_refused(5), EVTEST_OK);
    keep();
    CHECK_EQ_I64(test, evtest_kit_refold(bench_kit()), EVTEST_OK);
    CHECK(test, same_as_kept());
    CHECK(test, watch_raised(watch_bench_raises(), 1));
    CHECK(test, watch_waiting(watch_bench_raises(), 9));
    CHECK_EQ_U64(test, watch_bench_raises()->n_ignored, 1);
}

static bool preset_full_book(void) {
    memset(&world_raises, ALL_BITS, sizeof world_raises.raised);
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        world_raises.pending[slot] = (watch_pending){.seq = slot + 1u, .invoice = slot + 1u,
                                                     .kind = INVOICES_NOTIFY_UNPAID, .used = 1};
    }
    world_raises.n_ignored = 0;
    world_raises.n_pending_full = 0;
    return bench_preset_raises(&world_raises) == EVTEST_OK;
}

static bool fold_strays(void) {
    bool folded = watch_bench_fold_raise(INVOICES_NOTIFY_UNPAID, 0) == EVTEST_OK;
    folded = watch_bench_fold_raise(INVOICES_NOTIFY_UNPAID, LAST + 1u) == EVTEST_OK && folded;
    folded = fold_raise_with_high_byte() == EVTEST_OK && folded;
    folded = watch_bench_opened(INVOICES_NOTIFY_UNPAID, UINT32_MAX) == EVTEST_OK && folded;
    folded = watch_bench_rejected(INVOICES_NOTIFY_UNPAID, 0) == EVTEST_OK && folded;
    folded = fold_refused(LAST + 1u) == EVTEST_OK && folded;
    return watch_bench_opened(BENCH_OTHER_KIND, 1) == EVTEST_OK && folded;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK(test, preset_full_book());
    keep();
    CHECK(test, fold_strays());
    CHECK_EQ_U64(test, watch_bench_raises()->n_ignored, 6);
    kept.n_ignored = 6;
    CHECK(test, same_as_kept());
    CHECK_EQ_I64(test, watch_bench_fold_raise(INVOICES_NOTIFY_UNPAID, LAST), EVTEST_OK);
    CHECK_EQ_U64(test, watch_bench_raises()->n_pending_full, 1);
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
}

static void t_counts_on_a_stored_maximum_saturate(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK(test, preset_full_book());
    world_raises.n_ignored = UINT32_MAX;
    world_raises.n_pending_full = UINT32_MAX;
    CHECK_EQ_I64(test, bench_preset_raises(&world_raises), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_fold_raise(INVOICES_NOTIFY_UNPAID, 0), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_fold_raise(INVOICES_NOTIFY_UNPAID, LAST), EVTEST_OK);
    CHECK_EQ_U64(test, watch_bench_raises()->n_ignored, UINT32_MAX);
    CHECK_EQ_U64(test, watch_bench_raises()->n_pending_full, UINT32_MAX);
}

static void t_a_stored_pending_of_a_bad_pair_answers_no_refusal(ctest_t *test) {
    CHECK(test, watch_bench_open());
    memset(&world_raises, 0, sizeof world_raises);
    world_raises.pending[3] = (watch_pending){.seq = STRAY_SEQ, .invoice = 0, .kind = INVOICES_NOTIFY_UNPAID, .used = 1};
    world_raises.pending[4] = (watch_pending){.seq = STRAY_SEQ + 1u, .invoice = 5, .kind = BENCH_OTHER_KIND, .used = 1};
    world_raises.pending[5] = (watch_pending){.seq = STRAY_SEQ + 2u, .invoice = LAST + 1u,
                                              .kind = INVOICES_NOTIFY_UNPAID, .used = 7};
    CHECK_EQ_I64(test, bench_preset_raises(&world_raises), EVTEST_OK);
    for (uint64_t seq = STRAY_SEQ; seq <= STRAY_SEQ + 2u; seq++) {
        CHECK_EQ_I64(test, watch_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
        CHECK_EQ_U64(test, outputs(), 0);
    }
}

static void t_a_stored_record_count_past_the_cap_keeps_the_scan_inside(ctest_t *test) {
    money_invoices_slice *slice;
    CHECK(test, watch_bench_open());
    slice = bench_world_invoices();
    bench_put_overdue(slice, LAST);
    slice->n_records = UINT32_MAX;
    CHECK_EQ_I64(test, bench_preset_invoices(), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(LAST));
    CHECK(test, watch_bench_titled("Unpaid invoice #8192"));
}

static void t_a_stored_number_slot_past_the_pool_titles_by_id(ctest_t *test) {
    money_invoices_slice *slice;
    CHECK(test, watch_bench_open());
    slice = bench_world_invoices();
    bench_put_overdue(slice, 1);
    slice->records[0].text[MONEY_INVOICES_SLOT_NUMBER] =
        (money_invoices_text){.offset = MONEY_INVOICES_POOL_BYTES - 2u, .length = 9, .capacity = 9};
    bench_put_overdue(slice, 2);
    slice->records[1].text[MONEY_INVOICES_SLOT_NUMBER] =
        (money_invoices_text){.offset = UINT32_MAX, .length = UINT16_MAX, .capacity = UINT16_MAX};
    CHECK_EQ_I64(test, bench_preset_invoices(), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, watch_bench_titled("Unpaid invoice #1"));
    CHECK(test, bench_open_raised());
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S + 1), EVTEST_OK);
    CHECK(test, watch_bench_titled("Unpaid invoice #2"));
}

static bool preset_number(uint32_t invoice, const char *number, uint16_t length) {
    money_invoices_slice *slice = bench_world_invoices();
    uint32_t offset = slice->text_used;
    bench_put_overdue(slice, invoice);
    memcpy(slice->pool + offset, number, length);
    slice->records[invoice - 1u].text[MONEY_INVOICES_SLOT_NUMBER] =
        (money_invoices_text){.offset = offset, .length = length, .capacity = length};
    slice->text_used = offset + length;
    return bench_preset_invoices() == EVTEST_OK;
}

static void t_a_number_not_printable_raises_nothing_in_that_tick(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK(test, preset_number(1, "47\x01", 3));
    CHECK(test, preset_number(2, "48", 2));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK(test, preset_number(1, "\xC3\x28", 2));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK(test, preset_number(1, "4\0007", 3));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK(test, preset_number(1, "\x7F", 1));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK(test, preset_number(1, "49", 2));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, watch_bench_titled("Unpaid invoice 49"));
}

static void t_a_number_ending_in_zero_bytes_is_titled_before_them(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK(test, preset_number(1, "47\0\0", 4));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, watch_bench_titled("Unpaid invoice 47"));
}

static void t_a_pending_of_another_kind_does_not_hold_the_invoice(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    memset(&world_raises, 0, sizeof world_raises);
    world_raises.pending[0] = (watch_pending){.seq = STRAY_SEQ, .invoice = 1, .kind = BENCH_OTHER_KIND, .used = 1};
    CHECK_EQ_I64(test, bench_preset_raises(&world_raises), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

static void t_a_pending_of_seq_zero_holds_but_answers_no_refusal(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    memset(&world_raises, 0, sizeof world_raises);
    world_raises.pending[0] = (watch_pending){.seq = 0, .invoice = 1, .kind = INVOICES_NOTIFY_UNPAID, .used = 1};
    CHECK_EQ_I64(test, bench_preset_raises(&world_raises), EVTEST_OK);
    CHECK(test, watch_waiting(watch_bench_raises(), 1));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK_EQ_I64(test, watch_bench_refusal(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
}

CTEST_SUITE("watch_stored",
            {"refold_gives_the_same_state", t_refold_gives_the_same_state},
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"counts_on_a_stored_maximum_saturate", t_counts_on_a_stored_maximum_saturate},
            {"a_stored_pending_of_a_bad_pair_answers_no_refusal", t_a_stored_pending_of_a_bad_pair_answers_no_refusal},
            {"a_stored_record_count_past_the_cap_keeps_the_scan_inside",
             t_a_stored_record_count_past_the_cap_keeps_the_scan_inside},
            {"a_stored_number_slot_past_the_pool_titles_by_id", t_a_stored_number_slot_past_the_pool_titles_by_id},
            {"a_number_not_printable_raises_nothing_in_that_tick", t_a_number_not_printable_raises_nothing_in_that_tick},
            {"a_number_ending_in_zero_bytes_is_titled_before_them",
             t_a_number_ending_in_zero_bytes_is_titled_before_them},
            {"a_pending_of_another_kind_does_not_hold_the_invoice",
             t_a_pending_of_another_kind_does_not_hold_the_invoice},
            {"a_pending_of_seq_zero_holds_but_answers_no_refusal", t_a_pending_of_seq_zero_holds_but_answers_no_refusal})
