#include <stddef.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_glue.h"

static void icash_parse_receipts_thunk_outcall_answered(const ev_view *view, const ev_head *head,
                                                        const unsigned char *payload, ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_on_outcall_answered(view, head, &event, out);
}

static void icash_parse_receipts_thunk_clock_tick(const ev_view *view, const ev_head *head,
                                                  const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_on_clock_tick(view, head, &event, out);
}

static void icash_parse_receipts_thunk_parse_slice(const ev_view *view, const ev_head *head,
                                                   const unsigned char *payload, ev_out *out) {
    icash_parse_slice event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_on_parse_slice(view, head, &event, out);
}

static void icash_parse_receipts_thunk_step_refused(const ev_view *view, const ev_head *head,
                                                    const unsigned char *payload, ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_on_step_refused(view, head, &event, out);
}

static void icash_parse_receipts_receipts_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_receipts_on_go(state, head, &event);
}

static void icash_parse_receipts_receipts_thunk_parse_next(void *state, const ev_head *head,
                                                           const unsigned char *payload) {
    icash_parse_next event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_receipts_on_parse_next(state, head, &event);
}

static void icash_parse_receipts_receipts_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_receipts_on_result(state, head, &event);
}

static void icash_parse_receipts_receipts_thunk_pull_again(void *state, const ev_head *head,
                                                           const unsigned char *payload) {
    icash_pull_again event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_receipts_on_pull_again(state, head, &event);
}

static void icash_parse_receipts_receipts_thunk_put_receipt(void *state, const ev_head *head,
                                                            const unsigned char *payload) {
    money_sales_receipt event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_receipts_on_put_receipt(state, head, &event);
}

static void icash_parse_receipts_receipts_thunk_put_taken_up_to(void *state, const ev_head *head,
                                                                const unsigned char *payload) {
    money_sales_mark event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_receipts_on_put_taken_up_to(state, head, &event);
}

static void icash_parse_receipts_receipts_thunk_rt_started(void *state, const ev_head *head,
                                                           const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_receipts_on_rt_started(state, head, &event);
}

static void icash_parse_receipts_tills_thunk_tills_set(void *state, const ev_head *head, const unsigned char *payload) {
    icash_tills_set event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_tills_on_tills_set(state, head, &event);
}

static void icash_parse_receipts_clock_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_clock_on_tick(state, head, &event);
}

static void icash_parse_receipts_clock_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    icash_parse_receipts_clock_on_wake(state, head, &event);
}

static const ev_emit icash_parse_receipts_answered_emits[] = {
    {.kind = OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, .most = ICASH_PARSE_RECEIPTS_EMITS_MAX,
     .entry = &money_sales_put_receipt_entry},
    {.kind = OUTSIDE_FOREIGN_MONEY_SALES_PUT_TAKEN_UP_TO, .most = 1, .entry = &money_sales_put_taken_up_to_entry},
    {.kind = ICASH_LISTED, .most = ICASH_PARSE_RECEIPTS_EMITS_MAX, .entry = &icash_listed_entry},
    {.kind = ICASH_PARSE_NEXT, .most = 1, .entry = &icash_parse_next_entry},
    {.kind = ICASH_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit icash_parse_receipts_tick_emits[] = {
    {.kind = ICASH_PARSE_SLICE, .most = 1, .entry = &icash_parse_slice_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit icash_parse_receipts_slice_emits[] = {
    {.kind = OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, .most = ICASH_PARSE_RECEIPTS_EMITS_MAX,
     .entry = &money_sales_put_receipt_entry},
    {.kind = ICASH_LISTED, .most = ICASH_PARSE_RECEIPTS_EMITS_MAX, .entry = &icash_listed_entry},
    {.kind = ICASH_PARSE_NEXT, .most = 1, .entry = &icash_parse_next_entry},
    {.kind = ICASH_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit icash_parse_receipts_refused_emits[] = {
    {.kind = ICASH_PULL_AGAIN, .most = 1, .entry = &icash_pull_again_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler icash_parse_receipts_handlers[] = {
    {.kind = ICASH_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = icash_parse_receipts_thunk_outcall_answered, .emits = icash_parse_receipts_answered_emits,
     .emit_count = sizeof icash_parse_receipts_answered_emits / sizeof icash_parse_receipts_answered_emits[0]},
    {.kind = ICASH_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = icash_parse_receipts_thunk_clock_tick, .emits = icash_parse_receipts_tick_emits,
     .emit_count = sizeof icash_parse_receipts_tick_emits / sizeof icash_parse_receipts_tick_emits[0]},
    {.kind = ICASH_PARSE_SLICE, .least = sizeof(icash_parse_slice), .entry = &icash_parse_slice_entry,
     .handle = icash_parse_receipts_thunk_parse_slice, .emits = icash_parse_receipts_slice_emits,
     .emit_count = sizeof icash_parse_receipts_slice_emits / sizeof icash_parse_receipts_slice_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = icash_parse_receipts_thunk_step_refused, .emits = icash_parse_receipts_refused_emits,
     .emit_count = sizeof icash_parse_receipts_refused_emits / sizeof icash_parse_receipts_refused_emits[0]},
};

static const ev_fold icash_parse_receipts_receipts_folds[] = {
    {.kind = ICASH_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = icash_parse_receipts_receipts_thunk_go},
    {.kind = ICASH_PARSE_NEXT, .least = sizeof(icash_parse_next), .entry = &icash_parse_next_entry,
     .fold = icash_parse_receipts_receipts_thunk_parse_next},
    {.kind = ICASH_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = icash_parse_receipts_receipts_thunk_result},
    {.kind = ICASH_PULL_AGAIN, .least = sizeof(icash_pull_again), .entry = &icash_pull_again_entry,
     .fold = icash_parse_receipts_receipts_thunk_pull_again},
    {.kind = OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, .least = sizeof(money_sales_receipt),
     .entry = &money_sales_put_receipt_entry, .fold = icash_parse_receipts_receipts_thunk_put_receipt},
    {.kind = OUTSIDE_FOREIGN_MONEY_SALES_PUT_TAKEN_UP_TO, .least = sizeof(money_sales_mark),
     .entry = &money_sales_put_taken_up_to_entry, .fold = icash_parse_receipts_receipts_thunk_put_taken_up_to},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = icash_parse_receipts_receipts_thunk_rt_started},
    {.kind = ICASH_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = icash_parse_receipts_clock_thunk_tick},
    {.kind = ICASH_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = icash_parse_receipts_clock_thunk_wake},
};

static const ev_fold icash_parse_receipts_tills_folds[] = {
    {.kind = ICASH_TILLS_SET, .least = sizeof(icash_tills_set), .entry = &icash_tills_set_entry,
     .fold = icash_parse_receipts_tills_thunk_tills_set},
};

static const ev_selector icash_parse_receipts_selectors[] = {
    {.name = "icash.receipts", .offset = offsetof(icash_parse_receipts_state, receipts),
     .bytes = sizeof(icash_parse_receipts_receipts), .folds = icash_parse_receipts_receipts_folds,
     .fold_count = sizeof icash_parse_receipts_receipts_folds / sizeof icash_parse_receipts_receipts_folds[0]},
    {.name = "icash.tills", .offset = offsetof(icash_parse_receipts_state, tills),
     .bytes = sizeof(icash_parse_receipts_tills), .folds = icash_parse_receipts_tills_folds,
     .fold_count = sizeof icash_parse_receipts_tills_folds / sizeof icash_parse_receipts_tills_folds[0]},
};

static const ev_read icash_parse_receipts_reads[] = {
    {.selector = "icash.receipts", .bytes = sizeof(icash_parse_receipts_receipts)},
    {.selector = "icash.tills", .bytes = sizeof(icash_parse_receipts_tills)},
};

const ev_module icash_parse_receipts_module = {
    .name = "icash.parse_receipts",
    .handlers = icash_parse_receipts_handlers,
    .handler_count = sizeof icash_parse_receipts_handlers / sizeof icash_parse_receipts_handlers[0],
    .reads = icash_parse_receipts_reads,
    .read_count = sizeof icash_parse_receipts_reads / sizeof icash_parse_receipts_reads[0],
    .selectors = icash_parse_receipts_selectors,
    .selector_count = sizeof icash_parse_receipts_selectors / sizeof icash_parse_receipts_selectors[0],
    .state_bytes = sizeof(icash_parse_receipts_state),
    .scratch_bytes = sizeof(icash_parse_receipts_scratch),
};

const icash_parse_receipts_receipts *icash_parse_receipts_read_receipts(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(icash_parse_receipts_receipts));
}

const icash_parse_receipts_tills *icash_parse_receipts_read_tills(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(icash_parse_receipts_tills));
}

bool icash_parse_receipts_emit_put_receipt(ev_out *out, const money_sales_receipt *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_receipts_emit_put_taken_up_to(ev_out *out, const money_sales_mark *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_MONEY_SALES_PUT_TAKEN_UP_TO, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_receipts_emit_listed(ev_out *out, const icash_listed *event) {
    unsigned char *payload = ev_reserve(out, ICASH_LISTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_receipts_emit_parse_next(ev_out *out, const icash_parse_next *event) {
    unsigned char *payload = ev_reserve(out, ICASH_PARSE_NEXT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_receipts_emit_parse_slice(ev_out *out, const icash_parse_slice *event) {
    unsigned char *payload = ev_reserve(out, ICASH_PARSE_SLICE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_receipts_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, ICASH_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_receipts_emit_pull_again(ev_out *out, const icash_pull_again *event) {
    unsigned char *payload = ev_reserve(out, ICASH_PULL_AGAIN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
