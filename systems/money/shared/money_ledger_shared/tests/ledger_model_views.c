#include "systems/money/shared/money_ledger_shared/tests/ledger_model_check.h"

#include <string.h>

static uint32_t count_number(uint16_t line) {
    return (uint32_t)(line & ~MODEL_COUNT_LINE) + 1u;
}

static uint32_t previous_count_slot(const model *held, uint32_t slot) {
    while (slot > 0) {
        slot--;
        if ((held->order[slot] & MODEL_COUNT_LINE) != 0) return slot;
    }
    return UINT32_MAX;
}

static void since_entry(money_ledger_shared_count_view *view, const model_entry *entry) {
    if ((entry->flags & MODEL_VOIDED) != 0) {
        view->since_voided++;
        return;
    }
    view->since_entries++;
    if (entry->direction == 2) view->since_out_cents += entry->amount_cents;
    else view->since_in_cents += entry->amount_cents;
}

static money_ledger_shared_count_view view_of_count(const model *held, uint32_t slot) {
    money_ledger_shared_count_view view;
    uint32_t count = count_number(held->order[slot]);
    uint32_t previous = previous_count_slot(held, slot);
    uint32_t first = previous == UINT32_MAX ? 0 : previous + 1u;
    uint32_t left_out = previous == UINT32_MAX ? 0 : held->counts[count_number(held->order[previous]) - 1u].correction_entry;
    memset(&view, 0, sizeof view);
    view.count = count;
    view.previous = previous == UINT32_MAX ? 0 : count_number(held->order[previous]);
    view.book_cents = ledger_shared_model_balance_before(held, slot);
    view.difference_cents = (int64_t)held->counts[count - 1u].counted_cents - view.book_cents;
    for (uint32_t index = first; index < slot; index++) {
        uint16_t line = held->order[index];
        if ((line & MODEL_COUNT_LINE) == 0 && line + 1u != left_out) since_entry(&view, &held->entries[line]);
    }
    return view;
}

bool model_counts_match(const model *held, const money_ledger_shared_ledger *state) {
    static money_ledger_shared_count_view views[MODEL_PAGE];
    money_ledger_shared_page page = {.skip = 0, .cap = MODEL_PAGE};
    money_ledger_shared_range range = {INT32_MIN, INT32_MAX};
    size_t written = money_ledger_shared_counts_between(state, &range, &page, views);
    size_t seen = 0;
    for (uint32_t slot = 0; slot < held->n_lines; slot++) {
        money_ledger_shared_count_view wanted;
        if ((held->order[slot] & MODEL_COUNT_LINE) == 0) continue;
        wanted = view_of_count(held, slot);
        if (seen < written && memcmp(&wanted, &views[seen], sizeof wanted) != 0) return false;
        seen++;
    }
    return page.matched == seen && written == (seen < MODEL_PAGE ? seen : MODEL_PAGE);
}

static void total_entry(money_ledger_shared_totals *totals, const model_entry *entry) {
    int64_t *cell = &totals->cents[entry->direction][entry->kind][entry->category];
    uint32_t *held_entries = &totals->entries[entry->direction][entry->kind][entry->category];
    *cell += entry->amount_cents;
    (*held_entries)++;
    if (entry->direction == 2) {
        totals->out_cents += entry->amount_cents;
        totals->out_entries++;
    } else {
        totals->in_cents += entry->amount_cents;
        totals->in_entries++;
    }
    if (entry->kind == 1 && entry->till != 0) {
        totals->till_cents += entry->amount_cents;
        totals->till_entries++;
    }
}

static void model_totals(const model *held, int32_t from_night, int32_t to_night, money_ledger_shared_totals *totals) {
    memset(totals, 0, sizeof *totals);
    totals->from_night = from_night;
    totals->to_night = to_night;
    totals->opening_cents = from_night == INT32_MIN ? 0 : ledger_shared_model_balance_after(held, from_night - 1);
    totals->closing_cents = ledger_shared_model_balance_after(held, to_night);
    for (uint32_t index = 0; index < held->n_entries; index++) {
        const model_entry *entry = &held->entries[index];
        if (entry->night < from_night || entry->night > to_night) continue;
        if ((entry->flags & MODEL_VOIDED) != 0) totals->voided++;
        else total_entry(totals, entry);
    }
    for (uint32_t index = 0; index < held->n_counts; index++) {
        if (held->counts[index].night >= from_night && held->counts[index].night <= to_night) totals->counts++;
    }
}

bool model_totals_match(const model *held, const money_ledger_shared_ledger *state, int32_t from_night, int32_t to_night) {
    static money_ledger_shared_totals wanted;
    static money_ledger_shared_totals actual;
    model_totals(held, from_night, to_night, &wanted);
    if (!money_ledger_shared_totals_of(state, from_night, to_night, &actual)) return false;
    return memcmp(&wanted, &actual, sizeof wanted) == 0;
}

static uint32_t imported_entry_of(const model *held, int32_t night, uint32_t key) {
    uint32_t found = 0;
    for (uint32_t index = held->n_entries; index > 0; index--) {
        const model_entry *entry = &held->entries[index - 1u];
        bool imported = (entry->flags & MODEL_IMPORTED) != 0 && (entry->flags & MODEL_FROM_COUNT) == 0;
        if (imported && entry->night == night && entry->import_key == key) found = index;
    }
    return found;
}

static uint32_t imported_count_of(const model *held, int32_t night, uint32_t key) {
    uint32_t found = 0;
    for (uint32_t index = held->n_counts; index > 0; index--) {
        const model_count *count = &held->counts[index - 1u];
        if ((count->flags & 8) != 0 && count->night == night && count->import_key == key) found = index;
    }
    return found;
}

static bool imported_matches(const model *held, const money_ledger_shared_ledger *state, int32_t night, uint32_t key) {
    if (imported_entry_of(held, night, key) != money_ledger_shared_imported_entry(state, night, key)) return false;
    return imported_count_of(held, night, key) == money_ledger_shared_imported_count(state, night, key);
}

static bool links_match(const model *held, const money_ledger_shared_ledger *state) {
    for (uint32_t entry = 1; entry <= held->n_entries; entry++) {
        uint32_t corrected = 0;
        uint32_t replaced = 0;
        for (uint32_t index = held->n_counts; index > 0; index--) {
            if (held->counts[index - 1u].correction_entry == entry) corrected = index;
        }
        for (uint32_t index = held->n_voids; index > 0; index--) {
            if (held->voids[index - 1u].replaced_by == entry) replaced = held->voids[index - 1u].entry;
        }
        if (corrected != money_ledger_shared_corrected_count(state, entry)) return false;
        if (replaced != money_ledger_shared_replaced_entry(state, entry)) return false;
    }
    return true;
}

bool model_lookups_match(const model *held, const money_ledger_shared_ledger *state) {
    for (uint32_t index = 0; index < held->n_entries && index < 8u; index++) {
        if (!imported_matches(held, state, held->entries[index].night, held->entries[index].import_key)) return false;
    }
    for (uint32_t index = 0; index < held->n_counts && index < 8u; index++) {
        if (!imported_matches(held, state, held->counts[index].night, held->counts[index].import_key)) return false;
    }
    return links_match(held, state);
}

typedef struct slice_spec {
    uint32_t skip;
    uint32_t length;
    bool present;
} slice_spec;

static bool slice_is(core_str_t actual, const model *held, const model_text *text, const slice_spec *spec) {
    if (!spec->present || spec->length == 0) return actual.len == 0;
    return actual.len == spec->length && memcmp(actual.ptr, &held->pool[text->offset + spec->skip], spec->length) == 0;
}

static bool entry_texts_match(const model *held, const money_ledger_shared_ledger *state, uint32_t number) {
    const model_text *text = &held->entries[number - 1u].text;
    slice_spec counterparty = {0, text->counterparty_len, text->state == MODEL_TEXT_STORED || text->state == MODEL_TEXT_PARTIAL};
    slice_spec note = {text->counterparty_len, text->note_len, text->state == MODEL_TEXT_STORED};
    if (!slice_is(money_ledger_shared_counterparty(state, number), held, text, &counterparty)) return false;
    if (!slice_is(money_ledger_shared_note(state, number), held, text, &note)) return false;
    if (money_ledger_shared_note_complete(state, number) != (note.present && text->note_len > 0)) return false;
    if (money_ledger_shared_note_missing(state, number) != (text->state >= MODEL_TEXT_PARTIAL)) return false;
    return money_ledger_shared_note_len(state, number) == text->note_len;
}

static bool count_texts_match(const model *held, const money_ledger_shared_ledger *state, uint32_t number) {
    const model_text *text = &held->counts[number - 1u].text;
    slice_spec note = {0, text->note_len, text->state == MODEL_TEXT_STORED};
    if (!slice_is(money_ledger_shared_count_note(state, number), held, text, &note)) return false;
    if (money_ledger_shared_count_note_complete(state, number) != (note.present && text->note_len > 0)) return false;
    return money_ledger_shared_count_note_missing(state, number) == (text->state >= MODEL_TEXT_PARTIAL);
}

static bool reason_matches(const model *held, const money_ledger_shared_ledger *state, uint32_t slot) {
    const model_text *text = &held->voids[slot].text;
    slice_spec reason = {0, text->note_len, text->state == MODEL_TEXT_STORED};
    return slice_is(money_ledger_shared_void_reason(state, held->voids[slot].entry), held, text, &reason);
}

bool model_text_selectors_match(const model *held, const money_ledger_shared_ledger *state) {
    for (uint32_t number = 1; number <= held->n_entries; number++) {
        if (!entry_texts_match(held, state, number)) return false;
    }
    for (uint32_t number = 1; number <= held->n_counts; number++) {
        if (!count_texts_match(held, state, number)) return false;
    }
    for (uint32_t slot = 0; slot < held->n_voids; slot++) {
        if (!reason_matches(held, state, slot)) return false;
    }
    return true;
}
