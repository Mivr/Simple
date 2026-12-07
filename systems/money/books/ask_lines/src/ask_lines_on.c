#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/ask_lines/src/ask_lines_glue.h"

typedef void (*ask_lines_tool)(const ask_lines_run *run);

static const ask_lines_tool ask_lines_tools[ASK_LINES_TOOLS] = {ask_lines_accounts, ask_lines_set_account,
                                                                ask_lines_submit_statement, ask_lines_submit_lines,
                                                                ask_lines_lines};

static const char ask_lines_internal_failure[] = "the bank books are not available.";

typedef struct ask_lines_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} ask_lines_work;

static void ask_lines_emit_answer(const call_request *call, const books_answered *answered, core_str_t text,
                                  ev_out *out) {
    books_answered fixed = *answered;
    unsigned char *tail = NULL;
    fixed.call = *call;
    fixed.text_bytes = (uint16_t)text.len;
    tail = ask_lines_emit_books_answered_lines(out, &fixed, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void ask_lines_broken(const call_request *call, ev_out *out) {
    books_answered answered = {.outcome = BOOKS_OUTCOME_BROKEN};
    ask_lines_emit_answer(call, &answered, core_str_from_cstr(ask_lines_internal_failure), out);
}

void ask_lines_answer(const ask_lines_run *run, books_answered *answered, core_str_t text) {
    ask_lines_emit_answer(run->call, answered, text, run->out);
}

bool ask_lines_refused(const ask_lines_run *run) {
    books_answered answered = {.outcome = BOOKS_OUTCOME_BAD_ARGUMENTS};
    core_str_t text = core_buf_str(run->reader->text);
    if (!args_failing(run->reader)) return false;
    if (text.len == 0u) {
        ask_lines_broken(run->call, run->out);
        return true;
    }
    ask_lines_emit_answer(run->call, &answered, text, run->out);
    return true;
}

const args_keys *ask_lines_keys_of(const char *const *names, uint8_t count, args_keys *keys) {
    *keys = (args_keys){.names = names, .count = count, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                        .after = "."};
    return keys;
}

void ask_lines_known(const ask_lines_run *run, const char *const *names, uint8_t count) {
    args_keys keys;
    (void)args_known(run->reader, ask_lines_keys_of(names, count, &keys));
}

static bool ask_lines_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool ask_lines_envelope_holds(const call_request *call) {
    if (!ask_lines_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool ask_lines_for_another_group(const call_request *call) {
    return call->ticket.tool >= ASK_LINES_TOOLS && call->ticket.tool < BOOKS_TOOLS;
}

static bool ask_lines_open(ask_lines_work *work, const call_request *call, const ev_view *view,
                           ask_lines_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= ASK_LINES_TOOLS || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static int32_t ask_lines_today(int64_t time_us) {
    int64_t seconds = time_us == INT64_MIN ? 0 : time_us / ASK_LINES_MICROSECONDS;
    return eutime_local_day(seconds, ASK_LINES_UTC_OFFSET_S);
}

void ask_lines_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    ask_lines_scratch *scratch = ev_scratch(out, &scratch_bytes);
    ask_lines_work work;
    ask_lines_books books = {.book = ask_lines_read_book(view), .invoices = ask_lines_read_invoices(view)};
    ask_lines_run run = {.call = event, .reader = &work.reader, .books = &books, .scratch = scratch, .out = out,
                         .today = ask_lines_today(head->time_us)};
    if (!ask_lines_envelope_holds(event) || ask_lines_for_another_group(event)) return;
    if (books.book == NULL || books.invoices == NULL || scratch == NULL || scratch_bytes < sizeof *scratch ||
        !ask_lines_open(&work, event, view, scratch)) {
        ask_lines_broken(event, out);
        return;
    }
    ask_lines_tools[event->ticket.tool](&run);
}
