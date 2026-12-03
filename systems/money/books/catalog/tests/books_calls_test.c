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

static void t_set_account_adds_with_account_0_and_names_what_changes(ctest_t *test) {
    const ev_entry *entry = &books_set_account_entry;
    take(test, entry, "account", 0);
    take(test, entry, "account", BOOKS_ACCOUNTS_MAX);
    take(test, entry, "given", BOOKS_ACCOUNT_GIVEN_ALL);
    refuse(test, entry, "given", BOOKS_ACCOUNT_GIVEN_ALL + 1);
    refuse(test, entry, "iban_len", BOOKS_IBAN_MAX + 1);
    refuse(test, entry, "closed_day", BOOKS_DAY_MAX + 1);
    refuse(test, entry, "call.ticket.caller", 0);
}

static void t_submit_statement_takes_a_new_or_a_held_statement(ctest_t *test) {
    const ev_entry *entry = &books_submit_statement_entry;
    take(test, entry, "statement", 0);
    refuse(test, entry, "account", 0);
    take(test, entry, "n_lines", BOOKS_LINE_COUNT_MAX);
    refuse(test, entry, "n_lines", BOOKS_LINE_COUNT_MAX + 1);
    refuse(test, entry, "file", BOOKS_FILES_MAX + 1);
    take(test, entry, "source", 0);
}

static void t_submit_lines_records_take_the_ask_ranges(ctest_t *test) {
    const ev_entry *entry = &books_submit_lines_entry;
    CHECK_EQ_I64(test, books_kit_with_records(entry, "booked_day", BOOKS_DAY_MIN - 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, books_kit_with_records(entry, "value_day", 0), EVCAT_VALID);
    CHECK_EQ_I64(test, books_kit_with_records(entry, "amount_cents", -BOOKS_AMOUNT_MAX_CENTS), EVCAT_VALID);
    CHECK_EQ_I64(test, books_kit_with_records(entry, "amount_cents", BOOKS_AMOUNT_MAX_CENTS + 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, books_kit_with_records(entry, "balance_cents", INT64_MIN), EVCAT_VALID);
    CHECK_EQ_I64(test, books_kit_with_records(entry, "reserved", 1), EVCAT_NOT_ZERO);
    refuse(test, entry, "statement", 0);
}

static void t_suggest_reads_a_month_or_range_of_one_account_or_source(ctest_t *test) {
    const ev_entry *entry = &books_suggest_entry;
    refuse(test, entry, "from_day", 0);
    take(test, entry, "source", BOOKS_FROM_CASH);
    refuse(test, entry, "source", BOOKS_FROM_CASH + 1);
    refuse(test, entry, "offset", BOOKS_OFFSET_MAX + 1);
}

static void t_apply_suggestions_names_a_month(ctest_t *test) {
    refuse(test, &books_apply_suggestions_entry, "month_day", BOOKS_DAY_MAX + 1);
    take(test, &books_apply_suggestions_entry, "account", BOOKS_ACCOUNTS_MAX);
}

static void t_match_carries_its_plan_as_member_records(ctest_t *test) {
    const ev_entry *entry = &books_match_entry;
    CHECK_EQ_U64(test, entry->tail_record_bytes, sizeof(books_match_member));
    take(test, entry, "member_count", BOOKS_MATCH_MEMBERS_MAX);
    take(test, entry, "note_len", BOOKS_NOTE_MAX);
    refuse(test, entry, "note_len", BOOKS_NOTE_MAX + 1);
    refuse(test, entry, "reason", BOOKS_REASON_MAX + 1);
    refuse(test, entry, "payee", BOOKS_PAYEE_MAX + 1);
    CHECK_EQ_U64(test, books_kit_field(entry, "note")->count, BOOKS_NOTE_MAX);
}

static void t_unmatch_carries_why_as_its_tail(ctest_t *test) {
    refuse(test, &books_unmatch_entry, "why_len", 0);
    take(test, &books_unmatch_entry, "why_len", BOOKS_NOTE_MAX);
    refuse(test, &books_unmatch_entry, "match", 0);
}

static void t_void_names_a_line_or_statement_and_a_reason(ctest_t *test) {
    take(test, &books_void_entry, "what", BOOKS_VOID_STATEMENT);
    refuse(test, &books_void_entry, "what", 0);
    refuse(test, &books_void_entry, "reason", BOOKS_VOID_OTHER + 1);
}

static void t_confirm_takes_an_item_a_mark_and_a_48_byte_note(ctest_t *test) {
    const ev_entry *entry = &books_monthend_confirm_entry;
    refuse(test, entry, "item", 0);
    take(test, entry, "action", BOOKS_MARK_WAIVE);
    take(test, entry, "note_len", BOOKS_MARK_NOTE_MAX);
    refuse(test, entry, "note_len", BOOKS_MARK_NOTE_MAX + 1);
}

static void t_set_device_adds_with_device_0(ctest_t *test) {
    const ev_entry *entry = &books_monthend_set_device_entry;
    take(test, entry, "device", 0);
    refuse(test, entry, "device", BOOKS_DEVICES_MAX + 1);
    take(test, entry, "given", BOOKS_DEVICE_GIVEN_ALL);
    refuse(test, entry, "given", BOOKS_DEVICE_GIVEN_ALL + 1);
    refuse(test, entry, "serial_len", BOOKS_SERIAL_MAX + 1);
}

static void t_submit_fiscal_report_says_which_figures_were_given(ctest_t *test) {
    const ev_entry *entry = &books_monthend_submit_fiscal_report_entry;
    take(test, entry, "figures_given", BOOKS_FIGURES_GIVEN_ALL);
    refuse(test, entry, "figures_given", BOOKS_FIGURES_GIVEN_ALL + 1);
    refuse(test, entry, "device", 0);
    refuse(test, entry, "rates", BOOKS_RATE_MAX + 1);
}

static void t_set_supplier_class_takes_an_eik_of_9_or_13(ctest_t *test) {
    refuse(test, &books_monthend_set_supplier_class_entry, "eik_len", BOOKS_EIK_MIN - 1);
    take(test, &books_monthend_set_supplier_class_entry, "eik_len", BOOKS_EIK_MAX);
    refuse(test, &books_monthend_set_supplier_class_entry, "eik_len", BOOKS_EIK_MAX + 1);
}

static void t_close_and_reopen_name_a_month(ctest_t *test) {
    refuse(test, &books_monthend_close_entry, "month_day", BOOKS_DAY_MIN - 1);
    refuse(test, &books_monthend_reopen_entry, "reason_len", 0);
    take(test, &books_monthend_reopen_entry, "reason_len", BOOKS_REOPEN_NOTE_MAX);
}

static void t_every_answer_takes_the_six_outcomes(ctest_t *test) {
    const ev_entry *answers[] = {&books_answered_lines_entry,  &books_answered_batch_entry, &books_answered_match_entry,
                                 &books_answered_status_entry, &books_answered_pnl_entry,   &books_answered_devices_entry,
                                 &books_answered_export_entry};
    for (size_t index = 0; index < sizeof answers / sizeof answers[0]; index++) {
        refuse(test, answers[index], "outcome", 0);
        take(test, answers[index], "outcome", BOOKS_OUTCOME_BROKEN);
        refuse(test, answers[index], "outcome", BOOKS_OUTCOME_BROKEN + 1);
    }
}

static void t_every_text_answer_carries_up_to_4096_bytes(ctest_t *test) {
    const ev_entry *answers[] = {&books_answered_lines_entry, &books_answered_match_entry, &books_answered_status_entry,
                                 &books_answered_pnl_entry,   &books_answered_devices_entry, &books_answered_export_entry};
    for (size_t index = 0; index < sizeof answers / sizeof answers[0]; index++) {
        take(test, answers[index], "text_bytes", BOOKS_ANSWERED_TEXT_MAX);
        refuse(test, answers[index], "text_bytes", BOOKS_ANSWERED_TEXT_MAX + 1);
    }
}

static void t_batch_answers_one_result_per_line(ctest_t *test) {
    const ev_entry *entry = &books_answered_batch_entry;
    CHECK_EQ_U64(test, entry->tail_record_bytes, sizeof(books_line_result));
    CHECK_EQ_I64(test, books_kit_with_records(entry, "outcome", BOOKS_LINE_HELD), EVCAT_VALID);
    CHECK_EQ_I64(test, books_kit_with_records(entry, "outcome", 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, books_kit_with_records(entry, "stopped_field", BOOKS_TEXT_PARTY_ACCOUNT + 1), EVCAT_OUT_OF_RANGE);
}

static void t_answers_bound_the_fields_their_views_print(ctest_t *test) {
    refuse(test, &books_answered_status_entry, "not_ready", BOOKS_ITEMS_ALL + 1);
    refuse(test, &books_answered_pnl_entry, "view", BOOKS_VIEW_BOTH + 1);
    refuse(test, &books_answered_export_entry, "part", BOOKS_PART_CASH + 1);
    refuse(test, &books_answered_match_entry, "item_kind", BOOKS_MEMBER_REASON + 1);
    refuse(test, &books_answered_devices_entry, "device", BOOKS_DEVICES_MAX + 1);
    refuse(test, &books_answered_lines_entry, "status", BOOKS_STATUS_ALL + 1);
}

CTEST_SUITE("books_calls",
            {"set_account_adds_with_account_0_and_names_what_changes",
             t_set_account_adds_with_account_0_and_names_what_changes},
            {"submit_statement_takes_a_new_or_a_held_statement", t_submit_statement_takes_a_new_or_a_held_statement},
            {"submit_lines_records_take_the_ask_ranges", t_submit_lines_records_take_the_ask_ranges},
            {"suggest_reads_a_month_or_range_of_one_account_or_source",
             t_suggest_reads_a_month_or_range_of_one_account_or_source},
            {"apply_suggestions_names_a_month", t_apply_suggestions_names_a_month},
            {"match_carries_its_plan_as_member_records", t_match_carries_its_plan_as_member_records},
            {"unmatch_carries_why_as_its_tail", t_unmatch_carries_why_as_its_tail},
            {"void_names_a_line_or_statement_and_a_reason", t_void_names_a_line_or_statement_and_a_reason},
            {"confirm_takes_an_item_a_mark_and_a_48_byte_note", t_confirm_takes_an_item_a_mark_and_a_48_byte_note},
            {"set_device_adds_with_device_0", t_set_device_adds_with_device_0},
            {"submit_fiscal_report_says_which_figures_were_given",
             t_submit_fiscal_report_says_which_figures_were_given},
            {"set_supplier_class_takes_an_eik_of_9_or_13", t_set_supplier_class_takes_an_eik_of_9_or_13},
            {"close_and_reopen_name_a_month", t_close_and_reopen_name_a_month},
            {"every_answer_takes_the_six_outcomes", t_every_answer_takes_the_six_outcomes},
            {"every_text_answer_carries_up_to_4096_bytes", t_every_text_answer_carries_up_to_4096_bytes},
            {"batch_answers_one_result_per_line", t_batch_answers_one_result_per_line},
            {"answers_bound_the_fields_their_views_print", t_answers_bound_the_fields_their_views_print})
