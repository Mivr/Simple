#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

static const char *const piece_keys[LEDGER_SHARED_DENOMINATIONS] = {"pieces_1", "pieces_2", "pieces_3", "pieces_4", "pieces_5",
                                                                    "pieces_6", "pieces_7", "pieces_8", "pieces_9"};

static void entry_fields(dump_new_writer *writer, const money_ledger_shared_record *record) {
    dump_new_signed(writer, "night", record->night);
    dump_new_signed(writer, "amount", record->amount_cents);
    dump_new_unsigned(writer, "recorded_by", record->recorded_by);
    dump_new_signed(writer, "recorded", record->recorded_utc);
    dump_new_unsigned(writer, "import_key", record->import_key);
    dump_new_unsigned(writer, "direction", record->direction);
    dump_new_unsigned(writer, "kind", record->kind);
    dump_new_unsigned(writer, "category", record->category);
    dump_new_unsigned(writer, "till", record->till);
    dump_new_unsigned(writer, "flags", record->flags);
}

static void print_entry(dump_new_writer *writer, const money_ledger_shared_ledger *ledger, uint32_t number) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(ledger, number);
    if (record == NULL) return;
    dump_new_begin(writer, "cash.entry");
    dump_new_unsigned(writer, "id", number);
    entry_fields(writer, record);
    dump_new_string(writer, "counterparty", money_ledger_shared_counterparty(ledger, number));
    dump_new_string(writer, "note", money_ledger_shared_note(ledger, number));
    dump_new_end(writer);
}

static void print_void(dump_new_writer *writer, const money_ledger_shared_ledger *ledger, uint32_t number) {
    const money_ledger_shared_void *voided = money_ledger_shared_void_of(ledger, number);
    if (voided == NULL) return;
    dump_new_begin(writer, "cash.void");
    dump_new_unsigned(writer, "entry", voided->entry);
    dump_new_unsigned(writer, "voided_by", voided->voided_by);
    dump_new_signed(writer, "voided", voided->voided_utc);
    dump_new_unsigned(writer, "replaced_by", voided->replaced_by);
    dump_new_unsigned(writer, "flags", voided->flags);
    dump_new_string(writer, "reason", money_ledger_shared_void_reason(ledger, number));
    dump_new_end(writer);
}

static void count_fields(dump_new_writer *writer, const money_ledger_shared_count *count) {
    dump_new_signed(writer, "night", count->night);
    dump_new_signed(writer, "counted", count->counted_cents);
    dump_new_unsigned(writer, "recorded_by", count->recorded_by);
    dump_new_signed(writer, "counted_at", count->counted_utc);
    dump_new_signed(writer, "book", count->book_cents);
    dump_new_unsigned(writer, "import_key", count->import_key);
    dump_new_unsigned(writer, "correction_entry", count->correction_entry);
    dump_new_signed(writer, "coins", count->coins_cents);
    dump_new_unsigned(writer, "flags", count->flags);
}

static void print_count(dump_new_writer *writer, const money_ledger_shared_ledger *ledger, uint32_t number) {
    const money_ledger_shared_count *count = money_ledger_shared_count_of(ledger, number);
    if (count == NULL) return;
    dump_new_begin(writer, "cash.count");
    dump_new_unsigned(writer, "id", number);
    count_fields(writer, count);
    for (size_t index = 0; index < LEDGER_SHARED_DENOMINATIONS; index++) dump_new_unsigned(writer, piece_keys[index], count->pieces[index]);
    dump_new_string(writer, "note", money_ledger_shared_count_note(ledger, number));
    dump_new_end(writer);
}

static void print_lists(dump_new_writer *writer, const money_ledger_shared_ledger *ledger) {
    size_t entries = dump_money_clamp(ledger->n_entries, LEDGER_SHARED_ENTRIES_CAP);
    size_t counts = dump_money_clamp(ledger->n_counts, LEDGER_SHARED_COUNTS_CAP);
    for (uint32_t number = 1; number <= entries && dump_new_status(writer) == DUMP_NEW_OK; number++) {
        print_entry(writer, ledger, number);
    }
    for (uint32_t number = 1; number <= entries && dump_new_status(writer) == DUMP_NEW_OK; number++) {
        print_void(writer, ledger, number);
    }
    for (uint32_t number = 1; number <= counts && dump_new_status(writer) == DUMP_NEW_OK; number++) {
        print_count(writer, ledger, number);
    }
}

void dump_money_cash(dump_new_writer *writer) {
    const money_ledger_shared_ledger *ledger =
        dump_new_state_of(writer, "money.ledger_shared", sizeof(money_ledger_shared_ledger));
    if (ledger == NULL) return;
    print_lists(writer, ledger);
    dump_new_begin(writer, "cash.counts");
    dump_new_unsigned(writer, "entries", ledger->n_entries);
    dump_new_unsigned(writer, "counts", ledger->n_counts);
    dump_new_unsigned(writer, "voids", ledger->n_voids);
    dump_new_unsigned(writer, "rejected", ledger->n_rejected);
    dump_new_unsigned(writer, "texts_refused", ledger->n_texts_refused);
    dump_new_end(writer);
}
