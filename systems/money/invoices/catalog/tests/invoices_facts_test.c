#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/catalog/tests/invoices_kit.h"

static void take(ctest_t *test, const ev_entry *entry, const char *name, int64_t value) {
    CHECK_EQ_I64(test, invoices_kit_with(entry, name, value), EVCAT_VALID);
}

static void refuse(ctest_t *test, const ev_entry *entry, const char *name, int64_t value) {
    CHECK(test, invoices_kit_with(entry, name, value) != EVCAT_VALID);
}

static void unbounded(ctest_t *test, const ev_entry *entry, const char *name) {
    const ev_field *field = invoices_kit_field(entry, name);
    CHECK(test, field != NULL && !field->bounded);
}

static void t_file_added_takes_an_invoice_a_size_a_time_and_a_mime_type(ctest_t *test) {
    const ev_entry *entry = &invoices_file_added_entry;
    refuse(test, entry, "invoice", 0);
    take(test, entry, "invoice", INVOICES_ID_MAX);
    refuse(test, entry, "invoice", INVOICES_ID_MAX + 1);
    refuse(test, entry, "size", 0);
    take(test, entry, "size", UINT32_MAX);
    take(test, entry, "modified_utc", 0);
    take(test, entry, "modified_utc", 4102444799LL);
    refuse(test, entry, "modified_utc", -1);
    refuse(test, entry, "modified_utc", 4102444800LL);
    refuse(test, entry, "mime", 0);
    take(test, entry, "mime", INVOICES_MIME_OTHER);
    refuse(test, entry, "mime", INVOICES_MIME_OTHER + 1);
    unbounded(test, entry, "checksum");
}

static void t_file_added_holds_the_path_and_the_drive_id_as_its_tail(ctest_t *test) {
    const ev_entry *entry = &invoices_file_added_entry;
    CHECK_EQ_I64(test, invoices_kit_field(entry, "path_len")->role, EV_TAIL_PART);
    CHECK_EQ_I64(test, invoices_kit_field(entry, "drive_id_len")->role, EV_TAIL_PART);
    take(test, entry, "path_len", INVOICES_PATH_MAX);
    refuse(test, entry, "path_len", INVOICES_PATH_MAX + 1);
    take(test, entry, "drive_id_len", INVOICES_DRIVE_ID_MAX);
    refuse(test, entry, "drive_id_len", INVOICES_DRIVE_ID_MAX + 1);
    take(test, entry, "text_missing", INVOICES_MISSING_FILE_ALL);
    refuse(test, entry, "text_missing", INVOICES_MISSING_FILE_ALL + 1);
}

static void t_reading_set_takes_the_outcomes_a_reader_may_give(ctest_t *test) {
    const ev_entry *entry = &invoices_reading_set_entry;
    refuse(test, entry, "outcome", INVOICES_NEW);
    take(test, entry, "outcome", INVOICES_READ);
    take(test, entry, "outcome", INVOICES_SKIPPED);
    refuse(test, entry, "outcome", INVOICES_SKIPPED + 1);
    take(test, entry, "kind", INVOICES_KIND_PROFORMA);
    refuse(test, entry, "kind", INVOICES_KIND_PROFORMA + 1);
    take(test, entry, "method", INVOICES_METHOD_OTHER);
    refuse(test, entry, "method", INVOICES_METHOD_OTHER + 1);
    take(test, entry, "flags", INVOICES_FLAGS_ALL);
    refuse(test, entry, "flags", INVOICES_FLAGS_ALL + 1);
}

static void t_reading_set_takes_amounts_a_currency_and_a_confidence_in_range(ctest_t *test) {
    const ev_entry *entry = &invoices_reading_set_entry;
    take(test, entry, "gross_cents", -INVOICES_AMOUNT_MAX_CENTS);
    refuse(test, entry, "gross_cents", INVOICES_AMOUNT_MAX_CENTS + 1);
    refuse(test, entry, "net_cents", -INVOICES_AMOUNT_MAX_CENTS - 1);
    take(test, entry, "currency", INVOICES_CURRENCY_MAX);
    refuse(test, entry, "currency", INVOICES_CURRENCY_MAX + 1);
    take(test, entry, "confidence", INVOICES_CONFIDENCE_MAX);
    refuse(test, entry, "confidence", INVOICES_CONFIDENCE_MAX + 1);
    take(test, entry, "text_missing", INVOICES_MISSING_ALL);
    refuse(test, entry, "text_missing", INVOICES_MISSING_ALL + 1);
}

static void t_reading_set_holds_its_codes_inline_and_its_days_without_a_range(ctest_t *test) {
    const ev_entry *entry = &invoices_reading_set_entry;
    unbounded(test, entry, "issued_day");
    unbounded(test, entry, "tax_day");
    unbounded(test, entry, "due_day");
    unbounded(test, entry, "eik");
    CHECK_EQ_U64(test, invoices_kit_field(entry, "eik")->count, INVOICES_EIK_MAX);
    CHECK_EQ_U64(test, invoices_kit_field(entry, "bic")->count, INVOICES_BIC_MAX);
    CHECK_EQ_U64(test, invoices_kit_field(entry, "iban")->count, INVOICES_IBAN_MAX);
    take(test, entry, "iban_len", INVOICES_IBAN_MAX);
    refuse(test, entry, "iban_len", INVOICES_IBAN_MAX + 1);
    refuse(test, entry, "eik_len", INVOICES_EIK_MAX + 1);
    refuse(test, entry, "bic_len", INVOICES_BIC_MAX + 1);
}

static void t_corrected_names_a_person_and_the_fields_it_sets(ctest_t *test) {
    const ev_entry *entry = &invoices_corrected_entry;
    refuse(test, entry, "person", 0);
    take(test, entry, "person", UINT32_MAX);
    refuse(test, entry, "fields", 0);
    take(test, entry, "fields", UINT16_MAX);
    take(test, entry, "flags", INVOICES_FLAG_PRINTED_PAID);
    refuse(test, entry, "flags", INVOICES_FLAG_CLAUDE);
    take(test, entry, "kind", INVOICES_KIND_PROFORMA);
    refuse(test, entry, "kind", INVOICES_KIND_PROFORMA + 1);
    take(test, entry, "iban_len", INVOICES_IBAN_MAX);
    refuse(test, entry, "iban_len", INVOICES_IBAN_MAX + 1);
}

static void t_corrected_carries_three_texts_and_no_reader_note(ctest_t *test) {
    const ev_entry *entry = &invoices_corrected_entry;
    CHECK_EQ_U64(test, entry->tail_max_bytes, INVOICES_SUPPLIER_MAX + INVOICES_NUMBER_MAX + INVOICES_VAT_NO_MAX);
    CHECK(test, invoices_kit_field(entry, "note_len") == NULL);
    take(test, entry, "supplier_len", INVOICES_SUPPLIER_MAX);
    refuse(test, entry, "number_len", INVOICES_NUMBER_MAX + 1);
    refuse(test, entry, "vat_no_len", INVOICES_VAT_NO_MAX + 1);
}

static void t_text_set_names_a_field_and_a_text_of_one_to_255_bytes(ctest_t *test) {
    const ev_entry *entry = &invoices_text_set_entry;
    refuse(test, entry, "invoice", 0);
    refuse(test, entry, "field", 0);
    take(test, entry, "field", INVOICES_TEXT_FIELD_MAX);
    refuse(test, entry, "field", INVOICES_TEXT_FIELD_MAX + 1);
    refuse(test, entry, "text_bytes", 0);
    take(test, entry, "text_bytes", INVOICES_PATH_MAX);
    refuse(test, entry, "text_bytes", INVOICES_PATH_MAX + 1);
}

static void t_marked_names_a_person_and_a_note(ctest_t *test) {
    const ev_entry *entry = &invoices_marked_entry;
    refuse(test, entry, "person", 0);
    take(test, entry, "note_len", INVOICES_NOTE_MAX);
    refuse(test, entry, "note_len", INVOICES_NOTE_MAX + 1);
    take(test, entry, "text_missing", 1);
    refuse(test, entry, "text_missing", 2);
    CHECK_EQ_I64(test, invoices_kit_with(entry, "reserved", 1), EVCAT_NOT_ZERO);
}

static void t_payment_set_takes_every_way_a_payment_is_linked(ctest_t *test) {
    const ev_entry *entry = &invoices_payment_set_entry;
    take(test, entry, "paid_by", INVOICES_PAID_BY_NONE);
    take(test, entry, "paid_by", INVOICES_PAID_ELSEWHERE);
    refuse(test, entry, "paid_by", INVOICES_PAID_ELSEWHERE + 1);
    refuse(test, entry, "person", 0);
    unbounded(test, entry, "reference");
    refuse(test, entry, "note_len", INVOICES_NOTE_MAX + 1);
}

static void t_rejected_names_a_command_an_old_reason_and_a_field(ctest_t *test) {
    const ev_entry *entry = &invoices_rejected_entry;
    refuse(test, entry, "command", 0);
    take(test, entry, "command", INVOICES_COMMANDS);
    refuse(test, entry, "command", INVOICES_COMMANDS + 1);
    refuse(test, entry, "reason", 0);
    take(test, entry, "reason", INVOICES_REJECT_MAX);
    refuse(test, entry, "reason", INVOICES_REJECT_MAX + 1);
    take(test, entry, "field", INVOICES_TEXT_FIELD_MAX);
    refuse(test, entry, "field", INVOICES_TEXT_FIELD_MAX + 1);
    unbounded(test, entry, "invoice");
    unbounded(test, entry, "reference");
}

CTEST_SUITE("invoices_facts",
            {"file_added_takes_an_invoice_a_size_a_time_and_a_mime_type",
             t_file_added_takes_an_invoice_a_size_a_time_and_a_mime_type},
            {"file_added_holds_the_path_and_the_drive_id_as_its_tail",
             t_file_added_holds_the_path_and_the_drive_id_as_its_tail},
            {"reading_set_takes_the_outcomes_a_reader_may_give", t_reading_set_takes_the_outcomes_a_reader_may_give},
            {"reading_set_takes_amounts_a_currency_and_a_confidence_in_range",
             t_reading_set_takes_amounts_a_currency_and_a_confidence_in_range},
            {"reading_set_holds_its_codes_inline_and_its_days_without_a_range",
             t_reading_set_holds_its_codes_inline_and_its_days_without_a_range},
            {"corrected_names_a_person_and_the_fields_it_sets", t_corrected_names_a_person_and_the_fields_it_sets},
            {"corrected_carries_three_texts_and_no_reader_note", t_corrected_carries_three_texts_and_no_reader_note},
            {"text_set_names_a_field_and_a_text_of_one_to_255_bytes",
             t_text_set_names_a_field_and_a_text_of_one_to_255_bytes},
            {"marked_names_a_person_and_a_note", t_marked_names_a_person_and_a_note},
            {"payment_set_takes_every_way_a_payment_is_linked", t_payment_set_takes_every_way_a_payment_is_linked},
            {"rejected_names_a_command_an_old_reason_and_a_field", t_rejected_names_a_command_an_old_reason_and_a_field})
