#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static invfx_world_t g_world;
static ev_t g_out[INVFX_FACTS_CAP];

static void reset_with_files(uint32_t files) {
    uint32_t seed;
    memset(&g_world, 0, sizeof g_world);
    for (seed = 1; seed <= files; seed++) (void)invfx_add(&g_world, seed);
}

static invoices_reading_t good(void) {
    invfx_words_t words = invfx_words();
    invoices_reading_t reading = invfx_reading(1, invfx_today() - 10, invfx_today() + 4);
    return invfx_worded(&reading, &words);
}

static invoices_reading_t not_read(uint8_t outcome) {
    invoices_reading_t reading;
    memset(&reading, 0, sizeof reading);
    reading.invoice = 1;
    reading.outcome = outcome;
    reading.note_len = 12;
    return reading;
}

static unsigned put(const invoices_reading_t *reading) {
    return invfx_run(&g_world, INVOICES_PUT_READING, reading, sizeof *reading, g_out);
}

static bool refused(const invoices_reading_t *reading, uint8_t reason) {
    return invfx_refused(put(reading), g_out, reason);
}

static void t_a_read_invoice_stores_its_values_and_texts(ctest_t *test) {
    invoices_reading_t reading = good();
    invfx_words_t words = invfx_words();
    const invoices_record_t *record;
    reset_with_files(1);
    reading.review = (uint16_t)(1u << (INVOICES_FIELD_GROSS - 1u));
    reading.flags = INVOICES_FLAG_CLAUDE;
    reading.confidence[INVOICES_FIELD_GROSS - 1u] = 41;
    CHECK(test, invfx_answered(put(&reading), g_out, INVOICES_READING_SET));
    record = invoices_record(&g_world.slice, 1);
    CHECK_EQ_U64(test, record->reader_state, INVOICES_READ);
    CHECK_EQ_U64(test, record->review, reading.review);
    CHECK_EQ_U64(test, record->flags, INVOICES_FLAG_CLAUDE);
    CHECK_EQ_U64(test, record->confidence[INVOICES_FIELD_GROSS - 1u], 41);
    CHECK_EQ_I64(test, record->gross_cents, INVFX_GROSS);
    CHECK_EQ_U64(test, record->pending, INVOICES_MASK_CODES);
    CHECK(test, invfx_send_words(&g_world, 1, &words));
    CHECK_EQ_U64(test, record->pending, 0);
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_SUPPLIER), invfx_supplier));
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_NUMBER), invfx_number));
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_VAT_NO), invfx_vat_no));
    CHECK(test, invfx_is(invoices_code(&g_world.slice, 1, INVOICES_FIELD_EIK), invfx_eik));
    CHECK(test, invfx_is(invoices_code(&g_world.slice, 1, INVOICES_FIELD_IBAN), invfx_iban));
    CHECK(test, invfx_is(invoices_code(&g_world.slice, 1, INVOICES_FIELD_BIC), invfx_bic));
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 1), INVOICES_READ);
}

static void t_every_other_outcome_needs_only_a_reason(ctest_t *test) {
    uint8_t outcome;
    for (outcome = INVOICES_UNREADABLE; outcome <= INVOICES_SKIPPED; outcome++) {
        invoices_reading_t reading = not_read(outcome);
        reading.flags = INVOICES_FLAG_CLAUDE;
        reset_with_files(1);
        CHECK(test, invfx_answered(put(&reading), g_out, INVOICES_READING_SET));
        CHECK_EQ_U64(test, invoices_state(&g_world.slice, 1), outcome);
        CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->flags, INVOICES_FLAG_CLAUDE);
        CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_READER_NOTE, "blank scan 1"));
        CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_READER_NOTE), "blank scan 1"));
    }
}

static void t_a_reading_that_is_not_read_carries_no_values(ctest_t *test) {
    invoices_reading_t reading;
    reset_with_files(1);
    reading = not_read(INVOICES_UNREADABLE), reading.issued_day = invfx_today();
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_UNREADABLE), reading.gross_cents = 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_SKIPPED), reading.currency = INVOICES_CURRENCY_EUR;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_SKIPPED), reading.kind = INVOICES_KIND_INVOICE;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_SKIPPED), reading.method = INVOICES_METHOD_CASH;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_NOT_INVOICE), reading.codes = 2;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_NOT_INVOICE), reading.review = 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_NOT_INVOICE), reading.confidence[3] = 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_NOT_INVOICE), reading.supplier_len = 3;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_NOT_INVOICE), reading.number_len = 3;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_NOT_INVOICE), reading.vat_no_len = 4;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_NOT_INVOICE), reading.flags = INVOICES_FLAG_PRINTED_PAID;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_NOT_INVOICE), reading.note_len = 0;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_NOT_INVOICE), reading.note_len = 161;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = not_read(INVOICES_NOT_INVOICE), reading.note_len = 160;
    CHECK(test, invfx_answered(put(&reading), g_out, INVOICES_READING_SET));
}

static void t_a_read_reading_refuses_each_bad_field(ctest_t *test) {
    invoices_reading_t reading;
    reset_with_files(1);
    reading = good(), reading.invoice = 0;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.outcome = INVOICES_NEW;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.outcome = 6;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.fields = 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.person = 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.decided_utc = 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.kind = 0;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.kind = 5;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.method = 5;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.flags = 4;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.currency = 1000;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.confidence[15] = 101;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.supplier_len = 121;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.number_len = 33;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.vat_no_len = 3;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.vat_no_len = 15;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.note_len = 161;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.codes = 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->reader_state, INVOICES_NEW);
}

static void t_dates_amounts_and_unknown_records_in_check_order(ctest_t *test) {
    invoices_reading_t reading;
    reset_with_files(1);
    reading = good(), reading.issued_day = INVOICES_DAY_MIN - 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_DATE));
    reading = good(), reading.due_day = INVOICES_DAY_MAX + 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_DATE));
    reading = good(), reading.tax_day = -1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_DATE));
    reading = good(), reading.net_cents = INVOICES_AMOUNT_MAX_CENTS + 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_AMOUNT));
    reading = good(), reading.gross_cents = -INVOICES_AMOUNT_MAX_CENTS - 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_AMOUNT));
    reading = good(), reading.invoice = 2;
    CHECK(test, refused(&reading, INVOICES_REJECT_UNKNOWN));
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).invoice, 2);
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).command, INVOICES_PUT_READING);
}

static void t_the_first_failure_wins(ctest_t *test) {
    invoices_reading_t reading;
    reset_with_files(1);
    reading = good(), reading.kind = 0, reading.issued_day = 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_FIELD));
    reading = good(), reading.issued_day = 1, reading.vat_cents = INVOICES_AMOUNT_MAX_CENTS + 1;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_DATE));
    reading = good(), reading.vat_cents = INVOICES_AMOUNT_MAX_CENTS + 1, reading.invoice = 9;
    CHECK(test, refused(&reading, INVOICES_REJECT_BAD_AMOUNT));
    reading = good(), reading.gross_cents = INVOICES_AMOUNT_MAX_CENTS, reading.net_cents = -INVOICES_AMOUNT_MAX_CENTS;
    CHECK(test, invfx_answered(put(&reading), g_out, INVOICES_READING_SET));
}

static void t_a_retry_produces_nothing_and_a_change_is_already_read(ctest_t *test) {
    invoices_reading_t reading = good(), changed;
    reset_with_files(1);
    CHECK(test, invfx_answered(put(&reading), g_out, INVOICES_READING_SET));
    CHECK_EQ_U64(test, put(&reading), 0);
    reading.supplier_len = 3;
    CHECK_EQ_U64(test, put(&reading), 0);
    changed = good(), changed.gross_cents = 100;
    CHECK(test, refused(&changed, INVOICES_REJECT_ALREADY_READ));
    changed = good(), changed.flags = INVOICES_FLAG_CLAUDE;
    CHECK(test, refused(&changed, INVOICES_REJECT_ALREADY_READ));
    changed = good(), changed.review = 4;
    CHECK(test, refused(&changed, INVOICES_REJECT_ALREADY_READ));
    changed = good(), changed.confidence[0] = 3;
    CHECK(test, refused(&changed, INVOICES_REJECT_ALREADY_READ));
    changed = not_read(INVOICES_NOT_INVOICE);
    CHECK(test, refused(&changed, INVOICES_REJECT_ALREADY_READ));
}

static void t_reader_not_an_invoice_stays_unreadable_and_skipped_read_again(ctest_t *test) {
    invoices_reading_t reading = not_read(INVOICES_NOT_INVOICE), later = good();
    reset_with_files(1);
    CHECK(test, invfx_answered(put(&reading), g_out, INVOICES_READING_SET));
    CHECK_EQ_U64(test, put(&reading), 0);
    CHECK(test, refused(&later, INVOICES_REJECT_ALREADY_READ));
    reset_with_files(1);
    reading = not_read(INVOICES_UNREADABLE);
    CHECK(test, invfx_answered(put(&reading), g_out, INVOICES_READING_SET));
    reading = not_read(INVOICES_SKIPPED);
    CHECK(test, invfx_answered(put(&reading), g_out, INVOICES_READING_SET));
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 1), INVOICES_SKIPPED);
    CHECK(test, invfx_answered(put(&later), g_out, INVOICES_READING_SET));
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 1), INVOICES_READ);
}

static void t_a_person_decided_record_refuses_readings(ctest_t *test) {
    invoices_reading_t reading = good();
    invoices_reading_t correction = invfx_correction(1, (uint16_t)(1u << (INVOICES_FIELD_GROSS - 1u)));
    invoices_mark_t verdict = invfx_mark(2, 5);
    reset_with_files(2);
    correction.gross_cents = 500;
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_CORRECT, &correction, sizeof correction, g_out), g_out,
                               INVOICES_CORRECTED));
    CHECK(test, refused(&reading, INVOICES_REJECT_PERSON_DECIDED));
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_MARK, &verdict, sizeof verdict, g_out), g_out,
                               INVOICES_MARKED));
    reading = not_read(INVOICES_SKIPPED), reading.invoice = 2;
    CHECK(test, refused(&reading, INVOICES_REJECT_PERSON_DECIDED));
}

CTEST_SUITE("invoices_reading",
    {"a_read_invoice_stores_its_values_and_texts", t_a_read_invoice_stores_its_values_and_texts},
    {"every_other_outcome_needs_only_a_reason", t_every_other_outcome_needs_only_a_reason},
    {"a_reading_that_is_not_read_carries_no_values", t_a_reading_that_is_not_read_carries_no_values},
    {"a_read_reading_refuses_each_bad_field", t_a_read_reading_refuses_each_bad_field},
    {"dates_amounts_and_unknown_records_in_check_order", t_dates_amounts_and_unknown_records_in_check_order},
    {"the_first_failure_wins", t_the_first_failure_wins},
    {"a_retry_produces_nothing_and_a_change_is_already_read",
     t_a_retry_produces_nothing_and_a_change_is_already_read},
    {"reader_not_an_invoice_stays_unreadable_and_skipped_read_again",
     t_reader_not_an_invoice_stays_unreadable_and_skipped_read_again},
    {"a_person_decided_record_refuses_readings", t_a_person_decided_record_refuses_readings})
