#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthchange/tests/monthchange_fuzz.h"

enum { MONTH_BYTES = 4, CLOSES_AT = 4, NO_SLOT = MONTHCHANGE_PENDING_CAP };

void change_model_reset(change_model *model) {
    memset(model, 0, sizeof *model);
}

bool change_subject_valid(const uint8_t subject[BOOKS_SUBJECT_BYTES], change_pair *pair) {
    int32_t day = 0;
    memcpy(&day, subject, MONTH_BYTES);
    memset(pair, 0, sizeof *pair);
    for (uint32_t index = CLOSES_AT + 1; index < BOOKS_SUBJECT_BYTES; index++) {
        if (subject[index] != 0u) return false;
    }
    if (day < MODEL_FIRST_DAY || day > MODEL_LAST_DAY || eutime_month_first(day) != day) return false;
    pair->month = day;
    pair->closes = subject[CLOSES_AT];
    return true;
}

static bool same(change_pair left, change_pair right) {
    return left.month == right.month && left.closes == right.closes;
}

static uint32_t slot_of(const change_model *model, change_pair pair) {
    for (uint32_t slot = 0; slot < MONTHCHANGE_PENDING_CAP; slot++) {
        if (model->slots[slot].used != 0u && same(model->slots[slot].pair, pair)) return slot;
    }
    return NO_SLOT;
}

static uint32_t free_of(const change_model *model) {
    for (uint32_t slot = 0; slot < MONTHCHANGE_PENDING_CAP; slot++) {
        if (model->slots[slot].used == 0u) return slot;
    }
    return NO_SLOT;
}

static bool counted(change_model *model, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES], change_pair *pair) {
    if (kind != BOOKS_NOTIFY_CLOSED_CHANGED) return false;
    if (change_subject_valid(subject, pair)) return true;
    if (model->ignored < UINT32_MAX) model->ignored++;
    return false;
}

void change_model_raise(change_model *model, uint64_t seq, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    change_pair pair;
    uint32_t slot;
    if (!counted(model, kind, subject, &pair)) return;
    slot = slot_of(model, pair);
    if (slot == NO_SLOT) slot = free_of(model);
    if (slot == NO_SLOT) {
        if (model->full < UINT32_MAX) model->full++;
        return;
    }
    memset(&model->slots[slot], 0, sizeof model->slots[slot]);
    model->slots[slot].seq = seq;
    model->slots[slot].pair = pair;
    model->slots[slot].used = 1;
}

static bool raised_has(const change_model *model, change_pair pair) {
    for (uint32_t index = 0; index < model->raised_count; index++) {
        if (same(model->raised[index], pair)) return true;
    }
    return false;
}

static void release(change_model *model, change_pair pair) {
    uint32_t slot = slot_of(model, pair);
    if (slot != NO_SLOT) memset(&model->slots[slot], 0, sizeof model->slots[slot]);
}

void change_model_opened(change_model *model, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    change_pair pair;
    if (!counted(model, kind, subject, &pair)) return;
    if (!raised_has(model, pair)) {
        monthcheck_fuzz_require(model->raised_count < CHANGE_RAISED_MAX);
        model->raised[model->raised_count] = pair;
        model->raised_count++;
    }
    release(model, pair);
}

void change_model_release(change_model *model, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    change_pair pair;
    if (counted(model, kind, subject, &pair)) release(model, pair);
}

const change_slot *change_model_by_seq(const change_model *model, uint64_t seq) {
    for (uint32_t slot = 0; slot < MONTHCHANGE_PENDING_CAP; slot++) {
        if (model->slots[slot].used != 0u && model->slots[slot].seq == seq) return &model->slots[slot];
    }
    return NULL;
}

bool change_model_free(const change_model *model, change_pair pair) {
    return !raised_has(model, pair) && slot_of(model, pair) == NO_SLOT;
}

bool change_model_room(const change_model *model) {
    return free_of(model) != NO_SLOT;
}

static uint32_t live_bits(const monthchange_raises *live) {
    uint32_t bits = 0;
    for (uint32_t word = 0; word < MONTHCHANGE_RAISED_WORDS; word++) {
        for (uint64_t value = live->raised[word]; value != 0u; value &= value - 1u) bits++;
    }
    return bits;
}

void change_model_compare(const change_model *model, const monthchange_raises *live) {
    monthcheck_fuzz_require(live != NULL);
    monthcheck_fuzz_require(live->n_ignored == model->ignored && live->n_pending_full == model->full);
    for (uint32_t slot = 0; slot < MONTHCHANGE_PENDING_CAP; slot++) {
        const change_slot *expected = &model->slots[slot];
        const monthchange_pending *held = &live->pending[slot];
        monthcheck_fuzz_require(held->used == expected->used && held->seq == expected->seq);
        monthcheck_fuzz_require(held->month == expected->pair.month && held->closes == expected->pair.closes);
    }
    monthcheck_fuzz_require(live_bits(live) == model->raised_count);
    for (uint32_t index = 0; index < model->raised_count; index++) {
        monthcheck_fuzz_require(monthchange_raised(live, model->raised[index].month, model->raised[index].closes));
    }
}
