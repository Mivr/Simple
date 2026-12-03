#include <string.h>

#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_part.h"

typedef struct {
    money_ledger_shared_view *out;
    size_t cap;
    size_t skip;
    size_t written;
    size_t matched;
} page;

static bool in_set(uint32_t set, uint8_t value) {
    return set == 0 || (value < 32u && (set & (1u << value)) != 0);
}

static bool entry_passes(const money_ledger_shared_record *record, const money_ledger_shared_filter *filter) {
    if (!in_set(filter->kinds, record->kind) || !in_set(filter->categories, record->category)) return false;
    return in_set(filter->directions, record->direction);
}

static bool line_passes(const ledger_part *ledger, const money_ledger_shared_filter *filter, uint16_t line) {
    int32_t night = money_ledger_shared_line_night(ledger, line);
    if (night < filter->from_night || night > filter->to_night) return false;
    if (money_ledger_shared_line_is_count(line)) return filter->with_counts == 1;
    return entry_passes(&ledger->entries[line], filter);
}

static money_ledger_shared_view view_of(const ledger_part *ledger, uint16_t line, int64_t balance) {
    money_ledger_shared_view view;
    memset(&view, 0, sizeof view);
    if (money_ledger_shared_line_is_count(line)) view.count = (uint32_t)(line - LEDGER_SHARED_ORDER_COUNT_BASE) + 1u;
    else view.entry = (uint32_t)line + 1u;
    view.night = money_ledger_shared_line_night(ledger, line);
    view.balance_cents = balance;
    return view;
}

static void page_add(page *held, money_ledger_shared_view view) {
    held->matched++;
    if (held->matched <= held->skip || held->written >= held->cap) return;
    held->out[held->written++] = view;
}

static bool arguments_ok(const ledger_part *ledger, const money_ledger_shared_filter *filter, const money_ledger_shared_view *out,
                         const size_t *matched) {
    return ledger != NULL && filter != NULL && out != NULL && matched != NULL;
}

size_t money_ledger_shared_lines(const ledger_part *ledger, const money_ledger_shared_filter *filter, size_t skip,
                                 money_ledger_shared_view *out, size_t cap, size_t *matched) {
    page held = {out, cap, skip, 0, 0};
    int64_t balance = 0;
    uint32_t used;
    if (matched != NULL) *matched = 0;
    if (!arguments_ok(ledger, filter, out, matched) || cap == 0 || filter->from_night > filter->to_night) return 0;
    used = money_ledger_shared_lines_used(ledger);
    for (uint32_t slot = 0; slot < used; slot++) {
        uint16_t line = ledger->order[slot];
        if (!money_ledger_shared_line_is_count(line)) balance += money_ledger_shared_signed_cents(&ledger->entries[line]);
        if (line_passes(ledger, filter, line)) page_add(&held, view_of(ledger, line, balance));
    }
    *matched = held.matched;
    return held.written;
}
