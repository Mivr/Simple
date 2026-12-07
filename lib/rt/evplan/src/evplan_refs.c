#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/src/evplan_internal.h"

typedef struct evplan_use {
    const evplan_instance *instance;
    const ev_instance *decl;
    uint16_t kind;
    evplan_ref_form form;
    evplan_ref ref;
} evplan_use;

static uint16_t *count_of(evplan_kind *row, evplan_ref_form form) {
    if (form == EVPLAN_REF_HANDLER) return &row->handler_count;
    if (form == EVPLAN_REF_FOLD) return &row->fold_count;
    return &row->target_count;
}

static uint32_t first_of(const evplan_kind *row, evplan_ref_form form) {
    if (form == EVPLAN_REF_HANDLER) return row->handlers;
    if (form == EVPLAN_REF_FOLD) return row->folds;
    return row->targets;
}

static void add_ref(evplan_work *work, evplan_kind *row, evplan_ref_form form, const evplan_ref *ref) {
    uint16_t *count;
    uint64_t index;
    if (row == NULL || *count_of(row, form) == UINT16_MAX) {
        work->broken = true;
        return;
    }
    count = count_of(row, form);
    index = (uint64_t)first_of(row, form) + *count;
    if (work->placing && index >= work->plan->tables.ref_cap) {
        work->broken = true;
        return;
    }
    if (work->placing) work->plan->tables.refs[index] = *ref;
    *count = (uint16_t)(*count + 1u);
}

static void use_refs(evplan_work *work, const evplan_use *use) {
    for (uint16_t nth = 0; nth <= EV_MAX_BINDS; nth++) {
        uint16_t kind = evplan_row_kind(use->decl, use->instance->slots, use->kind, nth);
        if (kind == EV_NO_KIND) return;
        add_ref(work, evplan_kind_row(work->plan, use->instance->system, kind), use->form, &use->ref);
    }
}

static void selector_refs(evplan_work *work, evplan_use *use, uint16_t selector) {
    const ev_selector *declared = &use->instance->module->selectors[selector];
    uint16_t folds = evplan_listed(declared->folds, declared->fold_count, EV_MAX_FOLDS);
    for (uint16_t fold = 0; fold < folds; fold++) {
        use->kind = declared->folds[fold].kind;
        use->ref = (evplan_ref){use->instance->number, fold, (uint16_t)(use->instance->first_selector + selector),
                                EVPLAN_NONE};
        use_refs(work, use);
    }
}

static void instance_refs(evplan_work *work, uint16_t system, uint16_t number) {
    evplan_seat seat;
    evplan_use use = {.instance = evplan_instance_row(work->plan, system, number), .form = EVPLAN_REF_HANDLER};
    const ev_module *module = use.instance == NULL ? NULL : use.instance->module;
    if (module == NULL || !evplan_seat_at(work->plan->application, system, number, &seat)) {
        work->broken = true;
        return;
    }
    use.decl = seat.instance;
    for (uint16_t row = 0; row < evplan_listed(module->handlers, module->handler_count, EV_MAX_HANDLERS); row++) {
        use.kind = module->handlers[row].kind;
        use.ref = (evplan_ref){number, row, EVPLAN_NONE, EVPLAN_NONE};
        use_refs(work, &use);
    }
    use.form = EVPLAN_REF_FOLD;
    for (uint16_t selector = 0; selector < evplan_listed(module->selectors, module->selector_count, EV_MAX_SELECTORS);
         selector++) {
        selector_refs(work, &use, selector);
    }
}

static void walk_refs(evplan_work *work) {
    const ev_application *application = work->plan->application;
    uint16_t routes = evplan_listed(application->routes, application->route_count, EV_MAX_ROUTES);
    for (uint16_t system = 0; system < work->plan->system_count; system++) {
        for (uint16_t number = 0; number < work->plan->systems[system].instance_count; number++) {
            instance_refs(work, system, number);
        }
    }
    for (uint16_t route = 0; route < routes; route++) {
        const ev_route *declared = &application->routes[route];
        evplan_ref ref = {EVPLAN_NONE, EVPLAN_NONE, EVPLAN_NONE, route};
        add_ref(work, evplan_kind_row(work->plan, declared->from, declared->from_kind), EVPLAN_REF_TARGET, &ref);
    }
}

static uint32_t rows_used(const evplan *plan) {
    uint64_t rows = 0;
    for (uint16_t system = 0; system < plan->system_count; system++) rows += evplan_system_rows(&plan->systems[system]);
    return rows > plan->tables.kind_cap ? plan->tables.kind_cap : (uint32_t)rows;
}

static bool assign_offsets(evplan *plan) {
    uint32_t rows = rows_used(plan);
    uint64_t next = 0;
    for (uint32_t index = 0; index < rows; index++) {
        evplan_kind *row = &plan->tables.kinds[index];
        row->handlers = (uint32_t)(next > UINT32_MAX ? UINT32_MAX : next);
        next += row->handler_count;
        row->folds = (uint32_t)(next > UINT32_MAX ? UINT32_MAX : next);
        next += row->fold_count;
        row->targets = (uint32_t)(next > UINT32_MAX ? UINT32_MAX : next);
        next += row->target_count;
        row->handler_count = 0;
        row->fold_count = 0;
        row->target_count = 0;
    }
    return next <= plan->tables.ref_cap;
}

void evplan_fill_refs(evplan_work *work) {
    work->placing = false;
    walk_refs(work);
    if (work->broken) return;
    if (!assign_offsets(work->plan)) {
        work->broken = true;
        return;
    }
    work->placing = true;
    walk_refs(work);
}
