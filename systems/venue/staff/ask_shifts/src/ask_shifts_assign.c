#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

static const char *const ask_shifts_assign_names[] = {"event_id",   "date",     "position",  "slot", "person",
                                                      "start_time", "end_time", "pay_cents", "note"};

static const args_keys ask_shifts_assign_keys = {
    .names = ask_shifts_assign_names, .count = 9, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument ",
    .after = "; the arguments are event_id, date, position, slot, person, start_time, end_time, pay_cents, note"};

static const char *const ask_shifts_unassign_names[] = {"event_id", "date", "person", "position", "slot"};

static const args_keys ask_shifts_unassign_keys = {
    .names = ask_shifts_unassign_names, .count = 5, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument ",
    .after = "; the arguments are event_id, date, person, position, slot"};

static void ask_shifts_default_slot(const ask_shifts_run *run, size_t count, ask_shifts_shift_args *args) {
    const shifts_shift *held = ask_shifts_held(run, count, args->person);
    if (held != NULL && held->position == args->position) {
        args->slot = held->slot;
        return;
    }
    args->slot = ask_shifts_open_slot(run, count, args->position, false);
    if (args->slot != 0u) return;
    if (held != NULL) {
        ask_shifts_twice(run, held, args->person);
    } else {
        ask_shifts_no_open(run, args->position);
    }
}

static void ask_shifts_current(const ask_shifts_run *run, size_t count, ask_shifts_shift_args *args) {
    const shifts_shift *current = ask_shifts_find(run, count, args->position, args->slot);
    if (current == NULL) return;
    args->current_start = current->start_offset;
    args->current_end = current->end_offset;
}

void ask_shifts_assign_shift(const ask_shifts_run *run) {
    ask_shifts_shift_args args;
    size_t count = 0;
    memset(&args, 0, sizeof args);
    if (!ask_shifts_begin(run, &ask_shifts_assign_keys)) return;
    ask_shifts_event(run, &args.event);
    ask_shifts_position(run, true, &args.position);
    ask_shifts_slot(run, &args.slot);
    ask_shifts_person(run, true, &args.person);
    ask_shifts_extras_of(run, &args.extras);
    if (ask_shifts_refused(run)) return;
    count = ask_shifts_view(run, &args.event);
    if (args.slot == 0u) ask_shifts_default_slot(run, count, &args);
    ask_shifts_current(run, count, &args);
    ask_shifts_send_shift(run, STAFF_SHIFTS_ASSIGN, &args);
}

static void ask_shifts_has_none(const ask_shifts_run *run, uint32_t person) {
    core_buf_t *text = ask_shifts_failure(run);
    if (text == NULL) return;
    ask_shifts_put_who(run, text, person);
    ask_shifts_put(text, " has no shift on this event");
}

static void ask_shifts_person_key(const ask_shifts_run *run, ask_shifts_shift_args *args) {
    size_t count = ask_shifts_view(run, &args->event);
    const shifts_shift *held = ask_shifts_held(run, count, args->person);
    if (held == NULL) {
        ask_shifts_has_none(run, args->person);
        return;
    }
    args->position = held->position;
    args->slot = held->slot;
}

static void ask_shifts_unassign_key(const ask_shifts_run *run, bool by_key, ask_shifts_shift_args *args) {
    if (args->person != 0u && !by_key) {
        ask_shifts_person_key(run, args);
    } else if (args->person != 0u || args->position == 0u) {
        args_fail(run->reader, "give person, or position and slot");
    } else if (args->slot == 0u) {
        args_fail(run->reader, "give slot with position");
    }
}

void ask_shifts_unassign_shift(const ask_shifts_run *run) {
    ask_shifts_shift_args args;
    bool by_key = false;
    memset(&args, 0, sizeof args);
    if (!ask_shifts_begin(run, &ask_shifts_unassign_keys)) return;
    by_key = ask_shifts_given(run, "position") || ask_shifts_given(run, "slot");
    ask_shifts_event(run, &args.event);
    ask_shifts_person(run, false, &args.person);
    ask_shifts_position(run, false, &args.position);
    ask_shifts_slot(run, &args.slot);
    if (!args_failing(run->reader)) ask_shifts_unassign_key(run, by_key, &args);
    if (ask_shifts_refused(run)) return;
    ask_shifts_send_key(run, STAFF_SHIFTS_UNASSIGN, &args);
}
