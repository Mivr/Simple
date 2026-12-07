#include "tools/loggen/src/loggen_fill.h"

#include "tools/loggen/src/loggen_format.h"

enum { STATEMENT_MONTH_FIRST = 444, STATEMENT_MONTH_COUNT = 240, STATEMENT_ACCOUNTS = 16, LINE_NIGHT = 1 };

static uint64_t statement_day(uint32_t statement) {
    uint64_t month = STATEMENT_MONTH_FIRST + statement % STATEMENT_MONTH_COUNT;
    return loggen_days_from_civil(1970u + month / 12u, month % 12u + 1u, 1u + statement / STATEMENT_MONTH_COUNT);
}

void loggen_fill_invoice_files(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_INVOICE_FILE, loggen_with(index, 1000u + index % 5000u, LOGGEN_START_CLOCK - 1000));
}

void loggen_fill_invoice_rest(loggen_t *gen, uint32_t index) {
    loggen_fill_invoice_files(gen, index + FILL_IBANS + 1u);
}

void loggen_fill_invoice_readings(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_INVOICE_READING, loggen_with(1u + index, index, LOGGEN_START_NIGHT - 30u));
}

void loggen_fill_accounts(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_BOOKS_ACCOUNT, loggen_with(index, 0, 0));
}

static void put_line(loggen_t *gen, uint32_t statement, uint32_t place) {
    uint64_t number = (uint64_t)statement * FILL_LINE_BATCH + place + 1u;
    if (place > 0) {
        loggen_put(gen, ",");
    }
    loggen_text(gen, "{\"booked_date\":\"<date:a>\",\"amount\":-<euro:b>,\"bank_ref\":\"b<c>\",\"seq\":",
                loggen_with(statement_day(statement), number, number));
    loggen_put_u64(gen, place + 1u);
    loggen_put(gen, "}");
}

static void put_statement(loggen_t *gen, uint32_t statement) {
    uint32_t account = statement % STATEMENT_ACCOUNTS;
    loggen_call(gen, LOGGEN_CALL_BOOKS_STATEMENT, loggen_with(account, statement_day(statement), FILL_LINE_BATCH));
    if (statement >= FILL_STATEMENTS) {
        return;
    }
    loggen_call_head(gen, LOGGEN_CALL_BOOKS_LINES, loggen_with(account, 1u + statement, 0));
    for (uint32_t place = 0; place < FILL_LINE_BATCH; place++) {
        put_line(gen, statement, place);
    }
    loggen_put(gen, "]}\n");
}

static void put_extra_line(loggen_t *gen) {
    loggen_call_head(gen, LOGGEN_CALL_BOOKS_LINES, loggen_with(0, 1, 0));
    loggen_text(gen, "{\"booked_date\":\"<date:a>\",\"amount\":-5.5,\"bank_ref\":\"extra\",\"seq\":17}]}\n", loggen_with(statement_day(0), 0, 0));
}

void loggen_fill_statements(loggen_t *gen, uint32_t index) {
    if (index <= FILL_STATEMENTS) {
        put_statement(gen, index);
    } else {
        put_extra_line(gen);
    }
}

void loggen_fill_devices(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_MONTH_DEVICE, loggen_with(index, 0, 0));
}

void loggen_fill_reports(loggen_t *gen, uint32_t index) {
    uint64_t month = FILL_LAST_MONTH - index / 32u;
    loggen_call(gen, (index / 8u) % 2u == 0 ? LOGGEN_CALL_MONTH_REPORT_PAYMENTS : LOGGEN_CALL_MONTH_REPORT_VAT,
                loggen_with(index % FILL_DEVICES, month, index / 16u));
}

void loggen_fill_classes(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_MONTH_CLASS, loggen_with(index, 0, 0));
}

void loggen_fill_months(loggen_t *gen, uint32_t index) {
    uint64_t month = FILL_LAST_MONTH - index / FILL_MONTH_CALLS;
    uint32_t place = index % FILL_MONTH_CALLS;
    if (place < 6u) {
        loggen_call(gen, LOGGEN_CALL_MONTH_WAIVE, loggen_with(month, place, 0));
    } else if (place < 8u) {
        loggen_call(gen, LOGGEN_CALL_MONTH_CONFIRM, loggen_with(month, place - 6u, 0));
    } else {
        loggen_call(gen, LOGGEN_CALL_MONTH_CLOSE, loggen_with(month, 0, 0));
    }
}

void loggen_fill_packages(loggen_t *gen, uint32_t index) {
    loggen_call(gen, LOGGEN_CALL_MONTH_CONFIRM, loggen_with(FILL_LAST_MONTH - index, 2, 0));
}
