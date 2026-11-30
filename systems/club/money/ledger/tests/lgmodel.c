#include <string.h>

#include "systems/club/money/ledger/tests/lgmodel.h"

void lgm_reset(lgm_t *model) {
    memset(model, 0, sizeof *model);
}

static bool line_is_count(uint16_t line) {
    return (line & LGM_COUNT_LINE) != 0;
}

static int32_t line_night(const lgm_t *model, uint16_t line) {
    if (line_is_count(line)) return model->counts[line & ~LGM_COUNT_LINE].night;
    return model->entries[line].night;
}

static uint32_t after_last_of_night(const lgm_t *model, int32_t night) {
    uint32_t slot, position = 0;
    for (slot = 0; slot < model->n_lines; slot++) {
        if (line_night(model, model->order[slot]) <= night) position = slot + 1u;
    }
    return position;
}

static uint32_t first_count_of_night(const lgm_t *model, int32_t night) {
    uint32_t slot;
    for (slot = 0; slot < model->n_lines; slot++) {
        uint16_t line = model->order[slot];
        if (line_is_count(line) && line_night(model, line) == night) return slot;
    }
    return LGM_NO_LINE;
}

static bool count_at_or_after(const lgm_t *model, uint32_t position) {
    uint32_t slot;
    for (slot = position; slot < model->n_lines; slot++) {
        if (line_is_count(model->order[slot])) return true;
    }
    return false;
}

static uint32_t entry_position(const lgm_t *model, const ledger_entry_t *entry) {
    uint32_t first;
    if ((entry->flags & LEDGER_FLAG_BEFORE_COUNT) == 0) return after_last_of_night(model, entry->night);
    first = first_count_of_night(model, entry->night);
    return first == LGM_NO_LINE ? after_last_of_night(model, entry->night) : first;
}

static void insert_line(lgm_t *model, uint32_t position, uint16_t line) {
    uint32_t slot;
    for (slot = model->n_lines; slot > position; slot--) model->order[slot] = model->order[slot - 1u];
    model->order[position] = line;
    model->n_lines++;
}

static uint8_t replaces_refusal(const lgm_t *model, uint32_t replaces) {
    if (replaces == 0) return 0;
    if (replaces > model->n_entries) return LEDGER_REJECT_UNKNOWN;
    if (!model->entries[replaces].voided) return LEDGER_REJECT_NOT_VOIDED;
    return model->entries[replaces].replaced ? LEDGER_REJECT_ALREADY_REPLACED : 0;
}

uint8_t lgm_entry_refusal(const lgm_t *model, const ledger_entry_t *entry) {
    uint8_t refusal = replaces_refusal(model, entry->replaces);
    if (refusal != 0) return refusal;
    if ((entry->flags & LEDGER_FLAG_BEFORE_COUNT) != 0) return 0;
    return count_at_or_after(model, entry_position(model, entry)) ? LEDGER_REJECT_BEFORE_COUNT : 0;
}

uint32_t lgm_add_entry(lgm_t *model, const ledger_entry_t *entry) {
    lgm_entry_t *added = &model->entries[++model->n_entries];
    added->night = entry->night;
    added->amount_cents = entry->amount_cents;
    added->direction = entry->direction;
    added->kind = entry->kind;
    added->category = entry->category;
    added->till = entry->till;
    added->voided = false;
    added->replaced = false;
    if (entry->replaces != 0) model->entries[entry->replaces].replaced = true;
    insert_line(model, entry_position(model, entry), (uint16_t)model->n_entries);
    return model->n_entries;
}

static uint32_t line_of_entry(const lgm_t *model, uint32_t entry) {
    uint32_t slot;
    for (slot = 0; slot < model->n_lines; slot++) {
        if (model->order[slot] == entry) return slot;
    }
    return LGM_NO_LINE;
}

uint8_t lgm_void_refusal(const lgm_t *model, uint32_t entry, uint8_t flags) {
    if (entry == 0 || entry > model->n_entries) return LEDGER_REJECT_UNKNOWN;
    if (model->entries[entry].voided) return LEDGER_REJECT_ALREADY_VOIDED;
    if ((flags & LEDGER_FLAG_BEFORE_COUNT) != 0) return 0;
    return count_at_or_after(model, line_of_entry(model, entry) + 1u) ? LEDGER_REJECT_BEFORE_COUNT : 0;
}

void lgm_void(lgm_t *model, uint32_t entry) {
    model->entries[entry].voided = true;
    model->n_voids++;
}

static bool line_voided(const lgm_t *model, uint16_t line) {
    return !line_is_count(line) && model->entries[line].voided;
}

uint8_t lgm_count_refusal(const lgm_t *model, int32_t night) {
    uint32_t slot;
    for (slot = 0; slot < model->n_lines; slot++) {
        uint16_t line = model->order[slot];
        if (!line_voided(model, line) && line_night(model, line) > night) return LEDGER_REJECT_COUNT_NOT_LAST;
    }
    return 0;
}

static int64_t signed_amount(const lgm_entry_t *entry) {
    if (entry->voided) return 0;
    return entry->direction == LEDGER_OUT ? -(int64_t)entry->amount_cents : entry->amount_cents;
}

int64_t lgm_balance_before(const lgm_t *model, uint32_t line) {
    int64_t balance = 0;
    uint32_t slot;
    for (slot = 0; slot < line && slot < model->n_lines; slot++) {
        if (!line_is_count(model->order[slot])) balance += signed_amount(&model->entries[model->order[slot]]);
    }
    return balance;
}

static void add_correction(lgm_t *model, int32_t night, int64_t difference) {
    lgm_entry_t *added = &model->entries[++model->n_entries];
    memset(added, 0, sizeof *added);
    added->night = night;
    added->amount_cents = (int32_t)(difference < 0 ? -difference : difference);
    added->direction = difference < 0 ? LEDGER_OUT : LEDGER_IN;
    added->kind = LEDGER_KIND_CORRECTION;
    added->category = LEDGER_CATEGORY_COUNT_RECONCILIATION;
    model->order[model->n_lines++] = (uint16_t)model->n_entries;
}

uint32_t lgm_add_count(lgm_t *model, int32_t night, int32_t counted_cents, bool settle) {
    int64_t difference = counted_cents - lgm_balance_before(model, model->n_lines);
    lgm_count_t *added = &model->counts[++model->n_counts];
    added->night = night;
    added->counted_cents = counted_cents;
    added->correction = 0;
    model->order[model->n_lines++] = (uint16_t)(LGM_COUNT_LINE | model->n_counts);
    if (settle && difference != 0) {
        add_correction(model, night, difference);
        added->correction = model->n_entries;
    }
    return model->n_counts;
}

int64_t lgm_balance_after_night(const lgm_t *model, int32_t night) {
    int64_t balance = 0;
    uint32_t number;
    for (number = 1; number <= model->n_entries; number++) {
        if (model->entries[number].night <= night) balance += signed_amount(&model->entries[number]);
    }
    return balance;
}

int64_t lgm_cell(const lgm_t *model, int32_t from_night, int32_t to_night, uint8_t direction, uint8_t kind,
                 uint8_t category, uint32_t *entries) {
    int64_t cents = 0;
    uint32_t number;
    *entries = 0;
    for (number = 1; number <= model->n_entries; number++) {
        const lgm_entry_t *entry = &model->entries[number];
        if (entry->voided || entry->night < from_night || entry->night > to_night) continue;
        if (entry->direction != direction || entry->kind != kind || entry->category != category) continue;
        cents += entry->amount_cents;
        (*entries)++;
    }
    return cents;
}

uint32_t lgm_voided_between(const lgm_t *model, int32_t from_night, int32_t to_night) {
    uint32_t number, voided = 0;
    for (number = 1; number <= model->n_entries; number++) {
        const lgm_entry_t *entry = &model->entries[number];
        if (entry->voided && entry->night >= from_night && entry->night <= to_night) voided++;
    }
    return voided;
}
