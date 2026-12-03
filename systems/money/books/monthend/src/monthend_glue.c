#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthend/src/monthend_glue.h"

static void monthend_thunk_confirm(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_monthend_confirm event;
    memcpy(&event, payload, sizeof event);
    monthend_on_confirm(view, head, &event, out);
}

static void monthend_thunk_set_supplier_class(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                              ev_out *out) {
    books_monthend_set_supplier_class event;
    memcpy(&event, payload, sizeof event);
    monthend_on_set_supplier_class(view, head, &event, out);
}

static void monthend_thunk_reopen(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_monthend_reopen event;
    memcpy(&event, payload, sizeof event);
    monthend_on_reopen(view, head, &event, out);
}

static void monthend_months_thunk_marked(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_marked event;
    memcpy(&event, payload, sizeof event);
    monthend_months_on_marked(state, head, &event);
}

static void monthend_months_thunk_closed(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_closed event;
    memcpy(&event, payload, sizeof event);
    monthend_months_on_closed(state, head, &event);
}

static void monthend_months_thunk_reopened(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_reopened event;
    memcpy(&event, payload, sizeof event);
    monthend_months_on_reopened(state, head, &event);
}

static void monthend_months_thunk_class_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_class_set event;
    memcpy(&event, payload, sizeof event);
    monthend_months_on_class_set(state, head, &event);
}

static void monthend_months_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_rejected event;
    memcpy(&event, payload, sizeof event);
    monthend_months_on_rejected(state, head, &event);
}

static const ev_emit monthend_confirm_emits[] = {
    {.kind = BOOKS_MONTHEND_MARKED, .most = 1, .entry = &books_monthend_marked_entry},
    {.kind = BOOKS_MONTHEND_REJECTED, .most = 1, .entry = &books_monthend_rejected_entry},
    {.kind = BOOKS_ANSWERED_STATUS, .most = 1, .entry = &books_answered_status_entry},
};

static const ev_emit monthend_set_supplier_class_emits[] = {
    {.kind = BOOKS_MONTHEND_CLASS_SET, .most = 1, .entry = &books_monthend_class_set_entry},
    {.kind = BOOKS_MONTHEND_REJECTED, .most = 1, .entry = &books_monthend_rejected_entry},
    {.kind = BOOKS_ANSWERED_PNL, .most = 1, .entry = &books_answered_pnl_entry},
};

static const ev_emit monthend_reopen_emits[] = {
    {.kind = BOOKS_MONTHEND_REOPENED, .most = 1, .entry = &books_monthend_reopened_entry},
    {.kind = BOOKS_MONTHEND_REJECTED, .most = 1, .entry = &books_monthend_rejected_entry},
    {.kind = BOOKS_ANSWERED_STATUS, .most = 1, .entry = &books_answered_status_entry},
};

static const ev_handler monthend_handlers[] = {
    {.kind = BOOKS_MONTHEND_CONFIRM, .least = sizeof(books_monthend_confirm), .entry = &books_monthend_confirm_entry,
     .handle = monthend_thunk_confirm, .emits = monthend_confirm_emits,
     .emit_count = sizeof monthend_confirm_emits / sizeof monthend_confirm_emits[0]},
    {.kind = BOOKS_MONTHEND_SET_SUPPLIER_CLASS, .least = sizeof(books_monthend_set_supplier_class),
     .entry = &books_monthend_set_supplier_class_entry, .handle = monthend_thunk_set_supplier_class,
     .emits = monthend_set_supplier_class_emits,
     .emit_count = sizeof monthend_set_supplier_class_emits / sizeof monthend_set_supplier_class_emits[0]},
    {.kind = BOOKS_MONTHEND_REOPEN, .least = sizeof(books_monthend_reopen), .entry = &books_monthend_reopen_entry,
     .handle = monthend_thunk_reopen, .emits = monthend_reopen_emits,
     .emit_count = sizeof monthend_reopen_emits / sizeof monthend_reopen_emits[0]},
};

static const ev_fold monthend_months_folds[] = {
    {.kind = BOOKS_MONTHEND_MARKED, .least = sizeof(books_monthend_marked), .entry = &books_monthend_marked_entry,
     .fold = monthend_months_thunk_marked},
    {.kind = BOOKS_MONTHEND_CLOSED, .least = sizeof(books_monthend_closed), .entry = &books_monthend_closed_entry,
     .fold = monthend_months_thunk_closed},
    {.kind = BOOKS_MONTHEND_REOPENED, .least = sizeof(books_monthend_reopened),
     .entry = &books_monthend_reopened_entry, .fold = monthend_months_thunk_reopened},
    {.kind = BOOKS_MONTHEND_CLASS_SET, .least = sizeof(books_monthend_class_set),
     .entry = &books_monthend_class_set_entry, .fold = monthend_months_thunk_class_set},
    {.kind = BOOKS_MONTHEND_REJECTED, .least = sizeof(books_monthend_rejected),
     .entry = &books_monthend_rejected_entry, .fold = monthend_months_thunk_rejected},
};

static const ev_selector monthend_selectors[] = {
    {.name = "books.months", .offset = offsetof(monthend_state, months), .bytes = sizeof(monthend_months),
     .folds = monthend_months_folds, .fold_count = sizeof monthend_months_folds / sizeof monthend_months_folds[0]},
};

static const ev_read monthend_reads[] = {
    {.selector = "books.months", .bytes = sizeof(monthend_months)},
};

const ev_module monthend_module = {
    .name = "books.monthend",
    .handlers = monthend_handlers,
    .handler_count = sizeof monthend_handlers / sizeof monthend_handlers[0],
    .reads = monthend_reads,
    .read_count = sizeof monthend_reads / sizeof monthend_reads[0],
    .selectors = monthend_selectors,
    .selector_count = sizeof monthend_selectors / sizeof monthend_selectors[0],
    .state_bytes = sizeof(monthend_state),
};

const monthend_months *monthend_read_months(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(monthend_months));
}

bool monthend_emit_books_monthend_marked(ev_out *out, const books_monthend_marked *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_MARKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool monthend_emit_books_monthend_reopened(ev_out *out, const books_monthend_reopened *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_REOPENED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool monthend_emit_books_monthend_class_set(ev_out *out, const books_monthend_class_set *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_CLASS_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool monthend_emit_books_monthend_rejected(ev_out *out, const books_monthend_rejected *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_MONTHEND_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *monthend_emit_books_answered_status(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_STATUS, MONTHEND_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *monthend_emit_books_answered_pnl(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_PNL, MONTHEND_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
