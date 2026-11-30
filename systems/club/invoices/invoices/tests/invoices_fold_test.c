#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static invfx_world_t g_world;
static invoices_slice_t g_slice_once;
static invoices_texts_t g_texts_once;

static uint16_t bit(uint8_t field) {
    return (uint16_t)(1u << (field - 1u));
}

static void reset(void) {
    memset(&g_world, 0, sizeof g_world);
}

static ev_t file_fact(uint32_t invoice) {
    invoices_file_t file = invfx_file(invoice, INVFX_NOW_UTC);
    file.invoice = invoice;
    return invfx_ev(INVOICES_FILE_ADDED, &file, sizeof file);
}

static void fold(uint16_t type, const void *payload, size_t bytes) {
    ev_t fact = invfx_ev(type, payload, bytes);
    invfx_fold(&g_world, &fact);
}

static bool twice_equals_once(const ev_t *fact);

static bool twice(uint16_t type, const void *payload, size_t bytes) {
    ev_t fact = invfx_ev(type, payload, bytes);
    return twice_equals_once(&fact);
}

static void fold_file(uint32_t invoice) {
    ev_t fact = file_fact(invoice);
    invfx_fold(&g_world, &fact);
}

static bool twice_equals_once(const ev_t *fact) {
    invfx_fold(&g_world, fact);
    memcpy(&g_slice_once, &g_world.slice, sizeof g_slice_once);
    memcpy(&g_texts_once, &g_world.texts, sizeof g_texts_once);
    invfx_fold(&g_world, fact);
    return memcmp(&g_slice_once, &g_world.slice, sizeof g_slice_once) == 0 &&
           memcmp(&g_texts_once, &g_world.texts, sizeof g_texts_once) == 0;
}

static void t_file_added_appends_in_order_and_counts_a_gap(ctest_t *test) {
    ev_t first = file_fact(1), gap = file_fact(3);
    const invoices_record_t *record;
    reset();
    CHECK(test, twice_equals_once(&first));
    CHECK_EQ_U64(test, g_world.slice.n_records, 1);
    record = invoices_record(&g_world.slice, 1);
    CHECK_EQ_U64(test, record->reader_state, INVOICES_NEW);
    CHECK_EQ_U64(test, record->mime, INVOICES_MIME_PDF);
    CHECK_EQ_I64(test, record->modified_utc, INVFX_NOW_UTC - 3600);
    CHECK_EQ_U64(test, g_world.texts.refs[0][3].declared, strlen(invfx_path));
    CHECK_EQ_U64(test, g_world.texts.used, strlen(invfx_path) + strlen(invfx_drive_id));
    invfx_fold(&g_world, &gap);
    CHECK_EQ_U64(test, g_world.slice.n_records, 1);
    CHECK_EQ_U64(test, g_world.slice.n_rejected, 1);
}

static void t_a_reading_replaces_values_and_expects_its_codes(ctest_t *test) {
    invoices_reading_t reading = invfx_reading(1, invfx_today(), invfx_today() + 9);
    invfx_words_t words = invfx_words();
    ev_t first = file_fact(1), fact;
    const invoices_record_t *record;
    reset();
    invfx_fold(&g_world, &first);
    reading = invfx_worded(&reading, &words);
    reading.review = 3;
    fact = invfx_ev(INVOICES_READING_SET, &reading, sizeof reading);
    CHECK(test, twice_equals_once(&fact));
    record = invoices_record(&g_world.slice, 1);
    CHECK_EQ_U64(test, record->pending, INVOICES_MASK_CODES);
    CHECK_EQ_I64(test, record->due_day, invfx_today() + 9);
    CHECK_EQ_U64(test, record->review, 3);
    CHECK_EQ_U64(test, g_world.texts.refs[0][0].declared, strlen(invfx_supplier));
    CHECK_EQ_U64(test, g_world.texts.refs[0][2].declared, strlen(invfx_number));
    CHECK_EQ_U64(test, g_world.texts.refs[0][1].declared, strlen(invfx_vat_no));
    CHECK_EQ_U64(test, g_world.texts.refs[0][5].declared, 0);
    reading.invoice = 2;
    fact = invfx_ev(INVOICES_READING_SET, &reading, sizeof reading);
    invfx_fold(&g_world, &fact);
    CHECK_EQ_U64(test, g_world.slice.n_rejected, 1);
}

static void t_a_code_part_is_stored_once_while_pending(ctest_t *test) {
    textparts_part_t part = invfx_part(1, INVOICES_FIELD_EIK, invfx_eik, 0);
    invoices_reading_t reading = invfx_reading(1, invfx_today(), 0);
    reset();
    reading.codes = bit(INVOICES_FIELD_EIK);
    fold_file(1);
    fold(INVOICES_READING_SET, &reading, sizeof reading);
    CHECK(test, twice(INVOICES_TEXT_SET, &part, sizeof part));
    CHECK(test, invfx_is(invoices_code(&g_world.slice, 1, INVOICES_FIELD_EIK), invfx_eik));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->pending, 0);
    part = invfx_part(5, INVOICES_FIELD_EIK, invfx_eik, 0);
    fold(INVOICES_TEXT_SET, &part, sizeof part);
    CHECK_EQ_U64(test, g_world.slice.n_rejected, 1);
    part = invfx_part(5, INVOICES_FIELD_SUPPLIER, invfx_supplier, 0);
    fold(INVOICES_TEXT_SET, &part, sizeof part);
    CHECK_EQ_U64(test, g_world.slice.n_rejected, 1);
    CHECK_EQ_U64(test, g_world.texts.n_refused, 1);
}

static void t_a_correction_applies_the_person_layer(ctest_t *test) {
    invoices_reading_t reading = invfx_reading(1, invfx_today(), 0);
    invoices_reading_t correction = invfx_correction(1, bit(INVOICES_FIELD_EIK) | bit(INVOICES_FIELD_IBAN) |
                                                            bit(INVOICES_FIELD_NET) |
                                                            bit(INVOICES_FIELD_PRINTED_PAID));
    invfx_words_t words = invfx_words();
    ev_t fact;
    const invoices_record_t *record;
    reset();
    reading.flags = INVOICES_FLAG_CLAUDE;
    reading.review = (uint16_t)(bit(INVOICES_FIELD_NET) | bit(INVOICES_FIELD_VAT));
    CHECK_EQ_U64(test, invfx_add(&g_world, 1), 1);
    CHECK(test, invfx_read(&g_world, &reading, &words));
    correction.codes = bit(INVOICES_FIELD_EIK);
    correction.net_cents = 1;
    correction.flags = INVOICES_FLAG_PRINTED_PAID;
    fact = invfx_ev(INVOICES_CORRECTED, &correction, sizeof correction);
    CHECK(test, twice_equals_once(&fact));
    record = invoices_record(&g_world.slice, 1);
    CHECK_EQ_I64(test, record->net_cents, 1);
    CHECK_EQ_U64(test, record->flags, INVOICES_FLAG_PRINTED_PAID | INVOICES_FLAG_CLAUDE);
    CHECK_EQ_U64(test, record->pending, bit(INVOICES_FIELD_EIK));
    CHECK_EQ_U64(test, record->eik[0], 0);
    CHECK_EQ_U64(test, record->iban, 0);
    CHECK(test, invfx_is(invoices_code(&g_world.slice, 1, INVOICES_FIELD_BIC), invfx_bic));
    CHECK_EQ_U64(test, record->corrected, correction.fields);
    CHECK_EQ_U64(test, record->review, bit(INVOICES_FIELD_VAT));
    CHECK_EQ_U64(test, record->verdict, INVOICES_VERDICT_INVOICE);
    CHECK_EQ_U64(test, record->decided_by, INVFX_PERSON);
    CHECK_EQ_U64(test, record->kind, INVOICES_KIND_INVOICE);
}

static void t_marks_and_payments_fold(ctest_t *test) {
    invoices_mark_t verdict = invfx_mark(1, 6);
    invoices_payment_t payment = invfx_payment(1, INVOICES_PAID_BY_LEDGER, 4);
    reset();
    fold_file(1);
    CHECK(test, twice(INVOICES_MARKED, &verdict, sizeof verdict));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->verdict, INVOICES_VERDICT_NOT_INVOICE);
    CHECK_EQ_U64(test, g_world.texts.refs[0][6].declared, 6);
    CHECK(test, twice(INVOICES_PAYMENT_SET, &payment, sizeof payment));
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->paid_by, INVOICES_PAID_BY_LEDGER);
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->paid_ref, 4);
    CHECK_EQ_U64(test, g_world.texts.refs[0][6].declared, 6);
    verdict.invoice = 9;
    payment.invoice = 9;
    fold(INVOICES_MARKED, &verdict, sizeof verdict);
    fold(INVOICES_PAYMENT_SET, &payment, sizeof payment);
    CHECK_EQ_U64(test, g_world.slice.n_rejected, 2);
}

static void t_rejections_count_and_saturate(ctest_t *test) {
    invoices_rejected_t rejected = {1, 0, INVOICES_MARK, INVOICES_REJECT_UNKNOWN, 0, 0};
    reset();
    fold(INVOICES_REJECTED, &rejected, sizeof rejected);
    CHECK_EQ_U64(test, g_world.slice.n_rejected, 1);
    g_world.slice.n_rejected = UINT32_MAX;
    fold(INVOICES_REJECTED, &rejected, sizeof rejected);
    CHECK_EQ_U64(test, g_world.slice.n_rejected, UINT32_MAX);
}

static void t_text_declarations_follow_the_fold_rules(ctest_t *test) {
    invoices_payment_t elsewhere = invfx_payment(1, INVOICES_PAID_ELSEWHERE, 0);
    textparts_part_t note = invfx_part(1, INVOICES_FIELD_PERSON_NOTE, "cash at the market", 0);
    uint32_t used;
    reset();
    fold_file(1);
    elsewhere.note_len = 18;
    fold(INVOICES_PAYMENT_SET, &elsewhere, sizeof elsewhere);
    used = g_world.texts.used;
    fold(INVOICES_PAYMENT_SET, &elsewhere, sizeof elsewhere);
    CHECK_EQ_U64(test, g_world.texts.used, used);
    CHECK(test, twice(INVOICES_TEXT_SET, &note, sizeof note));
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_PERSON_NOTE), "cash at the market"));
    fold(INVOICES_PAYMENT_SET, &elsewhere, sizeof elsewhere);
    CHECK_EQ_U64(test, g_world.texts.used, used + 18u);
    CHECK(test, invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_PERSON_NOTE));
    elsewhere.note_len = 0;
    fold(INVOICES_PAYMENT_SET, &elsewhere, sizeof elsewhere);
    CHECK(test, !invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_PERSON_NOTE));
    CHECK_EQ_U64(test, g_world.texts.refs[0][6].at, 0);
}

static void t_text_parts_already_applied_change_nothing(ctest_t *test) {
    textparts_part_t part = invfx_part(1, INVOICES_FIELD_SUPPLIER, invfx_supplier_cyrillic, 0);
    invoices_reading_t reading = invfx_reading(1, invfx_today(), 0);
    reset();
    reading.supplier_len = (uint8_t)strlen(invfx_supplier_cyrillic);
    fold_file(1);
    fold(INVOICES_READING_SET, &reading, sizeof reading);
    fold(INVOICES_TEXT_SET, &part, sizeof part);
    part = invfx_part(1, INVOICES_FIELD_SUPPLIER, invfx_supplier_cyrillic, 1);
    CHECK(test, twice(INVOICES_TEXT_SET, &part, sizeof part));
    CHECK_EQ_U64(test, g_world.texts.refs[0][0].next_part, 2);
    part = invfx_part(INVOICES_CAP + 1u, INVOICES_FIELD_SUPPLIER, invfx_supplier, 0);
    CHECK(test, twice(INVOICES_TEXT_SET, &part, sizeof part));
    CHECK_EQ_U64(test, g_world.texts.n_refused, 0);
    part = invfx_part(1, INVOICES_FIELD_SUPPLIER, invfx_supplier_cyrillic, 0);
    fold(INVOICES_TEXT_SET, &part, sizeof part);
    CHECK_EQ_U64(test, g_world.texts.refs[0][0].next_part, 1);
}

static void t_other_types_versions_and_null_arguments_change_nothing(ctest_t *test) {
    ev_t first = file_fact(1), tick = invfx_tick_event(INVFX_NOW_UTC);
    reset();
    first.h.ver = 2;
    invfx_fold(&g_world, &first);
    invfx_fold(&g_world, &tick);
    invoices_fold(NULL, &tick);
    invoices_fold(&g_world.slice, NULL);
    invoices_texts_fold(NULL, &tick);
    invoices_texts_fold(&g_world.texts, NULL);
    CHECK_EQ_U64(test, g_world.slice.n_records + g_world.slice.n_rejected + g_world.texts.used, 0);
}

CTEST_SUITE("invoices_fold",
    {"file_added_appends_in_order_and_counts_a_gap", t_file_added_appends_in_order_and_counts_a_gap},
    {"a_reading_replaces_values_and_expects_its_codes", t_a_reading_replaces_values_and_expects_its_codes},
    {"a_code_part_is_stored_once_while_pending", t_a_code_part_is_stored_once_while_pending},
    {"a_correction_applies_the_person_layer", t_a_correction_applies_the_person_layer},
    {"marks_and_payments_fold", t_marks_and_payments_fold},
    {"rejections_count_and_saturate", t_rejections_count_and_saturate},
    {"text_declarations_follow_the_fold_rules", t_text_declarations_follow_the_fold_rules},
    {"text_parts_already_applied_change_nothing", t_text_parts_already_applied_change_nothing},
    {"other_types_versions_and_null_arguments_change_nothing",
     t_other_types_versions_and_null_arguments_change_nothing})
