#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/src/evstep_internal.h"

_Static_assert(sizeof(evplan_instance) % sizeof(uint64_t) == 0, "an instance row is whole words");
_Static_assert(offsetof(evplan_instance, view) % sizeof(uint64_t) == 0, "a view starts on a word");
_Static_assert(sizeof(ev_view) % sizeof(uint64_t) == 0, "a view is whole words");

enum { INSTANCE_WORDS = sizeof(evplan_instance) / sizeof(uint64_t), VIEW_WORD = offsetof(evplan_instance, view) / sizeof(uint64_t) };

static uint64_t larger(uint64_t left, uint64_t right) {
    return left > right ? left : right;
}

static uint32_t capped(uint64_t used, uint32_t cap, const void *table) {
    if (table == NULL) return 0;
    return used < cap ? (uint32_t)used : cap;
}

static uint64_t system_kinds(const evplan_system *layout) {
    uint64_t used = 0;
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        if (layout->scope_entries[scope] > 0) {
            used = larger(used, (uint64_t)layout->first_kind[scope] + layout->scope_entries[scope]);
        }
    }
    return used;
}

static uint64_t row_refs(const evplan_kind *row) {
    uint64_t most = larger((uint64_t)row->handlers + row->handler_count, (uint64_t)row->folds + row->fold_count);
    return larger(most, (uint64_t)row->targets + row->target_count);
}

void evstep_plan_used(const evplan *plan, evplan_counts *counts) {
    uint16_t systems = plan->system_count < EV_MAX_SYSTEMS ? plan->system_count : EV_MAX_SYSTEMS;
    uint64_t kinds = 0;
    uint64_t instances = 0;
    uint64_t refs = 0;
    for (uint16_t system = 0; system < systems; system++) {
        const evplan_system *layout = &plan->systems[system];
        kinds = larger(kinds, system_kinds(layout));
        instances = larger(instances, (uint64_t)layout->first_instance + layout->instance_count);
    }
    counts->kinds = capped(kinds, plan->tables.kind_cap, plan->tables.kinds);
    counts->instances = capped(instances, plan->tables.instance_cap, plan->tables.instances);
    for (uint32_t row = 0; row < counts->kinds; row++) refs = larger(refs, row_refs(&plan->tables.kinds[row]));
    counts->refs = capped(refs, plan->tables.ref_cap, plan->tables.refs);
}

static uint64_t table_digest(uint64_t digest, const void *table, uint64_t bytes) {
    const unsigned char *first = table;
    uint64_t done = 0;
    uint64_t chained = digest;
    if (bytes == 0) return evstep_word_chain(digest, 0);
    while (done < bytes) {
        uint32_t part = bytes - done > EVSTEP_TABLE_PART ? EVSTEP_TABLE_PART : (uint32_t)(bytes - done);
        chained = evstep_word_chain(chained, evstep_word_digest(first + done, part));
        done += part;
    }
    return chained;
}

static uint64_t instance_bytes(const evstep_work *work) {
    return (uint64_t)work->guard.used.instances * sizeof *work->plan->tables.instances;
}

static uint64_t instance_sum(const evplan *plan, uint32_t rows) {
    uint64_t sum = 0;
    for (uint32_t row = 0; row < rows; row++) {
        const void *instance = &plan->tables.instances[row];
        sum += evstep_word_sum(instance, sizeof(evplan_instance), (uint64_t)row * INSTANCE_WORDS);
    }
    return sum;
}

static uint64_t plan_close(const evstep_work *work) {
    return evstep_word_chain(work->guard.plan_head, evstep_word_close(work->guard.instance_sum, instance_bytes(work)));
}

uint64_t evstep_plan_digest(evstep_work *work) {
    const evplan *plan = work->plan;
    const evplan_counts *used = &work->guard.used;
    uint64_t bytes = instance_bytes(work);
    uint64_t digest = table_digest(0, plan, sizeof *plan);
    digest = table_digest(digest, plan->tables.kinds, (uint64_t)used->kinds * sizeof *plan->tables.kinds);
    digest = table_digest(digest, plan->tables.refs, (uint64_t)used->refs * sizeof *plan->tables.refs);
    work->guard.plan_sums = bytes > 0 && bytes <= EVSTEP_TABLE_PART;
    if (!work->guard.plan_sums) return table_digest(digest, plan->tables.instances, bytes);
    work->guard.plan_head = digest;
    work->guard.instance_sum = instance_sum(plan, used->instances);
    return plan_close(work);
}

uint64_t evstep_plan_now(evstep_work *work) {
    return work->guard.plan_sums ? plan_close(work) : evstep_plan_digest(work);
}

uint64_t evstep_view_terms(const evstep_work *work) {
    uint64_t row = (uint64_t)work->plan->systems[work->system].first_instance + work->turn.number;
    const void *instance = &work->turn.instance->view;
    return evstep_word_sum(instance, sizeof(ev_view), row * INSTANCE_WORDS + VIEW_WORD);
}

void evstep_view_moved(evstep_work *work, uint64_t before) {
    work->guard.instance_sum += evstep_view_terms(work) - before;
}
