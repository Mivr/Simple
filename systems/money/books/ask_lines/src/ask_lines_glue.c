#include <stddef.h>
#include <string.h>

#include "systems/money/books/ask_lines/src/ask_lines_glue.h"

static void ask_lines_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    ask_lines_on_call_asked(view, head, &event, out);
}

static const ev_emit ask_lines_call_asked_emits[] = {
    {.kind = BOOKS_SET_ACCOUNT, .most = 1, .entry = &books_set_account_entry},
    {.kind = BOOKS_SUBMIT_STATEMENT, .most = 1, .entry = &books_submit_statement_entry},
    {.kind = BOOKS_SUBMIT_LINES, .most = 1, .entry = &books_submit_lines_entry},
    {.kind = BOOKS_ANSWERED_LINES, .most = 1, .entry = &books_answered_lines_entry},
};

static const ev_handler ask_lines_handlers[] = {
    {.kind = BOOKS_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = ask_lines_thunk_call_asked, .emits = ask_lines_call_asked_emits,
     .emit_count = sizeof ask_lines_call_asked_emits / sizeof ask_lines_call_asked_emits[0]},
};

static const ev_read ask_lines_reads[] = {
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
    {.selector = "money.invoices", .bytes = sizeof(money_invoices_slice)},
};

const ev_module ask_lines_module = {
    .name = "books.ask_lines",
    .handlers = ask_lines_handlers,
    .handler_count = sizeof ask_lines_handlers / sizeof ask_lines_handlers[0],
    .reads = ask_lines_reads,
    .read_count = sizeof ask_lines_reads / sizeof ask_lines_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(ask_lines_scratch),
};

const bankbook_book *ask_lines_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(bankbook_book));
}

const money_invoices_slice *ask_lines_read_invoices(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_invoices_slice));
}

bool ask_lines_emit_books_set_account(ev_out *out, const books_set_account *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_SET_ACCOUNT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool ask_lines_emit_books_submit_statement(ev_out *out, const books_submit_statement *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_SUBMIT_STATEMENT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *ask_lines_emit_books_submit_lines(ev_out *out, const books_submit_lines *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_SUBMIT_LINES, ASK_LINES_BATCH_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_lines_emit_books_answered_lines(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_LINES, ASK_LINES_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
