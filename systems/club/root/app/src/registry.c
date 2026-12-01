#include "systems/club/root/app/src/registry.h"

#include "systems/club/access/keysync/keysync.h"
#include "systems/club/bank/banktool/banktool.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/bank/wallet/wallet.h"
#include "systems/club/books/bankbook/bankbook.h"
#include "systems/club/books/booktool/booktool.h"
#include "systems/club/books/closetool/closetool.h"
#include "systems/club/books/fiscal/fiscal.h"
#include "systems/club/books/monthcheck/monthcheck.h"
#include "systems/club/books/monthend/monthend.h"
#include "systems/club/books/recon/recon.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/calendar/caltool/caltool.h"
#include "systems/club/d1/d1sync/d1sync.h"
#include "systems/club/feedback/reqtool/reqtool.h"
#include "systems/club/feedback/requests/requests.h"
#include "systems/club/icash/icashsync/icashsync.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "systems/club/invoices/invtool/invtool.h"
#include "systems/club/money/forecast/forecast.h"
#include "systems/club/money/ledger/ledger.h"
#include "systems/club/money/ledgertool/ledgertool.h"
#include "systems/club/money/moneytool/moneytool.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/notify/alerttool/alerttool.h"
#include "systems/club/people/people/people.h"
#include "systems/club/people/peopletool/peopletool.h"
#include "systems/club/pos/catalog/catalog.h"
#include "systems/club/pos/postool/postool.h"
#include "systems/club/reservations/resv/resv.h"
#include "systems/club/reservations/resvtool/resvtool.h"
#include "systems/club/root/synctool/synctool.h"
#include "systems/club/staff/contracts/contracts.h"
#include "systems/club/staff/labourtool/labourtool.h"
#include "systems/club/staff/shifts/shifts.h"
#include "systems/club/staff/shifttool/shifttool.h"
#include "systems/club/viva/vivasync/vivasync.h"

const club_module_t *const app_modules[] = {
    &cal_module,
    &people_module,
    &requests_module,
    &sales_module,
    &forecast_module,
    &catalog_module,
    &resv_module,
    &shifts_module,
    &icashsync_module,
    &keysync_module,
    &d1sync_module,
    &ledger_module,
    &alerts_module,
    &cardpay_module,
    &wallet_module,
    &payreq_module,
    &vivasync_module,
    &invoices_module,
    &monthend_module,
    &bankbook_module,
    &recon_module,
    &fiscal_module,
    &monthcheck_module,
    &contracts_module,
};

const size_t app_n_modules = sizeof app_modules / sizeof app_modules[0];

const club_toolset_t *const app_toolsets[] = {
    &caltool_toolset,
    &peopletool_toolset,
    &synctool_toolset,
    &reqtool_toolset,
    &moneytool_toolset,
    &postool_toolset,
    &resvtool_toolset,
    &shifttool_toolset,
    &ledgertool_toolset,
    &alerttool_toolset,
    &banktool_toolset,
    &invtool_toolset,
    &booktool_toolset,
    &closetool_toolset,
    &labourtool_toolset,
};

const size_t app_n_toolsets = sizeof app_toolsets / sizeof app_toolsets[0];

const club_adapter_t *const app_adapters[] = {
    &icash_adapter,
    &access_adapter,
    &d1_adapter,
    &viva_adapter,
};

const size_t app_n_adapters = sizeof app_adapters / sizeof app_adapters[0];

static const mcp_action_t k_calendar_actions[] = {
    {{"upcoming", 8},
     {"Upcoming published events, soonest first, with times in UTC.", 60},
     {"list_upcoming_events", 20}},
    {{"find", 4},
     {"Events of one night or a range of nights, past or future, with the event ids other tools take.", 94},
     {"find_events", 11}},
    {{"series", 6}, {"Event series with their ids and number of upcoming events.", 58}, {"list_series", 11}},
};

static const mcp_action_t k_people_actions[] = {
    {{"list", 4}, {"People in id order; removed ones only with include_removed.", 59}, {"list_people", 11}},
    {{"add", 3}, {"Add a person; returns the new id.", 33}, {"add_person", 10}},
    {{"update", 6}, {"Rename a person or set or clear the sign-in email.", 50}, {"update_person", 13}},
    {{"remove", 6}, {"Remove a person from the active list; cannot be undone.", 55}, {"remove_person", 13}},
};

static const mcp_action_t k_sync_actions[] = {
    {{"status", 6},
     {"When each outside system last synced or failed, and what still waits to be sent.", 80},
     {"get_sync_status", 15}},
    {{"run", 3}, {"Sync one or all outside systems in the background now; then check status.", 73}, {"sync_now", 8}},
};

static const mcp_action_t k_feedback_actions[] = {
    {{"request", 7}, {"Ask for a new function of this server.", 38}, {"request_feature", 15}},
    {{"report", 6}, {"Report that something on this server does not work.", 51}, {"report_bug", 10}},
    {{"list", 4}, {"Requests and reports, most recently changed first, 20 per call.", 63}, {"list_requests", 13}},
    {{"get", 3}, {"One request in full, with history and comments.", 47}, {"get_request", 11}},
    {{"comment", 7}, {"Add a comment to a request.", 27}, {"comment_on_request", 18}},
    {{"edit", 4}, {"Change the title or body of your own open request.", 50}, {"edit_request", 12}},
    {{"withdraw", 8}, {"Withdraw your own open request.", 31}, {"withdraw_request", 16}},
    {{"set_status", 10}, {"Move a request to another status.", 33}, {"set_request_status", 18}},
};

static const mcp_action_t k_money_actions[] = {
    {{"get", 3}, {"Income of one night, split bar, door and other, with its forecast.", 66}, {"get_night_income", 16}},
    {{"list", 4}, {"Income night by night over at most 62 nights, with totals.", 58}, {"list_income", 11}},
    {{"set_forecast", 12}, {"Set the forecast of one night by hand.", 38}, {"set_night_forecast", 18}},
};

static const mcp_action_t k_pos_actions[] = {
    {{"list_products", 13}, {"Products with price, category and sync state.", 45}, {"list_products", 13}},
    {{"list_categories", 15}, {"Menu categories with their counts and defaults.", 47}, {"list_categories", 15}},
    {{"add_product", 11}, {"Ask the POS to add a product.", 29}, {"add_product", 11}},
    {{"update_product", 14},
     {"Ask the POS to change a product's name, category or price.", 58},
     {"update_product", 14}},
    {{"remove_product", 14}, {"Take a product off sale (it stays as retired).", 46}, {"remove_product", 14}},
    {{"restore_product", 15}, {"Put a retired product back on sale.", 35}, {"restore_product", 15}},
    {{"check_changes", 13}, {"Whether changes asked for here reached the POS.", 47}, {"get_product_change", 18}},
    {{"add_category", 12}, {"Ask the POS to add a category.", 30}, {"add_category", 12}},
    {{"update_category", 15}, {"Ask the POS to rename a category or change its order.", 53}, {"update_category", 15}},
    {{"remove_category", 15},
     {"Say how to delete a category, or drop one not yet on the POS.", 61},
     {"remove_category", 15}},
};

static const mcp_action_t k_reservations_actions[] = {
    {{"list", 4}, {"Reservations of one event or one night.", 39}, {"list_reservations", 17}},
    {{"get", 3}, {"One reservation in full, with its history.", 42}, {"get_reservation", 15}},
    {{"update", 6}, {"Change table, party size, arrival or notes.", 43}, {"update_reservation", 18}},
    {{"cancel", 6}, {"Cancel a reservation, with a reason.", 36}, {"cancel_reservation", 18}},
    {{"reinstate", 9}, {"Make a cancelled reservation active again.", 42}, {"reinstate_reservation", 21}},
    {{"book", 4}, {"Book a table for a guest.", 25}, {"book_reservation", 16}},
};

static const mcp_action_t k_shifts_actions[] = {
    {{"list", 4}, {"Shifts by event, night, range of nights or person.", 50}, {"list_shifts", 11}},
    {{"mine", 4}, {"Your own upcoming shifts.", 25}, {"my_shifts", 9}},
    {{"assign", 6}, {"Put a person on a shift.", 24}, {"assign_shift", 12}},
    {{"unassign", 8}, {"Take a person off a shift; the shift stays open.", 48}, {"unassign_shift", 14}},
    {{"add", 3}, {"Add one shift to one event.", 27}, {"add_shift", 9}},
    {{"remove", 6}, {"Remove one open shift from one event.", 37}, {"remove_shift", 12}},
    {{"list_defaults", 13}, {"Default shifts of event series.", 31}, {"list_default_shifts", 19}},
    {{"set_defaults", 12}, {"Replace the default shifts of a series.", 39}, {"set_default_shifts", 18}},
    {{"list_positions", 14}, {"Staff positions with default pay.", 33}, {"list_positions", 14}},
    {{"set_position", 12}, {"Add a position or change its name or pay.", 41}, {"set_position", 12}},
};

static const mcp_action_t k_cash_actions[] = {
    {{"list", 4}, {"Ledger lines of a range of nights with the balance after each.", 62}, {"list_cash_ledger", 16}},
    {{"balance", 7}, {"Book balance now or after a night, with the last count.", 55}, {"get_cash_balance", 16}},
    {{"summary", 7},
     {"Sums over a range of nights, and POS cash against till cash per night.", 70},
     {"get_cash_summary", 16}},
    {{"counts", 6}, {"Cash counts of a range of nights with their differences.", 56}, {"list_cash_counts", 16}},
    {{"add", 3}, {"Record cash put in or taken out.", 32}, {"add_cash_entry", 14}},
    {{"void", 4}, {"Void an entry; it stays listed as voided.", 41}, {"void_cash_entry", 15}},
    {{"count", 5}, {"Record a count of the cash against the book.", 44}, {"record_cash_count", 17}},
    {{"book_till", 9}, {"Book one night's POS cash as one income entry.", 46}, {"book_till_cash", 14}},
};

static const mcp_action_t k_notifications_actions[] = {
    {{"list", 4}, {"Notifications, newest first; open ones by default.", 50}, {"list_notifications", 18}},
    {{"mark_done", 9}, {"Mark a notification done, with an optional note; final.", 55}, {"mark_notification_done", 22}},
};

static const mcp_action_t k_bank_actions[] = {
    {{"card_income", 11},
     {"Viva card income against the receipts, per night or one night in detail.", 72},
     {"get_card_income", 15}},
    {{"wallet", 6}, {"Wallet balances and saved beneficiaries as last read from Viva.", 63}, {"get_wallet", 10}},
    {{"request_payment", 15}, {"Record a payment request to pay in the Viva app.", 48}, {"request_payment", 15}},
    {{"list_requests", 13}, {"Payment requests, or one in detail.", 35}, {"list_payment_requests", 21}},
    {{"mark_paid", 9}, {"Record that a request was paid in the Viva app.", 47}, {"mark_payment_paid", 17}},
    {{"cancel_request", 14}, {"Cancel an open payment request.", 31}, {"cancel_payment_request", 22}},
};

static const mcp_action_t k_invoices_actions[] = {
    {{"submit_file", 11}, {"Record a file found in the folder (for the reader).", 51}, {"submit_invoice_file", 19}},
    {{"list_files", 10}, {"Files waiting to be read (for the reader).", 42}, {"list_invoice_files_to_read", 26}},
    {{"submit_reading", 14},
     {"Record what was read from a file (for the reader).", 50},
     {"submit_invoice_reading", 22}},
    {{"list", 4}, {"Invoices with what is needed to pay them, and totals.", 53}, {"list_invoices", 13}},
    {{"get", 3}, {"One invoice with everything known about it.", 43}, {"get_invoice", 11}},
    {{"correct", 7}, {"Correct fields as a person read them.", 37}, {"correct_invoice", 15}},
    {{"link_payment", 12},
     {"Link an invoice to a cash entry or mark it paid elsewhere.", 58},
     {"link_invoice_payment", 20}},
    {{"unlink_payment", 14}, {"Remove an invoice's payment link.", 33}, {"unlink_invoice_payment", 22}},
    {{"mark_not_invoice", 16}, {"Mark a file as not an invoice.", 30}, {"mark_not_an_invoice", 19}},
};

static const mcp_action_t k_books_actions[] = {
    {{"accounts", 8}, {"Accounts, statement coverage, balances.", 39}, {"list_bank_accounts", 18}},
    {{"set_account", 11}, {"Add or change an account.", 25}, {"set_bank_account", 16}},
    {{"submit_statement", 16}, {"Reader: record a statement.", 27}, {"submit_bank_statement", 21}},
    {{"submit_lines", 12}, {"Reader: record up to 50 statement lines.", 40}, {"submit_bank_lines", 17}},
    {{"lines", 5}, {"Bank lines or cash entries, with matches.", 41}, {"list_bank_lines", 15}},
    {{"suggest", 7}, {"Proposed matches for unmatched money.", 37}, {"suggest_matches", 15}},
    {{"apply_suggestions", 17}, {"Make the matches suggest marks certain.", 39}, {"apply_certain_matches", 21}},
    {{"match", 5}, {"Explain money by documents or a reason; must balance.", 53}, {"match_money", 11}},
    {{"unmatch", 7}, {"Dissolve a wrong match; it stays listed.", 40}, {"dissolve_match", 14}},
    {{"void", 4}, {"Take a wrong line or statement out.", 35}, {"void_bank_entry", 15}},
};

static const mcp_action_t k_monthend_actions[] = {
    {{"status", 6}, {"A month's checklist and whether it can close.", 45}, {"get_month_status", 16}},
    {{"confirm", 7}, {"Confirm, waive or withdraw a step.", 34}, {"confirm_month_item", 18}},
    {{"devices", 7}, {"Fiscal devices and their monthly reports.", 41}, {"list_fiscal_devices", 19}},
    {{"set_device", 10}, {"Add or change a fiscal device.", 30}, {"set_fiscal_device", 17}},
    {{"submit_fiscal_report", 20}, {"Record a device's monthly report.", 33}, {"submit_fiscal_report", 20}},
    {{"fiscal", 6}, {"Fiscal reports against receipts or Z sums.", 42}, {"get_fiscal_month", 16}},
    {{"set_supplier_class", 18}, {"Set a supplier's expense class.", 31}, {"set_supplier_class", 18}},
    {{"pnl", 3}, {"Profit and loss, accounting or real.", 36}, {"get_month_pnl", 13}},
    {{"export", 6}, {"A part of a closed month's package, as CSV.", 43}, {"export_month", 12}},
    {{"close", 5}, {"Close a ready month, storing its figures.", 41}, {"close_month", 11}},
    {{"reopen", 6}, {"Reopen a closed month, with a reason.", 37}, {"reopen_month", 12}},
};

static const mcp_action_t k_labour_actions[] = {
    {{"contracts", 9}, {"Contracts and position roles.", 29}, {"list_contracts", 14}},
    {{"set_contract", 12}, {"Record or change a signed contract.", 35}, {"set_contract", 12}},
    {{"set_role", 8}, {"Count a position as bar, door or neither.", 41}, {"set_role", 8}},
    {{"report", 6}, {"Hours per declared person and week; findings.", 45}, {"get_labour_report", 17}},
    {{"coverage", 8}, {"Declared staff per hour against turnover.", 41}, {"get_staff_coverage", 18}},
    {{"approve_schedule", 16}, {"Approve a month's schedule as it stands.", 40}, {"approve_schedule", 16}},
    {{"export", 6}, {"A month's approved schedule or hours, as CSV.", 45}, {"export_schedule", 15}},
};

static const mcp_family_t k_families[] = {
    {{"calendar", 8},
     {"Calendar", 8},
     {"The venue's calendar: published events, events by night and event series. Reads only.", 85},
     k_calendar_actions,
     sizeof k_calendar_actions / sizeof k_calendar_actions[0]},
    {{"people", 6},
     {"People", 6},
     {"The venue's people (staff and owners) and their sign-in emails. Changes are immediate.", 86},
     k_people_actions,
     sizeof k_people_actions / sizeof k_people_actions[0]},
    {{"sync", 4},
     {"Sync", 4},
     {"The outside systems this server mirrors (point of sale, website and others): their sync state, "
      "and a sync on request that runs in the background without waiting.", 161},
     k_sync_actions,
     sizeof k_sync_actions / sizeof k_sync_actions[0]},
    {{"feedback", 8},
     {"Feedback", 8},
     {"Feature requests and bug reports about this server, with comments and statuses. Changes are immediate.", 102},
     k_feedback_actions,
     sizeof k_feedback_actions / sizeof k_feedback_actions[0]},
    {{"money", 5},
     {"Money", 5},
     {"Income per night from the point of sale, and income forecasts. Amounts in euro, VAT included. A "
      "forecast set here is immediate.", 127},
     k_money_actions,
     sizeof k_money_actions / sizeof k_money_actions[0]},
    {{"pos", 3},
     {"Point of sale", 13},
     {"The bar and door menu on the point-of-sale system (POS): products and categories. Changes wait "
      "until the POS accepts them.", 122},
     k_pos_actions,
     sizeof k_pos_actions / sizeof k_pos_actions[0]},
    {{"reservations", 12},
     {"Table reservations", 18},
     {"Table reservations of club events, mirrored with the website. Changes wait until the website has them.", 102},
     k_reservations_actions,
     sizeof k_reservations_actions / sizeof k_reservations_actions[0]},
    {{"shifts", 6},
     {"Staff shifts", 12},
     {"Staff shifts of club events, series default shifts and staff positions. Changes are immediate.", 94},
     k_shifts_actions,
     sizeof k_shifts_actions / sizeof k_shifts_actions[0]},
    {{"cash", 4},
     {"Cash ledger", 11},
     {"The club's cash ledger: cash put in and taken out, cash counts and the till cash of each night. "
      "Amounts in euro. Changes are immediate.", 135},
     k_cash_actions,
     sizeof k_cash_actions / sizeof k_cash_actions[0]},
    {{"notifications", 13},
     {"Notifications", 13},
     {"Notifications the system raised for the team: unpaid invoices, overdue payment requests, card income gaps, "
      "failing outside systems. Changes are immediate.", 154},
     k_notifications_actions,
     sizeof k_notifications_actions / sizeof k_notifications_actions[0]},
    {{"bank", 4},
     {"Bank", 4},
     {"Card income from Viva against the fiscal receipts, the Viva wallet, and payment requests a person pays in the "
      "Viva app. Changes are immediate and stay in this system; it never moves money.", 188},
     k_bank_actions,
     sizeof k_bank_actions / sizeof k_bank_actions[0]},
    {{"invoices", 8},
     {"Supplier invoices", 17},
     {"Supplier invoice files found in the invoices folder, what was read from them, and how each was paid. Changes "
      "are immediate and stay in this system.", 147},
     k_invoices_actions,
     sizeof k_invoices_actions / sizeof k_invoices_actions[0]},
    {{"books", 5},
     {"Bank books", 10},
     {"Bank accounts, statements, lines and their matches. Changes are immediate; no money moves.", 90},
     k_books_actions,
     sizeof k_books_actions / sizeof k_books_actions[0]},
    {{"monthend", 8},
     {"Month end", 9},
     {"Month end: checklist, fiscal reports, profit and loss, package and close. Changes are immediate.", 96},
     k_monthend_actions,
     sizeof k_monthend_actions / sizeof k_monthend_actions[0]},
    {{"labour", 6},
     {"Labour records", 14},
     {"Labour records from the recorded shifts, never changed here. Changes are immediate.", 83},
     k_labour_actions,
     sizeof k_labour_actions / sizeof k_labour_actions[0]},
};

const mcp_family_t *const app_families = k_families;

const size_t app_n_families = sizeof k_families / sizeof k_families[0];
