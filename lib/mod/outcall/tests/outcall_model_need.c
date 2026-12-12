#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/outcall/tests/outcall_bench.h"
#include "lib/mod/outcall/tests/outcall_model.h"

enum { MODEL_UNKNOWN_S = 60 };

typedef struct model_need {
    uint32_t seconds;
    bool data;
} model_need;

static uint32_t smaller(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

static uint32_t wait_of(uint32_t left, uint8_t fresh) {
    if (left == 0u) return 0u;
    return fresh != 0u ? 1u : left;
}

static bool in_air(const outcall_slot *slot) {
    return slot->phase == OUTCALL_PHASE_FLYING && slot->repeat == 0u;
}

static bool may_leave(const outcall_slot *slot) {
    return slot->phase == OUTCALL_PHASE_QUEUED || (slot->phase == OUTCALL_PHASE_FLYING && slot->repeat != 0u);
}

static uint32_t air_wait(const outcall_calls *calls) {
    uint32_t best = UINT32_MAX;
    for (uint32_t place = 0; place < calls->count && place < OUTCALL_QUEUE_SLOTS; place++) {
        const outcall_slot *slot = &calls->slots[place];
        if (in_air(slot)) best = smaller(best, slot->fresh != 0u || slot->lost_left_s == 0u ? 1u : slot->lost_left_s);
    }
    return best;
}

static const outcall_slot *first_to_leave(const outcall_calls *calls, uint16_t service) {
    const outcall_slot *found = NULL;
    for (uint32_t place = 0; place < calls->count && place < OUTCALL_QUEUE_SLOTS; place++) {
        const outcall_slot *slot = &calls->slots[place];
        if (slot->want.service != service) continue;
        if (in_air(slot)) return NULL;
        if (found == NULL && may_leave(slot)) found = slot;
    }
    return found;
}

static uint32_t service_wait(const outcall_calls *calls, uint16_t service) {
    const outcall_slot *slot = first_to_leave(calls, service);
    const outcall_service *hold = &calls->services[service - 1u];
    uint32_t own;
    uint32_t shared;
    if (slot == NULL) return UINT32_MAX;
    shared = wait_of(hold->hold_left_s, hold->fresh);
    own = slot->repeat != 0u ? wait_of(slot->hold_s, slot->fresh) : 0u;
    return shared > own ? shared : own;
}

static model_need need_of(const outcall_calls *calls, bool time_known) {
    model_need need = {.seconds = 0, .data = false};
    uint32_t best = air_wait(calls);
    bool ready = false;
    for (uint16_t service = 1; service <= OUTCALL_QUEUE_SERVICES; service++) {
        uint32_t wait = service_wait(calls, service);
        if (wait == 0u) ready = true;
        else best = smaller(best, wait);
    }
    if (ready && time_known) best = 1u;
    if (best != UINT32_MAX) need.seconds = best;
    if (ready && !time_known && (need.seconds == 0u || need.seconds > MODEL_UNKNOWN_S)) need = (model_need){MODEL_UNKNOWN_S, true};
    return need;
}

typedef struct model_input {
    const ev_head *head;
    const unsigned char *payload;
} model_input;

static bool wake_after(const outcall_calls *after, model_input step, uint32_t before, clock_wake *wake) {
    const ev_head *input = step.head;
    const unsigned char *payload = step.payload;
    model_need need = need_of(after, input->time_us != INT64_MIN);
    clock_tick tick;
    memset(wake, 0, sizeof *wake);
    if (need.seconds == 0u) return false;
    wake->after_s = need.seconds;
    if (input->kind == OUTCALL_BENCH_TICK) {
        memcpy(&tick, payload, sizeof tick);
        wake->from_s = tick.at_s;
        return true;
    }
    if (input->kind == EV_KIND_STARTED) return true;
    if (before != 0u && need.seconds >= before) return false;
    wake->after_s = need.data ? need.seconds : 1u;
    return true;
}

uint32_t outcall_model_folded(uint32_t wake_s, const unsigned char *payload) {
    clock_wake wake;
    uint32_t asked;
    memcpy(&wake, payload, sizeof wake);
    asked = wake.after_s > 1u ? wake.after_s : 1u;
    return wake_s == 0u || asked < wake_s ? asked : wake_s;
}

static bool wake_of(const outcall_model *model, model_input step, uint32_t first, clock_wake *wake) {
    static outcall_model room;
    room.book = model->book;
    outcall_model_fold(&room, step.head, step.payload);
    for (uint32_t index = first; index < model->record_count; index++) {
        outcall_model_fold(&room, &model->records[index].head, model->records[index].payload);
    }
    return wake_after(&room.book.calls, step, model->book.calls.wake_s, wake);
}

void outcall_model_post_wake(outcall_model *model, const ev_head *input, const unsigned char *payload, uint32_t first) {
    outcall_model_record *record;
    clock_wake wake;
    model_input step = {.head = input, .payload = payload};
    if (!wake_of(model, step, first, &wake)) return;
    if (model->record_count >= OUTCALL_MODEL_RECORDS) {
        model->book.broken++;
        return;
    }
    record = &model->records[model->record_count];
    memset(record, 0, sizeof *record);
    record->head.len = sizeof wake;
    record->head.kind = OUTCALL_BENCH_WAKE;
    record->head.seq = model->records[0].head.seq + model->record_count;
    record->head.cause = input->seq;
    record->head.time_us = model->records[0].head.time_us;
    memcpy(record->payload, &wake, sizeof wake);
    model->record_count++;
}
