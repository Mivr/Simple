#include "systems/money/shared/money_ledger_shared/tests/ledger_model_check.h"

#include <string.h>

static bool counters_match(const model *held, const money_ledger_shared_ledger *state) {
    if (held->n_entries != state->n_entries || held->n_counts != state->n_counts || held->n_voids != state->n_voids) return false;
    if (held->n_rejected != state->n_rejected || held->n_refused != state->n_texts_refused) return false;
    return held->pool_used == state->pool_used;
}

static bool entry_identity_matches(const model_entry *wanted, const money_ledger_shared_record *actual) {
    if (wanted->night != actual->night || wanted->amount_cents != actual->amount_cents) return false;
    if (wanted->recorded_by != actual->recorded_by || wanted->import_key != actual->import_key) return false;
    return wanted->recorded_utc == actual->recorded_utc;
}

static bool entry_matches(const model_entry *wanted, const money_ledger_shared_record *actual) {
    if (!entry_identity_matches(wanted, actual)) return false;
    if (wanted->direction != actual->direction || wanted->kind != actual->kind || wanted->category != actual->category) return false;
    if (wanted->till != actual->till || wanted->flags != actual->flags) return false;
    return (actual->reserved[0] | actual->reserved[1] | actual->reserved[2]) == 0;
}

static bool count_identity_matches(const model_count *wanted, const money_ledger_shared_count *actual) {
    if (wanted->night != actual->night || wanted->counted_cents != actual->counted_cents) return false;
    if (wanted->recorded_by != actual->recorded_by || wanted->import_key != actual->import_key) return false;
    return wanted->correction_entry == actual->correction_entry && wanted->coins_cents == actual->coins_cents;
}

static bool count_matches(const model_count *wanted, const money_ledger_shared_count *actual) {
    uint16_t note_len = wanted->text.state == MODEL_TEXT_NOT_HELD ? 0 : wanted->text.note_len;
    if (!count_identity_matches(wanted, actual)) return false;
    if (wanted->counted_utc != actual->counted_utc || wanted->book_cents != actual->book_cents) return false;
    if (memcmp(wanted->pieces, actual->pieces, sizeof wanted->pieces) != 0) return false;
    if (wanted->flags != actual->flags || wanted->text_missing != actual->text_missing) return false;
    return actual->note_len == note_len;
}

static bool void_matches(const model_void *wanted, const money_ledger_shared_void *actual) {
    if (wanted->entry != actual->entry || wanted->voided_by != actual->voided_by) return false;
    if (wanted->voided_utc != actual->voided_utc || wanted->replaced_by != actual->replaced_by) return false;
    return wanted->flags == actual->flags;
}

static bool rows_match(const model *held, const money_ledger_shared_ledger *state) {
    for (uint32_t index = 0; index < held->n_entries; index++) {
        if (!entry_matches(&held->entries[index], &state->entries[index])) return false;
    }
    for (uint32_t index = 0; index < held->n_counts; index++) {
        if (!count_matches(&held->counts[index], &state->counts[index])) return false;
    }
    for (uint32_t index = 0; index < held->n_voids; index++) {
        if (!void_matches(&held->voids[index], &state->voids[index])) return false;
    }
    return true;
}

static bool order_matches(const model *held, const money_ledger_shared_ledger *state) {
    for (uint32_t slot = 0; slot < held->n_lines; slot++) {
        uint16_t line = held->order[slot];
        uint16_t wanted = (line & MODEL_COUNT_LINE) != 0 ? (uint16_t)(LEDGER_SHARED_ORDER_COUNT_BASE + (line & ~MODEL_COUNT_LINE)) : line;
        if (state->order[slot] != wanted) return false;
    }
    return true;
}

bool model_state_matches(const model *held, const money_ledger_shared_ledger *state) {
    if (!counters_match(held, state) || !rows_match(held, state) || !order_matches(held, state)) return false;
    return model_texts_match(held, state);
}

static bool text_matches(const model_text *wanted, const money_ledger_shared_text *actual, const model *held,
                         const money_ledger_shared_ledger *state) {
    uint32_t length = (uint32_t)wanted->counterparty_len + wanted->note_len;
    if (wanted->state != actual->state) return false;
    if (wanted->state == MODEL_TEXT_NONE || wanted->state == MODEL_TEXT_NOT_HELD) return actual->offset == 0 && actual->note_len == 0;
    if (wanted->offset != actual->offset || wanted->note_len != actual->note_len) return false;
    if (wanted->counterparty_len != actual->counterparty_len) return false;
    return memcmp(&held->pool[wanted->offset], &state->pool[actual->offset], length) == 0;
}

bool model_texts_match(const model *held, const money_ledger_shared_ledger *state) {
    for (uint32_t index = 0; index < held->n_entries; index++) {
        if (!text_matches(&held->entries[index].text, &state->entry_text[index], held, state)) return false;
    }
    for (uint32_t index = 0; index < held->n_counts; index++) {
        if (!text_matches(&held->counts[index].text, &state->count_text[index], held, state)) return false;
    }
    for (uint32_t index = 0; index < held->n_voids; index++) {
        if (!text_matches(&held->voids[index].text, &state->void_text[index], held, state)) return false;
    }
    return true;
}

int64_t ledger_shared_model_signed(const model_entry *entry) {
    if ((entry->flags & MODEL_VOIDED) != 0) return 0;
    return entry->direction == 2 ? -(int64_t)entry->amount_cents : (int64_t)entry->amount_cents;
}

int64_t ledger_shared_model_balance_before(const model *held, uint32_t slot) {
    int64_t balance = 0;
    for (uint32_t index = 0; index < slot && index < held->n_lines; index++) {
        if ((held->order[index] & MODEL_COUNT_LINE) == 0) balance += ledger_shared_model_signed(&held->entries[held->order[index]]);
    }
    return balance;
}

int64_t ledger_shared_model_balance_after(const model *held, int32_t night) {
    int64_t balance = 0;
    for (uint32_t index = 0; index < held->n_entries; index++) {
        if (held->entries[index].night <= night) balance += ledger_shared_model_signed(&held->entries[index]);
    }
    return balance;
}

static bool balances_match(const model *held, const money_ledger_shared_ledger *state, int32_t night) {
    if (ledger_shared_model_balance_before(held, held->n_lines) != money_ledger_shared_balance(state)) return false;
    if (ledger_shared_model_balance_after(held, night) != money_ledger_shared_balance_after(state, night)) return false;
    return ledger_shared_model_balance_after(held, INT32_MAX) == money_ledger_shared_balance_after(state, INT32_MAX);
}

static bool till_matches(const model *held, const money_ledger_shared_ledger *state, int32_t night) {
    int64_t cash = 0;
    uint32_t first = 0;
    for (uint32_t slot = 0; slot < held->n_lines; slot++) {
        const model_entry *entry = (held->order[slot] & MODEL_COUNT_LINE) == 0 ? &held->entries[held->order[slot]] : NULL;
        if (entry == NULL || entry->night != night || entry->kind != 1 || entry->till == 0 || (entry->flags & MODEL_VOIDED) != 0) continue;
        cash += entry->amount_cents;
        if (first == 0) first = held->order[slot] + 1u;
    }
    return cash == money_ledger_shared_till_cash(state, night) && first == money_ledger_shared_till_entry(state, night);
}

static bool last_night_matches(const model *held, const money_ledger_shared_ledger *state) {
    int32_t wanted = held->n_lines == 0 ? 0 : ledger_shared_model_line_night(held, held->order[held->n_lines - 1u]);
    return wanted == money_ledger_shared_last_night(state);
}

static bool lines_match(const model *held, const money_ledger_shared_ledger *state) {
    static money_ledger_shared_view views[MODEL_PAGE];
    money_ledger_shared_filter filter = {.from_night = INT32_MIN, .to_night = INT32_MAX, .with_counts = 1};
    money_ledger_shared_page page = {.skip = 0, .cap = MODEL_PAGE};
    size_t written = money_ledger_shared_lines(state, &filter, &page, views);
    if (page.matched != held->n_lines) return false;
    for (size_t index = 0; index < written; index++) {
        uint16_t line = held->order[index];
        bool is_count = (line & MODEL_COUNT_LINE) != 0;
        if ((views[index].count != 0) != is_count) return false;
        if (views[index].balance_cents != ledger_shared_model_balance_before(held, (uint32_t)index + 1u)) return false;
    }
    return true;
}

bool model_selectors_match(const model *held, const money_ledger_shared_ledger *state, int32_t night) {
    if (!balances_match(held, state, night) || !till_matches(held, state, night)) return false;
    return last_night_matches(held, state) && lines_match(held, state);
}
