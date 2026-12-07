#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/ask_match/src/ask_match_glue.h"

enum { ASK_MATCH_UTC_OFFSET_S = 7200 };

static const int64_t ask_match_microseconds = 1000000;
static const int64_t ask_match_first_second = 946684800;
static const int64_t ask_match_end_second = 4102444800;

typedef void (*ask_match_tool)(const ask_match_run *run);

static const ask_match_tool ask_match_tools[ASK_MATCH_LAST_TOOL - ASK_MATCH_FIRST_TOOL + 1] = {
    ask_match_suggest, ask_match_apply, ask_match_match, ask_match_unmatch, ask_match_void};

static const char ask_match_books_failure[] = "the bank books are not available.";
static const char ask_match_matching_failure[] = "matching is not available yet.";

typedef struct ask_match_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} ask_match_work;

void ask_match_commit(ev_out *out, unsigned char *tail, const void *bytes, uint32_t length) {
    if (tail == NULL) return;
    if (length > 0u) memcpy(tail, bytes, length);
    ev_commit(out);
}

static void ask_match_closing(const call_request *call, uint8_t outcome, core_str_t text, ev_out *out) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = *call;
    answered.outcome = outcome;
    answered.text_bytes = (uint16_t)text.len;
    ask_match_commit(out, ask_match_emit_books_answered_match(out, &answered, (uint32_t)text.len), text.ptr,
                     (uint32_t)text.len);
}

static void ask_match_broken(const call_request *call, const char *text, ev_out *out) {
    ask_match_closing(call, BOOKS_OUTCOME_BROKEN, core_str_from_cstr(text), out);
}

bool ask_match_settled(const ask_match_run *run) {
    core_str_t text = core_buf_str(run->reader->text);
    if (!args_failing(run->reader)) return false;
    if (text.len > 0u) {
        ask_match_closing(run->call, BOOKS_OUTCOME_BAD_ARGUMENTS, text, run->out);
        return true;
    }
    ask_match_broken(run->call, ask_match_books_failure, run->out);
    return true;
}

static bool ask_match_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool ask_match_envelope_holds(const call_request *call) {
    if (!ask_match_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool ask_match_owned(const call_request *call) {
    return call->ticket.tool >= ASK_MATCH_FIRST_TOOL && call->ticket.tool <= ASK_MATCH_LAST_TOOL;
}

static ask_match_inputs ask_match_reads_of(const ev_view *view) {
    ask_match_inputs reads = {.book = ask_match_read_book(view), .matches = ask_match_read_matches(view),
                             .ledger = ask_match_read_ledger(view), .invoices = ask_match_read_invoices(view),
                             .bank = ask_match_read_bank(view), .venue = ask_match_read_venue(view)};
    return reads;
}

static const char *ask_match_missing(const ask_match_inputs *reads, uint16_t tool) {
    if (reads->book == NULL) return ask_match_books_failure;
    if (tool == ASK_MATCH_VOID) return NULL;
    if (reads->matches == NULL || reads->ledger == NULL || reads->invoices == NULL) return ask_match_matching_failure;
    if (reads->bank == NULL || reads->venue == NULL) return ask_match_matching_failure;
    return NULL;
}

static bool ask_match_open(ask_match_work *work, const call_request *call, const ev_view *view, ev_out *out) {
    uint32_t scratch_bytes = 0;
    uint32_t tail_bytes = 0;
    ask_match_scratch *scratch = ev_scratch(out, &scratch_bytes);
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (scratch == NULL || scratch_bytes < sizeof *scratch || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static int32_t ask_match_today(const ev_head *head) {
    int64_t seconds = ev_time_known(head) ? head->time_us / ask_match_microseconds : 0;
    int32_t day = 0;
    if (seconds < ask_match_first_second) return BOOKS_DAY_MIN;
    if (seconds >= ask_match_end_second) return BOOKS_DAY_MAX;
    day = eutime_local_day(seconds, ASK_MATCH_UTC_OFFSET_S);
    return day > BOOKS_DAY_MAX ? BOOKS_DAY_MAX : day;
}

void ask_match_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    ask_match_inputs reads = ask_match_reads_of(view);
    ask_match_work work;
    ask_match_run run = {.call = event, .reader = &work.reader, .reads = &reads, .today = ask_match_today(head),
                         .out = out};
    const char *missing = ask_match_missing(&reads, event->ticket.tool);
    if (!ask_match_envelope_holds(event) || !ask_match_owned(event)) return;
    if (missing != NULL) {
        ask_match_broken(event, missing, out);
        return;
    }
    if (!ask_match_open(&work, event, view, out)) {
        ask_match_broken(event, ask_match_books_failure, out);
        return;
    }
    ask_match_tools[event->ticket.tool - ASK_MATCH_FIRST_TOOL](&run);
}
