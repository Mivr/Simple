#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

static money_invoices_slice replayed;

static bool add_file_at(uint32_t seed, int64_t days_ago) {
    money_invoices_bench_time(BENCH_NOW_S - days_ago * BENCH_DAY_S);
    return bench_add_file(seed, seed) == EVTEST_OK;
}

static bool read_invoice(uint32_t invoice, const bench_words *words) {
    invoices_reading_set reading = bench_reading(invoice, bench_today() - 30, bench_today() - 2);
    reading.review = bench_bit(MONEY_INVOICES_FIELD_VAT);
    return bench_read(&reading, words) == EVTEST_OK;
}

static bool correct_and_mark(void) {
    invoices_corrected correction = bench_correction(2, bench_bit(INVOICES_FIELD_SUPPLIER) | bench_bit(INVOICES_FIELD_IBAN) |
                                                            bench_bit(MONEY_INVOICES_FIELD_GROSS));
    bench_words given = {bench_supplier_cyrillic, NULL, NULL, NULL, NULL, NULL, bench_iban_other};
    correction.gross_cents = 51000;
    return bench_correct(&correction, &given) == EVTEST_OK && money_invoices_bench_mark(3, "a second scan") == EVTEST_OK;
}

static bool payments(void) {
    return bench_pay(1, INVOICES_PAID_BY_REQUEST, 1, NULL) == EVTEST_OK &&
           bench_pay(2, INVOICES_PAID_BY_LEDGER, 1, NULL) == EVTEST_OK &&
           bench_pay(1, INVOICES_PAID_ELSEWHERE, 0, "owner card.") == EVTEST_OK &&
           bench_pay(2, INVOICES_PAID_BY_NONE, 0, NULL) == EVTEST_OK &&
           bench_pay(2, INVOICES_PAID_BY_LEDGER, 1, NULL) == EVTEST_OK;
}

static bool refusals(void) {
    return bench_reject(3) == EVTEST_OK && money_invoices_bench_text(9, INVOICES_FIELD_NUMBER, bench_number) == EVTEST_OK &&
           money_invoices_bench_mark(9, "ghost") == EVTEST_OK;
}

static bool files_and_readings(void) {
    bench_words words = bench_words_all();
    bench_words other = bench_words_all();
    other.eik = bench_eik_other;
    other.number = "INV-2026-0042";
    return add_file_at(1, 20) && add_file_at(2, 21) && add_file_at(3, 22) && add_file_at(4, 23) &&
           read_invoice(1, &words) && read_invoice(2, &other) && read_invoice(3, &words) &&
           money_invoices_bench_outcome(4, INVOICES_SKIPPED, "a payroll list") == EVTEST_OK;
}

static bool mixed_history(void) {
    if (!money_invoices_bench_open()) return false;
    memset(&replayed, 0, sizeof replayed);
    return files_and_readings() && correct_and_mark() && payments() && refusals();
}

static void t_replaying_every_fact_rebuilds_the_slice(ctest_t *test) {
    CHECK(test, mixed_history());
    CHECK(test, bench_logged() > 15);
    money_invoices_bench_replay_into(&replayed);
    CHECK_EQ_MEM(test, &replayed, sizeof replayed, bench_slice(), sizeof replayed);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 3);
    CHECK_EQ_U64(test, bench_slice()->n_refused, 0);
}

static void t_the_history_ends_where_the_facts_left_it(ctest_t *test) {
    money_invoices_link live = {.request_status = MONEY_INVOICES_REQUEST_REQUESTED, .entry_live = 1};
    CHECK(test, mixed_history());
    CHECK_EQ_U64(test, money_invoices_state_of(bench_slice(), 3), INVOICES_NOT_INVOICE);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_slice(), 4), INVOICES_SKIPPED);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &live), INVOICES_PAY_PAID);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 2, &live), INVOICES_PAY_PAID);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 2, INVOICES_FIELD_SUPPLIER), bench_supplier_cyrillic));
    CHECK(test, bench_is(money_invoices_iban_of(bench_slice(), 2), bench_iban_other));
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PERSON_NOTE), "owner card."));
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 3, INVOICES_FIELD_PERSON_NOTE), "a second scan"));
    CHECK_EQ_U64(test, money_invoices_twin(bench_slice(), 1), 0);
    CHECK_EQ_U64(test, bench_slice()->n_ibans, 2);
}

static void t_the_kit_refolds_the_same_history(ctest_t *test) {
    static money_invoices_slice live;
    CHECK(test, mixed_history());
    memcpy(&live, bench_slice(), sizeof live);
    CHECK(test, money_invoices_bench_refold());
    CHECK_EQ_MEM(test, bench_slice(), sizeof live, &live, sizeof live);
}

CTEST_SUITE("money_invoices_replay",
    {"replaying_every_fact_rebuilds_the_slice", t_replaying_every_fact_rebuilds_the_slice},
    {"the_history_ends_where_the_facts_left_it", t_the_history_ends_where_the_facts_left_it},
    {"the_kit_refolds_the_same_history", t_the_kit_refolds_the_same_history})
