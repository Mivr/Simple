#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/tests/fuzz_model.h"
#include "lib/rt/evstep/evstep.h"

enum { MODEL_FLUSH_GROUPS = 64 };

static model_seen run_seen;
static model_seen close_seen;

static bool stepped(const kit_record *record) {
    return record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
}

static void links_add(fuzz_model *model, const kit_record *record) {
    const ev_application *application = model->config.application;
    for (uint16_t index = 0; index < application->route_count; index++) {
        const ev_route *route = &application->routes[index];
        model_links *links = &model->links[route->into];
        if (route->from != record->system || route->from_kind != record->kind || route->into >= MODEL_SYSTEMS) continue;
        model_require(links->count < KIT_RECORDS);
        links->items[links->count++] = (model_link){.kind = route->into_kind,
                                                    .origin_system = (uint16_t)(record->system + 1u),
                                                    .origin_seq = record->seq};
    }
}

static void link_received(fuzz_model *model, const kit_record *record) {
    model_links *links = &model->links[record->system];
    const model_link *link = &links->items[links->first];
    model_require(links->first < links->count && record->kind == link->kind);
    model_require(record->origin.system == link->origin_system && record->origin.seq == link->origin_seq);
    links->first++;
}

static void links_from(fuzz_model *model, uint32_t from, uint32_t upto, bool received) {
    for (uint32_t index = from; index < upto; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type == RAWFILE_EVENT && record->system < MODEL_SYSTEMS) links_add(model, record);
        if (received && record->type == RAWFILE_RECEIVED && record->system < MODEL_SYSTEMS) link_received(model, record);
    }
}

void model_rebuild_links(fuzz_model *model, uint32_t count) {
    memset(model->links, 0, sizeof model->links);
    links_from(model, 0, count, true);
}

static void step_open(model_group *group, const kit_record *record) {
    model_step *step;
    model_require(group->count < MODEL_STEPS);
    step = &group->steps[group->count++];
    *step = (model_step){.system = record->system, .kind = record->kind, .routed = record->type == RAWFILE_RECEIVED,
                         .size = record->size, .value = record->value, .origin = record->origin};
}

static void step_record(model_group *group, const kit_record *record) {
    model_step *step;
    model_require(stepped(record) && (record->cause == 0 || group->count > 0));
    if (record->cause == 0) step_open(group, record);
    step = &group->steps[group->count - 1u];
    model_require(step->system == record->system);
    step->bytes += record->size;
    step->refused = step->refused || record->kind == EV_KIND_STEP_REFUSED;
}

static void group_records(model_seen *seen, uint32_t from, uint32_t upto) {
    uint64_t number = 0;
    for (uint32_t index = from; index < upto; index++) {
        const kit_record *record = &kit_records[index];
        if (seen->count == 0 || record->group != number) {
            model_require(seen->count < MODEL_GROUPS);
            memset(&seen->groups[seen->count++], 0, sizeof seen->groups[0]);
            seen->groups[seen->count - 1u].first_record = index;
            number = record->group;
        }
        step_record(&seen->groups[seen->count - 1u], record);
        seen->groups[seen->count - 1u].end_record = index + 1u;
    }
}

void model_observe(fuzz_model *model, model_seen *seen) {
    uint32_t count = kit_walk();
    seen->count = 0;
    seen->walked = count != UINT32_MAX && count >= model->records;
    if (seen->walked) group_records(seen, model->records, count);
}

static bool links_ready(const fuzz_model *model, uint16_t system) {
    return model->links[system].first < model->links[system].count;
}

static bool queue_ready(const model_fill *fill, uint16_t system) {
    const model_queue *queue = &fill->model->queues[system];
    if (queue->count > 0) return true;
    return queue->held && (fill->late || fill->flushing || queue->due);
}

static bool queue_first(const model_queue *queue, bool linked) {
    if (queue->held) return !linked || queue->inbox_next;
    return queue->count > 0 && (!linked || queue->inbox_next);
}

static const model_input *queue_front(const model_queue *queue) {
    return queue->held ? &queue->slot : &queue->inbox[0];
}

static void take_input(model_fill *fill, uint16_t system, const model_step *step) {
    const model_input *expected = queue_front(&fill->model->queues[system]);
    model_require(!step->routed && step->kind == expected->kind && step->value == expected->value);
    model_require(step->size == rawfile_event_bytes(RAWFILE_EVENT, expected->len));
    model_take_input(fill->model, system);
}

static void take_link(model_fill *fill, uint16_t system, const model_step *step) {
    model_links *links = &fill->model->links[system];
    const model_link *link = &links->items[links->first];
    model_require(step->routed && step->kind == link->kind);
    model_require(step->origin.system == link->origin_system && step->origin.seq == link->origin_seq);
    links->first++;
    fill->model->queues[system].inbox_next = true;
}

static void take_step(model_fill *fill, uint16_t system, bool from_inbox) {
    model_group *group = fill->group;
    const model_step *step;
    model_require(group != NULL && group->next < group->count);
    step = &group->steps[group->next++];
    model_require(step->system == system);
    if (from_inbox) take_input(fill, system, step);
    if (!from_inbox) take_link(fill, system, step);
    fill->used += step->bytes;
    fill->steps++;
    fill->refused = step->refused;
    if (step->refused) fill->model->refusals++;
}

static bool take_turn(model_fill *fill, uint16_t system) {
    fuzz_model *model = fill->model;
    bool linked = links_ready(model, system);
    bool queued = queue_ready(fill, system);
    bool from_inbox = queued && queue_first(&model->queues[system], linked);
    uint16_t kind;
    if (!linked && !queued) return false;
    kind = from_inbox ? queue_front(&model->queues[system])->kind : model->links[system].items[model->links[system].first].kind;
    if (evstep_reservation(&kit_host.plan, system, kind, !from_inbox) > fill->cap - fill->used) {
        fill->full = true;
        return false;
    }
    take_step(fill, system, from_inbox);
    return true;
}

static bool fill_open(const model_fill *fill, uint16_t idle, uint16_t count) {
    if (fill->full || idle >= count || fill->refused) return false;
    return fill->steps < fill->model->config.group_steps;
}

static void fill_pass(model_fill *fill) {
    fuzz_model *model = fill->model;
    uint16_t count = model->systems;
    uint16_t system = model->last_system >= count ? 0 : (uint16_t)((model->last_system + 1u) % count);
    uint16_t idle = 0;
    while (fill_open(fill, idle, count)) {
        bool took = take_turn(fill, system);
        if (took) model->last_system = system;
        idle = took ? 0 : (uint16_t)(idle + 1u);
        system = (uint16_t)((system + 1u) % count);
    }
}

void model_fill_group(model_fill *fill) {
    fill_pass(fill);
    if (!fill_open(fill, 0, 1) || !model_any_held(fill->model)) return;
    fill->late = true;
    fill_pass(fill);
}

static void simulate(fuzz_model *model, model_group *group, uint64_t cap, bool flushing) {
    model_fill fill = {.model = model, .group = group, .cap = cap, .flushing = flushing};
    model_fill_group(&fill);
    model_require(group == NULL || (group->next == group->count && group->count > 0));
    if (group == NULL) return;
    links_from(model, group->first_record, group->end_record, false);
    model->records = group->end_record;
}

void model_matches_host(const fuzz_model *model) {
    for (uint16_t system = 0; system < MODEL_SYSTEMS; system++) {
        const model_queue *queue = &model->queues[system];
        const evhost_waits *waits = &kit_host.waits[system];
        model_require(queue->held == waits->held && queue->count == evinbox_count(&kit_host.inboxes[system]));
        if (!queue->held) continue;
        model_require(queue->slot.kind == waits->kind && queue->slot.len == waits->len);
        model_require(queue->stamp_us == waits->stamp_us);
    }
}

static void compare_run(fuzz_model *model, evhost_rc result, bool ready, uint64_t cap) {
    model_observe(model, &run_seen);
    model_require(run_seen.walked || !evhost_is_open(&kit_host));
    model_require(run_seen.count <= 1 && (result != EVHOST_OK || run_seen.count == 1));
    if (run_seen.count == 1) simulate(model, &run_seen.groups[0], cap, false);
    if (run_seen.count == 0 && result == EVHOST_IDLE && ready) simulate(model, NULL, cap, false);
}

evhost_rc model_run(fuzz_model *model) {
    uint64_t cap = kit_host.group_limit;
    bool ready = model->open && model_ready(model, false);
    evhost_rc result = evhost_run(&kit_host, NULL);
    if (!model->open) {
        model_require(result == EVHOST_NOT_OPEN);
        return result;
    }
    compare_run(model, result, ready, cap);
    if (!evhost_is_open(&kit_host)) model_lost(model);
    return result;
}

static void flush_groups(fuzz_model *model, model_seen *seen, uint64_t cap, bool faulty) {
    uint32_t used = 0;
    for (uint32_t round = 0; round < MODEL_FLUSH_GROUPS && model_ready(model, true); round++) {
        if (used == seen->count) {
            model_require(faulty);
            return;
        }
        simulate(model, &seen->groups[used++], cap, true);
        if (model->refusals >= model->config.refusal_limit) break;
    }
    model_require(used == seen->count);
}

void model_close(fuzz_model *model, bool faulty) {
    uint64_t cap = kit_host.group_limit;
    bool watched = model->open && evhost_is_open(&kit_host);
    bool flushes = watched && model_any_held(model);
    evhost_close(&kit_host);
    if (watched) model_observe(model, &close_seen);
    if (watched && close_seen.walked && !flushes) model_require(close_seen.count == 0);
    if (flushes && close_seen.walked) flush_groups(model, &close_seen, cap, faulty);
    model_lost(model);
}
