#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/catalog/tests/books_kit.h"

static void take(ctest_t *test, const ev_entry *entry, const char *name, int64_t value) {
    CHECK_EQ_I64(test, books_kit_with(entry, name, value), EVCAT_VALID);
}

static void refuse(ctest_t *test, const ev_entry *entry, const char *name, int64_t value) {
    CHECK(test, books_kit_with(entry, name, value) != EVCAT_VALID);
}

static void unbounded(ctest_t *test, const ev_entry *entry, const char *name) {
    const ev_field *field = books_kit_field(entry, name);
    CHECK(test, field != NULL && !field->bounded);
}

static void t_account_set_takes_ids_1_to_16_and_the_four_kinds(ctest_t *test) {
    const ev_entry *entry = &books_bankbook_account_set_entry;
    refuse(test, entry, "account", 0);
    take(test, entry, "account", BOOKS_ACCOUNTS_MAX);
    refuse(test, entry, "account", BOOKS_ACCOUNTS_MAX + 1);
    take(test, entry, "kind", BOOKS_ACCOUNT_OTHER);
    refuse(test, entry, "kind", BOOKS_ACCOUNT_OTHER + 1);
    refuse(test, entry, "label_len", 0);
    unbounded(test, entry, "closed_day");
}

static void t_statement_set_takes_the_three_sources_and_void_reasons(ctest_t *test) {
    const ev_entry *entry = &books_bankbook_statement_set_entry;
    take(test, entry, "statement", BOOKS_STATEMENTS_MAX);
    refuse(test, entry, "statement", BOOKS_STATEMENTS_MAX + 1);
    take(test, entry, "source", BOOKS_STATEMENT_API);
    refuse(test, entry, "source", 0);
    take(test, entry, "void_reason", BOOKS_VOID_OTHER);
    unbounded(test, entry, "opening_cents");
}

static void t_line_set_carries_its_three_texts_as_parts(ctest_t *test) {
    const ev_entry *entry = &books_bankbook_line_set_entry;
    CHECK_EQ_I64(test, books_kit_field(entry, "name_len")->role, EV_TAIL_PART);
    CHECK_EQ_I64(test, books_kit_field(entry, "reference_len")->role, EV_TAIL_PART);
    CHECK_EQ_I64(test, books_kit_field(entry, "party_account_len")->role, EV_TAIL_PART);
    take(test, entry, "name_len", BOOKS_NAME_MAX);
    refuse(test, entry, "name_len", BOOKS_NAME_MAX + 1);
    refuse(test, entry, "party_account_len", BOOKS_PARTY_ACCOUNT_MAX + 1);
    take(test, entry, "text_missing", BOOKS_LINE_TEXTS_ALL);
    refuse(test, entry, "text_missing", BOOKS_LINE_TEXTS_ALL + 1);
    refuse(test, entry, "kind", BOOKS_LINE_KIND_MAX + 1);
    refuse(test, entry, "rows", 0);
    refuse(test, entry, "seq", 0);
}

static void t_text_set_names_one_of_the_three_line_texts(ctest_t *test) {
    const ev_entry *entry = &books_bankbook_text_set_entry;
    refuse(test, entry, "field", 0);
    take(test, entry, "field", BOOKS_TEXT_PARTY_ACCOUNT);
    refuse(test, entry, "field", BOOKS_TEXT_PARTY_ACCOUNT + 1);
    take(test, entry, "text_bytes", BOOKS_NAME_MAX);
    refuse(test, entry, "line", 0);
}

static void t_bankbook_rejected_names_a_request_and_an_old_reason(ctest_t *test) {
    const ev_entry *entry = &books_bankbook_rejected_entry;
    take(test, entry, "request", BOOKS_REQUEST_MONTHEND_REOPEN);
    refuse(test, entry, "request", 0);
    take(test, entry, "reason", BOOKS_BANKBOOK_REJECT_VOIDED);
    refuse(test, entry, "reason", BOOKS_BANKBOOK_REJECT_VOIDED + 1);
}

static void t_voided_names_a_line_or_statement_and_a_person(ctest_t *test) {
    const ev_entry *entry = &books_bankbook_voided_entry;
    take(test, entry, "what", BOOKS_VOID_STATEMENT);
    refuse(test, entry, "what", 3);
    refuse(test, entry, "reason", 0);
    refuse(test, entry, "person", 0);
    take(test, entry, "person", UINT32_MAX);
}

static void t_member_added_carries_the_note_of_its_match(ctest_t *test) {
    const ev_entry *entry = &books_recon_member_added_entry;
    CHECK_EQ_I64(test, books_kit_field(entry, "note_len")->role, EV_TAIL_PART);
    take(test, entry, "note_len", BOOKS_NOTE_MAX);
    refuse(test, entry, "note_len", BOOKS_NOTE_MAX + 1);
    take(test, entry, "kind", BOOKS_MEMBER_REASON);
    refuse(test, entry, "kind", 0);
    take(test, entry, "reason", BOOKS_REASON_COUNT_DIFFERENCE);
    refuse(test, entry, "reason", BOOKS_REASON_MAX + 1);
    refuse(test, entry, "undocumented", BOOKS_UNDOCUMENTED_MAX + 1);
    unbounded(test, entry, "amount_cents");
}

static void t_dissolved_carries_its_reason_text(ctest_t *test) {
    const ev_entry *entry = &books_recon_dissolved_entry;
    CHECK_EQ_I64(test, books_kit_field(entry, "reason_len")->role, EV_TAIL_PART);
    take(test, entry, "reason_len", BOOKS_NOTE_MAX);
    refuse(test, entry, "match", BOOKS_MATCHES_MAX + 1);
    take(test, entry, "text_missing", 1);
    refuse(test, entry, "text_missing", 2);
}

static void t_recon_text_set_is_a_note_or_a_dissolve_reason(ctest_t *test) {
    const ev_entry *entry = &books_recon_text_set_entry;
    take(test, entry, "field", BOOKS_RECON_TEXT_DISSOLVE);
    refuse(test, entry, "field", BOOKS_RECON_TEXT_DISSOLVE + 1);
    refuse(test, entry, "text_bytes", BOOKS_NOTE_MAX + 1);
}

static void t_recon_rejected_takes_the_fifteen_old_reasons(ctest_t *test) {
    take(test, &books_recon_rejected_entry, "reason", BOOKS_RECON_REJECT_SPAN);
    refuse(test, &books_recon_rejected_entry, "reason", BOOKS_RECON_REJECT_SPAN + 1);
    refuse(test, &books_recon_rejected_entry, "request", BOOKS_REQUEST_MONTHEND_REOPEN + 1);
}

static void t_device_set_takes_the_old_device_kinds(ctest_t *test) {
    const ev_entry *entry = &books_fiscal_device_set_entry;
    take(test, entry, "device", BOOKS_DEVICES_MAX);
    refuse(test, entry, "device", BOOKS_DEVICES_MAX + 1);
    take(test, entry, "register_kind", BOOKS_REGISTER_OTHER);
    refuse(test, entry, "register_kind", 0);
    take(test, entry, "vendor", BOOKS_VENDOR_OTHER);
    refuse(test, entry, "mirror", BOOKS_MIRROR_NONE + 1);
    refuse(test, entry, "serial_len", 0);
    take(test, entry, "memory_len", 0);
    refuse(test, entry, "label_len", BOOKS_DEVICE_LABEL_MAX + 1);
}

static void t_report_set_bounds_every_rate_to_25_percent(ctest_t *test) {
    const ev_entry *entry = &books_fiscal_report_set_entry;
    take(test, entry, "rates", BOOKS_RATE_MAX);
    refuse(test, entry, "rates", BOOKS_RATE_MAX + 1);
    take(test, entry, "kind", BOOKS_REPORT_VAT);
    refuse(test, entry, "source", BOOKS_REPORT_ZSUM + 1);
    refuse(test, entry, "flags", BOOKS_REPORT_FLAGS_ALL + 1);
    refuse(test, entry, "review", BOOKS_REVIEW_ALL + 1);
    unbounded(test, entry, "amounts");
}

static void t_fiscal_rejected_takes_the_nine_old_reasons(ctest_t *test) {
    take(test, &books_fiscal_rejected_entry, "reason", BOOKS_FISCAL_REJECT_FULL);
    refuse(test, &books_fiscal_rejected_entry, "reason", BOOKS_FISCAL_REJECT_FULL + 1);
}

static void t_marked_takes_the_nine_items_and_three_marks(ctest_t *test) {
    const ev_entry *entry = &books_monthend_marked_entry;
    take(test, entry, "item", BOOKS_ITEM_PACKAGE_SENT);
    refuse(test, entry, "item", 0);
    take(test, entry, "action", BOOKS_MARK_WITHDRAW);
    refuse(test, entry, "action", BOOKS_MARK_WITHDRAW + 1);
    take(test, entry, "report", BOOKS_REPORT_BOTH);
    refuse(test, entry, "subject", BOOKS_ACCOUNTS_MAX + 1);
    CHECK_EQ_U64(test, books_kit_field(entry, "note")->count, BOOKS_MARK_NOTE_MAX);
}

static void t_closed_keeps_the_seven_figures(ctest_t *test) {
    const ev_entry *entry = &books_monthend_closed_entry;
    CHECK_EQ_U64(test, entry->field_count, 9);
    unbounded(test, entry, "figures.bank_net_cents");
    unbounded(test, entry, "figures.shift_pay_cents");
    CHECK_EQ_U64(test, books_kit_field(entry, "figures.shift_pay_cents")->offset, 56);
}

static void t_reopened_keeps_its_56_byte_note(ctest_t *test) {
    CHECK_EQ_U64(test, books_kit_field(&books_monthend_reopened_entry, "note")->count, BOOKS_REOPEN_NOTE_MAX);
    CHECK_EQ_U64(test, books_kit_field(&books_monthend_reopened_entry, "note")->offset, 8);
}

static void t_class_set_takes_none_and_the_nine_classes(ctest_t *test) {
    take(test, &books_monthend_class_set_entry, "supplier_class", BOOKS_CLASS_NONE);
    take(test, &books_monthend_class_set_entry, "supplier_class", BOOKS_CLASS_OTHER);
    refuse(test, &books_monthend_class_set_entry, "supplier_class", BOOKS_CLASS_MAX + 1);
}

static void t_monthend_rejected_takes_the_nine_old_reasons(ctest_t *test) {
    take(test, &books_monthend_rejected_entry, "reason", BOOKS_MONTHEND_REJECT_FULL);
    refuse(test, &books_monthend_rejected_entry, "reason", BOOKS_MONTHEND_REJECT_FULL + 1);
    refuse(test, &books_monthend_rejected_entry, "request", 0);
}

CTEST_SUITE("books_facts",
            {"account_set_takes_ids_1_to_16_and_the_four_kinds", t_account_set_takes_ids_1_to_16_and_the_four_kinds},
            {"statement_set_takes_the_three_sources_and_void_reasons",
             t_statement_set_takes_the_three_sources_and_void_reasons},
            {"line_set_carries_its_three_texts_as_parts", t_line_set_carries_its_three_texts_as_parts},
            {"text_set_names_one_of_the_three_line_texts", t_text_set_names_one_of_the_three_line_texts},
            {"bankbook_rejected_names_a_request_and_an_old_reason",
             t_bankbook_rejected_names_a_request_and_an_old_reason},
            {"voided_names_a_line_or_statement_and_a_person", t_voided_names_a_line_or_statement_and_a_person},
            {"member_added_carries_the_note_of_its_match", t_member_added_carries_the_note_of_its_match},
            {"dissolved_carries_its_reason_text", t_dissolved_carries_its_reason_text},
            {"recon_text_set_is_a_note_or_a_dissolve_reason", t_recon_text_set_is_a_note_or_a_dissolve_reason},
            {"recon_rejected_takes_the_fifteen_old_reasons", t_recon_rejected_takes_the_fifteen_old_reasons},
            {"device_set_takes_the_old_device_kinds", t_device_set_takes_the_old_device_kinds},
            {"report_set_bounds_every_rate_to_25_percent", t_report_set_bounds_every_rate_to_25_percent},
            {"fiscal_rejected_takes_the_nine_old_reasons", t_fiscal_rejected_takes_the_nine_old_reasons},
            {"marked_takes_the_nine_items_and_three_marks", t_marked_takes_the_nine_items_and_three_marks},
            {"closed_keeps_the_seven_figures", t_closed_keeps_the_seven_figures},
            {"reopened_keeps_its_56_byte_note", t_reopened_keeps_its_56_byte_note},
            {"class_set_takes_none_and_the_nine_classes", t_class_set_takes_none_and_the_nine_classes},
            {"monthend_rejected_takes_the_nine_old_reasons", t_monthend_rejected_takes_the_nine_old_reasons})
