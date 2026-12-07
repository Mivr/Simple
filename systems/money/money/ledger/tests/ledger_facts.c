#include <string.h>

#include "systems/money/money/ledger/tests/ledger_bench.h"

static uint32_t text_length(const char *text) {
    return text == NULL ? 0u : (uint32_t)strlen(text);
}

static void put_tail(bench_record *record, uint32_t fixed, const char *first, const char *second) {
    uint32_t first_bytes = text_length(first);
    uint32_t second_bytes = text_length(second);
    if (fixed + first_bytes + second_bytes > BENCH_RECORD_BYTES) return;
    if (first_bytes > 0u) memcpy(record->bytes + fixed, first, first_bytes);
    if (second_bytes > 0u) memcpy(record->bytes + fixed + first_bytes, second, second_bytes);
    record->length = fixed + first_bytes + second_bytes;
}

void bench_entry_fact(const bench_entry *entry, const bench_fact *fact, bench_record *record) {
    money_ledger_entry_added added = {.entry = fact->entry, .night = entry->add.night,
                                      .amount_cents = entry->add.amount_cents, .import_key = fact->import_key,
                                      .replaces = entry->add.replaces, .direction = entry->add.direction,
                                      .kind = entry->add.kind, .category = entry->add.category, .till = entry->add.till,
                                      .counterparty_bytes = (uint16_t)text_length(entry->counterparty),
                                      .note_bytes = (uint16_t)text_length(entry->note), .flags = fact->flags,
                                      .text_missing = fact->text_missing};
    memset(record, 0, sizeof *record);
    record->kind = MONEY_LEDGER_ENTRY_ADDED;
    memcpy(record->bytes, &added, sizeof added);
    put_tail(record, sizeof added, entry->counterparty, entry->note);
}

void bench_count_fact(const bench_count *count, const bench_fact *fact, bench_record *record) {
    money_ledger_count_recorded recorded = {.count = fact->entry, .night = count->count.night,
                                            .counted_cents = count->count.counted_cents, .book_cents = fact->book_cents,
                                            .import_key = fact->import_key, .correction_entry = fact->correction_entry,
                                            .coins_cents = count->count.coins_cents,
                                            .note_bytes = (uint16_t)text_length(count->note), .flags = fact->flags,
                                            .text_missing = fact->text_missing};
    memcpy(recorded.pieces, count->count.pieces, sizeof recorded.pieces);
    memset(record, 0, sizeof *record);
    record->kind = MONEY_LEDGER_COUNT_RECORDED;
    memcpy(record->bytes, &recorded, sizeof recorded);
    put_tail(record, sizeof recorded, count->note, NULL);
}

void bench_void_fact(uint32_t entry, uint32_t number, const char *reason, bench_record *record) {
    money_ledger_entry_voided voided = {.entry = entry, .voided_by = BENCH_PERSON, .number = (uint16_t)number,
                                        .reason_bytes = (uint8_t)text_length(reason)};
    memset(record, 0, sizeof *record);
    record->kind = MONEY_LEDGER_ENTRY_VOIDED;
    memcpy(record->bytes, &voided, sizeof voided);
    put_tail(record, sizeof voided, reason, NULL);
}

uint32_t bench_import(const bench_entry *entry, uint32_t import_key) {
    static bench_record record;
    uint32_t next = bench_ledger()->n_entries + 1u;
    bench_fact fact = {.entry = next, .flags = LEDGER_SHARED_FLAG_IMPORTED, .import_key = import_key};
    bench_entry_fact(entry, &fact, &record);
    if (money_ledger_bench_fold(&record, true) != EVTEST_OK) return 0;
    return bench_ledger()->n_entries == next ? next : 0u;
}

static int64_t balance_now(void) {
    return money_ledger_shared_balance(bench_ledger());
}

static void import_correction(int32_t night, uint32_t entry, int64_t difference) {
    static bench_record record;
    bench_entry correction = bench_typed(difference > 0 ? LEDGER_SHARED_IN : LEDGER_SHARED_OUT,
                                         LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION,
                                         (int32_t)(difference > 0 ? difference : -difference));
    bench_fact fact = {.entry = entry, .flags = LEDGER_SHARED_FLAG_FROM_COUNT | LEDGER_SHARED_FLAG_IMPORTED};
    correction.add.night = night;
    correction.counterparty = "";
    bench_entry_fact(&correction, &fact, &record);
    (void)money_ledger_bench_fold(&record, true);
}

uint32_t bench_import_count(int32_t night, uint32_t import_key, int32_t counted_cents) {
    static bench_record record;
    bench_count count = bench_counting(night, counted_cents, true);
    int64_t difference = (int64_t)counted_cents - balance_now();
    uint32_t next = bench_ledger()->n_counts + 1u;
    bench_fact fact = {.entry = next, .flags = LEDGER_SHARED_COUNT_SETTLE | LEDGER_SHARED_COUNT_IMPORTED,
                       .import_key = import_key, .book_cents = balance_now(),
                       .correction_entry = difference != 0 ? bench_ledger()->n_entries + 1u : 0u};
    bench_count_fact(&count, &fact, &record);
    if (money_ledger_bench_fold(&record, true) != EVTEST_OK || bench_ledger()->n_counts != next) return 0;
    if (difference != 0) import_correction(night, fact.correction_entry, difference);
    return next;
}

void bench_fill(money_ledger_shared_ledger *ledger, uint32_t entries, int32_t amount_cents) {
    memset(ledger, 0, sizeof *ledger);
    for (uint32_t slot = 0; slot < entries && slot < LEDGER_SHARED_ENTRIES_CAP; slot++) {
        ledger->entries[slot] = (money_ledger_shared_record){.night = BENCH_NIGHT - 1, .amount_cents = amount_cents,
                                                             .recorded_by = BENCH_PERSON, .direction = LEDGER_SHARED_IN,
                                                             .kind = LEDGER_SHARED_KIND_INCOME,
                                                             .category = LEDGER_SHARED_CATEGORY_OPERATIONS};
        ledger->order[slot] = (uint16_t)slot;
    }
    ledger->n_entries = entries;
}
