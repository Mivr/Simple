#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

typedef struct fold_call {
    const evplan *plan;
    uint16_t system;
    const ev_head *head;
    const unsigned char *payload;
} fold_call;

typedef struct fold_target {
    const ev_fold *fold;
    unsigned char *state;
    uint32_t offset;
    uint32_t bytes;
} fold_target;

static const ev_selector *selector_of(const evplan_instance *instance, uint16_t selector) {
    const ev_module *module = instance == NULL ? NULL : instance->module;
    uint16_t local;
    if (module == NULL || module->selectors == NULL || module->selector_count > EV_MAX_SELECTORS) return NULL;
    if (selector < instance->first_selector) return NULL;
    local = (uint16_t)(selector - instance->first_selector);
    return local < module->selector_count ? &module->selectors[local] : NULL;
}

static const ev_fold *fold_of(const ev_selector *selector, uint16_t row) {
    if (selector == NULL || selector->folds == NULL || selector->fold_count > EV_MAX_FOLDS) return NULL;
    return row < selector->fold_count ? &selector->folds[row] : NULL;
}

static bool target_of(const fold_call *call, const evplan_ref *ref, fold_target *target) {
    const evplan_instance *instance = evplan_instance_at(call->plan, call->system, ref->instance);
    const ev_selector *selector = selector_of(instance, ref->selector);
    const ev_fold *fold = fold_of(selector, ref->row);
    if (fold == NULL || fold->fold == NULL || call->head->len < fold->least || instance->state == NULL) return false;
    if ((uint64_t)selector->offset + selector->bytes > instance->module->state_bytes) return false;
    *target = (fold_target){.fold = fold, .state = (unsigned char *)instance->state + selector->offset,
                            .offset = selector->offset, .bytes = selector->bytes};
    return true;
}

static void apply(const fold_call *call, const fold_target *target) {
    ev_head copy;
    memcpy(&copy, call->head, sizeof copy);
    target->fold->fold(target->state, &copy, call->payload);
}

void evstep_fold(const evplan *plan, uint16_t system, const ev_head *head, const unsigned char *payload) {
    fold_call call = {.plan = plan, .system = system, .head = head, .payload = payload};
    const evplan_kind *row;
    if (head == NULL || head->len > EV_MAX_PAYLOAD_BYTES || (payload == NULL && head->len > 0)) return;
    row = evplan_kind_of(plan, system, head->kind);
    if (row == NULL) return;
    for (uint16_t index = 0; index < row->fold_count; index++) {
        const evplan_ref *ref = evstep_ref_at(plan, row->folds, index);
        fold_target target;
        if (ref != NULL && target_of(&call, ref, &target)) apply(&call, &target);
    }
}

static evstep_target watched_of(const fold_target *target, uint16_t instance) {
    return (evstep_target){
        .state = target->state, .offset = target->offset, .bytes = target->bytes, .number = instance};
}

static void checked_fold(evstep_work *work, const fold_call *call, const evplan_ref *ref, const fold_target *target) {
    ev_refusal reason;
    uint16_t instance = ref->instance;
    evstep_target watched = watched_of(target, instance);
    evstep_guard_fold_watched(work, &watched);
    apply(call, target);
    reason = evstep_guard_fold_after(work);
    if (reason != EV_REFUSED_NONE && work->guard.unnamed) evstep_refuse_unnamed(work, reason);
    if (reason != EV_REFUSED_NONE) evstep_refuse_named(work, reason, instance, call->head);
}

static void watch_targets(evstep_work *work, const fold_call *call, uint32_t first, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        const evplan_ref *ref = evstep_ref_at(work->plan, first, index);
        fold_target target;
        if (ref != NULL && target_of(call, ref, &target)) {
            evstep_target watched = watched_of(&target, ref->instance);
            evstep_watch_target(work, &watched);
        }
    }
}

void evstep_fold_step(evstep_work *work, const ev_head *head, const unsigned char *payload) {
    fold_call call = {.plan = work->plan, .system = work->system, .head = head, .payload = payload};
    const evplan_kind *row = evplan_kind_of(work->plan, work->system, head->kind);
    uint16_t count = row == NULL ? 0 : row->fold_count;
    uint32_t first = row == NULL ? 0 : row->folds;
    if (!work->engine->check_states) {
        evstep_fold(work->plan, work->system, head, payload);
        return;
    }
    if (work->guard.watching != NULL) watch_targets(work, &call, first, count);
    for (uint16_t index = 0; index < count && work->fault.reason == EV_REFUSED_NONE; index++) {
        const evplan_ref *ref = evstep_ref_at(work->plan, first, index);
        fold_target target;
        if (ref != NULL && target_of(&call, ref, &target)) checked_fold(work, &call, ref, &target);
    }
}
