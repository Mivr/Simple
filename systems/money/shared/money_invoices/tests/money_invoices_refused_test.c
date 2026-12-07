#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

static money_invoices_slice kept;

static evtest_rc step_file(uint32_t invoice) {
    invoices_file_added file = bench_file(invoice, invoice);
    bench_tail tail = bench_tail_of(bench_path, bench_drive_id, NULL, NULL);
    return bench_step_tail(INVOICES_FILE_ADDED, &file, sizeof file, &tail);
}

static evtest_rc step_reading(uint32_t invoice) {
    invoices_reading_set reading = bench_reading(invoice, bench_today(), 0);
    bench_words words = bench_words_all();
    bench_tail tail = bench_reading_tail(&words);
    bench_fill_reading(&reading, &words);
    return bench_step_tail(INVOICES_READING_SET, &reading, sizeof reading, &tail);
}

static evtest_rc step_correction(uint32_t invoice) {
    invoices_corrected correction = bench_correction(invoice, bench_bit(MONEY_INVOICES_FIELD_NET));
    bench_tail tail = bench_tail_of(NULL, NULL, NULL, NULL);
    correction.net_cents = 77;
    return bench_step_tail(INVOICES_CORRECTED, &correction, sizeof correction, &tail);
}

static evtest_rc step_text(uint32_t invoice) {
    invoices_text_set made = bench_text_set(invoice, INVOICES_FIELD_READER_NOTE, "late scan");
    bench_tail tail = bench_tail_of("late scan", NULL, NULL, NULL);
    return bench_step_tail(INVOICES_TEXT_SET, &made, sizeof made, &tail);
}

static evtest_rc step_mark(uint32_t invoice) {
    invoices_marked marked = bench_marked(invoice, "twice");
    bench_tail tail = bench_tail_of("twice", NULL, NULL, NULL);
    return bench_step_tail(INVOICES_MARKED, &marked, sizeof marked, &tail);
}

static evtest_rc step_payment(uint32_t invoice) {
    invoices_payment_set payment = bench_payment(invoice, INVOICES_PAID_BY_REQUEST, 12);
    bench_tail tail = bench_tail_of(NULL, NULL, NULL, NULL);
    return bench_step_tail(INVOICES_PAYMENT_SET, &payment, sizeof payment, &tail);
}

static evtest_rc step_rejection(uint32_t invoice) {
    invoices_rejected rejected = bench_rejection(invoice);
    bench_tail tail = bench_tail_of(NULL, NULL, NULL, NULL);
    return bench_step_tail(INVOICES_REJECTED, &rejected, sizeof rejected, &tail);
}

static void t_a_refused_step_still_copies_the_fact(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    money_invoices_bench_refusing(true);
    CHECK_EQ_I64(test, step_file(1), EVTEST_REFUSED);
    CHECK_EQ_U64(test, bench_slice()->n_records, 1);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->reader_state, INVOICES_NEW);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PATH), bench_path));
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 0);
}

static void t_a_refused_reading_step_still_copies_the_fact(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, step_file(1), EVTEST_OK);
    money_invoices_bench_refusing(true);
    CHECK_EQ_I64(test, step_reading(1), EVTEST_REFUSED);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->reader_state, INVOICES_READ);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_SUPPLIER), bench_supplier));
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_IBAN), money_invoices_bench_iban));
}

static void t_a_refused_correction_step_still_copies_the_fact(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, step_file(1), EVTEST_OK);
    money_invoices_bench_refusing(true);
    CHECK_EQ_I64(test, step_correction(1), EVTEST_REFUSED);
    CHECK_EQ_I64(test, money_invoices_record_of(bench_slice(), 1)->net_cents, 77);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_slice(), 1), INVOICES_READ);
}

static void t_a_refused_text_step_still_copies_the_fact(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, step_file(1), EVTEST_OK);
    money_invoices_bench_refusing(true);
    CHECK_EQ_I64(test, step_text(1), EVTEST_REFUSED);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_READER_NOTE), "late scan"));
}

static void t_a_refused_mark_step_still_copies_the_fact(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, step_file(1), EVTEST_OK);
    money_invoices_bench_refusing(true);
    CHECK_EQ_I64(test, step_mark(1), EVTEST_REFUSED);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_slice(), 1), INVOICES_NOT_INVOICE);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PERSON_NOTE), "twice"));
}

static void t_a_refused_payment_step_still_copies_the_fact(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, step_file(1), EVTEST_OK);
    money_invoices_bench_refusing(true);
    CHECK_EQ_I64(test, step_payment(1), EVTEST_REFUSED);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->paid_by, INVOICES_PAID_BY_REQUEST);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->paid_ref, 12);
}

static void t_a_refused_rejection_step_still_copies_the_fact(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    money_invoices_bench_refusing(true);
    CHECK_EQ_I64(test, step_rejection(1), EVTEST_REFUSED);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 1);
}

static void t_a_refused_step_changes_only_what_the_fact_carries(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    money_invoices_bench_refusing(true);
    CHECK_EQ_I64(test, step_file(1), EVTEST_REFUSED);
    money_invoices_bench_refusing(false);
    memcpy(&kept, bench_slice(), sizeof kept);
    CHECK_EQ_I64(test, step_file(1), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_slice(), sizeof kept, &kept, sizeof kept);
}

static void t_a_step_that_is_not_refused_copies_the_fact(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, step_file(1), EVTEST_OK);
    CHECK_EQ_I64(test, step_payment(1), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->paid_ref, 12);
}

static void t_a_refused_step_leaves_a_state_that_refolds_the_same(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    money_invoices_bench_refusing(true);
    CHECK_EQ_I64(test, step_file(1), EVTEST_REFUSED);
    CHECK_EQ_I64(test, step_reading(1), EVTEST_REFUSED);
    CHECK_EQ_I64(test, step_mark(1), EVTEST_REFUSED);
    memcpy(&kept, bench_slice(), sizeof kept);
    CHECK(test, money_invoices_bench_refold());
    CHECK_EQ_MEM(test, bench_slice(), sizeof kept, &kept, sizeof kept);
}

CTEST_SUITE("money_invoices_refused",
    {"a_refused_step_still_copies_the_fact", t_a_refused_step_still_copies_the_fact},
    {"a_refused_reading_step_still_copies_the_fact", t_a_refused_reading_step_still_copies_the_fact},
    {"a_refused_correction_step_still_copies_the_fact", t_a_refused_correction_step_still_copies_the_fact},
    {"a_refused_text_step_still_copies_the_fact", t_a_refused_text_step_still_copies_the_fact},
    {"a_refused_mark_step_still_copies_the_fact", t_a_refused_mark_step_still_copies_the_fact},
    {"a_refused_payment_step_still_copies_the_fact", t_a_refused_payment_step_still_copies_the_fact},
    {"a_refused_rejection_step_still_copies_the_fact", t_a_refused_rejection_step_still_copies_the_fact},
    {"a_refused_step_changes_only_what_the_fact_carries", t_a_refused_step_changes_only_what_the_fact_carries},
    {"a_step_that_is_not_refused_copies_the_fact", t_a_step_that_is_not_refused_copies_the_fact},
    {"a_refused_step_leaves_a_state_that_refolds_the_same", t_a_refused_step_leaves_a_state_that_refolds_the_same})
