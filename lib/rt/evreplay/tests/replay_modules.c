#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evreplay/tests/replay_app.h"

static const desk_book *book_of(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(desk_book));
}

static const count_totals *totals_of(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(count_totals));
}

static void emit_bytes(ev_out *out, uint16_t kind, const void *bytes, uint32_t len) {
    unsigned char *place = ev_reserve(out, kind, len);
    if (place == NULL) return;
    memcpy(place, bytes, len);
    ev_commit(out);
}

int64_t app_blob_total(const unsigned char *blob, uint32_t bytes) {
    if (blob == NULL || bytes == 0) return -1;
    return (int64_t)bytes * 1000 + blob[0] + blob[bytes - 1u];
}

static void reply_blob(const ev_view *view, const desk_ask *ask, ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t blob_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    const unsigned char *blob = NULL;
    desk_reply reply = {ask->key, -1};
    if (tail != NULL && tail_bytes == EV_BLOB_HASH_BYTES) blob = ev_view_blob(view, tail, &blob_bytes);
    reply.total = app_blob_total(blob, blob_bytes);
    emit_bytes(out, DESK_REPLY, &reply, sizeof reply);
}

static void forward(const ev_view *view, const desk_ask *ask, ev_out *out) {
    const desk_book *book = book_of(view);
    count_add add = {ask->key, ask->amount, ask->mode, 0};
    if (book != NULL) add.serial = (uint16_t)(book->asks & 0xFFFFu);
    emit_bytes(out, FRONT_ADD, &add, sizeof add);
}

static void clerk_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    desk_ask ask;
    memcpy(&ask, payload, sizeof ask);
    (void)head;
    if (ask.mode == ASK_REFUSE) {
        ev_reserve(out, DESK_ASK, sizeof ask);
        return;
    }
    if (ask.mode == ASK_BLOB) {
        reply_blob(view, &ask, out);
        return;
    }
    forward(view, &ask, out);
}

static void reply_added(const ev_head *head, const unsigned char *payload, ev_out *out, int64_t skew) {
    count_added added;
    desk_reply reply;
    memcpy(&added, payload, sizeof added);
    (void)head;
    reply.key = added.key;
    reply.total = added.total + skew;
    emit_bytes(out, DESK_REPLY, &reply, sizeof reply);
}

static void clerk_on_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    reply_added(head, payload, out, 0);
}

static void skewed_on_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    reply_added(head, payload, out, 1);
}

static void clerk_on_mark(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mark_note note;
    desk_reply reply = {NOTE_KEY, 0};
    count_add add = {NOTE_KEY - 1u, 1, ASK_FORWARD, 0};
    memcpy(&note, payload, sizeof note);
    (void)view;
    (void)head;
    if (note.starts != NOTE_KEY) return;
    reply.total = (int64_t)note.system;
    emit_bytes(out, DESK_REPLY, &reply, sizeof reply);
    emit_bytes(out, FRONT_ADD, &add, sizeof add);
}

static void book_on_ask(void *state, const ev_head *head, const unsigned char *payload) {
    desk_book *book = state;
    desk_ask ask;
    memcpy(&ask, payload, sizeof ask);
    (void)head;
    book->asks++;
    book->amount += ask.amount;
}

static void book_on_reply(void *state, const ev_head *head, const unsigned char *payload) {
    desk_book *book = state;
    desk_reply reply;
    memcpy(&reply, payload, sizeof reply);
    (void)head;
    book->replies++;
    book->totals += reply.total;
}

static void book_on_added(void *state, const ev_head *head, const unsigned char *payload) {
    desk_book *book = state;
    (void)head;
    (void)payload;
    book->added++;
}

static void book_on_mark(void *state, const ev_head *head, const unsigned char *payload) {
    desk_book *book = state;
    (void)head;
    (void)payload;
    book->marks++;
}

static void book_on_started(void *state, const ev_head *head, const unsigned char *payload) {
    desk_book *book = state;
    ev_started started;
    memcpy(&started, payload, sizeof started);
    (void)head;
    book->starts = started.starts;
}

static void book_on_refused(void *state, const ev_head *head, const unsigned char *payload) {
    desk_book *book = state;
    (void)head;
    (void)payload;
    book->refused++;
}

static const ev_emit ask_emits[] = {
    {.kind = FRONT_ADD, .most = 1, .entry = &count_add_entry},
    {.kind = DESK_REPLY, .most = 1, .entry = &evreplay_desk_reply_entry},
};

static const ev_emit added_emits[] = {{.kind = DESK_REPLY, .most = 1, .entry = &evreplay_desk_reply_entry}};

static const ev_handler clerk_handlers[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evreplay_desk_ask_entry, .handle = clerk_on_ask,
     .emits = ask_emits, .emit_count = 2},
    {.kind = FRONT_ADDED, .least = sizeof(count_added), .entry = &count_added_entry, .handle = clerk_on_added,
     .emits = added_emits, .emit_count = 1},
    {.kind = FRONT_MARK, .least = sizeof(mark_note), .entry = &mark_note_entry, .handle = clerk_on_mark,
     .emits = ask_emits, .emit_count = 2},
};

static const ev_handler skewed_handlers[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evreplay_desk_ask_entry, .handle = clerk_on_ask,
     .emits = ask_emits, .emit_count = 2},
    {.kind = FRONT_ADDED, .least = sizeof(count_added), .entry = &count_added_entry, .handle = skewed_on_added,
     .emits = added_emits, .emit_count = 1},
    {.kind = FRONT_MARK, .least = sizeof(mark_note), .entry = &mark_note_entry, .handle = clerk_on_mark,
     .emits = ask_emits, .emit_count = 2},
};

static const ev_fold book_folds[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evreplay_desk_ask_entry, .fold = book_on_ask},
    {.kind = DESK_REPLY, .least = sizeof(desk_reply), .entry = &evreplay_desk_reply_entry, .fold = book_on_reply},
    {.kind = FRONT_ADDED, .least = sizeof(count_added), .entry = &count_added_entry, .fold = book_on_added},
    {.kind = FRONT_MARK, .least = sizeof(mark_note), .entry = &mark_note_entry, .fold = book_on_mark},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = book_on_started},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = book_on_refused},
};

static const ev_selector book_selectors[] = {
    {.name = "desk.book", .offset = 0, .bytes = sizeof(desk_book), .folds = book_folds, .fold_count = 6},
};

static const ev_read book_reads[] = {{.selector = "desk.book", .bytes = sizeof(desk_book)}};

const ev_module evreplay_desk_clerk_module = {.name = "desk.clerk", .handlers = clerk_handlers, .handler_count = 3,
                                     .reads = book_reads, .read_count = 1, .selectors = book_selectors,
                                     .selector_count = 1, .state_bytes = sizeof(desk_book)};

const ev_module desk_skewed_module = {.name = "desk.clerk", .handlers = skewed_handlers, .handler_count = 3,
                                      .reads = book_reads, .read_count = 1, .selectors = book_selectors,
                                      .selector_count = 1, .state_bytes = sizeof(desk_book)};

static const mark_note note_of_add = {NOTE_KEY, TALLY + 1u, 0, 0};

static void counter_on_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const count_totals *totals = totals_of(view);
    count_add add;
    count_added added;
    memcpy(&add, payload, sizeof add);
    (void)head;
    if (add.mode == ASK_REFUSE_THERE) {
        ev_reserve(out, COUNT_ADD, sizeof add);
        return;
    }
    added.key = add.key;
    added.total = (int64_t)add.amount + add.serial;
    if (totals != NULL) added.total += totals->sums[add.key % SUM_SLOTS];
    emit_bytes(out, COUNT_ADDED, &added, sizeof added);
    if (add.key >= NOTE_KEY) emit_bytes(out, TALLY_MARK, &note_of_add, sizeof note_of_add);
}

static void counter_on_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                               ev_out *out) {
    ev_started started;
    mark_note note = {0, 0, 0, 0};
    memcpy(&started, payload, sizeof started);
    (void)head;
    note.starts = started.starts;
    note.system = ev_view_system(view);
    emit_bytes(out, TALLY_MARK, &note, sizeof note);
}

static void totals_on_add(void *state, const ev_head *head, const unsigned char *payload) {
    count_totals *totals = state;
    count_add add;
    memcpy(&add, payload, sizeof add);
    (void)head;
    totals->sums[add.key % SUM_SLOTS] += add.amount;
}

static void totals_on_added(void *state, const ev_head *head, const unsigned char *payload) {
    count_totals *totals = state;
    (void)head;
    (void)payload;
    totals->added++;
}

static void totals_on_mark(void *state, const ev_head *head, const unsigned char *payload) {
    count_totals *totals = state;
    (void)head;
    (void)payload;
    totals->marks++;
}

static void totals_on_refused(void *state, const ev_head *head, const unsigned char *payload) {
    count_totals *totals = state;
    (void)head;
    (void)payload;
    totals->refused++;
}

static void totals_on_started(void *state, const ev_head *head, const unsigned char *payload) {
    count_totals *totals = state;
    (void)head;
    (void)payload;
    totals->starts++;
}

static const ev_emit add_emits[] = {{.kind = COUNT_ADDED, .most = 1, .entry = &count_added_entry},
                                    {.kind = TALLY_MARK, .most = 1, .entry = &mark_note_entry}};

static const ev_emit started_emits[] = {{.kind = TALLY_MARK, .most = 1, .entry = &mark_note_entry}};

static const ev_handler counter_handlers[] = {
    {.kind = COUNT_ADD, .least = sizeof(count_add), .entry = &count_add_entry, .handle = counter_on_add,
     .emits = add_emits, .emit_count = 2},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = counter_on_started, .emits = started_emits, .emit_count = 1},
};

static const ev_fold totals_folds[] = {
    {.kind = COUNT_ADD, .least = sizeof(count_add), .entry = &count_add_entry, .fold = totals_on_add},
    {.kind = COUNT_ADDED, .least = sizeof(count_added), .entry = &count_added_entry, .fold = totals_on_added},
    {.kind = TALLY_MARK, .least = sizeof(mark_note), .entry = &mark_note_entry, .fold = totals_on_mark},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = totals_on_refused},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = totals_on_started},
};

static const ev_selector totals_selectors[] = {
    {.name = "count.totals", .offset = 0, .bytes = sizeof(count_totals), .folds = totals_folds, .fold_count = 5},
};

static const ev_read totals_reads[] = {{.selector = "count.totals", .bytes = sizeof(count_totals)}};

const ev_module count_counter_module = {.name = "count.counter", .handlers = counter_handlers, .handler_count = 2,
                                        .reads = totals_reads, .read_count = 1, .selectors = totals_selectors,
                                        .selector_count = 1, .state_bytes = sizeof(count_totals)};
