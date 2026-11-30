#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static invfx_world_t g_world;
static ev_t g_out[INVFX_FACTS_CAP];

static uint16_t bit(uint8_t field) {
    return (uint16_t)(1u << (field - 1u));
}

static void reset_with_invoice(void) {
    memset(&g_world, 0, sizeof g_world);
    (void)invfx_invoice(&g_world, 1, invfx_today() - 10, invfx_today() + 4);
}

static const invoices_record_t *record(void) {
    return invoices_record(&g_world.slice, 1);
}

static unsigned correct(const invoices_reading_t *correction) {
    return invfx_run(&g_world, INVOICES_CORRECT, correction, sizeof *correction, g_out);
}

static bool corrected(const invoices_reading_t *correction) {
    return invfx_answered(correct(correction), g_out, INVOICES_CORRECTED);
}

static bool refused(const invoices_reading_t *correction, uint8_t reason) {
    return invfx_refused(correct(correction), g_out, reason);
}

static void t_a_number_field_is_set_and_cleared(ctest_t *test) {
    invoices_reading_t correction = invfx_correction(1, bit(INVOICES_FIELD_GROSS));
    reset_with_invoice();
    correction.gross_cents = 50000;
    CHECK(test, corrected(&correction));
    CHECK_EQ_I64(test, record()->gross_cents, 50000);
    CHECK_EQ_I64(test, record()->net_cents, INVFX_NET);
    CHECK_EQ_U64(test, record()->corrected, bit(INVOICES_FIELD_GROSS));
    CHECK_EQ_U64(test, record()->verdict, INVOICES_VERDICT_INVOICE);
    CHECK_EQ_U64(test, record()->decided_by, INVFX_PERSON);
    CHECK_EQ_I64(test, record()->decided_utc, INVFX_NOW_UTC);
    correction.gross_cents = 0;
    CHECK(test, corrected(&correction));
    CHECK_EQ_I64(test, record()->gross_cents, 0);
    correction = invfx_correction(1, bit(INVOICES_FIELD_DUE));
    CHECK(test, corrected(&correction));
    CHECK_EQ_I64(test, record()->due_day, 0);
}

static void t_a_text_field_is_set_and_cleared(ctest_t *test) {
    invoices_reading_t correction = invfx_correction(1, bit(INVOICES_FIELD_SUPPLIER));
    reset_with_invoice();
    correction.supplier_len = (uint8_t)strlen(invfx_supplier_cyrillic);
    CHECK(test, corrected(&correction));
    CHECK(test, invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_SUPPLIER));
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_SUPPLIER, invfx_supplier_cyrillic));
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_SUPPLIER), invfx_supplier_cyrillic));
    correction.supplier_len = 0;
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, invoices_text(&g_world.texts, 1, INVOICES_FIELD_SUPPLIER).len, 0);
    CHECK(test, !invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_SUPPLIER));
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_NUMBER), invfx_number));
}

static void t_a_code_field_is_expected_with_its_bit_and_cleared_without(ctest_t *test) {
    invoices_reading_t correction = invfx_correction(1, bit(INVOICES_FIELD_EIK));
    reset_with_invoice();
    correction.codes = bit(INVOICES_FIELD_EIK);
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, record()->pending, bit(INVOICES_FIELD_EIK));
    CHECK_EQ_U64(test, invoices_code(&g_world.slice, 1, INVOICES_FIELD_EIK).len, 0);
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_EIK, invfx_eik_other));
    CHECK(test, invfx_is(invoices_code(&g_world.slice, 1, INVOICES_FIELD_EIK), invfx_eik_other));
    CHECK_EQ_U64(test, record()->pending, 0);
    correction = invfx_correction(1, bit(INVOICES_FIELD_IBAN) | bit(INVOICES_FIELD_BIC));
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, record()->pending, 0);
    CHECK_EQ_U64(test, record()->iban, 0);
    CHECK_EQ_U64(test, invoices_code(&g_world.slice, 1, INVOICES_FIELD_BIC).len, 0);
    CHECK_EQ_U64(test, g_world.slice.n_ibans, 1);
}

static void t_paid_on_document_sets_its_flag_and_keeps_claude(ctest_t *test) {
    invoices_reading_t correction = invfx_correction(2, bit(INVOICES_FIELD_PRINTED_PAID));
    invoices_reading_t reading = invfx_reading(2, invfx_today(), 0);
    invfx_words_t words = invfx_words();
    reset_with_invoice();
    reading.flags = INVOICES_FLAG_CLAUDE;
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
    CHECK(test, invfx_read(&g_world, &reading, &words));
    correction.flags = INVOICES_FLAG_PRINTED_PAID;
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 2)->flags, INVOICES_FLAG_PRINTED_PAID | INVOICES_FLAG_CLAUDE);
    correction.flags = 0;
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 2)->flags, INVOICES_FLAG_CLAUDE);
}

static void t_a_correction_clears_exactly_its_review_bits(ctest_t *test) {
    invoices_reading_t reading = invfx_reading(2, invfx_today(), 0);
    invoices_reading_t correction = invfx_correction(2, bit(INVOICES_FIELD_GROSS) | bit(INVOICES_FIELD_NET));
    invfx_words_t words = invfx_words();
    reset_with_invoice();
    reading.review = (uint16_t)(bit(INVOICES_FIELD_GROSS) | bit(INVOICES_FIELD_EIK));
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
    CHECK(test, invfx_read(&g_world, &reading, &words));
    correction.gross_cents = INVFX_GROSS;
    correction.net_cents = INVFX_NET;
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 2)->review, bit(INVOICES_FIELD_EIK));
    CHECK_EQ_U64(test, correct(&correction), 0);
}

static void t_equal_numbers_on_a_corrected_record_change_nothing(ctest_t *test) {
    invoices_reading_t correction = invfx_correction(1, bit(INVOICES_FIELD_GROSS) | bit(INVOICES_FIELD_CURRENCY));
    invoices_reading_t text = invfx_correction(1, bit(INVOICES_FIELD_NUMBER));
    reset_with_invoice();
    correction.gross_cents = INVFX_GROSS;
    correction.currency = INVOICES_CURRENCY_EUR;
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, correct(&correction), 0);
    correction.currency = INVOICES_CURRENCY_BGN;
    CHECK(test, corrected(&correction));
    text.number_len = (uint8_t)strlen(invfx_number);
    CHECK(test, corrected(&text));
    CHECK(test, corrected(&text));
}

static void t_a_correction_flips_a_record_marked_not_an_invoice(ctest_t *test) {
    invoices_mark_t verdict = invfx_mark(1, 4);
    invoices_reading_t correction = invfx_correction(1, bit(INVOICES_FIELD_KIND));
    reset_with_invoice();
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_MARK, &verdict, sizeof verdict, g_out), g_out,
                               INVOICES_MARKED));
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 1), INVOICES_NOT_INVOICE);
    correction.kind = INVOICES_KIND_PROFORMA;
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 1), INVOICES_READ);
    CHECK_EQ_U64(test, record()->kind, INVOICES_KIND_PROFORMA);
}

static void t_the_kind_defaults_to_invoice(ctest_t *test) {
    invoices_reading_t correction = invfx_correction(2, bit(INVOICES_FIELD_GROSS));
    reset_with_invoice();
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
    correction.gross_cents = 1200;
    CHECK(test, corrected(&correction));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 2)->kind, INVOICES_KIND_INVOICE);
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 2), INVOICES_READ);
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 2)->reader_state, INVOICES_NEW);
}

static void t_payment_fields_are_locked_by_an_active_request(ctest_t *test) {
    static const uint8_t locked[] = {INVOICES_FIELD_EIK, INVOICES_FIELD_IBAN, INVOICES_FIELD_GROSS,
                                     INVOICES_FIELD_CURRENCY, INVOICES_FIELD_KIND};
    invoices_payment_t link;
    invoices_reading_t correction;
    size_t position;
    reset_with_invoice();
    link = invfx_payment(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_REQUESTED));
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_SET_PAYMENT, &link, sizeof link, g_out), g_out,
                               INVOICES_PAYMENT_SET));
    for (position = 0; position < sizeof locked; position++) {
        correction = invfx_correction(1, bit(locked[position]));
        correction.kind = INVOICES_KIND_INVOICE;
        if (locked[position] != INVOICES_FIELD_KIND) correction.kind = 0;
        CHECK(test, refused(&correction, INVOICES_REJECT_REQUEST_ACTIVE));
    }
    correction = invfx_correction(1, bit(INVOICES_FIELD_NET));
    CHECK(test, corrected(&correction));
    invfx_set_request(&g_world, 1, PAYREQ_PAID);
    correction = invfx_correction(1, bit(INVOICES_FIELD_GROSS));
    CHECK(test, refused(&correction, INVOICES_REJECT_REQUEST_ACTIVE));
    invfx_set_request(&g_world, 1, PAYREQ_CANCELLED);
    CHECK(test, corrected(&correction));
}

static void t_a_correction_refuses_each_bad_field(ctest_t *test) {
    invoices_reading_t correction;
    reset_with_invoice();
    correction = invfx_correction(0, bit(INVOICES_FIELD_NET));
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_NET)), correction.outcome = INVOICES_READ;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_NET)), correction.review = 1;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_NET)), correction.confidence[0] = 1;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, 0);
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_NET)), correction.person = 0;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_NET)), correction.decided_utc = 0;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_NET)), correction.gross_cents = 5;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_NET)), correction.supplier_len = 5;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_NET)), correction.codes = bit(INVOICES_FIELD_EIK);
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_NET)), correction.note_len = 4;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_PRINTED_PAID)), correction.flags = INVOICES_FLAG_CLAUDE;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_NET)), correction.flags = INVOICES_FLAG_PRINTED_PAID;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_KIND));
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_METHOD)), correction.method = 5;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_CURRENCY)), correction.currency = 1000;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_SUPPLIER)), correction.supplier_len = 121;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_NUMBER)), correction.number_len = 33;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_VAT_NO)), correction.vat_no_len = 2;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
    correction = invfx_correction(1, bit(INVOICES_FIELD_VAT_NO)), correction.vat_no_len = 15;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_FIELD));
}

static void t_dates_amounts_unknown_in_check_order(ctest_t *test) {
    invoices_reading_t correction;
    reset_with_invoice();
    correction = invfx_correction(1, bit(INVOICES_FIELD_ISSUED)), correction.issued_day = INVOICES_DAY_MAX + 1;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_DATE));
    correction = invfx_correction(1, bit(INVOICES_FIELD_VAT)), correction.vat_cents = INVOICES_AMOUNT_MAX_CENTS + 1;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_AMOUNT));
    correction = invfx_correction(7, bit(INVOICES_FIELD_VAT));
    CHECK(test, refused(&correction, INVOICES_REJECT_UNKNOWN));
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).invoice, 7);
    correction = invfx_correction(7, bit(INVOICES_FIELD_VAT)), correction.vat_cents = INVOICES_AMOUNT_MAX_CENTS + 1;
    CHECK(test, refused(&correction, INVOICES_REJECT_BAD_AMOUNT));
    correction = invfx_correction(1, bit(INVOICES_FIELD_VAT)), correction.vat_cents = INVOICES_AMOUNT_MAX_CENTS;
    CHECK(test, corrected(&correction));
}

CTEST_SUITE("invoices_correct",
    {"a_number_field_is_set_and_cleared", t_a_number_field_is_set_and_cleared},
    {"a_text_field_is_set_and_cleared", t_a_text_field_is_set_and_cleared},
    {"a_code_field_is_expected_with_its_bit_and_cleared_without",
     t_a_code_field_is_expected_with_its_bit_and_cleared_without},
    {"paid_on_document_sets_its_flag_and_keeps_claude", t_paid_on_document_sets_its_flag_and_keeps_claude},
    {"a_correction_clears_exactly_its_review_bits", t_a_correction_clears_exactly_its_review_bits},
    {"equal_numbers_on_a_corrected_record_change_nothing", t_equal_numbers_on_a_corrected_record_change_nothing},
    {"a_correction_flips_a_record_marked_not_an_invoice", t_a_correction_flips_a_record_marked_not_an_invoice},
    {"the_kind_defaults_to_invoice", t_the_kind_defaults_to_invoice},
    {"payment_fields_are_locked_by_an_active_request", t_payment_fields_are_locked_by_an_active_request},
    {"a_correction_refuses_each_bad_field", t_a_correction_refuses_each_bad_field},
    {"dates_amounts_unknown_in_check_order", t_dates_amounts_unknown_in_check_order})
