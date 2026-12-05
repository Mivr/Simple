#include <stddef.h>
#include <string.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

static void view_lines_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_answered event;
    memcpy(&event, payload, sizeof event);
    view_lines_on_answered(view, head, &event, out);
}

static void view_lines_thunk_answered_batch(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_answered_batch event;
    memcpy(&event, payload, sizeof event);
    view_lines_on_answered_batch(view, head, &event, out);
}

static const ev_emit view_lines_answered_emits[] = {
    {.kind = BOOKS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_emit view_lines_answered_batch_emits[] = {
    {.kind = BOOKS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_lines_handlers[] = {
    {.kind = BOOKS_ANSWERED_LINES, .least = sizeof(books_answered), .entry = &books_answered_lines_entry,
     .handle = view_lines_thunk_answered, .emits = view_lines_answered_emits,
     .emit_count = sizeof view_lines_answered_emits / sizeof view_lines_answered_emits[0]},
    {.kind = BOOKS_ANSWERED_BATCH, .least = sizeof(books_answered_batch), .entry = &books_answered_batch_entry,
     .handle = view_lines_thunk_answered_batch, .emits = view_lines_answered_batch_emits,
     .emit_count = sizeof view_lines_answered_batch_emits / sizeof view_lines_answered_batch_emits[0]},
};

static const ev_read view_lines_reads[] = {
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
    {.selector = "books.matches", .bytes = sizeof(recon_matches)},
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
};

const ev_module view_lines_module = {
    .name = "books.view_lines",
    .handlers = view_lines_handlers,
    .handler_count = sizeof view_lines_handlers / sizeof view_lines_handlers[0],
    .reads = view_lines_reads,
    .read_count = sizeof view_lines_reads / sizeof view_lines_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_lines_scratch),
};

unsigned char *view_lines_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const bankbook_book *view_lines_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(bankbook_book));
}

const recon_matches *view_lines_read_matches(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(recon_matches));
}

const money_ledger_shared_ledger *view_lines_read_ledger(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_ledger_shared_ledger));
}
