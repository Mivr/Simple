#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/endpoints/src/endpoints_glue.h"

static void endpoints_thunk_row(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    declare_row event;
    memcpy(&event, payload, sizeof event);
    endpoints_on_row(view, head, &event, out);
}

static void endpoints_table_thunk_row(void *state, const ev_head *head, const unsigned char *payload) {
    declare_row event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    endpoints_table_on_row(state, head, &event, tail);
}

static const ev_entry *const endpoints_slots[] = {&declare_row_entry, &endpoints_verdict_entry};

static const ev_emit endpoints_row_emits[] = {
    {.kind = ENDPOINTS_SLOT_VERDICT, .most = 1, .entry = &endpoints_verdict_entry},
};

static const ev_handler endpoints_handlers[] = {
    {.kind = ENDPOINTS_SLOT_ROW, .least = sizeof(declare_row), .entry = &declare_row_entry, .handle = endpoints_thunk_row,
     .emits = endpoints_row_emits, .emit_count = sizeof endpoints_row_emits / sizeof endpoints_row_emits[0]},
};

static const ev_fold endpoints_table_folds[] = {
    {.kind = ENDPOINTS_SLOT_ROW, .least = sizeof(declare_row), .entry = &declare_row_entry,
     .fold = endpoints_table_thunk_row},
};

static const ev_selector endpoints_selectors[] = {
    {.name = "endpoints.table", .offset = 0, .bytes = sizeof(endpoints_state), .folds = endpoints_table_folds,
     .fold_count = sizeof endpoints_table_folds / sizeof endpoints_table_folds[0]},
};

static const ev_read endpoints_reads[] = {
    {.selector = "endpoints.table", .bytes = sizeof(endpoints_state)},
};

const ev_module endpoints_module = {
    .name = "endpoints.table",
    .handlers = endpoints_handlers,
    .handler_count = sizeof endpoints_handlers / sizeof endpoints_handlers[0],
    .reads = endpoints_reads,
    .read_count = sizeof endpoints_reads / sizeof endpoints_reads[0],
    .selectors = endpoints_selectors,
    .selector_count = sizeof endpoints_selectors / sizeof endpoints_selectors[0],
    .slots = endpoints_slots,
    .slot_count = sizeof endpoints_slots / sizeof endpoints_slots[0],
    .state_bytes = sizeof(endpoints_state),
};

const endpoints_state *endpoints_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(endpoints_state));
}

bool endpoints_emit_verdict(ev_out *out, const endpoints_verdict *event) {
    unsigned char *payload = ev_reserve(out, ENDPOINTS_SLOT_VERDICT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
