#include <string.h>

#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_part.h"

uint32_t money_ledger_shared_clamp(uint32_t value, uint32_t cap) {
    return value < cap ? value : cap;
}

void money_ledger_shared_count_rejected(ledger_part *ledger) {
    if (ledger->n_rejected < UINT32_MAX) ledger->n_rejected++;
}

void money_ledger_shared_count_refused(ledger_part *ledger) {
    if (ledger->n_texts_refused < UINT32_MAX) ledger->n_texts_refused++;
}

int64_t money_ledger_shared_seconds(const ev_head *head) {
    if (head->time_us == INT64_MIN) return 0;
    return head->time_us / LEDGER_SHARED_MICROSECONDS;
}

uint32_t money_ledger_shared_lines_used(const ledger_part *ledger) {
    uint32_t entries = money_ledger_shared_clamp(ledger->n_entries, LEDGER_SHARED_ENTRIES_CAP);
    uint32_t counts = money_ledger_shared_clamp(ledger->n_counts, LEDGER_SHARED_COUNTS_CAP);
    return entries + counts;
}

bool money_ledger_shared_line_is_count(uint16_t line) {
    return line >= LEDGER_SHARED_ORDER_COUNT_BASE;
}

int32_t money_ledger_shared_line_night(const ledger_part *ledger, uint16_t line) {
    uint32_t count = (uint32_t)line - LEDGER_SHARED_ORDER_COUNT_BASE;
    if (!money_ledger_shared_line_is_count(line)) return ledger->entries[line].night;
    if (count >= LEDGER_SHARED_COUNTS_CAP) return 0;
    return ledger->counts[count].night;
}

uint32_t money_ledger_shared_line_index(const ledger_part *ledger, uint16_t line) {
    uint32_t slot = money_ledger_shared_lines_used(ledger);
    while (slot > 0) {
        slot--;
        if (ledger->order[slot] == line) return slot;
    }
    return LEDGER_SHARED_NO_INDEX;
}

uint32_t money_ledger_shared_last_count_index(const ledger_part *ledger) {
    uint32_t slot = money_ledger_shared_lines_used(ledger);
    if (ledger->n_counts == 0) return LEDGER_SHARED_NO_INDEX;
    while (slot > 0) {
        slot--;
        if (money_ledger_shared_line_is_count(ledger->order[slot])) return slot;
    }
    return LEDGER_SHARED_NO_INDEX;
}

static bool line_voided(const ledger_part *ledger, uint16_t line) {
    if (money_ledger_shared_line_is_count(line)) return false;
    return (ledger->entries[line].flags & LEDGER_SHARED_FLAG_VOIDED) != 0;
}

int32_t money_ledger_shared_last_night_not_voided(const ledger_part *ledger) {
    uint32_t slot = money_ledger_shared_lines_used(ledger);
    while (slot > 0) {
        uint16_t line = ledger->order[--slot];
        if (!line_voided(ledger, line)) return money_ledger_shared_line_night(ledger, line);
    }
    return 0;
}

bool money_ledger_shared_count_follows(const ledger_part *ledger, uint32_t position) {
    uint32_t last = money_ledger_shared_last_count_index(ledger);
    return last != LEDGER_SHARED_NO_INDEX && last >= position;
}

static uint32_t night_end(const ledger_part *ledger, int32_t night) {
    uint32_t low = 0;
    uint32_t high = money_ledger_shared_lines_used(ledger);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (money_ledger_shared_line_night(ledger, ledger->order[middle]) <= night) low = middle + 1u;
        else high = middle;
    }
    return low;
}

static uint32_t first_count_of_night(const ledger_part *ledger, int32_t night, uint32_t end) {
    uint32_t slot = end;
    uint32_t found = LEDGER_SHARED_NO_INDEX;
    while (slot > 0 && money_ledger_shared_line_night(ledger, ledger->order[slot - 1u]) == night) {
        slot--;
        if (money_ledger_shared_line_is_count(ledger->order[slot])) found = slot;
    }
    return found;
}

static uint32_t after_corrected_count(const ledger_part *ledger, uint32_t entry) {
    uint32_t count = money_ledger_shared_corrected_count(ledger, entry);
    uint32_t slot;
    if (count == 0) return LEDGER_SHARED_NO_INDEX;
    slot = money_ledger_shared_line_index(ledger, (uint16_t)(LEDGER_SHARED_ORDER_COUNT_BASE + count - 1u));
    return slot == LEDGER_SHARED_NO_INDEX ? slot : slot + 1u;
}

uint32_t money_ledger_shared_entry_position(const ledger_part *ledger, int32_t night, uint8_t flags, uint32_t entry) {
    uint32_t end = night_end(ledger, night);
    uint32_t before;
    if ((flags & LEDGER_SHARED_FLAG_FROM_COUNT) != 0) {
        before = after_corrected_count(ledger, entry);
        return before == LEDGER_SHARED_NO_INDEX ? end : before;
    }
    if ((flags & LEDGER_SHARED_FLAG_BEFORE_COUNT) == 0) return end;
    before = first_count_of_night(ledger, night, end);
    return before == LEDGER_SHARED_NO_INDEX ? end : before;
}

uint32_t money_ledger_shared_count_position(const ledger_part *ledger, int32_t night) {
    return night_end(ledger, night);
}

void money_ledger_shared_order_insert(ledger_part *ledger, uint32_t position, uint16_t line) {
    uint32_t used = money_ledger_shared_lines_used(ledger);
    if (used >= LEDGER_SHARED_LINES_CAP || position > used) return;
    memmove(&ledger->order[position + 1u], &ledger->order[position], (size_t)(used - position) * sizeof ledger->order[0]);
    ledger->order[position] = line;
}
