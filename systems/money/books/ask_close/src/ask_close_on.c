#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/ask_close/src/ask_close_glue.h"

enum { ASK_CLOSE_UTC_OFFSET_S = 7200 };

static const int64_t ask_close_microseconds = 1000000;
static const int64_t ask_close_first_second = 946684800;
static const int64_t ask_close_end_second = 4102444800;

static const char ask_close_failure[] = "the month-end tools are not available.";

typedef void (*ask_close_tool)(const ask_close_run *run);

static const ask_close_tool ask_close_tools[ASK_CLOSE_LAST_TOOL - ASK_CLOSE_FIRST_TOOL + 1] = {
    ask_close_status, ask_close_confirm, ask_close_devices, ask_close_set_device, ask_close_report, ask_close_fiscal,
    ask_close_class,  ask_close_pnl,     ask_close_export,  ask_close_close,      ask_close_reopen};

static const uint16_t ask_close_answer_kinds[ASK_CLOSE_LAST_TOOL - ASK_CLOSE_FIRST_TOOL + 1] = {
    BOOKS_ANSWERED_STATUS,  BOOKS_ANSWERED_STATUS,  BOOKS_ANSWERED_DEVICES, BOOKS_ANSWERED_DEVICES,
    BOOKS_ANSWERED_DEVICES, BOOKS_ANSWERED_DEVICES, BOOKS_ANSWERED_PNL,     BOOKS_ANSWERED_PNL,
    BOOKS_ANSWERED_EXPORT,  BOOKS_ANSWERED_STATUS,  BOOKS_ANSWERED_STATUS};

typedef struct ask_close_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} ask_close_work;

static unsigned char *ask_close_reserve(ev_out *out, uint16_t tool, const books_answered *answered) {
    uint16_t kind = ask_close_answer_kinds[tool - ASK_CLOSE_FIRST_TOOL];
    if (kind == BOOKS_ANSWERED_STATUS) return ask_close_emit_books_answered_status(out, answered, answered->text_bytes);
    if (kind == BOOKS_ANSWERED_PNL) return ask_close_emit_books_answered_pnl(out, answered, answered->text_bytes);
    if (kind == BOOKS_ANSWERED_EXPORT) return ask_close_emit_books_answered_export(out, answered, answered->text_bytes);
    return ask_close_emit_books_answered_devices(out, answered, answered->text_bytes);
}

static void ask_close_closing(const call_request *call, books_answered *answered, core_str_t text, ev_out *out) {
    unsigned char *tail = NULL;
    answered->call = *call;
    answered->text_bytes = (uint16_t)text.len;
    tail = ask_close_reserve(out, call->ticket.tool, answered);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void ask_close_broken(const call_request *call, ev_out *out) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = BOOKS_OUTCOME_BROKEN;
    ask_close_closing(call, &answered, core_str_from_cstr(ask_close_failure), out);
}

void ask_close_answer(const ask_close_run *run, books_answered *answered, core_str_t text) {
    ask_close_closing(run->call, answered, text, run->out);
}

bool ask_close_settled(const ask_close_run *run) {
    books_answered answered;
    core_str_t text = core_buf_str(run->reader->text);
    if (!args_failing(run->reader)) return false;
    if (text.len == 0u) {
        ask_close_broken(run->call, run->out);
        return true;
    }
    memset(&answered, 0, sizeof answered);
    answered.outcome = BOOKS_OUTCOME_BAD_ARGUMENTS;
    ask_close_answer(run, &answered, text);
    return true;
}

bool ask_close_keys(const ask_close_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    return args_known(run->reader, &keys);
}

void ask_close_fail_number(const ask_close_run *run, const char *before, uint64_t number, const char *after) {
    if (args_failing(run->reader)) return;
    args_fail(run->reader, before);
    core_buf_put_u64(run->reader->text, number);
    core_buf_put_str(run->reader->text, core_str_from_cstr(after));
}

static bool ask_close_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool ask_close_envelope_holds(const call_request *call) {
    if (!ask_close_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    if (call->address.slot < 1u || call->address.slot > CALL_SLOT_MAX) return false;
    return call->ticket.tool >= ASK_CLOSE_FIRST_TOOL && call->ticket.tool <= ASK_CLOSE_LAST_TOOL;
}

static ask_close_inputs ask_close_reads_of(const ev_view *view) {
    ask_close_inputs reads = {.months = ask_close_read_months(view), .book = ask_close_read_book(view),
                              .fiscal = ask_close_read_fiscal(view), .invoices = ask_close_read_invoices(view)};
    return reads;
}

static bool ask_close_all_read(const ask_close_inputs *reads) {
    return reads->months != NULL && reads->book != NULL && reads->fiscal != NULL && reads->invoices != NULL;
}

static bool ask_close_open(ask_close_work *work, const call_request *call, const ev_view *view, ev_out *out) {
    uint32_t scratch_bytes = 0;
    uint32_t tail_bytes = 0;
    ask_close_scratch *scratch = ev_scratch(out, &scratch_bytes);
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (scratch == NULL || scratch_bytes < sizeof *scratch || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static int32_t ask_close_today(const ev_head *head) {
    int64_t seconds = ev_time_known(head) ? head->time_us / ask_close_microseconds : 0;
    int32_t day = 0;
    if (seconds < ask_close_first_second) return BOOKS_DAY_MIN;
    if (seconds >= ask_close_end_second) return BOOKS_DAY_MAX;
    day = eutime_local_day(seconds, ASK_CLOSE_UTC_OFFSET_S);
    return day > BOOKS_DAY_MAX ? BOOKS_DAY_MAX : day;
}

void ask_close_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    ask_close_inputs reads = ask_close_reads_of(view);
    ask_close_work work;
    ask_close_run run = {.call = event, .reader = &work.reader, .reads = &reads, .out = out};
    if (!ask_close_envelope_holds(event)) return;
    if (!ask_close_all_read(&reads) || !ask_close_open(&work, event, view, out)) {
        ask_close_broken(event, out);
        return;
    }
    work.reader.today = ask_close_today(head);
    ask_close_tools[event->ticket.tool - ASK_CLOSE_FIRST_TOOL](&run);
}
