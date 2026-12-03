#include <stddef.h>
#include <string.h>

#include "systems/demo_kiosk/desk/desk/src/desk_glue.h"

static void desk_thunk_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    desk_ask event;
    memcpy(&event, payload, sizeof event);
    desk_on_ask(view, head, &event, out);
}

static void desk_thunk_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    counts_added event;
    memcpy(&event, payload, sizeof event);
    desk_on_added(view, head, &event, out);
}

static void desk_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    counts_refused event;
    memcpy(&event, payload, sizeof event);
    desk_on_refused(view, head, &event, out);
}

static void desk_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    desk_on_step_refused(view, head, &event, out);
}

static void desk_book_thunk_counts_add(void *state, const ev_head *head, const unsigned char *payload) {
    counts_add event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    desk_book_on_counts_add(state, head, &event, tail);
}

static void desk_book_thunk_waiting(void *state, const ev_head *head, const unsigned char *payload) {
    desk_waiting event;
    memcpy(&event, payload, sizeof event);
    desk_book_on_waiting(state, head, &event);
}

static void desk_book_thunk_answer(void *state, const ev_head *head, const unsigned char *payload) {
    desk_answer event;
    memcpy(&event, payload, sizeof event);
    desk_book_on_answer(state, head, &event);
}

static void desk_roster_thunk_present(void *state, const ev_head *head, const unsigned char *payload) {
    roll_present event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    desk_roster_on_present(state, head, &event, tail);
}

static const ev_entry *const desk_slots[] = {&counts_add_entry, &counts_added_entry, &counts_refused_entry};

static const ev_emit desk_ask_emits[] = {
    {.kind = DESK_SLOT_COUNTS_ADD, .most = 1, .entry = &counts_add_entry},
    {.kind = DESK_WAITING, .most = 1, .entry = &desk_waiting_entry},
    {.kind = DESK_ANSWER, .most = 1, .entry = &desk_answer_entry},
};

static const ev_emit desk_added_emits[] = {
    {.kind = DESK_ANSWER, .most = 1, .entry = &desk_answer_entry},
};

static const ev_emit desk_refused_emits[] = {
    {.kind = DESK_ANSWER, .most = 1, .entry = &desk_answer_entry},
};

static const ev_emit desk_step_refused_emits[] = {
    {.kind = DESK_ANSWER, .most = 1, .entry = &desk_answer_entry},
};

static const ev_handler desk_handlers[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &desk_ask_entry, .handle = desk_thunk_ask,
     .emits = desk_ask_emits, .emit_count = sizeof desk_ask_emits / sizeof desk_ask_emits[0]},
    {.kind = DESK_SLOT_COUNTS_ADDED, .least = sizeof(counts_added), .entry = &counts_added_entry,
     .handle = desk_thunk_added, .emits = desk_added_emits,
     .emit_count = sizeof desk_added_emits / sizeof desk_added_emits[0]},
    {.kind = DESK_SLOT_COUNTS_REFUSED, .least = sizeof(counts_refused), .entry = &counts_refused_entry,
     .handle = desk_thunk_refused, .emits = desk_refused_emits,
     .emit_count = sizeof desk_refused_emits / sizeof desk_refused_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = desk_thunk_step_refused, .emits = desk_step_refused_emits,
     .emit_count = sizeof desk_step_refused_emits / sizeof desk_step_refused_emits[0]},
};

static const ev_fold desk_book_folds[] = {
    {.kind = DESK_SLOT_COUNTS_ADD, .least = sizeof(counts_add), .entry = &counts_add_entry,
     .fold = desk_book_thunk_counts_add},
    {.kind = DESK_WAITING, .least = sizeof(desk_waiting), .entry = &desk_waiting_entry,
     .fold = desk_book_thunk_waiting},
    {.kind = DESK_ANSWER, .least = sizeof(desk_answer), .entry = &desk_answer_entry,
     .fold = desk_book_thunk_answer},
};

static const ev_fold desk_roster_folds[] = {
    {.kind = DESK_ROLL_PRESENT, .least = sizeof(roll_present), .entry = &roll_present_entry,
     .fold = desk_roster_thunk_present},
};

static const ev_selector desk_selectors[] = {
    {.name = "desk.book", .offset = offsetof(desk_state, book), .bytes = sizeof(desk_book),
     .folds = desk_book_folds, .fold_count = sizeof desk_book_folds / sizeof desk_book_folds[0]},
    {.name = "desk.roster", .offset = offsetof(desk_state, roster), .bytes = sizeof(desk_roster),
     .folds = desk_roster_folds, .fold_count = sizeof desk_roster_folds / sizeof desk_roster_folds[0]},
};

static const ev_read desk_reads[] = {
    {.selector = "desk.book", .bytes = sizeof(desk_book)},
};

const ev_module desk_module = {
    .name = "desk.desk",
    .handlers = desk_handlers,
    .handler_count = sizeof desk_handlers / sizeof desk_handlers[0],
    .reads = desk_reads,
    .read_count = sizeof desk_reads / sizeof desk_reads[0],
    .selectors = desk_selectors,
    .selector_count = sizeof desk_selectors / sizeof desk_selectors[0],
    .slots = desk_slots,
    .slot_count = sizeof desk_slots / sizeof desk_slots[0],
    .state_bytes = sizeof(desk_state),
};

const desk_book *desk_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(desk_book));
}

unsigned char *desk_emit_counts_add(ev_out *out, const counts_add *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, DESK_SLOT_COUNTS_ADD, COUNTS_ADD_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool desk_emit_waiting(ev_out *out, const desk_waiting *event) {
    unsigned char *payload = ev_reserve(out, DESK_WAITING, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool desk_emit_answer(ev_out *out, const desk_answer *event) {
    unsigned char *payload = ev_reserve(out, DESK_ANSWER, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
