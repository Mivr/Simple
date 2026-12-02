#include <stddef.h>
#include <string.h>

#include "lib/mod/roll/src/roll_glue.h"

enum { ROLL_SLOT_PRESENT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, ROLL_LABEL_MAX = 32 };

static void roll_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    roll_on_started(view, head, &event, out);
}

static const ev_entry *const roll_slots[] = {&roll_present_entry};

static const ev_emit roll_started_emits[] = {
    {.kind = ROLL_SLOT_PRESENT, .most = 1, .entry = &roll_present_entry},
};

static const ev_handler roll_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = roll_thunk_started, .emits = roll_started_emits, .emit_count = 1},
};

static const ev_selector roll_selectors[] = {
    {.name = "roll.label", .offset = offsetof(roll_state, label), .bytes = sizeof(roll_label)},
};

static const ev_read roll_reads[] = {
    {.selector = "roll.label", .bytes = sizeof(roll_label)},
};

const ev_module roll_module = {
    .name = "roll.call",
    .handlers = roll_handlers,
    .handler_count = sizeof roll_handlers / sizeof roll_handlers[0],
    .reads = roll_reads,
    .read_count = sizeof roll_reads / sizeof roll_reads[0],
    .selectors = roll_selectors,
    .selector_count = sizeof roll_selectors / sizeof roll_selectors[0],
    .slots = roll_slots,
    .slot_count = sizeof roll_slots / sizeof roll_slots[0],
    .state_bytes = sizeof(roll_state),
};

const roll_label *roll_read_label(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(roll_label));
}

unsigned char *roll_emit_present(ev_out *out, const roll_present *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ROLL_SLOT_PRESENT, ROLL_PRESENT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
