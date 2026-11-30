#include "systems/club/money/ledger/src/ledger_internal.h"

static void count_rejected(ledger_slice_t *ledger) {
    if (ledger->n_rejected < UINT32_MAX) ledger->n_rejected++;
}

static ledger_record_t record_of(const ledger_entry_t *entry) {
    ledger_record_t record = {0};
    record.night = entry->night;
    record.amount_cents = entry->amount_cents;
    record.recorded_by = entry->recorded_by;
    record.import_key = entry->import_key;
    record.recorded_utc = entry->recorded_utc;
    record.direction = entry->direction;
    record.kind = entry->kind;
    record.category = entry->category;
    record.till = entry->till;
    record.flags = (uint8_t)(entry->flags & ~LEDGER_FLAG_VOIDED);
    return record;
}

static void mark_replaced(ledger_slice_t *ledger, uint32_t replaces, uint32_t entry) {
    uint32_t slot = ledger_void_index(ledger, replaces);
    if (replaces != 0 && slot != LEDGER_NO_INDEX && ledger->voids[slot].replaced_by == 0) {
        ledger->voids[slot].replaced_by = entry;
    }
}

static void fold_entry(ledger_slice_t *ledger, const ev_t *event) {
    ledger_entry_t entry;
    uint32_t position;
    if (!ev_get(event, ledger_row(LEDGER_ENTRY_ADDED), &entry, sizeof entry)) return;
    if (entry.entry <= ledger->n_entries) return;
    if (entry.entry != ledger->n_entries + 1u || ledger->n_entries >= LEDGER_ENTRIES_CAP ||
        !ledger_entry_fact_ok(&entry)) {
        count_rejected(ledger);
        return;
    }
    position = ledger_entry_position(ledger, &entry);
    ledger_order_insert(ledger, position, (uint16_t)ledger->n_entries);
    ledger->entries[ledger->n_entries] = record_of(&entry);
    ledger->n_entries++;
    mark_replaced(ledger, entry.replaces, entry.entry);
}

static bool void_applies(const ledger_slice_t *ledger, const ledger_void_t *voiding) {
    const ledger_record_t *record = ledger_entry(ledger, voiding->entry);
    if (record == NULL || (record->flags & LEDGER_FLAG_VOIDED) != 0) return false;
    return voiding->number == ledger->n_voids + 1u && ledger->n_voids < LEDGER_VOIDS_CAP;
}

static void fold_void(ledger_slice_t *ledger, const ev_t *event) {
    ledger_void_t voiding;
    ledger_void_record_t *record;
    if (!ev_get(event, ledger_row(LEDGER_ENTRY_VOIDED), &voiding, sizeof voiding)) return;
    if (voiding.number <= ledger->n_voids) return;
    if (!void_applies(ledger, &voiding)) {
        count_rejected(ledger);
        return;
    }
    record = &ledger->voids[ledger->n_voids++];
    record->entry = voiding.entry;
    record->voided_by = voiding.voided_by;
    record->voided_utc = voiding.voided_utc;
    record->replaced_by = 0;
    record->flags = voiding.flags;
    ledger->entries[voiding.entry - 1u].flags |= LEDGER_FLAG_VOIDED;
}

static void fold_count(ledger_slice_t *ledger, const ev_t *event) {
    ledger_count_t count;
    uint32_t position;
    if (!ev_get(event, ledger_row(LEDGER_COUNT_RECORDED), &count, sizeof count)) return;
    if (count.count <= ledger->n_counts) return;
    if (count.count != ledger->n_counts + 1u || ledger->n_counts >= LEDGER_COUNTS_CAP ||
        !ledger_count_fact_ok(&count)) {
        count_rejected(ledger);
        return;
    }
    position = ledger_count_position(ledger, count.night);
    ledger_order_insert(ledger, position, (uint16_t)(LEDGER_ORDER_COUNT_BASE + ledger->n_counts));
    ledger->counts[ledger->n_counts++] = count;
}

static void fold_rejected(ledger_slice_t *ledger, const ev_t *event) {
    ledger_rejected_t rejected;
    if (ev_get(event, ledger_row(LEDGER_REJECTED), &rejected, sizeof rejected)) count_rejected(ledger);
}

void ledger_fold(void *slice, const ev_t *event) {
    ledger_slice_t *ledger = slice;
    if (ledger == NULL || event == NULL) return;
    switch (event->h.type) {
    case LEDGER_ENTRY_ADDED: fold_entry(ledger, event); break;
    case LEDGER_ENTRY_VOIDED: fold_void(ledger, event); break;
    case LEDGER_COUNT_RECORDED: fold_count(ledger, event); break;
    case LEDGER_REJECTED: fold_rejected(ledger, event); break;
    default: break;
    }
}
