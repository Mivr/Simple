#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

typedef void (*ask_labour_fn)(const ask_labour_run *run);

static const ask_labour_fn ask_labour_tools[ASK_LABOUR_TOOLS] = {
    ask_labour_list_contracts, ask_labour_set_contract,     ask_labour_set_role, ask_labour_labour_report,
    ask_labour_coverage,       ask_labour_approve_schedule, ask_labour_export};

static const char ask_labour_internal_failure[] = "the labour tools are not available.";

enum { ASK_LABOUR_MICROSECONDS = 1000000 };

typedef struct ask_labour_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} ask_labour_work;

static bool ask_labour_reports(uint16_t tool) {
    return tool == STAFF_TOOL_GET_LABOUR_REPORT || tool == STAFF_TOOL_GET_STAFF_COVERAGE;
}

static void ask_labour_send_report(const staff_answered_report *answered, core_str_t text, ev_out *out) {
    staff_answered_report fixed = *answered;
    unsigned char *tail = NULL;
    fixed.text_bytes = (uint16_t)text.len;
    tail = ask_labour_emit_staff_answered_report(out, &fixed, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void ask_labour_send_records(const staff_answered_records *answered, core_str_t text, ev_out *out) {
    staff_answered_records fixed = *answered;
    unsigned char *tail = NULL;
    fixed.text_bytes = (uint16_t)text.len;
    tail = ask_labour_emit_staff_answered_records(out, &fixed, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void ask_labour_say(const call_request *call, uint8_t outcome, core_str_t text, ev_out *out) {
    if (ask_labour_reports(call->ticket.tool)) {
        staff_answered_report answered = {.call = *call, .outcome = outcome};
        ask_labour_send_report(&answered, text, out);
        return;
    }
    staff_answered_records answered = {.call = *call, .outcome = outcome};
    ask_labour_send_records(&answered, text, out);
}

void ask_labour_records(const ask_labour_run *run, const staff_answered_records *answered) {
    staff_answered_records fixed = *answered;
    fixed.call = *run->call;
    ask_labour_send_records(&fixed, (core_str_t){NULL, 0}, run->out);
}

void ask_labour_report(const ask_labour_run *run, const staff_answered_report *answered) {
    staff_answered_report fixed = *answered;
    fixed.call = *run->call;
    fixed.outcome = STAFF_OUTCOME_READ;
    ask_labour_send_report(&fixed, (core_str_t){NULL, 0}, run->out);
}

void ask_labour_broken(const ask_labour_run *run) {
    ask_labour_say(run->call, STAFF_OUTCOME_REFUSED, core_str_from_cstr(ask_labour_internal_failure), run->out);
}

bool ask_labour_refused(const ask_labour_run *run) {
    if (!args_failing(run->reader)) return false;
    ask_labour_say(run->call, STAFF_OUTCOME_BAD_ARGUMENTS, core_buf_str(run->reader->text), run->out);
    return true;
}

bool ask_labour_begin(const ask_labour_run *run, const args_keys *keys) {
    if (args_known(run->reader, keys)) return true;
    return !ask_labour_refused(run);
}

static bool ask_labour_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool ask_labour_envelope_holds(const call_request *call) {
    if (!ask_labour_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool ask_labour_mine(const call_request *call) {
    return call->ticket.tool >= ASK_LABOUR_FIRST && call->ticket.tool < ASK_LABOUR_FIRST + ASK_LABOUR_TOOLS;
}

static bool ask_labour_open(ask_labour_work *work, const call_request *call, const ev_view *view,
                            ask_labour_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static bool ask_labour_ready(const ask_labour_run *run, const ask_labour_scratch *scratch, uint32_t scratch_bytes) {
    if (run->book == NULL || run->state.roster == NULL || run->state.calendar == NULL) return false;
    return run->people != NULL && scratch != NULL && scratch_bytes >= sizeof *scratch;
}

static int64_t ask_labour_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / ASK_LABOUR_MICROSECONDS;
}

void ask_labour_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    ask_labour_work work;
    ask_labour_scratch *scratch = ev_scratch(out, &scratch_bytes);
    ask_labour_run run = {.call = event, .reader = &work.reader, .book = ask_labour_read_book(view),
                          .state = {.roster = ask_labour_read_roster(view), .calendar = ask_labour_read_calendar(view)},
                          .people = ask_labour_read_people(view), .arena = &work.arena, .out = out,
                          .now_s = ask_labour_seconds_of(head->time_us)};
    if (!ask_labour_envelope_holds(event) || !ask_labour_mine(event)) return;
    if (!ask_labour_ready(&run, scratch, scratch_bytes) || !ask_labour_open(&work, event, view, scratch)) {
        ask_labour_broken(&run);
        return;
    }
    ask_labour_tools[event->ticket.tool - ASK_LABOUR_FIRST](&run);
}
