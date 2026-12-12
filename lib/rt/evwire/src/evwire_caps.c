#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

typedef struct cap_pair {
    uint64_t count;
    uint64_t cap;
} cap_pair;

static evwire_finding first_over(evwire_walk *walk, const cap_pair *pairs, size_t pair_count, uint16_t other) {
    for (size_t index = 0; index < pair_count; index++) {
        if (pairs[index].count > pairs[index].cap) {
            evwire_detail detail = {.kind = EVWIRE_NONE, .other = other, .bytes = pairs[index].count,
                                    .limit = pairs[index].cap};
            return evwire_fail_detail(walk, EVWIRE_TOO_MANY, &detail);
        }
    }
    return EVWIRE_OK;
}

static evwire_finding application_caps(evwire_walk *walk) {
    const cap_pair pairs[] = {
        {walk->application->system_count, EV_MAX_SYSTEMS},
        {walk->application->route_count, EV_MAX_ROUTES},
    };
    return first_over(walk, pairs, sizeof pairs / sizeof pairs[0], EVWIRE_NONE);
}

static evwire_finding system_caps(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_system *system = walk->system_decl;
    const cap_pair pairs[] = {
        {system->subsystem_count, EV_MAX_SUBSYSTEMS},
        {system->shared_count, EV_MAX_SHARED},
        {system->input_count, EV_MAX_INPUTS},
        {system->outlet_count, EV_MAX_OUTLETS},
    };
    return first_over(walk, pairs, sizeof pairs / sizeof pairs[0], EVWIRE_NONE);
}

static evwire_finding subsystem_caps(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const cap_pair pairs[] = {{walk->subsystem_decl->instance_count, EV_MAX_INSTANCES}};
    return first_over(walk, pairs, sizeof pairs / sizeof pairs[0], EVWIRE_NONE);
}

static evwire_finding selector_caps(evwire_walk *walk) {
    const ev_module *module = walk->module;
    for (uint16_t selector = 0; selector < module->selector_count; selector++) {
        const cap_pair pairs[] = {{module->selectors[selector].fold_count, EV_MAX_FOLDS}};
        evwire_finding finding = first_over(walk, pairs, sizeof pairs / sizeof pairs[0], selector);
        if (finding != EVWIRE_OK) return finding;
    }
    return EVWIRE_OK;
}

static evwire_finding instance_caps(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_module *module = walk->module;
    const cap_pair pairs[] = {
        {walk->instance_decl->bind_count, EV_MAX_BINDS},
        {walk->instance_decl->state_bytes, EV_MAX_STATE_BYTES},
        {module->handler_count, EV_MAX_HANDLERS},
        {module->read_count, EV_MAX_READS},
        {module->selector_count, EV_MAX_SELECTORS},
        {module->slot_count, EV_MAX_SLOTS},
        {module->state_bytes, EV_MAX_STATE_BYTES},
        {module->scratch_bytes, EV_MAX_SCRATCH_BYTES},
    };
    evwire_finding finding = first_over(walk, pairs, sizeof pairs / sizeof pairs[0], EVWIRE_NONE);
    if (finding != EVWIRE_OK) return finding;
    return selector_caps(walk);
}

static evwire_finding row_caps(evwire_walk *walk, const evwire_row *row) {
    evwire_detail detail = {.kind = row->kind, .other = row->number, .bytes = 0, .limit = EV_MAX_MOST};
    if (row->form == EVWIRE_ROW_HANDLER) {
        const cap_pair pairs[] = {{row->handler_row->emit_count, EV_MAX_EMITS}};
        return first_over(walk, pairs, sizeof pairs / sizeof pairs[0], row->number);
    }
    if (row->form == EVWIRE_ROW_FOLD) return EVWIRE_OK;
    detail.bytes = row->emit_row->most;
    if (detail.bytes >= 1 && detail.bytes <= EV_MAX_MOST && row->emit_row->group != 0) {
        detail.bytes = row->emit_row->group_most;
    }
    if (detail.bytes >= 1 && detail.bytes <= EV_MAX_MOST) return EVWIRE_OK;
    return evwire_fail_detail(walk, EVWIRE_TOO_MANY, &detail);
}

evwire_finding evwire_find_too_many(evwire_walk *walk) {
    evwire_finding finding = application_caps(walk);
    if (finding == EVWIRE_OK) finding = evwire_each_system(walk, system_caps);
    if (finding == EVWIRE_OK) finding = evwire_each_subsystem(walk, subsystem_caps);
    if (finding == EVWIRE_OK) finding = evwire_each_instance(walk, instance_caps);
    if (finding == EVWIRE_OK) finding = evwire_each_row(walk, row_caps);
    return finding;
}
