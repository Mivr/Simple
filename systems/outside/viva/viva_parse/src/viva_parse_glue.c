#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_glue.h"

static void viva_parse_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    viva_parse_on_answered(view, head, &event, out);
}

static void viva_parse_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    viva_parse_on_tick(view, head, &event, out);
}

static void viva_parse_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    viva_parse_on_step_refused(view, head, &event, out);
}

static void viva_parse_thunk_parse_slice(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    viva_parse_slice event;
    memcpy(&event, payload, sizeof event);
    viva_parse_on_parse_slice(view, head, &event, out);
}

static void viva_parse_walk_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    viva_parse_walk_on_go(state, head, &event);
}

static void viva_parse_walk_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    viva_parse_walk_on_answered(state, head, &event);
}

static void viva_parse_walk_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    viva_parse_walk_on_done(state, head, &event);
}

static void viva_parse_walk_thunk_parse_next(void *state, const ev_head *head, const unsigned char *payload) {
    viva_parse_next event;
    memcpy(&event, payload, sizeof event);
    viva_parse_walk_on_parse_next(state, head, &event);
}

static void viva_parse_walk_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    viva_parse_walk_on_result(state, head, &event);
}

static void viva_parse_walk_thunk_pull_again(void *state, const ev_head *head, const unsigned char *payload) {
    viva_pull_again event;
    memcpy(&event, payload, sizeof event);
    viva_parse_walk_on_pull_again(state, head, &event);
}

static void viva_parse_walk_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    viva_parse_walk_on_started(state, head, &event);
}

static void viva_parse_walk_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    viva_parse_walk_on_clock_tick(state, head, &event);
}

static void viva_parse_walk_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    viva_parse_walk_on_clock_wake(state, head, &event);
}

static void viva_parse_walk_thunk_parse_slice(void *state, const ev_head *head, const unsigned char *payload) {
    viva_parse_slice event;
    memcpy(&event, payload, sizeof event);
    viva_parse_walk_on_parse_slice(state, head, &event);
}

static const ev_emit viva_parse_answered_emits[] = {
    {.kind = OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_SALE, .most = VIVA_PARSE_KIND_MOST, .entry = &bank_cardpay_put_sale_entry},
    {.kind = OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_TAKEN_UP_TO, .most = 2, .entry = &bank_cardpay_put_taken_up_to_entry},
    {.kind = OUTSIDE_FOREIGN_BANK_WALLET_PUT_BALANCE, .most = VIVA_PARSE_KIND_MOST, .entry = &bank_wallet_put_balance_entry},
    {.kind = OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY, .most = VIVA_PARSE_KIND_MOST,
     .entry = &bank_wallet_put_beneficiary_entry},
    {.kind = OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY_NAME, .most = VIVA_PARSE_KIND_MOST,
     .entry = &bank_wallet_put_beneficiary_name_entry},
    {.kind = OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, .most = VIVA_PARSE_KIND_MOST, .entry = &bank_wallet_put_txn_entry},
    {.kind = VIVA_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = VIVA_PARSE_NEXT, .most = 1, .entry = &viva_parse_next_entry},
    {.kind = VIVA_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit viva_parse_tick_emits[] = {
    {.kind = VIVA_PARSE_SLICE, .most = 1, .entry = &viva_parse_slice_entry},
    {.kind = VIVA_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit viva_parse_step_refused_emits[] = {
    {.kind = VIVA_PULL_AGAIN, .most = 1, .entry = &viva_pull_again_entry},
    {.kind = VIVA_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static void viva_parse_config_thunk_config_set(void *state, const ev_head *head, const unsigned char *payload) {
    viva_config_set event;
    memcpy(&event, payload, sizeof event);
    viva_parse_config_on_config_set(state, head, &event);
}

static const ev_handler viva_parse_handlers[] = {
    {.kind = VIVA_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry, .handle = viva_parse_thunk_answered,
     .emits = viva_parse_answered_emits, .emit_count = sizeof viva_parse_answered_emits / sizeof viva_parse_answered_emits[0]},
    {.kind = VIVA_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = viva_parse_thunk_tick,
     .emits = viva_parse_tick_emits, .emit_count = sizeof viva_parse_tick_emits / sizeof viva_parse_tick_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry, .handle = viva_parse_thunk_step_refused,
     .emits = viva_parse_step_refused_emits, .emit_count = sizeof viva_parse_step_refused_emits / sizeof viva_parse_step_refused_emits[0]},
    {.kind = VIVA_PARSE_SLICE, .least = sizeof(viva_parse_slice), .entry = &viva_parse_slice_entry, .handle = viva_parse_thunk_parse_slice,
     .emits = viva_parse_answered_emits, .emit_count = sizeof viva_parse_answered_emits / sizeof viva_parse_answered_emits[0]},
};

static const ev_fold viva_parse_walk_folds[] = {
    {.kind = VIVA_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .fold = viva_parse_walk_thunk_go},
    {.kind = VIVA_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .fold = viva_parse_walk_thunk_answered},
    {.kind = VIVA_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = viva_parse_walk_thunk_done},
    {.kind = VIVA_PARSE_NEXT, .least = sizeof(viva_parse_next), .entry = &viva_parse_next_entry,
     .fold = viva_parse_walk_thunk_parse_next},
    {.kind = VIVA_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = viva_parse_walk_thunk_result},
    {.kind = VIVA_PULL_AGAIN, .least = sizeof(viva_pull_again), .entry = &viva_pull_again_entry,
     .fold = viva_parse_walk_thunk_pull_again},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = viva_parse_walk_thunk_started},
    {.kind = VIVA_PARSE_SLICE, .least = sizeof(viva_parse_slice), .entry = &viva_parse_slice_entry,
     .fold = viva_parse_walk_thunk_parse_slice},
    {.kind = VIVA_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = viva_parse_walk_thunk_clock_tick},
    {.kind = VIVA_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = viva_parse_walk_thunk_clock_wake},
};

static const ev_fold viva_parse_config_folds[] = {
    {.kind = VIVA_CONFIG_SET, .least = sizeof(viva_config_set), .entry = &viva_config_set_entry,
     .fold = viva_parse_config_thunk_config_set},
};

static const ev_selector viva_parse_selectors[] = {
    {.name = "viva.walk", .offset = offsetof(viva_parse_state, walk), .bytes = sizeof(viva_parse_walk), .folds = viva_parse_walk_folds,
     .fold_count = sizeof viva_parse_walk_folds / sizeof viva_parse_walk_folds[0]},
    {.name = "viva.config", .offset = offsetof(viva_parse_state, config), .bytes = sizeof(viva_parse_config),
     .folds = viva_parse_config_folds, .fold_count = sizeof viva_parse_config_folds / sizeof viva_parse_config_folds[0]},
};

static const ev_read viva_parse_reads[] = {
    {.selector = "viva.walk", .bytes = sizeof(viva_parse_walk)},
    {.selector = "viva.config", .bytes = sizeof(viva_parse_config)},
};

const ev_module viva_parse_module = {
    .name = "viva.parse",
    .handlers = viva_parse_handlers,
    .handler_count = sizeof viva_parse_handlers / sizeof viva_parse_handlers[0],
    .reads = viva_parse_reads,
    .read_count = sizeof viva_parse_reads / sizeof viva_parse_reads[0],
    .selectors = viva_parse_selectors,
    .selector_count = sizeof viva_parse_selectors / sizeof viva_parse_selectors[0],
    .state_bytes = sizeof(viva_parse_state),
    .scratch_bytes = sizeof(viva_parse_room),
};

const viva_parse_walk *viva_parse_read_walk(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(viva_parse_walk));
}

const viva_parse_config *viva_parse_read_config(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(viva_parse_config));
}

bool viva_parse_emit_bank_cardpay_put_sale(ev_out *out, const bank_cardpay_sale *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_SALE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_parse_emit_bank_cardpay_put_taken_up_to(ev_out *out, const bank_cardpay_mark *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_TAKEN_UP_TO, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_parse_emit_bank_wallet_put_balance(ev_out *out, const bank_wallet_balance *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BALANCE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_parse_emit_bank_wallet_put_beneficiary(ev_out *out, const bank_wallet_beneficiary *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_parse_emit_bank_wallet_put_beneficiary_name(ev_out *out, const bank_wallet_name *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY_NAME, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_parse_emit_bank_wallet_put_txn(ev_out *out, const bank_wallet_txn *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_parse_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, VIVA_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_parse_emit_parse_next(ev_out *out, const viva_parse_next *event) {
    unsigned char *payload = ev_reserve(out, VIVA_PARSE_NEXT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_parse_emit_pull_again(ev_out *out, const viva_pull_again *event) {
    unsigned char *payload = ev_reserve(out, VIVA_PULL_AGAIN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_parse_emit_parse_slice(ev_out *out, const viva_parse_slice *event) {
    unsigned char *payload = ev_reserve(out, VIVA_PARSE_SLICE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
