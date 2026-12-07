#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

typedef void (*ask_cash_tool)(ask_cash_run *run);

static const ask_cash_tool ask_cash_tools[ASK_CASH_TOOLS] = {ask_cash_list, ask_cash_balance, ask_cash_summary,
                                                             ask_cash_counts, ask_cash_add, ask_cash_void,
                                                             ask_cash_count, ask_cash_till};

static const char ask_cash_internal_failure[] = "the cash ledger is not available.";

typedef struct ask_cash_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} ask_cash_work;

static bool ask_cash_writes(const call_request *call) {
    return call->ticket.tool >= ASK_CASH_FIRST_WRITE;
}

static void ask_cash_books_answer(const call_request *call, money_answered_cash_books *answered, core_str_t text,
                                  ev_out *out) {
    unsigned char *tail = NULL;
    answered->call = *call;
    answered->text_bytes = (uint16_t)text.len;
    tail = ask_cash_emit_money_answered_cash_books(out, answered, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void ask_cash_write_answer(const call_request *call, money_answered_cash_write *answered, core_str_t text,
                                  ev_out *out) {
    unsigned char *tail = NULL;
    answered->call = *call;
    answered->text_bytes = (uint16_t)text.len;
    tail = ask_cash_emit_money_answered_cash_write(out, answered, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void ask_cash_broken(const call_request *call, ev_out *out) {
    core_str_t text = core_str_from_cstr(ask_cash_internal_failure);
    money_answered_cash_books books = {.outcome = MONEY_BOOKS_BROKEN};
    money_answered_cash_write write = {.outcome = MONEY_WRITE_BROKEN};
    if (ask_cash_writes(call)) {
        ask_cash_write_answer(call, &write, text, out);
        return;
    }
    ask_cash_books_answer(call, &books, text, out);
}

void ask_cash_refuse(const ask_cash_run *run) {
    core_str_t text = core_buf_str(run->text);
    money_answered_cash_books books = {.outcome = MONEY_BOOKS_BAD_ARGUMENTS};
    money_answered_cash_write write = {.outcome = MONEY_WRITE_BAD_ARGUMENTS};
    if (ask_cash_writes(run->call)) {
        ask_cash_write_answer(run->call, &write, text, run->out);
        return;
    }
    ask_cash_books_answer(run->call, &books, text, run->out);
}

void ask_cash_read(const ask_cash_run *run, money_answered_cash_books *answered) {
    answered->outcome = MONEY_BOOKS_READ;
    ask_cash_books_answer(run->call, answered, (core_str_t){NULL, 0}, run->out);
}

void ask_cash_not_booked(const ask_cash_run *run, money_answered_cash_write *answered) {
    answered->outcome = MONEY_WRITE_NOT_BOOKED;
    ask_cash_write_answer(run->call, answered, core_buf_str(run->text), run->out);
}

static bool ask_cash_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool ask_cash_envelope_holds(const call_request *call) {
    if (!ask_cash_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool ask_cash_ours(const call_request *call) {
    return call->ticket.tool >= ASK_CASH_FIRST_TOOL && call->ticket.tool < MONEY_TOOLS;
}

static bool ask_cash_open(ask_cash_work *work, const call_request *call, const ev_view *view,
                          ask_cash_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static int64_t ask_cash_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / ASK_CASH_MICROSECONDS;
}

static void ask_cash_begin(ask_cash_run *run, const ev_view *view, const ev_head *head, ev_out *out) {
    memset(run, 0, sizeof *run);
    run->ledger = ask_cash_read_ledger_shared(view);
    run->sales = ask_cash_read_sales_shared(view);
    run->out = out;
    run->now_utc = ask_cash_seconds_of(head->time_us);
    run->tonight = eutime_night(run->now_utc, ASK_CASH_UTC_OFFSET_S);
    ask_cash_put_late(run);
}

void ask_cash_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    ask_cash_scratch *scratch = ev_scratch(out, &scratch_bytes);
    ask_cash_work work;
    ask_cash_run run;
    if (!ask_cash_envelope_holds(event) || !ask_cash_ours(event)) return;
    ask_cash_begin(&run, view, head, out);
    run.call = event;
    if (run.ledger == NULL || run.sales == NULL || scratch == NULL || scratch_bytes < sizeof *scratch ||
        !ask_cash_open(&work, event, view, scratch)) {
        ask_cash_broken(event, out);
        return;
    }
    run.reader = &work.reader;
    run.text = &work.text;
    ask_cash_tools[event->ticket.tool - ASK_CASH_FIRST_TOOL](&run);
}
