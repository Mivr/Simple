#include "tools/loggen/src/loggen_fill.h"

const loggen_stage loggen_stages[] = {
    {"people", loggen_fill_people, FILL_PEOPLE_COUNT},
    {"reservations", loggen_fill_reservations, FILL_RESERVATION_COUNT},
    {"feedback_requests", loggen_fill_requests, FILL_REQUESTS + 1},
    {"feedback_comments", loggen_fill_comments, FILL_COMMENTS + 1},
    {"feedback_edits", loggen_fill_edits, FILL_EDITS + 1},
    {"cash_head", loggen_fill_entries, FILL_VOIDS + 1},
    {"cash_tail", loggen_fill_entries_tail, FILL_ENTRIES - FILL_VOIDS},
    {"cash_voids", loggen_fill_voids, FILL_VOIDS + 1},
    {"cash_counts", loggen_fill_counts, FILL_COUNTS + 1},
    {"forecasts", loggen_fill_forecasts, FILL_FORECASTS + 1},
    {"payments", loggen_fill_payments, FILL_PAYMENTS + 1},
    {"overdue", loggen_fill_overdue, 1},
    {"invoice_first", loggen_fill_invoice_files, FILL_IBANS + 1},
    {"invoice_readings", loggen_fill_invoice_readings, FILL_IBANS + 1},
    {"invoice_rest", loggen_fill_invoice_rest, FILL_INVOICES - FILL_IBANS},
    {"bank_accounts", loggen_fill_accounts, FILL_ACCOUNTS + 1},
    {"bank_statements", loggen_fill_statements, FILL_STATEMENTS + 2},
    {"fiscal_devices", loggen_fill_devices, FILL_DEVICES + 1},
    {"fiscal_reports", loggen_fill_reports, FILL_REPORTS + 1},
    {"supplier_classes", loggen_fill_classes, FILL_CLASSES + 1},
    {"contracts", loggen_fill_contracts, FILL_CONTRACTS + 1},
    {"categories", loggen_fill_categories, FILL_CATEGORIES + 1},
    {"match_subject", loggen_fill_subject, FILL_SUBJECT + 1},
    {"match_pool", loggen_fill_pool, FILL_POOL_MATCHES},
    {"match_each", loggen_fill_each, (FILL_EACH_LINES + FILL_EACH_BATCH - 1) / FILL_EACH_BATCH},
    {"match_past", loggen_fill_past, 1},
    {"months", loggen_fill_months, FILL_MONTHS * FILL_MONTH_CALLS + 1},
    {"packages", loggen_fill_packages, FILL_PACKAGES + 1},
};

const uint32_t loggen_stage_total = sizeof loggen_stages / sizeof loggen_stages[0];
