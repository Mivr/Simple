#include <string.h>

#include "systems/club/money/ledger/src/ledger_internal.h"

uint32_t ledger_lines_used(const ledger_slice_t *ledger) {
    uint32_t entries = ledger->n_entries < LEDGER_ENTRIES_CAP ? ledger->n_entries : LEDGER_ENTRIES_CAP;
    uint32_t counts = ledger->n_counts < LEDGER_COUNTS_CAP ? ledger->n_counts : LEDGER_COUNTS_CAP;
    return entries + counts;
}

bool ledger_line_is_count(uint16_t line) {
    return line >= LEDGER_ORDER_COUNT_BASE;
}

int32_t ledger_line_night(const ledger_slice_t *ledger, uint16_t line) {
    if (!ledger_line_is_count(line)) return ledger->entries[line].night;
    if (line - LEDGER_ORDER_COUNT_BASE >= LEDGER_COUNTS_CAP) return 0;
    return ledger->counts[line - LEDGER_ORDER_COUNT_BASE].night;
}

uint32_t ledger_line_index(const ledger_slice_t *ledger, uint16_t line) {
    uint32_t slot = ledger_lines_used(ledger);
    while (slot > 0) {
        slot--;
        if (ledger->order[slot] == line) return slot;
    }
    return LEDGER_NO_INDEX;
}

uint32_t ledger_last_count_index(const ledger_slice_t *ledger) {
    uint32_t slot = ledger_lines_used(ledger);
    if (ledger->n_counts == 0) return LEDGER_NO_INDEX;
    while (slot > 0) {
        slot--;
        if (ledger_line_is_count(ledger->order[slot])) return slot;
    }
    return LEDGER_NO_INDEX;
}

static bool line_voided(const ledger_slice_t *ledger, uint16_t line) {
    return !ledger_line_is_count(line) && (ledger->entries[line].flags & LEDGER_FLAG_VOIDED) != 0;
}

int32_t ledger_last_night_not_voided(const ledger_slice_t *ledger) {
    uint32_t slot = ledger_lines_used(ledger);
    while (slot > 0) {
        uint16_t line = ledger->order[--slot];
        if (!line_voided(ledger, line)) return ledger_line_night(ledger, line);
    }
    return 0;
}

bool ledger_count_follows(const ledger_slice_t *ledger, uint32_t position) {
    uint32_t last = ledger_last_count_index(ledger);
    return last != LEDGER_NO_INDEX && last >= position;
}

static uint32_t night_end(const ledger_slice_t *ledger, int32_t night) {
    uint32_t low = 0, high = ledger_lines_used(ledger);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (ledger_line_night(ledger, ledger->order[middle]) <= night) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

static uint32_t first_count_of_night(const ledger_slice_t *ledger, int32_t night, uint32_t end) {
    uint32_t slot = end;
    uint32_t found = LEDGER_NO_INDEX;
    while (slot > 0 && ledger_line_night(ledger, ledger->order[slot - 1u]) == night) {
        slot--;
        if (ledger_line_is_count(ledger->order[slot])) found = slot;
    }
    return found;
}

static uint32_t after_corrected_count(const ledger_slice_t *ledger, uint32_t entry) {
    uint32_t count = ledger_corrected_count(ledger, entry);
    uint32_t slot;
    if (count == 0) return LEDGER_NO_INDEX;
    slot = ledger_line_index(ledger, (uint16_t)(LEDGER_ORDER_COUNT_BASE + count - 1u));
    return slot == LEDGER_NO_INDEX ? slot : slot + 1u;
}

uint32_t ledger_entry_position(const ledger_slice_t *ledger, const ledger_entry_t *entry) {
    uint32_t end = night_end(ledger, entry->night);
    uint32_t before;
    if ((entry->flags & LEDGER_FLAG_FROM_COUNT) != 0) {
        before = after_corrected_count(ledger, entry->entry);
        return before == LEDGER_NO_INDEX ? end : before;
    }
    if ((entry->flags & LEDGER_FLAG_BEFORE_COUNT) == 0) return end;
    before = first_count_of_night(ledger, entry->night, end);
    return before == LEDGER_NO_INDEX ? end : before;
}

uint32_t ledger_count_position(const ledger_slice_t *ledger, int32_t night) {
    return night_end(ledger, night);
}

void ledger_order_insert(ledger_slice_t *ledger, uint32_t position, uint16_t line) {
    uint32_t used = ledger_lines_used(ledger);
    if (used >= LEDGER_LINES_CAP || position > used) return;
    memmove(&ledger->order[position + 1u], &ledger->order[position],
            (size_t)(used - position) * sizeof ledger->order[0]);
    ledger->order[position] = line;
}

int64_t ledger_signed_cents(const ledger_record_t *record) {
    if ((record->flags & LEDGER_FLAG_VOIDED) != 0) return 0;
    return record->direction == LEDGER_OUT ? -(int64_t)record->amount_cents : (int64_t)record->amount_cents;
}

int64_t ledger_balance_before(const ledger_slice_t *ledger, uint32_t index) {
    int64_t balance = 0;
    uint32_t slot;
    for (slot = 0; slot < index && slot < ledger_lines_used(ledger); slot++) {
        uint16_t line = ledger->order[slot];
        if (!ledger_line_is_count(line)) balance += ledger_signed_cents(&ledger->entries[line]);
    }
    return balance;
}

uint32_t ledger_void_index(const ledger_slice_t *ledger, uint32_t entry) {
    uint32_t slot;
    uint32_t used = ledger->n_voids < LEDGER_VOIDS_CAP ? ledger->n_voids : LEDGER_VOIDS_CAP;
    for (slot = 0; slot < used; slot++) {
        if (ledger->voids[slot].entry == entry) return slot;
    }
    return LEDGER_NO_INDEX;
}
