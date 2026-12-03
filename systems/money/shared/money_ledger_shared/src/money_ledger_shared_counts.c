#include <string.h>

#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_part.h"

typedef struct {
    money_ledger_shared_count_view *out;
    size_t cap;
    size_t skip;
    size_t written;
    size_t seen;
} page;

static uint16_t count_line(uint32_t count) {
    return (uint16_t)(LEDGER_SHARED_ORDER_COUNT_BASE + count - 1u);
}

static bool line_is_wanted_count(const ledger_part *ledger, uint16_t line, int32_t from_night, int32_t to_night) {
    int32_t night = money_ledger_shared_line_night(ledger, line);
    return money_ledger_shared_line_is_count(line) && night >= from_night && night <= to_night;
}

uint32_t money_ledger_shared_last_count(const ledger_part *ledger, int32_t up_to_night) {
    uint32_t slot;
    if (ledger == NULL) return 0;
    slot = money_ledger_shared_lines_used(ledger);
    while (slot > 0) {
        uint16_t line = ledger->order[--slot];
        if (line_is_wanted_count(ledger, line, INT32_MIN, up_to_night)) return (uint32_t)(line - LEDGER_SHARED_ORDER_COUNT_BASE) + 1u;
    }
    return 0;
}

static uint32_t previous_count_index(const ledger_part *ledger, uint32_t index) {
    while (index > 0) {
        index--;
        if (money_ledger_shared_line_is_count(ledger->order[index])) return index;
    }
    return LEDGER_SHARED_NO_INDEX;
}

static void add_since(money_ledger_shared_count_view *view, const money_ledger_shared_record *record) {
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) {
        view->since_voided++;
        return;
    }
    view->since_entries++;
    if (record->direction == LEDGER_SHARED_OUT) view->since_out_cents += record->amount_cents;
    else view->since_in_cents += record->amount_cents;
}

static void sum_since(const ledger_part *ledger, uint32_t first, uint32_t end, uint32_t left_out,
                      money_ledger_shared_count_view *view) {
    for (uint32_t slot = first; slot < end; slot++) {
        uint16_t line = ledger->order[slot];
        if (!money_ledger_shared_line_is_count(line) && (uint32_t)line + 1u != left_out) add_since(view, &ledger->entries[line]);
    }
}

static void fill_previous(const ledger_part *ledger, uint32_t index, money_ledger_shared_count_view *view) {
    uint32_t previous_at = previous_count_index(ledger, index);
    uint32_t left_out = 0;
    uint32_t first = 0;
    if (previous_at != LEDGER_SHARED_NO_INDEX) {
        view->previous = (uint32_t)(ledger->order[previous_at] - LEDGER_SHARED_ORDER_COUNT_BASE) + 1u;
        left_out = ledger->counts[view->previous - 1u].correction_entry;
        first = previous_at + 1u;
    }
    sum_since(ledger, first, index, left_out, view);
}

bool money_ledger_shared_count_view_of(const ledger_part *ledger, uint32_t count, money_ledger_shared_count_view *out) {
    const money_ledger_shared_count *recorded = money_ledger_shared_count_of(ledger, count);
    uint32_t index;
    if (recorded == NULL || out == NULL) return false;
    index = money_ledger_shared_line_index(ledger, count_line(count));
    if (index == LEDGER_SHARED_NO_INDEX) return false;
    memset(out, 0, sizeof *out);
    out->count = count;
    out->book_cents = money_ledger_shared_balance_before(ledger, index);
    out->difference_cents = (int64_t)recorded->counted_cents - out->book_cents;
    fill_previous(ledger, index, out);
    return true;
}

static void page_add(const ledger_part *ledger, page *held, uint16_t line) {
    uint32_t count = (uint32_t)(line - LEDGER_SHARED_ORDER_COUNT_BASE) + 1u;
    held->seen++;
    if (held->seen <= held->skip || held->written >= held->cap) return;
    if (money_ledger_shared_count_view_of(ledger, count, &held->out[held->written])) held->written++;
}

size_t money_ledger_shared_counts_between(const ledger_part *ledger, int32_t from_night, int32_t to_night, size_t skip,
                                          money_ledger_shared_count_view *out, size_t cap, size_t *matched) {
    page held = {out, cap, skip, 0, 0};
    uint32_t used;
    if (matched != NULL) *matched = 0;
    if (ledger == NULL || out == NULL || matched == NULL || cap == 0 || from_night > to_night) return 0;
    used = money_ledger_shared_lines_used(ledger);
    for (uint32_t slot = 0; slot < used; slot++) {
        if (line_is_wanted_count(ledger, ledger->order[slot], from_night, to_night)) page_add(ledger, &held, ledger->order[slot]);
    }
    *matched = held.seen;
    return held.written;
}
