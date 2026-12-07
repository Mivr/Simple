#include <string.h>

#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_part.h"

typedef struct fill {
    money_ledger_shared_count_view *rows;
    size_t cap;
    size_t skip;
    size_t written;
    size_t seen;
} fill;

typedef struct span {
    uint32_t first;
    uint32_t end;
    uint32_t left_out;
} span;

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

static void add_since(money_ledger_shared_count_view *figures, const money_ledger_shared_record *record) {
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) {
        figures->since_voided++;
        return;
    }
    figures->since_entries++;
    if (record->direction == LEDGER_SHARED_OUT) figures->since_out_cents += record->amount_cents;
    else figures->since_in_cents += record->amount_cents;
}

static void sum_since(const ledger_part *ledger, const span *window, money_ledger_shared_count_view *figures) {
    for (uint32_t slot = window->first; slot < window->end; slot++) {
        uint16_t line = ledger->order[slot];
        if (!money_ledger_shared_line_is_count(line) && (uint32_t)line + 1u != window->left_out) add_since(figures, &ledger->entries[line]);
    }
}

static void fill_previous(const ledger_part *ledger, uint32_t index, money_ledger_shared_count_view *figures) {
    uint32_t previous_slot = previous_count_index(ledger, index);
    span window = {0, index, 0};
    if (previous_slot != LEDGER_SHARED_NO_INDEX) {
        figures->previous = (uint32_t)(ledger->order[previous_slot] - LEDGER_SHARED_ORDER_COUNT_BASE) + 1u;
        window.left_out = ledger->counts[figures->previous - 1u].correction_entry;
        window.first = previous_slot + 1u;
    }
    sum_since(ledger, &window, figures);
}

bool money_ledger_shared_count_view_of(const ledger_part *ledger, uint32_t count, money_ledger_shared_count_view *result) {
    const money_ledger_shared_count *recorded = money_ledger_shared_count_of(ledger, count);
    uint32_t index;
    if (recorded == NULL || result == NULL) return false;
    index = money_ledger_shared_line_index(ledger, count_line(count));
    if (index == LEDGER_SHARED_NO_INDEX) return false;
    memset(result, 0, sizeof *result);
    result->count = count;
    result->book_cents = money_ledger_shared_balance_before(ledger, index);
    result->difference_cents = (int64_t)recorded->counted_cents - result->book_cents;
    fill_previous(ledger, index, result);
    return true;
}

static void fill_add(const ledger_part *ledger, fill *held, uint16_t line) {
    uint32_t count = (uint32_t)(line - LEDGER_SHARED_ORDER_COUNT_BASE) + 1u;
    held->seen++;
    if (held->seen <= held->skip || held->written >= held->cap) return;
    if (money_ledger_shared_count_view_of(ledger, count, &held->rows[held->written])) held->written++;
}

static bool arguments_ok(const ledger_part *ledger, const money_ledger_shared_range *range, const money_ledger_shared_page *page,
                         const money_ledger_shared_count_view *rows) {
    if (ledger == NULL || range == NULL || page == NULL || rows == NULL) return false;
    return page->cap != 0 && range->from_night <= range->to_night;
}

size_t money_ledger_shared_counts_between(const ledger_part *ledger, const money_ledger_shared_range *range,
                                          money_ledger_shared_page *page, money_ledger_shared_count_view *rows) {
    fill held = {rows, 0, 0, 0, 0};
    uint32_t used;
    if (page != NULL) page->matched = 0;
    if (!arguments_ok(ledger, range, page, rows)) return 0;
    held.cap = page->cap;
    held.skip = page->skip;
    used = money_ledger_shared_lines_used(ledger);
    for (uint32_t slot = 0; slot < used; slot++) {
        uint16_t line = ledger->order[slot];
        if (line_is_wanted_count(ledger, line, range->from_night, range->to_night)) fill_add(ledger, &held, line);
    }
    page->matched = held.seen;
    return held.written;
}
