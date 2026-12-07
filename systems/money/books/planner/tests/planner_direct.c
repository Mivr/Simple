#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/money/books/planner/tests/planner_world.h"

enum {
    DIRECT_SINK_BYTES = 262144,
    DIRECT_SINK_EVENTS = 1200,
    DIRECT_SCRATCH_BYTES = 131072,
    DIRECT_FILL_BYTE = 0xA5,
    DIRECT_NO_EMIT = -1
};

typedef struct direct_event {
    ev_head head;
    uint32_t offset;
    bool committed;
} direct_event;

static _Alignas(8) unsigned char sink_bytes[DIRECT_SINK_BYTES];
static _Alignas(8) unsigned char scratch_bytes[DIRECT_SCRATCH_BYTES];
static _Alignas(8) unsigned char packed[DIRECT_SINK_BYTES / 4];
static direct_event events[DIRECT_SINK_EVENTS];
static uint32_t event_count;
static uint32_t sink_used;
static bool sink_sound;
static const ev_handler *sink_row;
static uint16_t emit_counts[EV_MAX_EMITS];
static bool reads_dropped;
static int64_t step_time_us = SCENE_TIME_US;

static int32_t direct_emit_index(uint16_t kind) {
    for (uint16_t index = 0; sink_row != NULL && index < sink_row->emit_count; index++) {
        if (sink_row->emits[index].kind == kind) return index;
    }
    return DIRECT_NO_EMIT;
}

static bool direct_room(int32_t index, uint32_t aligned) {
    if (index == DIRECT_NO_EMIT || event_count >= DIRECT_SINK_EVENTS || aligned > DIRECT_SINK_BYTES - sink_used) {
        return false;
    }
    return emit_counts[index] < sink_row->emits[index].most;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    int32_t index = direct_emit_index(kind);
    uint32_t aligned = (len + 7u) & ~7u;
    (void)out;
    if (event_count > 0 && !events[event_count - 1u].committed) sink_sound = false;
    if (!direct_room(index, aligned)) {
        sink_sound = false;
        return NULL;
    }
    emit_counts[index]++;
    events[event_count] = (direct_event){.head = {.len = len, .kind = kind, .seq = event_count + 1u, .time_us = step_time_us},
                                         .offset = sink_used, .committed = false};
    memset(sink_bytes + sink_used, DIRECT_FILL_BYTE, aligned);
    sink_used += aligned;
    event_count++;
    return sink_bytes + events[event_count - 1u].offset;
}

static void direct_commit(ev_out *out) {
    direct_event *event = event_count == 0 ? NULL : &events[event_count - 1u];
    const ev_entry *entry;
    (void)out;
    if (event == NULL || event->committed) {
        sink_sound = false;
        return;
    }
    event->committed = true;
    entry = sink_row->emits[direct_emit_index(event->head.kind)].entry;
    if (evcat_layout(entry, sink_bytes + event->offset, event->head.len) != EVCAT_VALID) sink_sound = false;
    if (evcat_values(entry, sink_bytes + event->offset, event->head.len) != EVCAT_VALID) sink_sound = false;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof scratch_bytes;
    memset(scratch_bytes, DIRECT_FILL_BYTE, sizeof scratch_bytes);
    return scratch_bytes;
}

static void direct_sink_reset(const ev_handler *row) {
    sink_row = row;
    event_count = 0;
    sink_used = 0;
    sink_sound = true;
    memset(emit_counts, 0, sizeof emit_counts);
}

void direct_time(int64_t time_us) {
    step_time_us = time_us;
}

void direct_drop_reads(bool dropped) {
    reads_dropped = dropped;
}

static const evplan_instance *direct_instance(void) {
    for (uint16_t number = 0; number < evplan_instance_count(scene_plan(), 0); number++) {
        const evplan_instance *row = evplan_instance_at(scene_plan(), 0, number);
        if (row != NULL && row->module == &planner_module) return row;
    }
    return NULL;
}

static const ev_handler *direct_row(uint16_t kind) {
    for (uint16_t row = 0; row < planner_module.handler_count; row++) {
        if (planner_module.handlers[row].kind == kind) return &planner_module.handlers[row];
    }
    return NULL;
}

bool direct_handle(uint16_t kind, const void *payload, uint32_t bytes) {
    const ev_handler *row = direct_row(kind);
    const evplan_instance *instance = direct_instance();
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_scratch, .host = NULL};
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = step_time_us};
    ev_view view;
    direct_sink_reset(row);
    if (row == NULL || instance == NULL || bytes < row->least || bytes > sizeof packed) return false;
    view = instance->view;
    if (reads_dropped) view.read_count = 0;
    memcpy(packed, payload, bytes);
    view.tail = packed + row->entry->fixed_bytes;
    view.tail_bytes = bytes - row->entry->fixed_bytes;
    row->handle(&view, &head, packed, &out);
    return planner_direct_fold_outputs();
}

uint32_t direct_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < event_count; index++) {
        if (events[index].committed && events[index].head.kind == kind) found++;
    }
    return found;
}

uint32_t direct_total(void) {
    return direct_count(BOOKS_ANSWERED_MATCH) + direct_count(BOOKS_RECON_MEMBER_ADDED) +
           direct_count(BOOKS_RECON_REJECTED) + direct_count(BOOKS_RECON_DISSOLVED) +
           direct_count(BOOKS_BANKBOOK_VOIDED) + direct_count(BOOKS_BANKBOOK_REJECTED) +
           direct_count(INVOICES_SET_PAYMENT) + direct_count(BANK_PAYREQ_PAYMENT_MARKED) +
           direct_count(BANK_PAYREQ_REJECTED);
}

static const direct_event *direct_nth(uint16_t kind, uint32_t nth) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < event_count; index++) {
        if (!events[index].committed || events[index].head.kind != kind) continue;
        if (found++ == nth) return &events[index];
    }
    return NULL;
}

bool direct_find(uint16_t kind, uint32_t nth, void *out, size_t bytes) {
    const direct_event *event = direct_nth(kind, nth);
    memset(out, 0, bytes);
    if (event == NULL || event->head.len < bytes) return false;
    memcpy(out, sink_bytes + event->offset, bytes);
    return true;
}

bool direct_sound(void) {
    if (!sink_sound || (event_count > 0 && !events[event_count - 1u].committed)) return false;
    if (event_count == 0) return true;
    return events[event_count - 1u].head.kind == BOOKS_ANSWERED_MATCH && direct_count(BOOKS_ANSWERED_MATCH) == 1;
}

const books_answered *direct_answer(void) {
    static books_answered answered;
    if (!direct_find(BOOKS_ANSWERED_MATCH, 0, &answered, sizeof answered)) memset(&answered, 0xFF, sizeof answered);
    return &answered;
}

core_str_t direct_answer_text(void) {
    const direct_event *event = direct_nth(BOOKS_ANSWERED_MATCH, 0);
    core_str_t text = {NULL, 0};
    if (event == NULL || event->head.len < sizeof(books_answered)) return text;
    text.ptr = (const char *)sink_bytes + event->offset + sizeof(books_answered);
    text.len = event->head.len - sizeof(books_answered);
    return text;
}

static void direct_fold_one(const ev_head *head, const unsigned char *payload) {
    const evplan_kind *row = evplan_kind_of(scene_plan(), 0, head->kind);
    for (uint16_t index = 0; row != NULL && index < row->fold_count; index++) {
        const evplan_ref *ref = evplan_ref_at(scene_plan(), row->folds + index);
        const evplan_instance *instance = ref == NULL ? NULL : evplan_instance_at(scene_plan(), 0, ref->instance);
        const ev_selector *selector;
        ev_head copy = *head;
        if (instance == NULL || instance->state == NULL || ref->selector < instance->first_selector) continue;
        selector = &instance->module->selectors[ref->selector - instance->first_selector];
        selector->folds[ref->row].fold((unsigned char *)instance->state + selector->offset, &copy, payload);
    }
}

bool planner_scene_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    static _Alignas(8) unsigned char copy[DIRECT_SINK_BYTES / 4];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = step_time_us};
    if (bytes > sizeof copy || evplan_kind_of(scene_plan(), 0, kind) == NULL) return false;
    memcpy(copy, payload, bytes);
    direct_fold_one(&head, copy);
    return true;
}

bool planner_direct_fold_outputs(void) {
    for (uint32_t index = 0; index < event_count; index++) {
        const direct_event *event = &events[index];
        uint16_t kind = event->head.kind == INVOICES_SET_PAYMENT ? (uint16_t)INVOICES_PAYMENT_SET : event->head.kind;
        if (!event->committed) continue;
        if (!planner_scene_fold(kind, sink_bytes + event->offset, event->head.len)) return false;
    }
    return true;
}
