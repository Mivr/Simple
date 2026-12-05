#include "systems/money/money/catalog/money_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_entry *const money_entries[] = {
    &money_sales_put_receipt_entry,        &money_sales_put_taken_up_to_entry,   &money_sales_receipt_set_entry,
    &money_sales_night_totals_set_entry,   &money_sales_night_totals_dropped_entry, &money_sales_taken_up_to_entry,
    &money_sales_rejected_entry,           &money_sales_night_figures_entry,     &money_forecast_put_entry,
    &money_forecast_set_entry,             &money_forecast_cleared_entry,        &money_forecast_rejected_entry,
    &money_ledger_add_entry,               &money_ledger_void_entry,             &money_ledger_count_entry,
    &money_ledger_entry_added_entry,       &money_ledger_entry_voided_entry,     &money_ledger_count_recorded_entry,
    &money_ledger_rejected_entry,          &money_answered_money_entry,          &money_answered_cash_books_entry,
    &money_answered_cash_write_entry,      &money_imported_call_entry,           &clock_tick_entry,
    &call_asked_entry,                     &call_reply_entry,                    &declare_row_entry, &clock_wake_entry};

static const ev_catalog *const money_libraries[] = {&clock_library, &call_library, &declare_library};

const ev_catalog money_catalog = {
    .name = "money.money",
    .scope = MONEY_SCOPE,
    .entries = money_entries,
    .entry_count = sizeof money_entries / sizeof money_entries[0],
    .libraries = money_libraries,
    .library_count = sizeof money_libraries / sizeof money_libraries[0],
};
