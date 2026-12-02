#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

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

typedef struct {
    const evplan *plan;
    uint16_t system;
    const ev_head *head;
    const unsigned char *payload;
} fold_call;

static void fold_ref(const fold_call *call, const evplan_ref *ref) {
    const evplan_instance *instance = evplan_instance_at(call->plan, call->system, ref->instance);
    const ev_selector *selector = selector_of(instance, ref->selector);
    const ev_fold *fold = fold_of(selector, ref->row);
    ev_head copy;
    if (fold == NULL || fold->fold == NULL || call->head->len < fold->least || instance->state == NULL) return;
    if ((uint64_t)selector->offset + selector->bytes > instance->module->state_bytes) return;
    memcpy(&copy, call->head, sizeof copy);
    fold->fold((unsigned char *)instance->state + selector->offset, &copy, call->payload);
}

void evstep_fold(const evplan *plan, uint16_t system, const ev_head *head, const unsigned char *payload) {
    fold_call call = {.plan = plan, .system = system, .head = head, .payload = payload};
    const evplan_kind *row;
    if (head == NULL || head->len > EV_MAX_PAYLOAD_BYTES || (payload == NULL && head->len > 0)) return;
    row = evplan_kind_of(plan, system, head->kind);
    if (row == NULL) return;
    for (uint16_t index = 0; index < row->fold_count; index++) {
        const evplan_ref *ref = evstep_ref_at(plan, row->folds, index);
        if (ref != NULL) fold_ref(&call, ref);
    }
}
