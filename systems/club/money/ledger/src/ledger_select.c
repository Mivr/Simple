#include "systems/club/money/ledger/src/ledger_internal.h"

const ledger_record_t *ledger_entry(const ledger_slice_t *ledger, uint32_t entry) {
    if (ledger == NULL || entry == 0 || entry > ledger->n_entries || entry > LEDGER_ENTRIES_CAP) return NULL;
    return &ledger->entries[entry - 1u];
}

const ledger_count_t *ledger_count(const ledger_slice_t *ledger, uint32_t count) {
    if (ledger == NULL || count == 0 || count > ledger->n_counts || count > LEDGER_COUNTS_CAP) return NULL;
    return &ledger->counts[count - 1u];
}

const ledger_void_record_t *ledger_void(const ledger_slice_t *ledger, uint32_t entry) {
    uint32_t slot;
    if (ledger_entry(ledger, entry) == NULL) return NULL;
    slot = ledger_void_index(ledger, entry);
    return slot == LEDGER_NO_INDEX ? NULL : &ledger->voids[slot];
}

uint32_t ledger_replaced_entry(const ledger_slice_t *ledger, uint32_t entry) {
    uint32_t slot;
    if (ledger_entry(ledger, entry) == NULL) return 0;
    for (slot = 0; slot < ledger->n_voids && slot < LEDGER_VOIDS_CAP; slot++) {
        if (ledger->voids[slot].replaced_by == entry) return ledger->voids[slot].entry;
    }
    return 0;
}

uint32_t ledger_corrected_count(const ledger_slice_t *ledger, uint32_t entry) {
    uint32_t slot;
    if (ledger == NULL || entry == 0) return 0;
    for (slot = 0; slot < ledger->n_counts && slot < LEDGER_COUNTS_CAP; slot++) {
        if (ledger->counts[slot].correction_entry == entry) return slot + 1u;
    }
    return 0;
}

static bool imported_entry_is(const ledger_record_t *record, int32_t night, uint32_t import_key) {
    if ((record->flags & LEDGER_FLAG_IMPORTED) == 0 || (record->flags & LEDGER_FLAG_FROM_COUNT) != 0) return false;
    return record->night == night && record->import_key == import_key;
}

uint32_t ledger_imported_entry(const ledger_slice_t *ledger, int32_t night, uint32_t import_key) {
    uint32_t slot;
    if (ledger == NULL) return 0;
    for (slot = 0; slot < ledger->n_entries && slot < LEDGER_ENTRIES_CAP; slot++) {
        if (imported_entry_is(&ledger->entries[slot], night, import_key)) return slot + 1u;
    }
    return 0;
}

uint32_t ledger_imported_count(const ledger_slice_t *ledger, int32_t night, uint32_t import_key) {
    uint32_t slot;
    if (ledger == NULL) return 0;
    for (slot = 0; slot < ledger->n_counts && slot < LEDGER_COUNTS_CAP; slot++) {
        const ledger_count_t *count = &ledger->counts[slot];
        bool imported = (count->flags & LEDGER_COUNT_IMPORTED) != 0;
        if (imported && count->night == night && count->import_key == import_key) return slot + 1u;
    }
    return 0;
}

int64_t ledger_balance(const ledger_slice_t *ledger) {
    if (ledger == NULL) return 0;
    return ledger_balance_before(ledger, ledger_lines_used(ledger));
}

int64_t ledger_balance_after(const ledger_slice_t *ledger, int32_t night) {
    int64_t balance = 0;
    uint32_t slot;
    if (ledger == NULL) return 0;
    for (slot = 0; slot < ledger->n_entries && slot < LEDGER_ENTRIES_CAP; slot++) {
        if (ledger->entries[slot].night <= night) balance += ledger_signed_cents(&ledger->entries[slot]);
    }
    return balance;
}

int32_t ledger_last_night(const ledger_slice_t *ledger) {
    uint32_t used;
    if (ledger == NULL) return 0;
    used = ledger_lines_used(ledger);
    return used == 0 ? 0 : ledger_line_night(ledger, ledger->order[used - 1u]);
}
