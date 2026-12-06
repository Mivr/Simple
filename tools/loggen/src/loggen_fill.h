#ifndef TOOLS_LOGGEN_SRC_LOGGEN_FILL_H
#define TOOLS_LOGGEN_SRC_LOGGEN_FILL_H

#include "tools/loggen/src/loggen_internal.h"

enum {
    FILL_PEOPLE_COUNT = 1,
    FILL_BOOKED_NEW = 48,
    FILL_BOOKED_CHANGES = 208,
    FILL_RESERVATION_COUNT = FILL_BOOKED_NEW + FILL_BOOKED_CHANGES + 2,
    FILL_REQUESTS = 1024,
    FILL_COMMENTS = 4096,
    FILL_EDITS = 4096,
    FILL_ENTRIES = 6144,
    FILL_VOIDS = 512,
    FILL_COUNTS = 512,
    FILL_FORECASTS = 1024,
    FILL_PAYMENTS = 2048,
    FILL_OVERDUE_SECONDS = 2300,
    FILL_INVOICES = 8192,
    FILL_IBANS = 1024,
    FILL_ACCOUNTS = 16,
    FILL_STATEMENTS = 1024,
    FILL_LINE_BATCH = 16,
    FILL_DEVICES = 8,
    FILL_REPORTS = 1024,
    FILL_CLASSES = 512,
    FILL_MONTHS = 240,
    FILL_MONTH_CALLS = 9,
    FILL_PACKAGES = 128,
    FILL_CONTRACTS = 64,
    FILL_CATEGORIES = 64,
    FILL_SUBJECT = 255,
    FILL_POOL_MATCHES = 546,
    FILL_POOL_LINES = 64,
    FILL_EACH_FIRST = 67,
    FILL_EACH_LINES = 15583,
    FILL_EACH_BATCH = 16,
    FILL_SUBJECT_LINE = 65,
    FILL_LAST_MONTH = 683
};

void loggen_fill_people(loggen_t *gen, uint32_t index);
void loggen_fill_reservations(loggen_t *gen, uint32_t index);
void loggen_fill_requests(loggen_t *gen, uint32_t index);
void loggen_fill_comments(loggen_t *gen, uint32_t index);
void loggen_fill_edits(loggen_t *gen, uint32_t index);
void loggen_fill_entries(loggen_t *gen, uint32_t index);
void loggen_fill_entries_tail(loggen_t *gen, uint32_t index);
void loggen_fill_voids(loggen_t *gen, uint32_t index);
void loggen_fill_counts(loggen_t *gen, uint32_t index);
void loggen_fill_forecasts(loggen_t *gen, uint32_t index);
void loggen_fill_payments(loggen_t *gen, uint32_t index);
void loggen_fill_overdue(loggen_t *gen, uint32_t index);
void loggen_fill_invoice_files(loggen_t *gen, uint32_t index);
void loggen_fill_invoice_rest(loggen_t *gen, uint32_t index);
void loggen_fill_invoice_readings(loggen_t *gen, uint32_t index);
void loggen_fill_accounts(loggen_t *gen, uint32_t index);
void loggen_fill_statements(loggen_t *gen, uint32_t index);
void loggen_fill_devices(loggen_t *gen, uint32_t index);
void loggen_fill_reports(loggen_t *gen, uint32_t index);
void loggen_fill_classes(loggen_t *gen, uint32_t index);
void loggen_fill_months(loggen_t *gen, uint32_t index);
void loggen_fill_packages(loggen_t *gen, uint32_t index);
void loggen_fill_contracts(loggen_t *gen, uint32_t index);
void loggen_fill_categories(loggen_t *gen, uint32_t index);
void loggen_fill_subject(loggen_t *gen, uint32_t index);
void loggen_fill_pool(loggen_t *gen, uint32_t index);
void loggen_fill_each(loggen_t *gen, uint32_t index);
void loggen_fill_past(loggen_t *gen, uint32_t index);

#endif
