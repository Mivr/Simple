#include <string.h>

#include "systems/club/money/ledger/src/ledger_internal.h"

static uint16_t count_line(uint32_t count) {
    return (uint16_t)(LEDGER_ORDER_COUNT_BASE + count - 1u);
}

uint32_t ledger_last_count(const ledger_slice_t *ledger, int32_t up_to_night) {
    uint32_t slot;
    if (ledger == NULL) return 0;
    slot = ledger_lines_used(ledger);
    while (slot > 0) {
        uint16_t line = ledger->order[--slot];
        if (ledger_line_is_count(line) && ledger_line_night(ledger, line) <= up_to_night) {
            return (uint32_t)(line - LEDGER_ORDER_COUNT_BASE) + 1u;
        }
    }
    return 0;
}

static uint32_t previous_count_index(const ledger_slice_t *ledger, uint32_t index) {
    while (index > 0) {
        index--;
        if (ledger_line_is_count(ledger->order[index])) return index;
    }
    return LEDGER_NO_INDEX;
}

static void add_since(ledger_count_view_t *view, const ledger_record_t *record) {
    if ((record->flags & LEDGER_FLAG_VOIDED) != 0) {
        view->since_voided++;
        return;
    }
    view->since_entries++;
    if (record->direction == LEDGER_OUT) {
        view->since_out_cents += record->amount_cents;
    } else {
        view->since_in_cents += record->amount_cents;
    }
}

static void sum_since(const ledger_slice_t *ledger, uint32_t first, uint32_t end, uint32_t left_out,
                      ledger_count_view_t *view) {
    uint32_t slot;
    for (slot = first; slot < end; slot++) {
        uint16_t line = ledger->order[slot];
        if (!ledger_line_is_count(line) && (uint32_t)line + 1u != left_out) add_since(view, &ledger->entries[line]);
    }
}

static void fill_previous(const ledger_slice_t *ledger, uint32_t index, ledger_count_view_t *view) {
    uint32_t previous_at = previous_count_index(ledger, index);
    uint32_t left_out = 0;
    uint32_t first = 0;
    if (previous_at != LEDGER_NO_INDEX) {
        view->previous = (uint32_t)(ledger->order[previous_at] - LEDGER_ORDER_COUNT_BASE) + 1u;
        left_out = ledger->counts[view->previous - 1u].correction_entry;
        first = previous_at + 1u;
    }
    sum_since(ledger, first, index, left_out, view);
}

bool ledger_count_view(const ledger_slice_t *ledger, uint32_t count, ledger_count_view_t *out) {
    const ledger_count_t *recorded = ledger_count(ledger, count);
    uint32_t index;
    if (recorded == NULL || out == NULL) return false;
    index = ledger_line_index(ledger, count_line(count));
    if (index == LEDGER_NO_INDEX) return false;
    memset(out, 0, sizeof *out);
    out->count = count;
    out->book_cents = ledger_balance_before(ledger, index);
    out->difference_cents = (int64_t)recorded->counted_cents - out->book_cents;
    fill_previous(ledger, index, out);
    return true;
}

size_t ledger_counts_between(const ledger_slice_t *ledger, int32_t from_night, int32_t to_night, size_t skip,
                             ledger_count_view_t *out, size_t cap, size_t *matched) {
    size_t written = 0, seen = 0;
    uint32_t slot;
    if (matched != NULL) *matched = 0;
    if (ledger == NULL || out == NULL || matched == NULL || cap == 0 || from_night > to_night) return 0;
    for (slot = 0; slot < ledger_lines_used(ledger); slot++) {
        uint16_t line = ledger->order[slot];
        int32_t night = ledger_line_night(ledger, line);
        if (!ledger_line_is_count(line) || night < from_night || night > to_night) continue;
        seen++;
        if (seen <= skip || written >= cap) continue;
        if (ledger_count_view(ledger, (uint32_t)(line - LEDGER_ORDER_COUNT_BASE) + 1u, &out[written])) written++;
    }
    *matched = seen;
    return written;
}

static bool is_till_income(const ledger_record_t *record) {
    return record->kind == LEDGER_KIND_INCOME && record->till != LEDGER_TILL_NONE &&
           (record->flags & LEDGER_FLAG_VOIDED) == 0;
}

int64_t ledger_till_cash(const ledger_slice_t *ledger, int32_t night) {
    int64_t cash = 0;
    uint32_t slot;
    if (ledger == NULL) return 0;
    for (slot = 0; slot < ledger->n_entries && slot < LEDGER_ENTRIES_CAP; slot++) {
        const ledger_record_t *record = &ledger->entries[slot];
        if (record->night == night && is_till_income(record)) cash += record->amount_cents;
    }
    return cash;
}

uint32_t ledger_till_entry(const ledger_slice_t *ledger, int32_t night) {
    uint32_t slot;
    if (ledger == NULL) return 0;
    for (slot = 0; slot < ledger_lines_used(ledger); slot++) {
        uint16_t line = ledger->order[slot];
        if (ledger_line_is_count(line)) continue;
        if (ledger->entries[line].night == night && is_till_income(&ledger->entries[line])) return (uint32_t)line + 1u;
    }
    return 0;
}
