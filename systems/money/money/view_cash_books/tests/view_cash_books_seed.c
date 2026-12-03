#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

enum { FACT_BYTES = 2048, DEFAULT_CORRECTION_FLAGS = LEDGER_SHARED_FLAG_FROM_COUNT };

static _Alignas(8) unsigned char fact[FACT_BYTES];
static int64_t fact_utc;

static void deliver(const ev_module *module, void *state, uint16_t kind, uint32_t length) {
    const ev_selector *selector = &module->selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = fact_utc * 1000000};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(state, &head, fact);
    }
}

static uint32_t text_length(const char *text) {
    return text == NULL ? 0 : (uint32_t)strlen(text);
}

static uint16_t entry_text_bytes(const char *text, uint16_t given) {
    return given != 0 ? given : (uint16_t)text_length(text);
}

static uint32_t put_texts(uint32_t used, const char *first, const char *second) {
    uint32_t first_bytes = text_length(first);
    uint32_t second_bytes = text_length(second);
    if (first_bytes > 0) memcpy(fact + used, first, first_bytes);
    if (second_bytes > 0) memcpy(fact + used + first_bytes, second, second_bytes);
    return used + first_bytes + second_bytes;
}

static uint32_t put_entry_texts(uint32_t used, const books_entry *given) {
    uint32_t first = entry_text_bytes(given->counterparty, given->counterparty_bytes);
    uint32_t second = entry_text_bytes(given->note, given->note_bytes);
    if (first > 0) memcpy(fact + used, given->counterparty, first);
    if (second > 0) memcpy(fact + used + first, given->note, second);
    return used + first + second;
}

books_entry books_entry_typed(const char *date, uint8_t direction, uint8_t kind, uint8_t category) {
    books_entry given = {.date = date, .direction = direction, .kind = kind, .category = category};
    return given;
}

books_entry books_entry_of(const char *date, uint8_t direction, int32_t amount_cents) {
    uint8_t kind = direction == LEDGER_SHARED_OUT ? LEDGER_SHARED_KIND_EXPENSE : LEDGER_SHARED_KIND_INCOME;
    books_entry given = books_entry_typed(date, direction, kind, LEDGER_SHARED_CATEGORY_OPERATIONS);
    given.amount_cents = amount_cents;
    return given;
}

static int32_t entry_night(const books_entry *given) {
    return given->night != 0 ? given->night : books_day(given->date);
}

static int64_t entry_utc(const books_entry *given) {
    if (given->at_utc != 0) return given->at_utc;
    return eutime_night_start_utc(entry_night(given), BOOKS_UTC_OFFSET) + BOOKS_EVENING_S;
}

uint32_t books_add(const books_entry *given) {
    money_ledger_shared_ledger *ledger = books_ledger();
    uint32_t before = ledger->n_entries;
    money_ledger_entry_added fixed = {
        .entry = before + 1u, .night = entry_night(given), .amount_cents = given->amount_cents,
        .recorded_by = given->person != 0 ? given->person : BOOKS_ANA, .import_key = given->import_key,
        .replaces = given->replaces, .direction = given->direction, .kind = given->kind, .category = given->category,
        .till = given->till, .counterparty_bytes = entry_text_bytes(given->counterparty, given->counterparty_bytes),
        .note_bytes = entry_text_bytes(given->note, given->note_bytes), .flags = given->flags, .text_missing = given->text_missing};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fact_utc = entry_utc(given);
    deliver(&money_ledger_shared_module, ledger, MONEY_LEDGER_ENTRY_ADDED, put_entry_texts(sizeof fixed, given));
    return ledger->n_entries > before ? ledger->n_entries : 0;
}

bool books_void(uint32_t entry, const char *reason, uint32_t person, int64_t at_utc) {
    money_ledger_shared_ledger *ledger = books_ledger();
    uint32_t before = ledger->n_voids;
    money_ledger_entry_voided fixed = {.entry = entry, .voided_by = person, .number = (uint16_t)(before + 1u),
                                       .reason_bytes = (uint8_t)text_length(reason)};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fact_utc = at_utc;
    deliver(&money_ledger_shared_module, ledger, MONEY_LEDGER_ENTRY_VOIDED, put_texts(sizeof fixed, reason, NULL));
    return ledger->n_voids > before;
}

books_count books_count_of(const char *date, int32_t counted_cents) {
    books_count given = {.date = date, .counted_cents = counted_cents, .flags = LEDGER_SHARED_COUNT_SETTLE};
    return given;
}

static int32_t count_night(const books_count *given) {
    return given->night != 0 ? given->night : books_day(given->date);
}

static int64_t count_utc(const books_count *given) {
    if (given->at_utc != 0) return given->at_utc;
    return eutime_night_start_utc(count_night(given), BOOKS_UTC_OFFSET) + BOOKS_EVENING_S + 3 * 3600;
}

static void correct(const books_count *given, int64_t difference, uint32_t person) {
    books_entry correction = books_entry_typed(given->date, difference > 0 ? LEDGER_SHARED_IN : LEDGER_SHARED_OUT,
                                               LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION);
    correction.amount_cents = (int32_t)(difference > 0 ? difference : -difference);
    correction.flags = (uint8_t)(DEFAULT_CORRECTION_FLAGS | (given->flags & LEDGER_SHARED_COUNT_IMPORTED));
    correction.person = person;
    correction.at_utc = count_utc(given);
    correction.night = count_night(given);
    (void)books_add(&correction);
}

uint32_t books_record(const books_count *given) {
    money_ledger_shared_ledger *ledger = books_ledger();
    uint32_t before = ledger->n_counts;
    int64_t book = money_ledger_shared_balance(ledger);
    int64_t difference = (int64_t)given->counted_cents - book;
    bool settles = (given->flags & LEDGER_SHARED_COUNT_SETTLE) != 0 && difference != 0;
    uint32_t person = given->person != 0 ? given->person : BOOKS_BORIS;
    money_ledger_count_recorded fixed = {
        .count = before + 1u, .night = count_night(given), .counted_cents = given->counted_cents, .recorded_by = person,
        .book_cents = book, .import_key = given->import_key, .correction_entry = settles ? ledger->n_entries + 1u : 0u,
        .coins_cents = given->coins_cents, .note_bytes = (uint16_t)text_length(given->note), .flags = given->flags,
        .text_missing = given->text_missing};
    memcpy(fixed.pieces, given->pieces, sizeof fixed.pieces);
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fact_utc = count_utc(given);
    deliver(&money_ledger_shared_module, ledger, MONEY_LEDGER_COUNT_RECORDED, put_texts(sizeof fixed, given->note, NULL));
    if (ledger->n_counts == before) return 0;
    if (settles) correct(given, difference, person);
    return ledger->n_counts;
}

bool books_receipts(uint32_t first, uint32_t count, const char *date, const books_receipt *receipt) {
    money_sales_shared_sales *sales = books_sales();
    int32_t night = books_day(date);
    money_sales_receipt fixed = {
        .night = night, .complete_utc = eutime_night_start_utc(night, BOOKS_UTC_OFFSET) + BOOKS_RECEIPT_AFTER_START_S,
        .cash_cents = receipt->cash_cents, .card_cents = receipt->card_cents, .reg = receipt->reg,
        .status = MONEY_RECEIPT_COMPLETE, .kind = receipt->kind};
    uint32_t rejected = sales->n_rejected;
    fact_utc = 1;
    for (uint32_t index = 0; index < count; index++) {
        fixed.receipt = first + index;
        memset(fact, 0, sizeof fact);
        memcpy(fact, &fixed, sizeof fixed);
        deliver(&money_sales_shared_module, sales, MONEY_SALES_RECEIPT_SET, sizeof fixed);
    }
    return sales->n_rejected == rejected;
}

bool books_totals(const char *date, int64_t bar_cents, int64_t door_cents) {
    money_sales_shared_sales *sales = books_sales();
    uint32_t rejected = sales->n_rejected;
    money_sales_night_totals fixed = {.night = books_day(date), .bar_cents = bar_cents, .door_cents = door_cents};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fact_utc = 1;
    deliver(&money_sales_shared_module, sales, MONEY_SALES_NIGHT_TOTALS_SET, sizeof fixed);
    return sales->n_rejected == rejected;
}

bool books_taken(int64_t utc) {
    money_sales_shared_sales *sales = books_sales();
    money_sales_mark fixed = {.up_to_utc = utc};
    memset(fact, 0, sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fact_utc = 1;
    deliver(&money_sales_shared_module, sales, MONEY_SALES_TAKEN_UP_TO, sizeof fixed);
    return sales->taken_up_to_utc == utc;
}

bool books_fold_raw(const books_raw *given) {
    if (given->fixed_bytes + given->tail_bytes > sizeof fact) return false;
    memset(fact, 0, sizeof fact);
    memcpy(fact, given->fixed, given->fixed_bytes);
    if (given->tail_bytes > 0) memcpy(fact + given->fixed_bytes, given->tail, given->tail_bytes);
    deliver(&money_ledger_shared_module, books_ledger(), given->kind, given->fixed_bytes + given->tail_bytes);
    return true;
}

void books_clock(int64_t utc) {
    fact_utc = utc;
}
