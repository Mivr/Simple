#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/src/fiscal_glue.h"

static void fiscal_thunk_set_device(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    books_monthend_set_device event;
    memcpy(&event, payload, sizeof event);
    fiscal_on_set_device(view, head, &event, out);
}

static void fiscal_thunk_submit_report(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    books_monthend_submit_fiscal_report event;
    memcpy(&event, payload, sizeof event);
    fiscal_on_submit_report(view, head, &event, out);
}

static void fiscal_book_thunk_device_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_fiscal_device_set event;
    memcpy(&event, payload, sizeof event);
    fiscal_book_on_device_set(state, head, &event);
}

static void fiscal_book_thunk_report_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_fiscal_report_set event;
    memcpy(&event, payload, sizeof event);
    fiscal_book_on_report_set(state, head, &event);
}

static void fiscal_book_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    books_fiscal_rejected event;
    memcpy(&event, payload, sizeof event);
    fiscal_book_on_rejected(state, head, &event);
}

static void fiscal_book_thunk_closed(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_closed event;
    memcpy(&event, payload, sizeof event);
    fiscal_book_on_closed(state, head, &event);
}

static void fiscal_book_thunk_reopened(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_reopened event;
    memcpy(&event, payload, sizeof event);
    fiscal_book_on_reopened(state, head, &event);
}

static const ev_emit fiscal_set_device_emits[] = {
    {.kind = BOOKS_FISCAL_DEVICE_SET, .most = 1, .entry = &books_fiscal_device_set_entry},
    {.kind = BOOKS_FISCAL_REJECTED, .most = 1, .entry = &books_fiscal_rejected_entry},
    {.kind = BOOKS_ANSWERED_DEVICES, .most = 1, .entry = &books_answered_devices_entry},
};

static const ev_emit fiscal_submit_report_emits[] = {
    {.kind = BOOKS_FISCAL_REPORT_SET, .most = 1, .entry = &books_fiscal_report_set_entry},
    {.kind = BOOKS_FISCAL_REJECTED, .most = 1, .entry = &books_fiscal_rejected_entry},
    {.kind = BOOKS_ANSWERED_DEVICES, .most = 1, .entry = &books_answered_devices_entry},
};

static const ev_handler fiscal_handlers[] = {
    {.kind = BOOKS_MONTHEND_SET_DEVICE, .least = sizeof(books_monthend_set_device),
     .entry = &books_monthend_set_device_entry, .handle = fiscal_thunk_set_device, .emits = fiscal_set_device_emits,
     .emit_count = sizeof fiscal_set_device_emits / sizeof fiscal_set_device_emits[0]},
    {.kind = BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT, .least = sizeof(books_monthend_submit_fiscal_report),
     .entry = &books_monthend_submit_fiscal_report_entry, .handle = fiscal_thunk_submit_report,
     .emits = fiscal_submit_report_emits,
     .emit_count = sizeof fiscal_submit_report_emits / sizeof fiscal_submit_report_emits[0]},
};

static const ev_fold fiscal_book_folds[] = {
    {.kind = BOOKS_FISCAL_DEVICE_SET, .least = sizeof(books_fiscal_device_set),
     .entry = &books_fiscal_device_set_entry, .fold = fiscal_book_thunk_device_set},
    {.kind = BOOKS_FISCAL_REPORT_SET, .least = sizeof(books_fiscal_report_set),
     .entry = &books_fiscal_report_set_entry, .fold = fiscal_book_thunk_report_set},
    {.kind = BOOKS_FISCAL_REJECTED, .least = sizeof(books_fiscal_rejected), .entry = &books_fiscal_rejected_entry,
     .fold = fiscal_book_thunk_rejected},
    {.kind = BOOKS_MONTHEND_CLOSED, .least = sizeof(books_monthend_closed), .entry = &books_monthend_closed_entry,
     .fold = fiscal_book_thunk_closed},
    {.kind = BOOKS_MONTHEND_REOPENED, .least = sizeof(books_monthend_reopened),
     .entry = &books_monthend_reopened_entry, .fold = fiscal_book_thunk_reopened},
};

static const ev_selector fiscal_selectors[] = {
    {.name = "books.fiscal", .offset = offsetof(fiscal_state, book), .bytes = sizeof(fiscal_book),
     .folds = fiscal_book_folds, .fold_count = sizeof fiscal_book_folds / sizeof fiscal_book_folds[0]},
};

static const ev_read fiscal_reads[] = {
    {.selector = "books.fiscal", .bytes = sizeof(fiscal_book)},
};

const ev_module fiscal_module = {
    .name = "books.fiscal",
    .handlers = fiscal_handlers,
    .handler_count = sizeof fiscal_handlers / sizeof fiscal_handlers[0],
    .reads = fiscal_reads,
    .read_count = sizeof fiscal_reads / sizeof fiscal_reads[0],
    .selectors = fiscal_selectors,
    .selector_count = sizeof fiscal_selectors / sizeof fiscal_selectors[0],
    .state_bytes = sizeof(fiscal_state),
};

const fiscal_book *fiscal_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(fiscal_book));
}

bool fiscal_emit_device_set(ev_out *out, const books_fiscal_device_set *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_FISCAL_DEVICE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool fiscal_emit_report_set(ev_out *out, const books_fiscal_report_set *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_FISCAL_REPORT_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool fiscal_emit_rejected(ev_out *out, const books_fiscal_rejected *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_FISCAL_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *fiscal_emit_answered(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_DEVICES, FISCAL_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
