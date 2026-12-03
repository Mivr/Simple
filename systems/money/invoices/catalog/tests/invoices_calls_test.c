#include <stddef.h>
#include <stdint.h>
#include <string.h>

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

static void t_submit_file_takes_what_the_ask_lets_through(ctest_t *test) {
    const ev_entry *entry = &invoices_submit_file_entry;
    refuse(test, entry, "size", 0);
    take(test, entry, "size", UINT32_MAX);
    take(test, entry, "modified_utc", 4102444799LL);
    refuse(test, entry, "modified_utc", 4102444800LL);
    refuse(test, entry, "path_len", 0);
    take(test, entry, "path_len", INVOICES_PATH_MAX);
    refuse(test, entry, "drive_id_len", 0);
    take(test, entry, "drive_id_len", INVOICES_DRIVE_ID_MAX);
    refuse(test, entry, "mime", 0);
    unbounded(test, entry, "checksum");
    refuse(test, entry, "call.ticket.caller", 0);
    CHECK_EQ_I64(test, invoices_kit_with(entry, "reserved", 1), EVCAT_NOT_ZERO);
}

static void t_submit_reading_takes_the_outcomes_values_and_codes_of_a_reading(ctest_t *test) {
    const ev_entry *entry = &invoices_submit_reading_entry;
    refuse(test, entry, "invoice", 0);
    take(test, entry, "invoice", INVOICES_ID_MAX);
    refuse(test, entry, "outcome", INVOICES_NEW);
    take(test, entry, "outcome", INVOICES_SKIPPED);
    take(test, entry, "confidence", INVOICES_CONFIDENCE_MAX);
    refuse(test, entry, "confidence", INVOICES_CONFIDENCE_MAX + 1);
    take(test, entry, "gross_cents", INVOICES_AMOUNT_MAX_CENTS);
    refuse(test, entry, "gross_cents", INVOICES_AMOUNT_MAX_CENTS + 1);
    unbounded(test, entry, "review");
    unbounded(test, entry, "due_day");
    refuse(test, entry, "iban_len", INVOICES_IBAN_MAX + 1);
}

static void t_submit_reading_has_two_reserved_blocks_that_must_stay_zero(ctest_t *test) {
    const ev_entry *entry = &invoices_submit_reading_entry;
    CHECK_EQ_I64(test, invoices_kit_with(entry, "reserved", 1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, invoices_kit_with(entry, "reserved_tail", 1), EVCAT_NOT_ZERO);
    CHECK(test, invoices_kit_field(entry, "text_missing") == NULL);
}

static void t_correct_names_the_fields_it_sets_and_no_outcome(ctest_t *test) {
    const ev_entry *entry = &invoices_correct_entry;
    refuse(test, entry, "fields", 0);
    take(test, entry, "fields", UINT16_MAX);
    take(test, entry, "flags", INVOICES_FLAG_PRINTED_PAID);
    refuse(test, entry, "flags", INVOICES_FLAG_CLAUDE);
    take(test, entry, "kind", INVOICES_KIND_PROFORMA);
    refuse(test, entry, "method", INVOICES_METHOD_OTHER + 1);
    CHECK(test, invoices_kit_field(entry, "outcome") == NULL);
    CHECK(test, invoices_kit_field(entry, "confidence") == NULL);
    CHECK(test, invoices_kit_field(entry, "person") == NULL);
}

static void t_link_payment_takes_a_cash_entry_or_paid_elsewhere(ctest_t *test) {
    const ev_entry *entry = &invoices_link_payment_entry;
    refuse(test, entry, "paid_by", INVOICES_PAID_BY_REQUEST);
    take(test, entry, "paid_by", INVOICES_PAID_BY_LEDGER);
    take(test, entry, "paid_by", INVOICES_PAID_ELSEWHERE);
    refuse(test, entry, "paid_by", INVOICES_PAID_ELSEWHERE + 1);
    take(test, entry, "entry", INVOICES_LEDGER_ENTRY_MAX);
    refuse(test, entry, "entry", INVOICES_LEDGER_ENTRY_MAX + 1);
    take(test, entry, "note_len", INVOICES_NOTE_MAX);
    refuse(test, entry, "note_len", INVOICES_NOTE_MAX + 1);
}

static void t_unlink_payment_names_an_invoice(ctest_t *test) {
    const ev_entry *entry = &invoices_unlink_payment_entry;
    refuse(test, entry, "invoice", 0);
    take(test, entry, "invoice", INVOICES_ID_MAX);
    refuse(test, entry, "invoice", INVOICES_ID_MAX + 1);
    CHECK_EQ_I64(test, invoices_kit_with(entry, "reserved", 1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
}

static void t_mark_not_invoice_names_an_invoice_and_a_reason(ctest_t *test) {
    const ev_entry *entry = &invoices_mark_not_invoice_entry;
    refuse(test, entry, "invoice", 0);
    refuse(test, entry, "note_len", 0);
    take(test, entry, "note_len", INVOICES_NOTE_MAX);
    refuse(test, entry, "note_len", INVOICES_NOTE_MAX + 1);
    CHECK_EQ_I64(test, invoices_kit_with(entry, "reserved", 1), EVCAT_NOT_ZERO);
}

static void t_set_payment_is_the_request_of_the_other_subsystems(ctest_t *test) {
    const ev_entry *entry = &invoices_set_payment_entry;
    CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    CHECK(test, strncmp(entry->fields[0].name, "call.", 5) != 0);
    refuse(test, entry, "invoice", 0);
    refuse(test, entry, "person", 0);
    take(test, entry, "paid_by", INVOICES_PAID_BY_REQUEST);
    take(test, entry, "paid_by", INVOICES_PAID_BY_NONE);
    refuse(test, entry, "paid_by", INVOICES_PAID_ELSEWHERE + 1);
    unbounded(test, entry, "reference");
    CHECK_EQ_I64(test, invoices_kit_with(entry, "reserved", 1), EVCAT_NOT_ZERO);
}

static void t_answered_files_takes_the_enumerations_its_ask_writes(ctest_t *test) {
    const ev_entry *entry = &invoices_answered_files_entry;
    refuse(test, entry, "outcome", 0);
    take(test, entry, "outcome", INVOICES_OUTCOME_BROKEN);
    refuse(test, entry, "outcome", INVOICES_OUTCOME_BROKEN + 1);
    take(test, entry, "result", INVOICES_RESULT_UNCHANGED);
    refuse(test, entry, "result", INVOICES_RESULT_UNCHANGED + 1);
    take(test, entry, "refusal", INVOICES_REJECT_MAX);
    refuse(test, entry, "refusal", INVOICES_REJECT_MAX + 1);
    take(test, entry, "reading_state", INVOICES_SKIPPED);
    refuse(test, entry, "reading_state", INVOICES_SKIPPED + 1);
    take(test, entry, "flags", INVOICES_FILES_FLAGS_ALL);
    refuse(test, entry, "flags", INVOICES_FILES_FLAGS_ALL + 1);
    refuse(test, entry, "include_unreadable", 2);
    take(test, entry, "offset", INVOICES_OFFSET_MAX);
    refuse(test, entry, "offset", INVOICES_OFFSET_MAX + 1);
}

static void t_answered_files_holds_an_error_text_and_the_copy_offered(ctest_t *test) {
    const ev_entry *entry = &invoices_answered_files_entry;
    CHECK_EQ_I64(test, invoices_kit_field(entry, "text_bytes")->role, EV_TAIL_PART);
    take(test, entry, "text_bytes", INVOICES_ANSWERED_TEXT_MAX);
    refuse(test, entry, "text_bytes", INVOICES_ANSWERED_TEXT_MAX + 1);
    take(test, entry, "path_len", INVOICES_PATH_MAX);
    refuse(test, entry, "path_len", INVOICES_PATH_MAX + 1);
    refuse(test, entry, "drive_id_len", INVOICES_DRIVE_ID_MAX + 1);
    unbounded(test, entry, "call.ticket.person");
}

static void t_answered_list_takes_the_filters_and_the_echoes_of_its_tools(ctest_t *test) {
    const ev_entry *entry = &invoices_answered_list_entry;
    take(test, entry, "status", INVOICES_LIST_PROBLEMS);
    refuse(test, entry, "status", INVOICES_LIST_PROBLEMS + 1);
    refuse(test, entry, "by_md5", 2);
    take(test, entry, "pay_before", INVOICES_PAY_PAID);
    refuse(test, entry, "pay_before", INVOICES_PAY_PAID + 1);
    take(test, entry, "from_day", INVOICES_DAY_MAX);
    refuse(test, entry, "to_day", INVOICES_DAY_MAX + 1);
    take(test, entry, "entry", INVOICES_LEDGER_ENTRY_MAX);
    refuse(test, entry, "entry", INVOICES_LEDGER_ENTRY_MAX + 1);
    take(test, entry, "flags", INVOICES_LIST_FLAGS_ALL);
    refuse(test, entry, "flags", INVOICES_LIST_FLAGS_ALL + 1);
    unbounded(test, entry, "checksum");
    unbounded(test, entry, "given");
}

static void t_answered_list_holds_an_error_text_and_the_supplier_filter(ctest_t *test) {
    const ev_entry *entry = &invoices_answered_list_entry;
    take(test, entry, "supplier_bytes", INVOICES_SUPPLIER_FILTER_MAX);
    refuse(test, entry, "supplier_bytes", INVOICES_SUPPLIER_FILTER_MAX + 1);
    take(test, entry, "text_bytes", INVOICES_ANSWERED_TEXT_MAX);
    refuse(test, entry, "text_bytes", INVOICES_ANSWERED_TEXT_MAX + 1);
    CHECK_EQ_U64(test, entry->tail_max_bytes, INVOICES_ANSWERED_TEXT_MAX + INVOICES_SUPPLIER_FILTER_MAX);
}

CTEST_SUITE("invoices_calls",
            {"submit_file_takes_what_the_ask_lets_through", t_submit_file_takes_what_the_ask_lets_through},
            {"submit_reading_takes_the_outcomes_values_and_codes_of_a_reading",
             t_submit_reading_takes_the_outcomes_values_and_codes_of_a_reading},
            {"submit_reading_has_two_reserved_blocks_that_must_stay_zero",
             t_submit_reading_has_two_reserved_blocks_that_must_stay_zero},
            {"correct_names_the_fields_it_sets_and_no_outcome", t_correct_names_the_fields_it_sets_and_no_outcome},
            {"link_payment_takes_a_cash_entry_or_paid_elsewhere", t_link_payment_takes_a_cash_entry_or_paid_elsewhere},
            {"unlink_payment_names_an_invoice", t_unlink_payment_names_an_invoice},
            {"mark_not_invoice_names_an_invoice_and_a_reason", t_mark_not_invoice_names_an_invoice_and_a_reason},
            {"set_payment_is_the_request_of_the_other_subsystems", t_set_payment_is_the_request_of_the_other_subsystems},
            {"answered_files_takes_the_enumerations_its_ask_writes",
             t_answered_files_takes_the_enumerations_its_ask_writes},
            {"answered_files_holds_an_error_text_and_the_copy_offered",
             t_answered_files_holds_an_error_text_and_the_copy_offered},
            {"answered_list_takes_the_filters_and_the_echoes_of_its_tools",
             t_answered_list_takes_the_filters_and_the_echoes_of_its_tools},
            {"answered_list_holds_an_error_text_and_the_supplier_filter",
             t_answered_list_holds_an_error_text_and_the_supplier_filter})
