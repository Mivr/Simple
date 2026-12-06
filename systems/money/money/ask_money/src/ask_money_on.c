#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/ask_money/src/ask_money_glue.h"

typedef void (*ask_money_fn)(const ask_money_run *run);

static const ask_money_fn ask_money_tools[MONEY_TOOLS_OF_MONEY] = {ask_money_get, ask_money_list, ask_money_set};

static const char ask_money_internal_failure[] = "the money data is not available.";

typedef struct ask_money_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} ask_money_work;

static void ask_money_answer(const money_answered_money *answered, core_str_t text, ev_out *out) {
    money_answered_money fixed = *answered;
    unsigned char *tail = NULL;
    fixed.text_bytes = (uint16_t)text.len;
    tail = ask_money_emit_money_answered_money(out, &fixed, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void ask_money_broken(const call_request *call, ev_out *out) {
    money_answered_money answered = {.call = *call, .outcome = MONEY_OUTCOME_BROKEN};
    ask_money_answer(&answered, core_str_from_cstr(ask_money_internal_failure), out);
}

bool ask_money_refused(const ask_money_run *run) {
    money_answered_money answered = {.call = *run->call, .outcome = MONEY_OUTCOME_BAD_ARGUMENTS};
    if (!args_failing(run->reader)) return false;
    ask_money_answer(&answered, core_buf_str(run->reader->text), run->out);
    return true;
}

void ask_money_close(const ask_money_run *run, money_answered_money *answered) {
    if (ask_money_refused(run)) return;
    answered->call = *run->call;
    answered->outcome = MONEY_OUTCOME_READ;
    ask_money_answer(answered, (core_str_t){NULL, 0}, run->out);
}

void ask_money_known(const ask_money_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_KEEP_CONTROL, .before = "unknown argument: ",
                      .after = "."};
    (void)args_known(run->reader, &keys);
}

static bool ask_money_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool ask_money_envelope_holds(const call_request *call) {
    if (!ask_money_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool ask_money_for_cash(const call_request *call) {
    return call->ticket.tool >= MONEY_TOOLS_OF_MONEY && call->ticket.tool < MONEY_TOOLS;
}

static bool ask_money_open(ask_money_work *work, const call_request *call, const ev_view *view,
                           ask_money_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= MONEY_TOOLS_OF_MONEY || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

void ask_money_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    ask_money_scratch *scratch = ev_scratch(out, &scratch_bytes);
    ask_money_work work;
    ask_money_run run = {.call = event, .reader = &work.reader, .venue = ask_money_read_venue(view), .out = out};
    (void)head;
    if (!ask_money_envelope_holds(event) || ask_money_for_cash(event)) return;
    if (run.venue == NULL || scratch == NULL || scratch_bytes < sizeof *scratch ||
        !ask_money_open(&work, event, view, scratch)) {
        ask_money_broken(event, out);
        return;
    }
    ask_money_tools[event->ticket.tool](&run);
}
