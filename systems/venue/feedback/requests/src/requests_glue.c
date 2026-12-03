#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

static void requests_thunk_open(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    feedback_open event;
    memcpy(&event, payload, sizeof event);
    requests_on_open(view, head, &event, out);
}

static void requests_thunk_edit(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    feedback_edit event;
    memcpy(&event, payload, sizeof event);
    requests_on_edit(view, head, &event, out);
}

static void requests_thunk_set_status(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    feedback_set_status event;
    memcpy(&event, payload, sizeof event);
    requests_on_set_status(view, head, &event, out);
}

static void requests_thunk_comment(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    feedback_comment event;
    memcpy(&event, payload, sizeof event);
    requests_on_comment(view, head, &event, out);
}

static void requests_book_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    feedback_opened event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    requests_book_on_opened(state, head, &event, tail);
}

static void requests_book_thunk_edited(void *state, const ev_head *head, const unsigned char *payload) {
    feedback_edited event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    requests_book_on_edited(state, head, &event, tail);
}

static void requests_book_thunk_status_set(void *state, const ev_head *head, const unsigned char *payload) {
    feedback_status_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    requests_book_on_status_set(state, head, &event, tail);
}

static void requests_book_thunk_commented(void *state, const ev_head *head, const unsigned char *payload) {
    feedback_commented event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    requests_book_on_commented(state, head, &event, tail);
}

static void requests_book_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    feedback_rejected event;
    memcpy(&event, payload, sizeof event);
    requests_book_on_rejected(state, head, &event);
}

static const ev_emit requests_open_emits[] = {
    {.kind = FEEDBACK_OPENED, .most = 1, .entry = &feedback_opened_entry},
    {.kind = FEEDBACK_REJECTED, .most = 1, .entry = &feedback_rejected_entry},
    {.kind = FEEDBACK_ANSWERED, .most = 1, .entry = &feedback_answered_entry},
};

static const ev_emit requests_edit_emits[] = {
    {.kind = FEEDBACK_EDITED, .most = 1, .entry = &feedback_edited_entry},
    {.kind = FEEDBACK_REJECTED, .most = 1, .entry = &feedback_rejected_entry},
    {.kind = FEEDBACK_ANSWERED, .most = 1, .entry = &feedback_answered_entry},
};

static const ev_emit requests_set_status_emits[] = {
    {.kind = FEEDBACK_STATUS_SET, .most = 1, .entry = &feedback_status_set_entry},
    {.kind = FEEDBACK_REJECTED, .most = 1, .entry = &feedback_rejected_entry},
    {.kind = FEEDBACK_ANSWERED, .most = 1, .entry = &feedback_answered_entry},
};

static const ev_emit requests_comment_emits[] = {
    {.kind = FEEDBACK_COMMENTED, .most = 1, .entry = &feedback_commented_entry},
    {.kind = FEEDBACK_REJECTED, .most = 1, .entry = &feedback_rejected_entry},
    {.kind = FEEDBACK_ANSWERED, .most = 1, .entry = &feedback_answered_entry},
};

static const ev_handler requests_handlers[] = {
    {.kind = FEEDBACK_OPEN, .least = sizeof(feedback_open), .entry = &feedback_open_entry,
     .handle = requests_thunk_open, .emits = requests_open_emits,
     .emit_count = sizeof requests_open_emits / sizeof requests_open_emits[0]},
    {.kind = FEEDBACK_EDIT, .least = sizeof(feedback_edit), .entry = &feedback_edit_entry,
     .handle = requests_thunk_edit, .emits = requests_edit_emits,
     .emit_count = sizeof requests_edit_emits / sizeof requests_edit_emits[0]},
    {.kind = FEEDBACK_SET_STATUS, .least = sizeof(feedback_set_status), .entry = &feedback_set_status_entry,
     .handle = requests_thunk_set_status, .emits = requests_set_status_emits,
     .emit_count = sizeof requests_set_status_emits / sizeof requests_set_status_emits[0]},
    {.kind = FEEDBACK_COMMENT, .least = sizeof(feedback_comment), .entry = &feedback_comment_entry,
     .handle = requests_thunk_comment, .emits = requests_comment_emits,
     .emit_count = sizeof requests_comment_emits / sizeof requests_comment_emits[0]},
};

static const ev_fold requests_book_folds[] = {
    {.kind = FEEDBACK_OPENED, .least = sizeof(feedback_opened), .entry = &feedback_opened_entry,
     .fold = requests_book_thunk_opened},
    {.kind = FEEDBACK_EDITED, .least = sizeof(feedback_edited), .entry = &feedback_edited_entry,
     .fold = requests_book_thunk_edited},
    {.kind = FEEDBACK_STATUS_SET, .least = sizeof(feedback_status_set), .entry = &feedback_status_set_entry,
     .fold = requests_book_thunk_status_set},
    {.kind = FEEDBACK_COMMENTED, .least = sizeof(feedback_commented), .entry = &feedback_commented_entry,
     .fold = requests_book_thunk_commented},
    {.kind = FEEDBACK_REJECTED, .least = sizeof(feedback_rejected), .entry = &feedback_rejected_entry,
     .fold = requests_book_thunk_rejected},
};

static const ev_selector requests_selectors[] = {
    {.name = "feedback.book", .offset = offsetof(requests_state, book), .bytes = sizeof(requests_book),
     .folds = requests_book_folds, .fold_count = sizeof requests_book_folds / sizeof requests_book_folds[0]},
};

static const ev_read requests_reads[] = {
    {.selector = "feedback.book", .bytes = sizeof(requests_book)},
};

const ev_module requests_module = {
    .name = "feedback.requests",
    .handlers = requests_handlers,
    .handler_count = sizeof requests_handlers / sizeof requests_handlers[0],
    .reads = requests_reads,
    .read_count = sizeof requests_reads / sizeof requests_reads[0],
    .selectors = requests_selectors,
    .selector_count = sizeof requests_selectors / sizeof requests_selectors[0],
    .state_bytes = sizeof(requests_state),
};

const requests_book *requests_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(requests_book));
}

unsigned char *requests_emit_opened(ev_out *out, const feedback_opened *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_OPENED, FEEDBACK_OPENED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *requests_emit_edited(ev_out *out, const feedback_edited *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_EDITED, FEEDBACK_EDITED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *requests_emit_status_set(ev_out *out, const feedback_status_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_STATUS_SET, FEEDBACK_STATUS_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *requests_emit_commented(ev_out *out, const feedback_commented *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_COMMENTED, FEEDBACK_COMMENTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool requests_emit_rejected(ev_out *out, const feedback_rejected *event) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *requests_emit_answered(ev_out *out, const feedback_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, FEEDBACK_ANSWERED, FEEDBACK_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
