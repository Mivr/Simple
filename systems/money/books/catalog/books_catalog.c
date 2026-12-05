#include "systems/money/books/catalog/books_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_entry *const books_entries[] = {
    &books_bankbook_account_set_entry, &books_bankbook_statement_set_entry, &books_bankbook_line_set_entry,
    &books_bankbook_text_set_entry, &books_bankbook_rejected_entry, &books_bankbook_voided_entry,
    &books_recon_member_added_entry, &books_recon_dissolved_entry, &books_recon_text_set_entry,
    &books_recon_rejected_entry, &books_fiscal_device_set_entry, &books_fiscal_report_set_entry,
    &books_fiscal_rejected_entry, &books_monthend_marked_entry, &books_monthend_closed_entry,
    &books_monthend_reopened_entry, &books_monthend_class_set_entry, &books_monthend_rejected_entry,
    &books_set_account_entry, &books_submit_statement_entry, &books_submit_lines_entry, &books_suggest_entry,
    &books_apply_suggestions_entry, &books_match_entry, &books_unmatch_entry, &books_void_entry,
    &books_monthend_confirm_entry, &books_monthend_set_device_entry, &books_monthend_submit_fiscal_report_entry,
    &books_monthend_set_supplier_class_entry, &books_monthend_close_entry, &books_monthend_reopen_entry,
    &books_answered_lines_entry, &books_answered_batch_entry, &books_answered_match_entry,
    &books_answered_status_entry, &books_answered_pnl_entry, &books_answered_devices_entry,
    &books_answered_export_entry, &books_raise_refused_entry, &clock_tick_entry, &call_asked_entry, &call_reply_entry,
    &declare_row_entry, &clock_wake_entry};

static const ev_catalog *const books_libraries[] = {&clock_library, &call_library, &declare_library};

const ev_catalog books_catalog = {
    .name = "money.books",
    .scope = BOOKS_SCOPE,
    .entries = books_entries,
    .entry_count = sizeof books_entries / sizeof books_entries[0],
    .libraries = books_libraries,
    .library_count = sizeof books_libraries / sizeof books_libraries[0],
};
