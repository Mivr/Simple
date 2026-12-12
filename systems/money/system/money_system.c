#include "systems/money/system/money_system.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/money/bank/bank_ask/bank_ask.h"
#include "systems/money/bank/cardpay/cardpay.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/bank/view_card/view_card.h"
#include "systems/money/bank/view_requests/view_requests.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/books/ask_close/ask_close.h"
#include "systems/money/books/ask_lines/ask_lines.h"
#include "systems/money/books/ask_match/ask_match.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthchange/monthchange.h"
#include "systems/money/books/monthcheck/monthcheck.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/planner/planner.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/books/rules/rules.h"
#include "systems/money/books/view_devices/view_devices.h"
#include "systems/money/books/view_export/view_export.h"
#include "systems/money/books/view_lines/view_lines.h"
#include "systems/money/books/view_match/view_match.h"
#include "systems/money/books/view_pnl/view_pnl.h"
#include "systems/money/books/view_status/view_status.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/invoices/invoices.h"
#include "systems/money/invoices/invoices_ask/invoices_ask.h"
#include "systems/money/invoices/view_files/view_files.h"
#include "systems/money/invoices/view_list/view_list.h"
#include "systems/money/invoices/watch/watch.h"
#include "systems/money/money/ask_cash/ask_cash.h"
#include "systems/money/money/ask_money/ask_money.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/forecast/forecast.h"
#include "systems/money/money/ledger/ledger.h"
#include "systems/money/money/sales/sales.h"
#include "systems/money/money/view_cash_books/view_cash_books.h"
#include "systems/money/money/view_cash_write/view_cash_write.h"
#include "systems/money/money/view_money/view_money.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/changes/changes.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/pos/pos_ask/pos_ask.h"
#include "systems/money/pos/view_categories/view_categories.h"
#include "systems/money/pos/view_products/view_products.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

static money_sales_shared_state money_sales_shared_object;
static money_ledger_shared_state money_ledger_shared_object;
static money_bank_state money_bank_shared_object;
static money_invoices_state money_invoices_shared_object;
static money_venue_state money_venue_shared_object;

static forecast_state money_forecast_object;
static declare_state money_money_declare_object;
static call_state money_money_call_object;

static items_state money_items_object;
static declare_state money_pos_declare_object;
static call_state money_pos_call_object;

static wallet_state money_wallet_object;
static payreq_state money_payreq_object;
static declare_state money_bank_declare_object;
static call_state money_bank_call_object;

static watch_state money_watch_object;
static declare_state money_invoices_declare_object;
static call_state money_invoices_call_object;

static bankbook_state money_bankbook_object;
static recon_state money_recon_object;
static fiscal_state money_fiscal_object;
static monthend_state money_monthend_object;
static monthcheck_state money_monthcheck_object;
static monthchange_state money_monthchange_object;
static declare_state money_books_declare_object;
static call_state money_books_call_object;

static const declare_state money_money_declare_initial = {
    .table = {.tools = money_rows, .tool_count = MONEY_TOOLS},
    .progress = {.own = {.system = MONEY_SYSTEM_NUMBER, .slot = MONEY_MONEY_SLOT}}};

static const declare_state money_pos_declare_initial = {
    .table = {.tools = pos_rows, .tool_count = POS_TOOLS},
    .progress = {.own = {.system = MONEY_SYSTEM_NUMBER, .slot = MONEY_POS_SLOT}}};

static const declare_state money_bank_declare_initial = {
    .table = {.tools = bank_rows, .tool_count = BANK_TOOLS},
    .progress = {.own = {.system = MONEY_SYSTEM_NUMBER, .slot = MONEY_BANK_SLOT}}};

static const declare_state money_invoices_declare_initial = {
    .table = {.tools = invoices_rows, .tool_count = INVOICES_TOOLS},
    .progress = {.own = {.system = MONEY_SYSTEM_NUMBER, .slot = MONEY_INVOICES_SLOT}}};

static const declare_state money_books_declare_initial = {
    .table = {.tools = books_rows, .tool_count = BOOKS_TOOLS},
    .progress = {.own = {.system = MONEY_SYSTEM_NUMBER, .slot = MONEY_BOOKS_SLOT}}};

static const ev_instance money_shared[MONEY_SHARED_INSTANCES] = {
    {.module = &money_sales_shared_module, .state = &money_sales_shared_object,
     .state_bytes = sizeof money_sales_shared_object},
    {.module = &money_ledger_shared_module, .state = &money_ledger_shared_object,
     .state_bytes = sizeof money_ledger_shared_object},
    {.module = &money_bank_module, .state = &money_bank_shared_object, .state_bytes = sizeof money_bank_shared_object},
    {.module = &money_invoices_module, .state = &money_invoices_shared_object,
     .state_bytes = sizeof money_invoices_shared_object},
    {.module = &money_venue_module, .state = &money_venue_shared_object, .state_bytes = sizeof money_venue_shared_object},
};

static const ev_instance money_money_instances[MONEY_MONEY_INSTANCES] = {
    {.module = &sales_module},
    {.module = &forecast_module, .state = &money_forecast_object, .state_bytes = sizeof money_forecast_object},
    {.module = &ledger_module},
    {.module = &ask_money_module},
    {.module = &ask_cash_module},
    {.module = &view_money_module},
    {.module = &view_cash_books_module},
    {.module = &view_cash_write_module},
    {.module = &declare_module, .state = &money_money_declare_object, .initial = &money_money_declare_initial,
     .state_bytes = sizeof money_money_declare_object},
    {.module = &call_2_module, .state = &money_money_call_object, .state_bytes = sizeof money_money_call_object},
};

static const ev_instance money_pos_instances[MONEY_POS_INSTANCES] = {
    {.module = &items_module, .state = &money_items_object, .state_bytes = sizeof money_items_object},
    {.module = &changes_module},
    {.module = &pos_ask_module},
    {.module = &view_products_module},
    {.module = &view_categories_module},
    {.module = &declare_module, .state = &money_pos_declare_object, .initial = &money_pos_declare_initial,
     .state_bytes = sizeof money_pos_declare_object},
    {.module = &call_2_module, .state = &money_pos_call_object, .state_bytes = sizeof money_pos_call_object},
};

static const ev_bind money_payreq_binds[] = {{PAYREQ_BIND_RECEIPT_SET, MONEY_SALES_RECEIPT_SET},
                                            {PAYREQ_BIND_NIGHT_TOTALS_SET, MONEY_SALES_NIGHT_TOTALS_SET},
                                            {PAYREQ_BIND_NIGHT_TOTALS_DROPPED, MONEY_SALES_NIGHT_TOTALS_DROPPED},
                                            {PAYREQ_BIND_TAKEN_UP_TO, MONEY_SALES_TAKEN_UP_TO},
                                            {PAYREQ_BIND_SALES_REJECTED, MONEY_SALES_REJECTED}};

static const ev_bind money_watch_binds[] = {{WATCH_BIND_PAYREQ_ADDED, BANK_PAYREQ_ADDED},
                                           {WATCH_BIND_PAYMENT_MARKED, BANK_PAYREQ_PAYMENT_MARKED},
                                           {WATCH_BIND_CANCEL_RECORDED, BANK_PAYREQ_CANCEL_RECORDED},
                                           {WATCH_BIND_LEDGER_ADDED, MONEY_LEDGER_ENTRY_ADDED},
                                           {WATCH_BIND_LEDGER_VOIDED, MONEY_LEDGER_ENTRY_VOIDED}};

static const ev_bind money_monthcheck_binds[] = {
    {MONTHCHECK_BIND_LEDGER_ADDED, MONEY_LEDGER_ENTRY_ADDED},
    {MONTHCHECK_BIND_LEDGER_VOIDED, MONEY_LEDGER_ENTRY_VOIDED},
    {MONTHCHECK_BIND_LEDGER_COUNTED, MONEY_LEDGER_COUNT_RECORDED},
    {MONTHCHECK_BIND_RECEIPT_SET, MONEY_SALES_RECEIPT_SET},
    {MONTHCHECK_BIND_NIGHT_TOTALS_SET, MONEY_SALES_NIGHT_TOTALS_SET},
    {MONTHCHECK_BIND_NIGHT_TOTALS_DROPPED, MONEY_SALES_NIGHT_TOTALS_DROPPED},
    {MONTHCHECK_BIND_TAKEN_UP_TO, MONEY_SALES_TAKEN_UP_TO}};

static const ev_bind money_monthchange_binds[] = {
    {MONTHCHANGE_BIND_LEDGER_ADDED, MONEY_LEDGER_ENTRY_ADDED},
    {MONTHCHANGE_BIND_LEDGER_VOIDED, MONEY_LEDGER_ENTRY_VOIDED},
    {MONTHCHANGE_BIND_INVOICE_FILED, INVOICES_FILE_ADDED},
    {MONTHCHANGE_BIND_INVOICE_READ, INVOICES_READING_SET},
    {MONTHCHANGE_BIND_INVOICE_CORRECTED, INVOICES_CORRECTED},
    {MONTHCHANGE_BIND_INVOICE_MARKED, INVOICES_MARKED},
    {MONTHCHANGE_BIND_INVOICE_PAID, INVOICES_PAYMENT_SET},
    {MONTHCHANGE_BIND_RECEIPT_SET, MONEY_SALES_RECEIPT_SET},
    {MONTHCHANGE_BIND_NIGHT_TOTALS_SET, MONEY_SALES_NIGHT_TOTALS_SET},
    {MONTHCHANGE_BIND_NIGHT_TOTALS_DROPPED, MONEY_SALES_NIGHT_TOTALS_DROPPED},
    {MONTHCHANGE_BIND_TAKEN_UP_TO, MONEY_SALES_TAKEN_UP_TO}};

static const ev_instance money_bank_instances[MONEY_BANK_INSTANCES] = {
    {.module = &cardpay_module},
    {.module = &wallet_module, .state = &money_wallet_object, .state_bytes = sizeof money_wallet_object},
    {.module = &payreq_module, .state = &money_payreq_object, .state_bytes = sizeof money_payreq_object,
     .binds = money_payreq_binds, .bind_count = sizeof money_payreq_binds / sizeof money_payreq_binds[0]},
    {.module = &bank_ask_module},
    {.module = &view_card_module},
    {.module = &view_requests_module},
    {.module = &declare_module, .state = &money_bank_declare_object, .initial = &money_bank_declare_initial,
     .state_bytes = sizeof money_bank_declare_object},
    {.module = &call_2_module, .state = &money_bank_call_object, .state_bytes = sizeof money_bank_call_object},
};

static const ev_instance money_invoices_instances[MONEY_INVOICES_INSTANCES] = {
    {.module = &invoices_module},
    {.module = &watch_module, .state = &money_watch_object, .state_bytes = sizeof money_watch_object,
     .binds = money_watch_binds, .bind_count = sizeof money_watch_binds / sizeof money_watch_binds[0]},
    {.module = &invoices_ask_module},
    {.module = &view_list_module},
    {.module = &view_files_module},
    {.module = &declare_module, .state = &money_invoices_declare_object, .initial = &money_invoices_declare_initial,
     .state_bytes = sizeof money_invoices_declare_object},
    {.module = &call_2_module, .state = &money_invoices_call_object, .state_bytes = sizeof money_invoices_call_object},
};

static const ev_instance money_books_instances[MONEY_BOOKS_INSTANCES] = {
    {.module = &bankbook_module, .state = &money_bankbook_object, .state_bytes = sizeof money_bankbook_object},
    {.module = &recon_module, .state = &money_recon_object, .state_bytes = sizeof money_recon_object},
    {.module = &fiscal_module, .state = &money_fiscal_object, .state_bytes = sizeof money_fiscal_object},
    {.module = &monthend_module, .state = &money_monthend_object, .state_bytes = sizeof money_monthend_object},
    {.module = &monthcheck_module, .state = &money_monthcheck_object, .state_bytes = sizeof money_monthcheck_object,
     .binds = money_monthcheck_binds, .bind_count = sizeof money_monthcheck_binds / sizeof money_monthcheck_binds[0]},
    {.module = &monthchange_module, .state = &money_monthchange_object, .state_bytes = sizeof money_monthchange_object,
     .binds = money_monthchange_binds, .bind_count = sizeof money_monthchange_binds / sizeof money_monthchange_binds[0]},
    {.module = &rules_module},
    {.module = &planner_module},
    {.module = &ask_lines_module},
    {.module = &ask_match_module},
    {.module = &ask_close_module},
    {.module = &view_lines_module},
    {.module = &view_match_module},
    {.module = &view_status_module},
    {.module = &view_pnl_module},
    {.module = &view_devices_module},
    {.module = &view_export_module},
    {.module = &declare_module, .state = &money_books_declare_object, .initial = &money_books_declare_initial,
     .state_bytes = sizeof money_books_declare_object},
    {.module = &call_2_module, .state = &money_books_call_object, .state_bytes = sizeof money_books_call_object},
};

static const ev_subsystem money_subsystems[] = {
    {.name = "money", .catalog = &money_catalog, .instances = money_money_instances,
     .instance_count = MONEY_MONEY_INSTANCES},
    {.name = "pos", .catalog = &pos_catalog, .instances = money_pos_instances, .instance_count = MONEY_POS_INSTANCES},
    {.name = "bank", .catalog = &bank_catalog, .instances = money_bank_instances, .instance_count = MONEY_BANK_INSTANCES},
    {.name = "invoices", .catalog = &invoices_catalog, .instances = money_invoices_instances,
     .instance_count = MONEY_INVOICES_INSTANCES},
    {.name = "books", .catalog = &books_catalog, .instances = money_books_instances,
     .instance_count = MONEY_BOOKS_INSTANCES},
};

static const ev_kind_ref money_inputs[MONEY_INPUT_COUNT] = {
    {MONEY_CLOCK_TICK, &clock_tick_entry},
    {POS_CLOCK_TICK, &clock_tick_entry},
    {BANK_CLOCK_TICK, &clock_tick_entry},
    {INVOICES_CLOCK_TICK, &clock_tick_entry},
    {BOOKS_CLOCK_TICK, &clock_tick_entry},
};

static const ev_kind_ref money_outlets[] = {
    {MONEY_CLOCK_WAKE, &clock_wake_entry}, {POS_CLOCK_WAKE, &clock_wake_entry}, {BANK_CLOCK_WAKE, &clock_wake_entry},
    {INVOICES_CLOCK_WAKE, &clock_wake_entry}, {BOOKS_CLOCK_WAKE, &clock_wake_entry},
};

const ev_system money_system = {
    .name = "money",
    .subsystems = money_subsystems,
    .subsystem_count = sizeof money_subsystems / sizeof money_subsystems[0],
    .foreign = &money_foreign,
    .shared = money_shared,
    .shared_count = MONEY_SHARED_INSTANCES,
    .inputs = money_inputs,
    .input_count = MONEY_INPUT_COUNT,
    .outlets = money_outlets,
    .outlet_count = sizeof money_outlets / sizeof money_outlets[0],
    .step_bytes = MONEY_STEP_BYTES,
    .inbox_bytes = MONEY_INBOX_BYTES,
    .inbox_inputs = MONEY_INBOX_INPUTS,
};
