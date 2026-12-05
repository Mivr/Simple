#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/watch/src/watch_glue.h"

static void watch_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    watch_on_tick(view, head, &event, out);
}

static void watch_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    watch_on_step_refused(view, head, &event, out);
}

static void watch_raises_thunk_raise(void *state, const ev_head *head, const unsigned char *payload) {
    notify_raise event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    watch_raises_on_raise(state, head, &event, tail);
}

static void watch_raises_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    watch_raises_on_opened(state, head, &event, tail);
}

static void watch_raises_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    watch_raises_on_rejected(state, head, &event);
}

static void watch_raises_thunk_raise_refused(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_raise_refused event;
    memcpy(&event, payload, sizeof event);
    watch_raises_on_raise_refused(state, head, &event);
}

static const ev_entry *const watch_slots[] = {&notify_raise_entry, &notify_opened_entry, &notify_rejected_entry};

static const ev_emit watch_tick_emits[] = {
    {.kind = WATCH_SLOT_NOTIFY_RAISE, .most = 1, .entry = &notify_raise_entry},
};

static const ev_emit watch_step_refused_emits[] = {
    {.kind = INVOICES_RAISE_REFUSED, .most = 1, .entry = &invoices_raise_refused_entry},
};

static const ev_handler watch_handlers[] = {
    {.kind = INVOICES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = watch_thunk_tick,
     .emits = watch_tick_emits, .emit_count = sizeof watch_tick_emits / sizeof watch_tick_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = watch_thunk_step_refused, .emits = watch_step_refused_emits,
     .emit_count = sizeof watch_step_refused_emits / sizeof watch_step_refused_emits[0]},
};

static const ev_fold watch_raises_folds[] = {
    {.kind = WATCH_SLOT_NOTIFY_RAISE, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .fold = watch_raises_thunk_raise},
    {.kind = WATCH_SLOT_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .fold = watch_raises_thunk_opened},
    {.kind = WATCH_SLOT_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .fold = watch_raises_thunk_rejected},
    {.kind = INVOICES_RAISE_REFUSED, .least = sizeof(invoices_raise_refused), .entry = &invoices_raise_refused_entry,
     .fold = watch_raises_thunk_raise_refused},
};

static const ev_selector watch_selectors[] = {
    {.name = "invoices.watch_raises", .offset = offsetof(watch_state, raises), .bytes = sizeof(watch_raises),
     .folds = watch_raises_folds, .fold_count = sizeof watch_raises_folds / sizeof watch_raises_folds[0]},
};

static const ev_read watch_reads[] = {
    {.selector = "invoices.watch_raises", .bytes = sizeof(watch_raises)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
};

const ev_module watch_module = {
    .name = "invoices.watch",
    .handlers = watch_handlers,
    .handler_count = sizeof watch_handlers / sizeof watch_handlers[0],
    .reads = watch_reads,
    .read_count = sizeof watch_reads / sizeof watch_reads[0],
    .selectors = watch_selectors,
    .selector_count = sizeof watch_selectors / sizeof watch_selectors[0],
    .slots = watch_slots,
    .slot_count = sizeof watch_slots / sizeof watch_slots[0],
    .state_bytes = sizeof(watch_state),
};

const watch_raises *watch_read_raises(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(watch_raises));
}

const money_invoices_slice *watch_read_invoices(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_invoices_slice));
}

const money_bank_bank *watch_read_bank(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_bank_bank));
}

const money_ledger_shared_ledger *watch_read_ledger(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(money_ledger_shared_ledger));
}

unsigned char *watch_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, WATCH_SLOT_NOTIFY_RAISE, WATCH_RAISE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool watch_emit_raise_refused(ev_out *out, const invoices_raise_refused *event) {
    unsigned char *payload = ev_reserve(out, INVOICES_RAISE_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
