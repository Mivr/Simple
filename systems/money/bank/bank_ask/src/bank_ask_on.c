#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/bank_ask/src/bank_ask_glue.h"

typedef void (*bank_ask_tool)(const bank_ask_run *run);

static const bank_ask_tool bank_ask_tools[BANK_TOOLS] = {bank_ask_card_income,   bank_ask_wallet,
                                                         bank_ask_request_payment, bank_ask_list_requests,
                                                         bank_ask_mark_paid,     bank_ask_cancel_request};

static const char bank_ask_internal_failure[] = "the bank tools are not available.";

typedef struct bank_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} bank_ask_work;

static bool bank_ask_answers_card(uint16_t tool) {
    return tool < BANK_ASK_TOOL_REQUEST_PAYMENT || tool >= BANK_TOOLS;
}

static void bank_ask_card_text(const call_request *call, bank_answered_card *answered, core_str_t text, ev_out *out) {
    unsigned char *tail = NULL;
    answered->call = *call;
    answered->text_bytes = (uint16_t)text.len;
    tail = bank_ask_emit_bank_answered_card(out, answered, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void bank_ask_requests_text(const call_request *call, bank_answered_requests *answered, core_str_t text,
                                   ev_out *out) {
    unsigned char *tail = NULL;
    answered->call = *call;
    answered->text_bytes = (uint16_t)text.len;
    tail = bank_ask_emit_bank_answered_requests(out, answered, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void bank_ask_closing(const call_request *call, uint8_t outcome, core_str_t text, ev_out *out) {
    bank_answered_card card = {.outcome = outcome};
    bank_answered_requests requests = {.outcome = outcome};
    if (bank_ask_answers_card(call->ticket.tool)) {
        bank_ask_card_text(call, &card, text, out);
        return;
    }
    bank_ask_requests_text(call, &requests, text, out);
}

void bank_ask_answer_card(const bank_ask_run *run, bank_answered_card *answered) {
    bank_ask_card_text(run->call, answered, (core_str_t){NULL, 0}, run->out);
}

void bank_ask_answer_requests(const bank_ask_run *run, bank_answered_requests *answered, core_str_t text) {
    bank_ask_requests_text(run->call, answered, text, run->out);
}

bool bank_ask_refused(const bank_ask_run *run) {
    if (!args_failing(run->reader)) return false;
    bank_ask_closing(run->call, BANK_OUTCOME_BAD_ARGUMENTS, core_buf_str(run->reader->text), run->out);
    return true;
}

void bank_ask_known(const bank_ask_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    (void)args_known(run->reader, &keys);
}

static bool bank_ask_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool bank_ask_envelope_holds(const call_request *call) {
    if (!bank_ask_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool bank_ask_books_held(const bank_ask_books *books) {
    if (books->bank == NULL || books->invoices == NULL) return false;
    return books->ledger != NULL && books->wallet != NULL;
}

static bool bank_ask_open(bank_ask_work *work, const call_request *call, const ev_view *view,
                          bank_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= BANK_TOOLS || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static void bank_ask_clock(bank_ask_run *run, int64_t time_us) {
    int64_t seconds = time_us == INT64_MIN ? 0 : time_us / BANK_ASK_MICROSECONDS;
    run->today = eutime_local_day(seconds, BANK_ASK_UTC_OFFSET_S);
    run->tonight = eutime_night(seconds, BANK_ASK_UTC_OFFSET_S);
}

static void bank_ask_books_of(const ev_view *view, bank_ask_books *books) {
    books->bank = bank_ask_read_bank(view);
    books->invoices = bank_ask_read_invoices(view);
    books->ledger = bank_ask_read_ledger(view);
    books->wallet = bank_ask_read_wallet(view);
}

void bank_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    bank_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    bank_ask_work work;
    bank_ask_books books;
    bank_ask_run run = {.call = event, .reader = &work.reader, .books = &books, .out = out};
    if (!bank_ask_envelope_holds(event)) return;
    bank_ask_books_of(view, &books);
    bank_ask_clock(&run, head->time_us);
    if (!bank_ask_books_held(&books) || scratch == NULL || scratch_bytes < sizeof *scratch ||
        !bank_ask_open(&work, event, view, scratch)) {
        bank_ask_closing(event, BANK_OUTCOME_BROKEN, core_str_from_cstr(bank_ask_internal_failure), out);
        return;
    }
    bank_ask_tools[event->ticket.tool](&run);
}
