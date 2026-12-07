#include "systems/money/shared/money_ledger_shared/tests/ledger_model.h"

#include <string.h>

enum { MODEL_MICROS = 1000000 };

void model_reset(model *held) {
    memset(held, 0, sizeof *held);
}

static void bump(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static int64_t seconds_of(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / MODEL_MICROS;
}

int32_t ledger_shared_model_line_night(const model *held, uint16_t line) {
    if ((line & MODEL_COUNT_LINE) != 0) return held->counts[line & ~MODEL_COUNT_LINE].night;
    return held->entries[line].night;
}

static uint32_t night_end(const model *held, int32_t night) {
    uint32_t low = 0;
    uint32_t high = held->n_lines;
    while (low < high) {
        uint32_t middle = (low + high) / 2u;
        if (ledger_shared_model_line_night(held, held->order[middle]) <= night) low = middle + 1u;
        else high = middle;
    }
    return low;
}

static uint32_t slot_of_line(const model *held, uint16_t line) {
    for (uint32_t slot = held->n_lines; slot > 0; slot--) {
        if (held->order[slot - 1u] == line) return slot - 1u;
    }
    return UINT32_MAX;
}

static uint32_t first_count_slot_of_night(const model *held, int32_t night, uint32_t end) {
    uint32_t found = UINT32_MAX;
    for (uint32_t slot = end; slot > 0; slot--) {
        uint16_t line = held->order[slot - 1u];
        if (ledger_shared_model_line_night(held, line) != night) break;
        if ((line & MODEL_COUNT_LINE) != 0) found = slot - 1u;
    }
    return found;
}

static uint32_t position_of_correction(const model *held, uint32_t entry, uint32_t end) {
    for (uint32_t index = 0; index < held->n_counts; index++) {
        uint32_t slot;
        if (held->counts[index].correction_entry != entry) continue;
        slot = slot_of_line(held, (uint16_t)(MODEL_COUNT_LINE | index));
        return slot == UINT32_MAX ? end : slot + 1u;
    }
    return end;
}

static uint32_t entry_position(const model *held, const money_ledger_entry_added *fixed) {
    uint32_t end = night_end(held, fixed->night);
    uint32_t first;
    if ((fixed->flags & MODEL_FROM_COUNT) != 0) return position_of_correction(held, fixed->entry, end);
    if ((fixed->flags & MODEL_BEFORE_COUNT) == 0) return end;
    first = first_count_slot_of_night(held, fixed->night, end);
    return first == UINT32_MAX ? end : first;
}

static void insert_line(model *held, uint32_t position, uint16_t line) {
    if (held->n_lines >= MODEL_LINES || position > held->n_lines) return;
    for (uint32_t slot = held->n_lines; slot > position; slot--) held->order[slot] = held->order[slot - 1u];
    held->order[position] = line;
    held->n_lines++;
}

static bool kind_shape_ok(const money_ledger_entry_added *fixed) {
    static const uint16_t categories[7] = {0, 1u << 1, 0x7Eu, 1u << 1, 0x1C0u << 1, 1u << 10, 1u << 1};
    static const uint8_t directions[7] = {0, 2, 4, 4, 6, 6, 2};
    if ((directions[fixed->kind] & (1u << fixed->direction)) == 0) return false;
    return (categories[fixed->kind] & (1u << fixed->category)) != 0;
}

static bool combination_ok(const money_ledger_entry_added *fixed) {
    if (fixed->kind < 1 || fixed->kind > 6 || fixed->direction < 1 || fixed->direction > 2) return false;
    if (fixed->category < 1 || fixed->category > 10 || fixed->till > 3) return false;
    if (!kind_shape_ok(fixed)) return false;
    return fixed->till == 0 || fixed->kind == 1;
}

static bool entry_fact_ok(const money_ledger_entry_added *fixed) {
    if (fixed->night < MODEL_NIGHT_FIRST || fixed->night > MODEL_NIGHT_LAST) return false;
    if (fixed->amount_cents < 0 || fixed->amount_cents > 2000000) return false;
    return combination_ok(fixed);
}

static void refuse_text(model *held, model_text *text) {
    memset(text, 0, sizeof *text);
    text->state = MODEL_TEXT_NOT_HELD;
    bump(&held->n_refused);
}

static void keep_text(model *held, model_text *text, const model_input *input, uint32_t first) {
    uint32_t used = held->pool_used < MODEL_POOL ? held->pool_used : MODEL_POOL;
    if (input->tail_length > MODEL_POOL - used) {
        refuse_text(held, text);
        return;
    }
    memset(text, 0, sizeof *text);
    if (input->tail_length > 0) memcpy(&held->pool[used], input->tail, input->tail_length);
    text->offset = used;
    text->counterparty_len = (uint8_t)first;
    text->note_len = (uint16_t)(input->tail_length - first);
    text->state = MODEL_TEXT_STORED;
    held->pool_used = used + input->tail_length;
}

static void mark_partial(model_text *text, uint8_t missing) {
    if (missing != 0 && text->state == MODEL_TEXT_STORED) text->state = MODEL_TEXT_PARTIAL;
}

static void link_replacement(model *held, uint32_t replaces, uint32_t entry) {
    for (uint32_t index = 0; index < held->n_voids && replaces != 0; index++) {
        if (held->voids[index].entry != replaces) continue;
        if (held->voids[index].replaced_by == 0) held->voids[index].replaced_by = entry;
        return;
    }
}

static model_entry entry_of(const money_ledger_entry_added *fixed, int64_t time_us) {
    model_entry entry = {.night = fixed->night, .amount_cents = fixed->amount_cents, .recorded_by = fixed->recorded_by,
                         .import_key = fixed->import_key, .recorded_utc = seconds_of(time_us), .direction = fixed->direction,
                         .kind = fixed->kind, .category = fixed->category, .till = fixed->till,
                         .flags = (uint8_t)(fixed->flags & ~MODEL_VOIDED)};
    return entry;
}

static bool entry_accepted(const model *held, const money_ledger_entry_added *fixed) {
    return fixed->entry == held->n_entries + 1u && held->n_entries < MODEL_ENTRIES && entry_fact_ok(fixed);
}

void model_entry_fact(model *held, const model_input *input, const money_ledger_entry_added *fixed) {
    model_entry *entry;
    bool text_fits = fixed->counterparty_bytes <= 32 && fixed->note_bytes <= 768 &&
                     input->tail_length == (uint32_t)fixed->counterparty_bytes + fixed->note_bytes;
    if (fixed->entry <= held->n_entries) return;
    if (!entry_accepted(held, fixed)) {
        bump(&held->n_rejected);
        return;
    }
    insert_line(held, entry_position(held, fixed), (uint16_t)held->n_entries);
    entry = &held->entries[held->n_entries++];
    *entry = entry_of(fixed, input->time_us);
    link_replacement(held, fixed->replaces, fixed->entry);
    if (!text_fits) {
        refuse_text(held, &entry->text);
        return;
    }
    keep_text(held, &entry->text, input, fixed->counterparty_bytes);
    mark_partial(&entry->text, fixed->text_missing);
}

static bool void_accepted(const model *held, const money_ledger_entry_voided *fixed) {
    if (fixed->entry == 0 || fixed->entry > held->n_entries || fixed->entry > MODEL_ENTRIES) return false;
    if ((held->entries[fixed->entry - 1u].flags & MODEL_VOIDED) != 0) return false;
    return fixed->number == held->n_voids + 1u && held->n_voids < MODEL_VOIDS;
}

void model_void_fact(model *held, const model_input *input, const money_ledger_entry_voided *fixed) {
    model_void *record;
    bool text_fits = fixed->reason_bytes >= 1 && fixed->reason_bytes <= 52 && input->tail_length == fixed->reason_bytes;
    if (fixed->number <= held->n_voids) return;
    if (!void_accepted(held, fixed)) {
        bump(&held->n_rejected);
        return;
    }
    record = &held->voids[held->n_voids++];
    *record = (model_void){.entry = fixed->entry, .voided_by = fixed->voided_by, .voided_utc = seconds_of(input->time_us),
                           .flags = fixed->flags};
    held->entries[fixed->entry - 1u].flags |= MODEL_VOIDED;
    if (text_fits) keep_text(held, &record->text, input, 0);
    else refuse_text(held, &record->text);
}

static bool count_accepted(const model *held, const money_ledger_count_recorded *fixed) {
    if (fixed->count != held->n_counts + 1u || held->n_counts >= MODEL_COUNTS) return false;
    if (fixed->night < MODEL_NIGHT_FIRST || fixed->night > MODEL_NIGHT_LAST) return false;
    return fixed->counted_cents >= 0 && fixed->counted_cents <= 10000000;
}

static model_count count_of(const money_ledger_count_recorded *fixed, int64_t time_us) {
    model_count count = {.night = fixed->night, .counted_cents = fixed->counted_cents, .recorded_by = fixed->recorded_by,
                         .import_key = fixed->import_key, .correction_entry = fixed->correction_entry,
                         .coins_cents = fixed->coins_cents, .counted_utc = seconds_of(time_us), .book_cents = fixed->book_cents,
                         .flags = fixed->flags, .text_missing = fixed->text_missing};
    memcpy(count.pieces, fixed->pieces, sizeof count.pieces);
    return count;
}

void model_count_fact(model *held, const model_input *input, const money_ledger_count_recorded *fixed) {
    model_count *count;
    if (fixed->count <= held->n_counts) return;
    if (!count_accepted(held, fixed)) {
        bump(&held->n_rejected);
        return;
    }
    insert_line(held, night_end(held, fixed->night), (uint16_t)(MODEL_COUNT_LINE | held->n_counts));
    count = &held->counts[held->n_counts++];
    *count = count_of(fixed, input->time_us);
    if (fixed->note_bytes > 768 || input->tail_length != fixed->note_bytes) {
        refuse_text(held, &count->text);
        return;
    }
    keep_text(held, &count->text, input, 0);
    mark_partial(&count->text, fixed->text_missing);
}

void model_rejected_fact(model *held) {
    bump(&held->n_rejected);
}

static model_input tail_of(const model_input *whole, uint32_t fixed_bytes) {
    model_input input = {.time_us = whole->time_us, .tail = whole->tail + fixed_bytes,
                         .tail_length = whole->tail_length - fixed_bytes};
    return input;
}

static void entry_from_bytes(model *held, const model_input *whole) {
    money_ledger_entry_added fixed;
    model_input input = tail_of(whole, sizeof fixed);
    memcpy(&fixed, whole->tail, sizeof fixed);
    model_entry_fact(held, &input, &fixed);
}

static void void_from_bytes(model *held, const model_input *whole) {
    money_ledger_entry_voided fixed;
    model_input input = tail_of(whole, sizeof fixed);
    memcpy(&fixed, whole->tail, sizeof fixed);
    model_void_fact(held, &input, &fixed);
}

static void count_from_bytes(model *held, const model_input *whole) {
    money_ledger_count_recorded fixed;
    model_input input = tail_of(whole, sizeof fixed);
    memcpy(&fixed, whole->tail, sizeof fixed);
    model_count_fact(held, &input, &fixed);
}

bool model_fact(model *held, uint16_t kind, const model_input *whole) {
    uint32_t least = 0;
    if (kind == MONEY_LEDGER_REJECTED) {
        model_rejected_fact(held);
        return true;
    }
    if (kind == MONEY_LEDGER_ENTRY_ADDED) least = sizeof(money_ledger_entry_added);
    if (kind == MONEY_LEDGER_ENTRY_VOIDED) least = sizeof(money_ledger_entry_voided);
    if (kind == MONEY_LEDGER_COUNT_RECORDED) least = sizeof(money_ledger_count_recorded);
    if (least == 0 || whole->tail_length < least) return false;
    if (kind == MONEY_LEDGER_ENTRY_ADDED) entry_from_bytes(held, whole);
    if (kind == MONEY_LEDGER_ENTRY_VOIDED) void_from_bytes(held, whole);
    if (kind == MONEY_LEDGER_COUNT_RECORDED) count_from_bytes(held, whole);
    return true;
}
