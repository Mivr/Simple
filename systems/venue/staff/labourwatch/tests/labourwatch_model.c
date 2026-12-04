#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/labourwatch/tests/labourwatch_model.h"

enum { PENDING = 32, RAISED = 2048, FINDING_TAIL = 9, DAY_TAIL = 4, NO_SLOT = 0x7FFFFFFF };

static bool labour(uint16_t kind) {
    return kind == 0x0601 || kind == 0x0602 || kind == 0x0603;
}

static bool canonical(uint16_t kind, const uint8_t *subject) {
    uint32_t from = kind == 0x0601 ? FINDING_TAIL : DAY_TAIL;
    if (!labour(kind)) return false;
    for (uint32_t index = from; index < NOTIFY_SUBJECT_BYTES; index++) {
        if (subject[index] != 0) return false;
    }
    return true;
}

static void saturating_add(uint32_t *count) {
    if (*count != UINT32_MAX) *count += 1u;
}

static bool pair_is(const labourwatch_pair *pair, uint16_t kind, const uint8_t *subject) {
    return pair->kind == kind && memcmp(pair->subject, subject, NOTIFY_SUBJECT_BYTES) == 0;
}

static uint32_t pending_slot(const labourwatch_raises *raises, uint16_t kind, const uint8_t *subject) {
    for (uint32_t slot = 0; slot < PENDING; slot++) {
        if (raises->pending[slot].used != 0 && pair_is(&raises->pending[slot].pair, kind, subject)) return slot;
    }
    return NO_SLOT;
}

static uint32_t empty_slot(const labourwatch_raises *raises) {
    for (uint32_t slot = 0; slot < PENDING; slot++) {
        if (raises->pending[slot].used == 0) return slot;
    }
    return NO_SLOT;
}

static bool in_raised(const labourwatch_raises *raises, uint16_t kind, const uint8_t *subject) {
    uint32_t count = raises->n_raised > RAISED ? RAISED : raises->n_raised;
    for (uint32_t index = 0; index < count; index++) {
        if (pair_is(&raises->raised[index], kind, subject)) return true;
    }
    return false;
}

static void free_pending(labourwatch_raises *raises, uint16_t kind, const uint8_t *subject) {
    uint32_t slot = pending_slot(raises, kind, subject);
    if (slot != NO_SLOT) memset(&raises->pending[slot], 0, sizeof raises->pending[slot]);
}

static void fold_raise(labourwatch_raises *raises, const model_fold_input *input) {
    uint32_t slot = pending_slot(raises, input->kind, input->subject);
    if (slot == NO_SLOT) slot = empty_slot(raises);
    if (slot == NO_SLOT) {
        saturating_add(&raises->n_pending_full);
        return;
    }
    memset(&raises->pending[slot], 0, sizeof raises->pending[slot]);
    raises->pending[slot].seq = input->seq;
    raises->pending[slot].used = 1;
    raises->pending[slot].pair.kind = input->kind;
    memcpy(raises->pending[slot].pair.subject, input->subject, NOTIFY_SUBJECT_BYTES);
}

static void fold_opened(labourwatch_raises *raises, const model_fold_input *input) {
    uint32_t count = raises->n_raised > RAISED ? RAISED : raises->n_raised;
    if (!in_raised(raises, input->kind, input->subject) && count == RAISED) saturating_add(&raises->n_raised_full);
    if (!in_raised(raises, input->kind, input->subject) && count < RAISED) {
        memset(&raises->raised[count], 0, sizeof raises->raised[count]);
        raises->raised[count].kind = input->kind;
        memcpy(raises->raised[count].subject, input->subject, NOTIFY_SUBJECT_BYTES);
        raises->n_raised = count + 1u;
    }
    free_pending(raises, input->kind, input->subject);
}

void model_fold(labourwatch_raises *raises, const model_fold_input *input) {
    if (!labour(input->kind)) return;
    if (!canonical(input->kind, input->subject)) {
        saturating_add(&raises->n_ignored);
        return;
    }
    if (input->record == MODEL_RAISE) fold_raise(raises, input);
    if (input->record == MODEL_OPENED) fold_opened(raises, input);
    if (input->record == MODEL_REJECTED || input->record == MODEL_REFUSED) {
        free_pending(raises, input->kind, input->subject);
    }
}

model_raise model_refusal(const model_world *world, const ev_step_refused *refusal) {
    model_raise answer;
    memset(&answer, 0, sizeof answer);
    if (refusal->origin_seq == 0 || refusal->origin_system != world->system) return answer;
    for (uint32_t slot = 0; slot < PENDING; slot++) {
        const labourwatch_pending *pending = &world->raises->pending[slot];
        if (pending->used == 0 || pending->seq != refusal->origin_seq) continue;
        if (!canonical(pending->pair.kind, pending->pair.subject)) continue;
        answer.raised = true;
        answer.kind = pending->pair.kind;
        memcpy(answer.subject, pending->pair.subject, NOTIFY_SUBJECT_BYTES);
        return answer;
    }
    return answer;
}
