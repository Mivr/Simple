#include <stddef.h>
#include <string.h>

#include "systems/money/books/bankbook/src/bankbook_glue.h"

static void bankbook_thunk_set_account(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    books_set_account event;
    memcpy(&event, payload, sizeof event);
    bankbook_on_set_account(view, head, &event, out);
}

static void bankbook_thunk_submit_statement(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    books_submit_statement event;
    memcpy(&event, payload, sizeof event);
    bankbook_on_submit_statement(view, head, &event, out);
}

static void bankbook_thunk_submit_lines(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    books_submit_lines event;
    memcpy(&event, payload, sizeof event);
    bankbook_on_submit_lines(view, head, &event, out);
}

static void bankbook_book_thunk_account_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_bankbook_account_set event;
    memcpy(&event, payload, sizeof event);
    bankbook_book_on_account_set(state, head, &event);
}

static void bankbook_book_thunk_statement_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_bankbook_statement_set event;
    memcpy(&event, payload, sizeof event);
    bankbook_book_on_statement_set(state, head, &event);
}

static void bankbook_book_thunk_line_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_bankbook_line_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    bankbook_book_on_line_set(state, head, &event, tail);
}

static void bankbook_book_thunk_text_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_bankbook_text_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    bankbook_book_on_text_set(state, head, &event, tail);
}

static void bankbook_book_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    books_bankbook_rejected event;
    memcpy(&event, payload, sizeof event);
    bankbook_book_on_rejected(state, head, &event);
}

static void bankbook_book_thunk_voided(void *state, const ev_head *head, const unsigned char *payload) {
    books_bankbook_voided event;
    memcpy(&event, payload, sizeof event);
    bankbook_book_on_voided(state, head, &event);
}

static void bankbook_book_thunk_monthend_closed(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_closed event;
    memcpy(&event, payload, sizeof event);
    bankbook_book_on_monthend_closed(state, head, &event);
}

static void bankbook_book_thunk_monthend_reopened(void *state, const ev_head *head, const unsigned char *payload) {
    books_monthend_reopened event;
    memcpy(&event, payload, sizeof event);
    bankbook_book_on_monthend_reopened(state, head, &event);
}

static const ev_emit bankbook_set_account_emits[] = {
    {.kind = BOOKS_BANKBOOK_ACCOUNT_SET, .most = 1, .entry = &books_bankbook_account_set_entry},
    {.kind = BOOKS_BANKBOOK_REJECTED, .most = 1, .entry = &books_bankbook_rejected_entry},
    {.kind = BOOKS_ANSWERED_LINES, .most = 1, .entry = &books_answered_lines_entry},
};

static const ev_emit bankbook_submit_statement_emits[] = {
    {.kind = BOOKS_BANKBOOK_STATEMENT_SET, .most = 1, .entry = &books_bankbook_statement_set_entry},
    {.kind = BOOKS_BANKBOOK_REJECTED, .most = 1, .entry = &books_bankbook_rejected_entry},
    {.kind = BOOKS_ANSWERED_LINES, .most = 1, .entry = &books_answered_lines_entry},
};

static const ev_emit bankbook_submit_lines_emits[] = {
    {.kind = BOOKS_BANKBOOK_LINE_SET, .most = BOOKS_SUBMIT_LINES_MAX, .entry = &books_bankbook_line_set_entry},
    {.kind = BOOKS_BANKBOOK_REJECTED, .most = BOOKS_SUBMIT_LINES_MAX, .entry = &books_bankbook_rejected_entry},
    {.kind = BOOKS_ANSWERED_BATCH, .most = 1, .entry = &books_answered_batch_entry},
};

static const ev_handler bankbook_handlers[] = {
    {.kind = BOOKS_SET_ACCOUNT, .least = sizeof(books_set_account), .entry = &books_set_account_entry,
     .handle = bankbook_thunk_set_account, .emits = bankbook_set_account_emits,
     .emit_count = sizeof bankbook_set_account_emits / sizeof bankbook_set_account_emits[0]},
    {.kind = BOOKS_SUBMIT_STATEMENT, .least = sizeof(books_submit_statement), .entry = &books_submit_statement_entry,
     .handle = bankbook_thunk_submit_statement, .emits = bankbook_submit_statement_emits,
     .emit_count = sizeof bankbook_submit_statement_emits / sizeof bankbook_submit_statement_emits[0]},
    {.kind = BOOKS_SUBMIT_LINES, .least = sizeof(books_submit_lines), .entry = &books_submit_lines_entry,
     .handle = bankbook_thunk_submit_lines, .emits = bankbook_submit_lines_emits,
     .emit_count = sizeof bankbook_submit_lines_emits / sizeof bankbook_submit_lines_emits[0]},
};

static const ev_fold bankbook_book_folds[] = {
    {.kind = BOOKS_BANKBOOK_ACCOUNT_SET, .least = sizeof(books_bankbook_account_set),
     .entry = &books_bankbook_account_set_entry, .fold = bankbook_book_thunk_account_set},
    {.kind = BOOKS_BANKBOOK_STATEMENT_SET, .least = sizeof(books_bankbook_statement_set),
     .entry = &books_bankbook_statement_set_entry, .fold = bankbook_book_thunk_statement_set},
    {.kind = BOOKS_BANKBOOK_LINE_SET, .least = sizeof(books_bankbook_line_set), .entry = &books_bankbook_line_set_entry,
     .fold = bankbook_book_thunk_line_set},
    {.kind = BOOKS_BANKBOOK_TEXT_SET, .least = sizeof(books_bankbook_text_set), .entry = &books_bankbook_text_set_entry,
     .fold = bankbook_book_thunk_text_set},
    {.kind = BOOKS_BANKBOOK_REJECTED, .least = sizeof(books_bankbook_rejected), .entry = &books_bankbook_rejected_entry,
     .fold = bankbook_book_thunk_rejected},
    {.kind = BOOKS_BANKBOOK_VOIDED, .least = sizeof(books_bankbook_voided), .entry = &books_bankbook_voided_entry,
     .fold = bankbook_book_thunk_voided},
    {.kind = BOOKS_MONTHEND_CLOSED, .least = sizeof(books_monthend_closed), .entry = &books_monthend_closed_entry,
     .fold = bankbook_book_thunk_monthend_closed},
    {.kind = BOOKS_MONTHEND_REOPENED, .least = sizeof(books_monthend_reopened), .entry = &books_monthend_reopened_entry,
     .fold = bankbook_book_thunk_monthend_reopened},
};

static const ev_selector bankbook_selectors[] = {
    {.name = "books.book", .offset = offsetof(bankbook_state, book), .bytes = sizeof(bankbook_book),
     .folds = bankbook_book_folds, .fold_count = sizeof bankbook_book_folds / sizeof bankbook_book_folds[0]},
};

static const ev_read bankbook_reads[] = {
    {.selector = "books.book", .bytes = sizeof(bankbook_book)},
};

const ev_module bankbook_module = {
    .name = "books.bankbook",
    .handlers = bankbook_handlers,
    .handler_count = sizeof bankbook_handlers / sizeof bankbook_handlers[0],
    .reads = bankbook_reads,
    .read_count = sizeof bankbook_reads / sizeof bankbook_reads[0],
    .selectors = bankbook_selectors,
    .selector_count = sizeof bankbook_selectors / sizeof bankbook_selectors[0],
    .state_bytes = sizeof(bankbook_state),
    .scratch_bytes = sizeof(bankbook_batch),
};

const bankbook_book *bankbook_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(bankbook_book));
}

bool bankbook_emit_account_set(ev_out *out, const books_bankbook_account_set *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_BANKBOOK_ACCOUNT_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool bankbook_emit_statement_set(ev_out *out, const books_bankbook_statement_set *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_BANKBOOK_STATEMENT_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *bankbook_emit_line_set(ev_out *out, const books_bankbook_line_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_BANKBOOK_LINE_SET, BANKBOOK_LINE_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool bankbook_emit_rejected(ev_out *out, const books_bankbook_rejected *event) {
    unsigned char *payload = ev_reserve(out, BOOKS_BANKBOOK_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *bankbook_emit_answered_lines(ev_out *out, const books_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_LINES, BANKBOOK_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *bankbook_emit_answered_batch(ev_out *out, const books_answered_batch *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_ANSWERED_BATCH, BANKBOOK_BATCH_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
