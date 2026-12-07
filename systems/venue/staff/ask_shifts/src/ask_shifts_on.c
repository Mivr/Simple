#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

typedef void (*ask_shifts_fn)(const ask_shifts_run *run);

static const ask_shifts_fn ask_shifts_tools[ASK_SHIFTS_TOOLS] = {
    ask_shifts_list_shifts,         ask_shifts_my_shifts,          ask_shifts_assign_shift, ask_shifts_unassign_shift,
    ask_shifts_add_shift,           ask_shifts_remove_shift,       ask_shifts_list_default_shifts,
    ask_shifts_set_default_shifts,  ask_shifts_list_positions,     ask_shifts_set_position};

static const char ask_shifts_internal_failure[] = "the staff data is not available";

typedef struct ask_shifts_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} ask_shifts_work;

void ask_shifts_answer(const staff_answered_shifts *answered, core_str_t text, ev_out *out) {
    staff_answered_shifts fixed = *answered;
    unsigned char *tail = NULL;
    fixed.text_bytes = (uint16_t)text.len;
    tail = ask_shifts_emit_staff_answered_shifts(out, &fixed, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void ask_shifts_broken(const call_request *call, ev_out *out) {
    staff_answered_shifts answered = {.call = *call, .outcome = STAFF_OUTCOME_REFUSED};
    ask_shifts_answer(&answered, core_str_from_cstr(ask_shifts_internal_failure), out);
}

void ask_shifts_refuse(const ask_shifts_run *run) {
    staff_answered_shifts answered = {.call = *run->call, .outcome = STAFF_OUTCOME_BAD_ARGUMENTS};
    ask_shifts_answer(&answered, core_buf_str(run->reader->text), run->out);
}

void ask_shifts_read(const ask_shifts_run *run, staff_answered_shifts *answered) {
    answered->call = *run->call;
    answered->outcome = STAFF_OUTCOME_READ;
    ask_shifts_answer(answered, (core_str_t){NULL, 0}, run->out);
}

bool ask_shifts_begin(const ask_shifts_run *run, const args_keys *keys) {
    if (args_known(run->reader, keys)) return true;
    ask_shifts_refuse(run);
    return false;
}

bool ask_shifts_refused(const ask_shifts_run *run) {
    if (!args_failing(run->reader)) return false;
    ask_shifts_refuse(run);
    return true;
}

static bool ask_shifts_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool ask_shifts_envelope_holds(const call_request *call) {
    if (!ask_shifts_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool ask_shifts_labours(const call_request *call) {
    return call->ticket.tool >= ASK_SHIFTS_LABOUR_FIRST && call->ticket.tool < STAFF_TOOL_COUNT;
}

static bool ask_shifts_open(ask_shifts_work *work, const call_request *call, const ev_view *view,
                            ask_shifts_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= ASK_SHIFTS_TOOLS || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static bool ask_shifts_ready(const ask_shifts_run *run, uint32_t scratch_bytes) {
    if (run->state.roster == NULL || run->state.calendar == NULL || run->people == NULL) return false;
    return run->scratch != NULL && scratch_bytes >= sizeof *run->scratch;
}

void ask_shifts_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    ask_shifts_work work;
    ask_shifts_run run = {.call = event, .reader = &work.reader,
                          .state = {.roster = ask_shifts_read_roster(view), .calendar = ask_shifts_read_calendar(view)},
                          .people = ask_shifts_read_people(view), .scratch = ev_scratch(out, &scratch_bytes),
                          .out = out};
    (void)head;
    if (!ask_shifts_envelope_holds(event) || ask_shifts_labours(event)) return;
    if (!ask_shifts_ready(&run, scratch_bytes) || !ask_shifts_open(&work, event, view, run.scratch)) {
        ask_shifts_broken(event, out);
        return;
    }
    ask_shifts_tools[event->ticket.tool](&run);
}
