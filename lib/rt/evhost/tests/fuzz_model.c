#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evhost/tests/fuzz_model.h"

enum { ENTRY_HEAD_BYTES = 8, ALIGN_BYTES = 8 };

static const int64_t SECONDS_MOST = 9223372036853;
static const int64_t MICROSECONDS_PER_SECOND = 1000000;
static const int64_t MICROSECONDS_PER_MILLISECOND = 1000;
static const uint16_t MILLISECONDS_MOST = 999;

fuzz_model fuzz_host_model;

void model_require(bool holds) {
    if (!holds) abort();
}

static uint32_t round_up(uint64_t value) {
    return (uint32_t)((value + ALIGN_BYTES - 1u) / ALIGN_BYTES * ALIGN_BYTES);
}

static bool declared_input(const ev_system *declared, uint16_t kind) {
    for (uint16_t index = 0; index < declared->input_count; index++) {
        if (declared->inputs[index].kind == kind) return true;
    }
    return false;
}

static bool mark_holds(const ev_application *application, const evhost_wait_kind *mark) {
    if (mark->system >= application->system_count || mark->kind == EV_KIND_STARTED) return false;
    return declared_input(application->systems[mark->system], mark->kind);
}

bool model_marks_hold(const evhost_config *config) {
    if (config->wait_kind_count == 0) return true;
    if (config->wait_kind_count > EVHOST_MAX_WAIT_KINDS || config->wait_kinds == NULL) return false;
    for (uint16_t index = 0; index < config->wait_kind_count; index++) {
        if (!mark_holds(config->application, &config->wait_kinds[index])) return false;
    }
    return true;
}

static bool system_marked(const evhost_config *config, uint16_t system) {
    for (uint16_t index = 0; index < config->wait_kind_count; index++) {
        if (config->wait_kinds[index].system == system) return true;
    }
    return false;
}

static bool kind_marked(const evhost_config *config, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < config->wait_kind_count; index++) {
        const evhost_wait_kind *mark = &config->wait_kinds[index];
        if (mark->system == system && mark->kind == kind) return true;
    }
    return false;
}

uint64_t model_drain_bytes(const evhost_config *config) {
    const ev_application *application = config->application;
    uint64_t total = 0;
    if (config->wait_kind_count > EVHOST_MAX_WAIT_KINDS || (config->wait_kind_count > 0 && config->wait_kinds == NULL)) {
        return 0;
    }
    for (uint16_t system = 0; system < application->system_count; system++) {
        const ev_system *declared = application->systems[system];
        uint64_t inputs = declared->inbox_inputs + (system_marked(config, system) ? 1u : 0u);
        if (declared->input_count > 0) total += inputs * declared->step_bytes;
    }
    return total;
}

int64_t model_wall_us(void) {
    ports_wall_t wall = simclock_wall_port(&kit_clock);
    ports_wall_time_t now = {.sec = 0, .ms = 0};
    if (wall.ops->now_utc(wall.ctx, &now) != PORTS_WALL_OK) return INT64_MIN;
    if (now.sec > SECONDS_MOST || now.sec < -SECONDS_MOST || now.ms > MILLISECONDS_MOST) return INT64_MIN;
    return now.sec * MICROSECONDS_PER_SECOND + (int64_t)now.ms * MICROSECONDS_PER_MILLISECOND;
}

bool model_waited(int64_t stamp_us, int64_t now_us) {
    uint64_t bound = (uint64_t)EVHOST_WAIT_MS * (uint64_t)MICROSECONDS_PER_MILLISECOND;
    if (stamp_us == INT64_MIN || now_us == INT64_MIN || now_us < stamp_us) return true;
    return (uint64_t)now_us - (uint64_t)stamp_us >= bound;
}

void model_lost(fuzz_model *model) {
    for (uint16_t system = 0; system < MODEL_SYSTEMS; system++) {
        memset(&model->queues[system], 0, sizeof model->queues[system]);
        model->queues[system].inbox_next = true;
    }
    model->open = false;
}

void model_opened(fuzz_model *model, const evhost_config *config) {
    uint32_t count = kit_walk();
    model_require(count != UINT32_MAX && config->application->system_count <= MODEL_SYSTEMS);
    model_lost(model);
    model->config = *config;
    model->systems = config->application->system_count;
    model->last_system = EVHOST_NONE;
    model->refusals = 0;
    model->open = true;
    model->records = count;
    model_rebuild_links(model, count);
}

bool model_any_held(const fuzz_model *model) {
    for (uint16_t system = 0; system < model->systems; system++) {
        if (model->queues[system].held) return true;
    }
    return false;
}

static uint64_t value_of(const evhost_input *input) {
    uint64_t value = 0;
    if (input->len >= sizeof value) memcpy(&value, input->payload, sizeof value);
    return value;
}

static bool held_here(const fuzz_model *model, const evhost_input *input) {
    const model_queue *queue = &model->queues[input->system];
    if (queue->held || input->len > EVHOST_WAIT_BYTES || queue->count > 0) return false;
    return kind_marked(&model->config, input->system, input->kind);
}

static bool placed(const fuzz_model *model, uint16_t system, uint32_t bytes, uint32_t *offset) {
    const ev_system *declared = model->config.application->systems[system];
    const model_queue *queue = &model->queues[system];
    uint32_t cap = round_up(declared->inbox_bytes);
    *offset = 0;
    if (queue->count >= declared->inbox_inputs || queue->count >= MODEL_QUEUE) return false;
    if (queue->count == 0) return bytes <= cap;
    if (queue->first < queue->end) {
        if ((uint64_t)queue->end + bytes <= cap) *offset = queue->end;
        return (uint64_t)queue->end + bytes <= cap || bytes <= queue->first;
    }
    *offset = queue->end;
    return (uint64_t)queue->end + bytes <= queue->first;
}

static void hold(model_queue *queue, const evhost_input *input) {
    queue->slot = (model_input){.kind = input->kind, .len = input->len, .value = value_of(input)};
    queue->stamp_us = model_wall_us();
    queue->due = false;
    queue->held = true;
}

static void enqueue(model_queue *queue, const evhost_input *input, uint32_t offset, uint32_t bytes) {
    queue->inbox[queue->count] = (model_input){.kind = input->kind, .len = input->len, .value = value_of(input),
                                               .offset = offset, .bytes = bytes};
    if (queue->count == 0) queue->first = offset;
    queue->end = offset + bytes;
    queue->count++;
}

void model_push(fuzz_model *model, const evhost_input *input, evhost_rc result) {
    uint32_t bytes = ENTRY_HEAD_BYTES + round_up(input->len);
    uint32_t offset = 0;
    if (!model->open) {
        model_require(result == EVHOST_NOT_OPEN);
        return;
    }
    if (input->system >= model->systems) model_require(result == EVHOST_ARG);
    if (input->system >= model->systems || (result != EVHOST_OK && result != EVHOST_FULL)) return;
    if (held_here(model, input)) {
        model_require(result == EVHOST_OK);
        hold(&model->queues[input->system], input);
        return;
    }
    model_require((result == EVHOST_OK) == placed(model, input->system, bytes, &offset));
    if (result == EVHOST_OK) enqueue(&model->queues[input->system], input, offset, bytes);
}

void model_take_input(fuzz_model *model, uint16_t system) {
    model_queue *queue = &model->queues[system];
    queue->inbox_next = false;
    if (queue->held) {
        queue->held = false;
        return;
    }
    memmove(&queue->inbox[0], &queue->inbox[1], (size_t)(queue->count - 1u) * sizeof queue->inbox[0]);
    queue->count--;
    queue->first = queue->count == 0 ? 0 : queue->inbox[0].offset;
    if (queue->count == 0) queue->end = 0;
}

static bool links_ready(const fuzz_model *model, uint16_t system) {
    return model->links[system].first < model->links[system].count;
}

static bool queued(const fuzz_model *model, uint16_t system, bool flushing) {
    const model_queue *queue = &model->queues[system];
    if (links_ready(model, system) || queue->count > 0) return true;
    return queue->held && (flushing || queue->due);
}

bool model_ready(fuzz_model *model, bool flushing) {
    bool ready = false;
    int64_t now_us = model_wall_us();
    for (uint16_t system = 0; system < model->systems; system++) ready = ready || queued(model, system, flushing);
    if (model->config.wait_kind_count == 0) return ready;
    for (uint16_t system = 0; system < model->systems; system++) {
        model_queue *queue = &model->queues[system];
        queue->due = queue->held && queue->count == 0 && model_waited(queue->stamp_us, now_us);
        ready = ready || queue->due;
    }
    return ready;
}
