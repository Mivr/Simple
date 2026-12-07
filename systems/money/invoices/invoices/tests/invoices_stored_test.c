#include <limits.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices/tests/invoices_bench.h"
#include "systems/money/invoices/invoices/tests/invoices_direct.h"

enum { SUPPLIER = 1u << (INVOICES_FIELD_SUPPLIER - 1), GROSS = 1u << (MONEY_INVOICES_FIELD_GROSS - 1) };

static bench_record record;

static void fold_extreme_reading(uint32_t invoice) {
    invoices_reading_set made = {.invoice = invoice, .issued_day = INT32_MIN, .tax_day = INT32_MAX, .due_day = -1,
                                 .net_cents = INT32_MIN, .vat_cents = INT32_MAX, .gross_cents = INT32_MIN,
                                 .currency = UINT16_MAX, .review = UINT16_MAX, .outcome = UINT8_MAX, .kind = UINT8_MAX,
                                 .method = UINT8_MAX, .flags = UINT8_MAX};
    bench_parts parts = {.kind = INVOICES_READING_SET, .fixed = &made, .fixed_bytes = sizeof made};
    memset(made.confidence, UINT8_MAX, sizeof made.confidence);
    invoices_bench_pack(&parts, &record);
    (void)invoices_bench_fold(&record);
}

static void t_a_huge_record_count_is_full_and_bounded(ctest_t *test) {
    bench_reading reading = bench_read_of(INVOICES_ID_MAX);
    CHECK(test, bench_open_direct());
    direct_invoices()->n_records = UINT32_MAX;
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 0);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_FULL);
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_READING_SET), 1);
    reading.reading.invoice = INVOICES_ID_MAX + 1u;
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bench_files_answer().invoice, 0);
    CHECK_EQ_U64(test, invoices_bench_rejected().invoice, INVOICES_ID_MAX + 1u);
}

static void t_a_text_pool_past_its_end_gives_no_room(ctest_t *test) {
    CHECK(test, bench_open_direct());
    direct_invoices()->text_used = UINT32_MAX;
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 0);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_TEXTS_FULL);
}

static void t_garbled_text_references_give_no_slot_room(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, SUPPLIER);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    direct_invoices()->records[0].text[MONEY_INVOICES_SLOT_SUPPLIER] =
        (money_invoices_text){.offset = UINT32_MAX, .length = UINT16_MAX, .capacity = UINT16_MAX};
    direct_invoices()->text_used = MONEY_INVOICES_POOL_BYTES - 3u;
    correction.supplier = "Velvet";
    CHECK_EQ_U64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_TEXTS_FULL);
    correction.supplier = "Vel";
    CHECK_EQ_U64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_CORRECTED), 1);
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_SUPPLIER), "Vel"));
    CHECK_EQ_U64(test, bench_invoices()->n_refused, 0);
}

static void t_a_huge_iban_count_is_bounded(ctest_t *test) {
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    direct_invoices()->n_ibans = UINT32_MAX;
    CHECK_EQ_U64(test, bench_add_read(2), 2);
    CHECK_EQ_U64(test, bench_files_answer().flags, INVOICES_FILES_IBANS_FULL);
    CHECK_EQ_U64(test, money_invoices_code(bench_invoices(), 2, INVOICES_FIELD_IBAN).len, 0);
}

static void t_a_stored_link_to_a_huge_reference_is_dead(ctest_t *test) {
    invoices_link_payment link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 0, 0);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    direct_invoices()->records[0].paid_by = INVOICES_PAID_BY_LEDGER;
    direct_invoices()->records[0].paid_ref = UINT32_MAX;
    CHECK_EQ_U64(test, bench_send_unlink(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_list_answer().entry, 0);
    CHECK_EQ_U64(test, bench_list_answer().pay_before, INVOICES_PAY_UNPAID);
    direct_invoices()->records[0].paid_by = INVOICES_PAID_BY_REQUEST;
    link.entry = bench_ledger_entry(LEDGER_SHARED_OUT, 0);
    CHECK_EQ_U64(test, bench_send_link(&link, ""), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_PAYMENT_SET), 1);
}

static void t_a_stored_paid_by_out_of_range_is_not_live(ctest_t *test) {
    invoices_link_payment link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 0, 0);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    direct_invoices()->records[0].paid_by = UINT8_MAX;
    CHECK_EQ_U64(test, bench_send_mark(1, "odd"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_LINKED);
    link.entry = bench_ledger_entry(LEDGER_SHARED_OUT, 0);
    CHECK_EQ_U64(test, bench_send_link(&link, ""), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_PAYMENT_SET), 1);
}

static void t_shared_counts_past_their_caps_are_bounded(ctest_t *test) {
    invoices_link_payment link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, LEDGER_SHARED_ENTRIES_CAP + 1u, 0);
    invoices_set_payment set = {.invoice = 1, .reference = MONEY_BANK_REQUESTS_CAP + 1u, .person = BENCH_PERSON,
                                .paid_by = INVOICES_PAID_BY_REQUEST};
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    bench_ledger_image()->n_entries = UINT32_MAX;
    bench_bank_image()->n_requests = UINT32_MAX;
    CHECK(test, bench_push());
    CHECK_EQ_U64(test, bench_send_link(&link, ""), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bench_send_set(&set, ""), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_UNKNOWN);
}

static void t_extreme_stored_readings_fold_before_requests(ctest_t *test) {
    static bench_correction correction;
    static bench_reading reading;
    correction = bench_correction_of(1, GROSS);
    reading = bench_read_of(2);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    CHECK_EQ_U64(test, invoices_bench_add_file(2), 2);
    fold_extreme_reading(1);
    fold_extreme_reading(2);
    correction.correct.gross_cents = INVOICES_AMOUNT_MAX_CENTS;
    CHECK_EQ_U64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_CORRECTED), 1);
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_READING_SET), 1);
    CHECK_EQ_U64(test, bench_send_mark(2, "after all"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_MARKED), 1);
}

CTEST_SUITE("invoices_stored",
    {"a_huge_record_count_is_full_and_bounded", t_a_huge_record_count_is_full_and_bounded},
    {"a_text_pool_past_its_end_gives_no_room", t_a_text_pool_past_its_end_gives_no_room},
    {"garbled_text_references_give_no_slot_room", t_garbled_text_references_give_no_slot_room},
    {"a_huge_iban_count_is_bounded", t_a_huge_iban_count_is_bounded},
    {"a_stored_link_to_a_huge_reference_is_dead", t_a_stored_link_to_a_huge_reference_is_dead},
    {"a_stored_paid_by_out_of_range_is_not_live", t_a_stored_paid_by_out_of_range_is_not_live},
    {"shared_counts_past_their_caps_are_bounded", t_shared_counts_past_their_caps_are_bounded},
    {"extreme_stored_readings_fold_before_requests", t_extreme_stored_readings_fold_before_requests})
