#include "systems/money/invoices/catalog/invoices_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_entry *const invoices_entries[] = {
    &invoices_file_added_entry, &invoices_reading_set_entry, &invoices_corrected_entry, &invoices_text_set_entry,
    &invoices_marked_entry, &invoices_payment_set_entry, &invoices_rejected_entry, &invoices_submit_file_entry,
    &invoices_submit_reading_entry, &invoices_correct_entry, &invoices_link_payment_entry,
    &invoices_unlink_payment_entry, &invoices_mark_not_invoice_entry, &invoices_set_payment_entry,
    &invoices_answered_files_entry, &invoices_answered_list_entry, &invoices_raise_refused_entry, &clock_tick_entry,
    &call_asked_entry, &call_reply_entry, &declare_row_entry, &clock_wake_entry};

static const ev_catalog *const invoices_libraries[] = {&clock_library, &call_library, &declare_library};

const ev_catalog invoices_catalog = {
    .name = "money.invoices",
    .scope = INVOICES_SCOPE,
    .entries = invoices_entries,
    .entry_count = sizeof invoices_entries / sizeof invoices_entries[0],
    .libraries = invoices_libraries,
    .library_count = sizeof invoices_libraries / sizeof invoices_libraries[0],
};
