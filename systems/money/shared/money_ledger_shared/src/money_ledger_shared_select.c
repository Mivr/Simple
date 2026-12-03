#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_part.h"

const money_ledger_shared_record *money_ledger_shared_entry(const ledger_part *ledger, uint32_t entry) {
    if (ledger == NULL || entry == 0 || entry > ledger->n_entries) return NULL;
    return entry > LEDGER_SHARED_ENTRIES_CAP ? NULL : &ledger->entries[entry - 1u];
}

const money_ledger_shared_count *money_ledger_shared_count_of(const ledger_part *ledger, uint32_t count) {
    if (ledger == NULL || count == 0 || count > ledger->n_counts) return NULL;
    return count > LEDGER_SHARED_COUNTS_CAP ? NULL : &ledger->counts[count - 1u];
}

uint32_t money_ledger_shared_void_index(const ledger_part *ledger, uint32_t entry) {
    uint32_t used = money_ledger_shared_clamp(ledger->n_voids, LEDGER_SHARED_VOIDS_CAP);
    for (uint32_t slot = 0; slot < used; slot++) {
        if (ledger->voids[slot].entry == entry) return slot;
    }
    return LEDGER_SHARED_NO_INDEX;
}

const money_ledger_shared_void *money_ledger_shared_void_of(const ledger_part *ledger, uint32_t entry) {
    uint32_t slot;
    if (money_ledger_shared_entry(ledger, entry) == NULL) return NULL;
    slot = money_ledger_shared_void_index(ledger, entry);
    return slot == LEDGER_SHARED_NO_INDEX ? NULL : &ledger->voids[slot];
}

uint32_t money_ledger_shared_replaced_entry(const ledger_part *ledger, uint32_t entry) {
    uint32_t used;
    if (money_ledger_shared_entry(ledger, entry) == NULL) return 0;
    used = money_ledger_shared_clamp(ledger->n_voids, LEDGER_SHARED_VOIDS_CAP);
    for (uint32_t slot = 0; slot < used; slot++) {
        if (ledger->voids[slot].replaced_by == entry) return ledger->voids[slot].entry;
    }
    return 0;
}

uint32_t money_ledger_shared_corrected_count(const ledger_part *ledger, uint32_t entry) {
    uint32_t used;
    if (ledger == NULL || entry == 0) return 0;
    used = money_ledger_shared_clamp(ledger->n_counts, LEDGER_SHARED_COUNTS_CAP);
    for (uint32_t slot = 0; slot < used; slot++) {
        if (ledger->counts[slot].correction_entry == entry) return slot + 1u;
    }
    return 0;
}

static bool imported_entry_is(const money_ledger_shared_record *record, int32_t night, uint32_t import_key) {
    if ((record->flags & LEDGER_SHARED_FLAG_IMPORTED) == 0) return false;
    if ((record->flags & LEDGER_SHARED_FLAG_FROM_COUNT) != 0) return false;
    return record->night == night && record->import_key == import_key;
}

uint32_t money_ledger_shared_imported_entry(const ledger_part *ledger, int32_t night, uint32_t import_key) {
    uint32_t used;
    if (ledger == NULL) return 0;
    used = money_ledger_shared_clamp(ledger->n_entries, LEDGER_SHARED_ENTRIES_CAP);
    for (uint32_t slot = 0; slot < used; slot++) {
        if (imported_entry_is(&ledger->entries[slot], night, import_key)) return slot + 1u;
    }
    return 0;
}

uint32_t money_ledger_shared_imported_count(const ledger_part *ledger, int32_t night, uint32_t import_key) {
    uint32_t used;
    if (ledger == NULL) return 0;
    used = money_ledger_shared_clamp(ledger->n_counts, LEDGER_SHARED_COUNTS_CAP);
    for (uint32_t slot = 0; slot < used; slot++) {
        const money_ledger_shared_count *count = &ledger->counts[slot];
        bool imported = (count->flags & LEDGER_SHARED_COUNT_IMPORTED) != 0;
        if (imported && count->night == night && count->import_key == import_key) return slot + 1u;
    }
    return 0;
}

int64_t money_ledger_shared_signed_cents(const money_ledger_shared_record *record) {
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) return 0;
    return record->direction == LEDGER_SHARED_OUT ? -(int64_t)record->amount_cents : (int64_t)record->amount_cents;
}

int64_t money_ledger_shared_balance_before(const ledger_part *ledger, uint32_t index) {
    int64_t balance = 0;
    uint32_t used;
    if (ledger == NULL) return 0;
    used = money_ledger_shared_lines_used(ledger);
    for (uint32_t slot = 0; slot < index && slot < used; slot++) {
        uint16_t line = ledger->order[slot];
        if (!money_ledger_shared_line_is_count(line)) balance += money_ledger_shared_signed_cents(&ledger->entries[line]);
    }
    return balance;
}

int64_t money_ledger_shared_balance(const ledger_part *ledger) {
    if (ledger == NULL) return 0;
    return money_ledger_shared_balance_before(ledger, money_ledger_shared_lines_used(ledger));
}

int64_t money_ledger_shared_balance_after(const ledger_part *ledger, int32_t night) {
    int64_t balance = 0;
    uint32_t used;
    if (ledger == NULL) return 0;
    used = money_ledger_shared_clamp(ledger->n_entries, LEDGER_SHARED_ENTRIES_CAP);
    for (uint32_t slot = 0; slot < used; slot++) {
        if (ledger->entries[slot].night <= night) balance += money_ledger_shared_signed_cents(&ledger->entries[slot]);
    }
    return balance;
}

int32_t money_ledger_shared_last_night(const ledger_part *ledger) {
    uint32_t used;
    if (ledger == NULL) return 0;
    used = money_ledger_shared_lines_used(ledger);
    return used == 0 ? 0 : money_ledger_shared_line_night(ledger, ledger->order[used - 1u]);
}

static bool is_till_income(const money_ledger_shared_record *record) {
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) return false;
    return record->kind == LEDGER_SHARED_KIND_INCOME && record->till != LEDGER_SHARED_TILL_NONE;
}

int64_t money_ledger_shared_till_cash(const ledger_part *ledger, int32_t night) {
    int64_t cash = 0;
    uint32_t used;
    if (ledger == NULL) return 0;
    used = money_ledger_shared_clamp(ledger->n_entries, LEDGER_SHARED_ENTRIES_CAP);
    for (uint32_t slot = 0; slot < used; slot++) {
        const money_ledger_shared_record *record = &ledger->entries[slot];
        if (record->night == night && is_till_income(record)) cash += record->amount_cents;
    }
    return cash;
}

uint32_t money_ledger_shared_till_entry(const ledger_part *ledger, int32_t night) {
    uint32_t used;
    if (ledger == NULL) return 0;
    used = money_ledger_shared_lines_used(ledger);
    for (uint32_t slot = 0; slot < used; slot++) {
        uint16_t line = ledger->order[slot];
        if (money_ledger_shared_line_is_count(line)) continue;
        if (ledger->entries[line].night == night && is_till_income(&ledger->entries[line])) return (uint32_t)line + 1u;
    }
    return 0;
}

bool money_ledger_shared_space_of(const ledger_part *ledger, money_ledger_shared_space *space) {
    uint32_t pool_used;
    if (ledger == NULL || space == NULL) return false;
    pool_used = money_ledger_shared_clamp(ledger->pool_used, LEDGER_SHARED_TEXT_POOL);
    space->entries_free = LEDGER_SHARED_ENTRIES_CAP - money_ledger_shared_clamp(ledger->n_entries, LEDGER_SHARED_ENTRIES_CAP);
    space->counts_free = LEDGER_SHARED_COUNTS_CAP - money_ledger_shared_clamp(ledger->n_counts, LEDGER_SHARED_COUNTS_CAP);
    space->voids_free = LEDGER_SHARED_VOIDS_CAP - money_ledger_shared_clamp(ledger->n_voids, LEDGER_SHARED_VOIDS_CAP);
    space->text_free = LEDGER_SHARED_TEXT_POOL - pool_used;
    return true;
}
