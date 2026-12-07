#include "tools/loggen/src/loggen_internal.h"

enum { ENTRIES_FIRST = 2, ENTRIES_SPAN = 4, MONEY_AHEAD = 2, PAYMENT_DUE_DAYS = 3, INVOICE_BYTES = 40000 };

static void add_entry(loggen_t *gen, loggen_call_kind kind, uint64_t night) {
    gen->counts.entries++;
    loggen_call(gen, kind, loggen_with(gen->counts.entries, gen->counts.entries, night));
}

static void void_and_replace(loggen_t *gen) {
    uint64_t victim = gen->counts.entries - 1u;
    loggen_call(gen, LOGGEN_CALL_CASH_VOID, loggen_with(victim, 0, 0));
    loggen_call(gen, LOGGEN_CALL_CASH_REPLACE, loggen_with(victim, 0, 0));
    gen->counts.entries++;
}

void loggen_unit_cash(loggen_t *gen, uint32_t day) {
    uint64_t night = LOGGEN_START_NIGHT + day;
    uint32_t extra = ENTRIES_FIRST + loggen_random_below(gen, ENTRIES_SPAN);
    add_entry(gen, LOGGEN_CALL_CASH_ADD_OUT, night);
    gen->counts.out_entry = gen->counts.entries;
    for (uint32_t place = 0; place < extra; place++) {
        add_entry(gen, LOGGEN_CALL_CASH_ADD_IN, night);
    }
    loggen_call(gen, LOGGEN_CALL_CASH_COUNT, loggen_with(night, day, 0));
    loggen_call(gen, LOGGEN_CALL_CASH_BOOK_TILL, loggen_with(night, 0, 0));
    if (day % 4u == 2u) {
        void_and_replace(gen);
    }
}

static void payment_cycle(loggen_t *gen, uint32_t day, uint64_t night) {
    gen->counts.payments++;
    loggen_call(gen, LOGGEN_CALL_PAYMENT_REQUEST, loggen_with(day, day, night + PAYMENT_DUE_DAYS));
    if (gen->counts.payments >= 2u) {
        loggen_call(gen, LOGGEN_CALL_PAYMENT_PAID, loggen_with(gen->counts.payments - 1u, night, 0));
    }
    if (day % 4u == 3u && gen->counts.payments >= 3u) {
        loggen_call(gen, LOGGEN_CALL_PAYMENT_CANCEL, loggen_with(gen->counts.payments - 2u, 0, 0));
    }
}

void loggen_unit_money(loggen_t *gen, uint32_t day) {
    uint64_t night = LOGGEN_START_NIGHT + day;
    for (uint32_t ahead = 1; ahead <= MONEY_AHEAD; ahead++) {
        loggen_call(gen, LOGGEN_CALL_FORECAST_SET, loggen_with(night + ahead, day + ahead, 0));
    }
    payment_cycle(gen, day, night);
}

static void first_invoice(loggen_t *gen, uint32_t day, uint64_t night) {
    uint64_t invoice = gen->counts.invoices;
    loggen_call(gen, LOGGEN_CALL_INVOICE_READING, loggen_with(invoice, day, night - 20u));
    loggen_call(gen, LOGGEN_CALL_INVOICE_CORRECT, loggen_with(invoice, day + 1u, 0));
    if (day % 2u == 0) {
        loggen_call(gen, LOGGEN_CALL_INVOICE_LINK_CASH, loggen_with(invoice, gen->counts.out_entry, 0));
        loggen_call(gen, LOGGEN_CALL_INVOICE_UNLINK, loggen_with(invoice, 0, 0));
    } else {
        loggen_call(gen, LOGGEN_CALL_INVOICE_LINK_ELSEWHERE, loggen_with(invoice, 0, 0));
    }
}

void loggen_unit_invoices(loggen_t *gen, uint32_t day) {
    uint64_t night = LOGGEN_START_NIGHT + day;
    for (uint32_t place = 0; place < 2u; place++) {
        gen->counts.invoices++;
        loggen_call(gen, LOGGEN_CALL_INVOICE_FILE, loggen_with(gen->counts.invoices, INVOICE_BYTES + gen->counts.invoices, LOGGEN_START_CLOCK));
        if (place == 0) {
            first_invoice(gen, day, night);
        }
    }
    loggen_call(gen, LOGGEN_CALL_INVOICE_NOT_INVOICE, loggen_with(gen->counts.invoices, 0, 0));
}
