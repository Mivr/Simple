#include "systems/club/money/ledger/ledger.h"
#include "tools/dump/old/src/dump_old_walk.h"

static const char *const piece_keys[LEDGER_DENOMINATIONS] = {"pieces_1", "pieces_2", "pieces_3", "pieces_4", "pieces_5",
                                                             "pieces_6", "pieces_7", "pieces_8", "pieces_9"};

static void entry_fields(dump_old_writer *writer, const ledger_record_t *record) {
    dump_old_signed(writer, "night", record->night);
    dump_old_signed(writer, "amount", record->amount_cents);
    dump_old_unsigned(writer, "recorded_by", record->recorded_by);
    dump_old_signed(writer, "recorded", record->recorded_utc);
    dump_old_unsigned(writer, "import_key", record->import_key);
    dump_old_unsigned(writer, "direction", record->direction);
    dump_old_unsigned(writer, "kind", record->kind);
    dump_old_unsigned(writer, "category", record->category);
    dump_old_unsigned(writer, "till", record->till);
    dump_old_unsigned(writer, "flags", record->flags);
}

static void print_entry(dump_old_writer *writer, const ledger_texts_t *texts, const ledger_record_t *record, uint32_t number) {
    dump_old_begin(writer, "cash.entry");
    dump_old_unsigned(writer, "id", number);
    entry_fields(writer, record);
    dump_old_string(writer, "counterparty", ledger_counterparty(texts, number));
    dump_old_string(writer, "note", ledger_note(texts, number));
    dump_old_end(writer);
}

static void print_void(dump_old_writer *writer, const ledger_slice_t *ledger, const ledger_texts_t *texts, uint32_t number) {
    const ledger_void_record_t *voided = ledger_void(ledger, number);
    if (voided == NULL) return;
    dump_old_begin(writer, "cash.void");
    dump_old_unsigned(writer, "entry", voided->entry);
    dump_old_unsigned(writer, "voided_by", voided->voided_by);
    dump_old_signed(writer, "voided", voided->voided_utc);
    dump_old_unsigned(writer, "replaced_by", voided->replaced_by);
    dump_old_unsigned(writer, "flags", voided->flags);
    dump_old_string(writer, "reason", ledger_void_reason(ledger, texts, number));
    dump_old_end(writer);
}

static void count_fields(dump_old_writer *writer, const ledger_count_t *count) {
    dump_old_signed(writer, "night", count->night);
    dump_old_signed(writer, "counted", count->counted_cents);
    dump_old_unsigned(writer, "recorded_by", count->recorded_by);
    dump_old_signed(writer, "counted_at", count->counted_utc);
    dump_old_signed(writer, "book", count->book_cents);
    dump_old_unsigned(writer, "import_key", count->import_key);
    dump_old_unsigned(writer, "correction_entry", count->correction_entry);
    dump_old_signed(writer, "coins", count->coins_cents);
    dump_old_unsigned(writer, "flags", count->flags);
}

static void print_count(dump_old_writer *writer, const ledger_texts_t *texts, const ledger_count_t *count, uint32_t number) {
    dump_old_begin(writer, "cash.count");
    dump_old_unsigned(writer, "id", number);
    count_fields(writer, count);
    for (size_t index = 0; index < LEDGER_DENOMINATIONS; index++) dump_old_unsigned(writer, piece_keys[index], count->pieces[index]);
    dump_old_string(writer, "note", ledger_count_note(texts, number));
    dump_old_end(writer);
}

static void print_lists(dump_old_writer *writer, const ledger_slice_t *ledger, const ledger_texts_t *texts) {
    size_t entries = dump_old_clamp(ledger->n_entries, LEDGER_ENTRIES_CAP);
    size_t counts = dump_old_clamp(ledger->n_counts, LEDGER_COUNTS_CAP);
    for (uint32_t number = 1; number <= entries && dump_old_status(writer) == DUMP_OLD_OK; number++) {
        print_entry(writer, texts, ledger_entry(ledger, number), number);
    }
    for (uint32_t number = 1; number <= entries && dump_old_status(writer) == DUMP_OLD_OK; number++) {
        print_void(writer, ledger, texts, number);
    }
    for (uint32_t number = 1; number <= counts && dump_old_status(writer) == DUMP_OLD_OK; number++) {
        print_count(writer, texts, ledger_count(ledger, number), number);
    }
}

void dump_old_cash(dump_old_writer *writer) {
    const ledger_slice_t *ledger = dump_old_slice(writer, LEDGER_SLICE, sizeof(ledger_slice_t));
    const ledger_texts_t *texts = dump_old_slice(writer, LEDGER_TEXTS_SLICE, sizeof(ledger_texts_t));
    if (ledger == NULL || texts == NULL) return;
    print_lists(writer, ledger, texts);
    dump_old_begin(writer, "cash.counts");
    dump_old_unsigned(writer, "entries", ledger->n_entries);
    dump_old_unsigned(writer, "counts", ledger->n_counts);
    dump_old_unsigned(writer, "voids", ledger->n_voids);
    dump_old_unsigned(writer, "rejected", ledger->n_rejected);
    dump_old_unsigned(writer, "texts_refused", texts->n_refused);
    dump_old_end(writer);
}
