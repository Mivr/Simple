#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/ask_cash/tests/ask_cash_bench.h"

enum {
    FACT_BYTES = 2048,
    SEED_TIME_US = 7000000,
    SEED_PERSON = 7,
    RECEIPT_AFTER_START_S = 3600
};

static _Alignas(8) unsigned char fact[FACT_BYTES];
static _Alignas(16) unsigned char direct_scratch[sizeof(ask_cash_scratch)];

static void deliver(const ev_module *module, void *state, uint16_t kind, uint32_t length) {
    const ev_selector *selector = &module->selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = SEED_TIME_US};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(state, &head, fact);
    }
}

static uint32_t text_length(const char *text) {
    return text == NULL ? 0 : (uint32_t)strlen(text);
}

static uint32_t put_texts(uint32_t used, const char *first, const char *second) {
    uint32_t first_bytes = text_length(first);
    uint32_t second_bytes = text_length(second);
    if (first_bytes > 0) memcpy(fact + used, first, first_bytes);
    if (second_bytes > 0) memcpy(fact + used + first_bytes, second, second_bytes);
    return used + first_bytes + second_bytes;
}

uint32_t cash_bench_add(const cash_bench_entry *given) {
    money_ledger_shared_ledger *ledger = cash_bench_ledger();
    uint32_t before = ledger->n_entries;
    money_ledger_entry_added fixed = {
        .entry = before + 1u, .night = cash_bench_day(given->date), .amount_cents = given->amount_cents,
        .recorded_by = SEED_PERSON, .direction = given->direction, .kind = given->kind, .category = given->category,
        .till = given->till, .counterparty_bytes = (uint16_t)text_length(given->counterparty),
        .note_bytes = (uint16_t)text_length(given->note), .text_missing = given->text_missing};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    deliver(&money_ledger_shared_module, ledger, MONEY_LEDGER_ENTRY_ADDED,
            put_texts(sizeof fixed, given->counterparty, given->note));
    return ledger->n_entries > before ? ledger->n_entries : 0;
}

bool cash_bench_void(uint32_t entry, const char *reason) {
    money_ledger_shared_ledger *ledger = cash_bench_ledger();
    uint32_t before = ledger->n_voids;
    money_ledger_entry_voided fixed = {.entry = entry, .voided_by = SEED_PERSON, .number = (uint16_t)(before + 1u),
                                       .reason_bytes = (uint8_t)text_length(reason)};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    deliver(&money_ledger_shared_module, ledger, MONEY_LEDGER_ENTRY_VOIDED, put_texts(sizeof fixed, reason, NULL));
    return ledger->n_voids > before;
}

uint32_t cash_bench_count(const char *date, int32_t counted_cents) {
    money_ledger_shared_ledger *ledger = cash_bench_ledger();
    uint32_t before = ledger->n_counts;
    money_ledger_count_recorded fixed = {.count = before + 1u, .night = cash_bench_day(date),
                                         .counted_cents = counted_cents, .recorded_by = SEED_PERSON,
                                         .book_cents = money_ledger_shared_balance(ledger)};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    deliver(&money_ledger_shared_module, ledger, MONEY_LEDGER_COUNT_RECORDED, sizeof fixed);
    return ledger->n_counts > before ? ledger->n_counts : 0;
}

bool cash_bench_receipts(uint32_t first, uint32_t count, const char *date, const cash_bench_receipt *receipt) {
    money_sales_shared_sales *sales = cash_bench_sales();
    int32_t night = cash_bench_day(date);
    money_sales_receipt fixed = {
        .night = night, .complete_utc = eutime_night_start_utc(night, CASH_BENCH_UTC_OFFSET) + RECEIPT_AFTER_START_S,
        .cash_cents = receipt->cash_cents, .card_cents = receipt->card_cents, .reg = receipt->reg,
        .status = MONEY_RECEIPT_COMPLETE, .kind = receipt->kind};
    uint32_t rejected = sales->n_rejected;
    for (uint32_t index = 0; index < count; index++) {
        fixed.receipt = first + index;
        memset(fact, 0, sizeof fact);
        memcpy(fact, &fixed, sizeof fixed);
        deliver(&money_sales_shared_module, sales, MONEY_SALES_RECEIPT_SET, sizeof fixed);
    }
    return sales->n_rejected == rejected;
}

bool cash_bench_totals(const char *date, int64_t bar_cents, int64_t door_cents) {
    money_sales_shared_sales *sales = cash_bench_sales();
    uint32_t rejected = sales->n_rejected;
    money_sales_night_totals fixed = {.night = cash_bench_day(date), .bar_cents = bar_cents, .door_cents = door_cents};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    deliver(&money_sales_shared_module, sales, MONEY_SALES_NIGHT_TOTALS_SET, sizeof fixed);
    return sales->n_rejected == rejected;
}

bool cash_bench_taken(int64_t utc) {
    money_sales_shared_sales *sales = cash_bench_sales();
    money_sales_mark fixed = {.up_to_utc = utc};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    deliver(&money_sales_shared_module, sales, MONEY_SALES_TAKEN_UP_TO, sizeof fixed);
    return sales->taken_up_to_utc == utc;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    cash_bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    cash_bench_book *book = out->host;
    book->commits++;
}

static uint32_t direct_scratch_bytes;

static void *direct_scratch_of(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_scratch_bytes;
    return direct_scratch_bytes == 0u ? NULL : direct_scratch;
}

void cash_bench_direct(const cash_bench_scene *scene, const call_request *call, cash_bench_book *book) {
    const ev_view_read reads[CASH_BENCH_READS] = {
        {.state = cash_bench_ledger(), .bytes = sizeof(money_ledger_shared_ledger)},
        {.state = cash_bench_sales(), .bytes = sizeof(money_sales_shared_sales)}};
    ev_view view = {.reads = reads, .read_count = scene->reads, .tail = scene->tail, .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch_of};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = MONEY_CALL_ASKED, .seq = 1, .time_us = scene->time_us};
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    direct_scratch_bytes = scene->scratch_bytes;
    ask_cash_module.handlers[0].handle(&view, &head, payload, &out);
}
