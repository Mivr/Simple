#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/assign/src/assign_glue.h"

static bool leaves_tombstone(const shifts_scope *scope, const shifts_item *item) {
    return scope->state == SHIFTS_STATE_PLANNED && item->source == SHIFTS_FROM_DEFAULTS;
}

static uint8_t tombstone_problem(const assign_key_run *run) {
    shifts_place place = {run->key->position, run->key->slot};
    if (shifts_row_index(run->scope.entry, place) != SHIFTS_NOT_FOUND) return 0;
    return shifts_room_problem(&run->scope);
}

static shifts_row buried_row(const assign_key_run *run, const shifts_item *item) {
    shifts_row row = shifts_row_for(&run->scope, item);
    row.flags = (uint8_t)((row.flags & ~STAFF_ROW_ADDED) | STAFF_ROW_REMOVED);
    row.person = 0;
    return row;
}

static bool bury_default(ev_out *out, const assign_key_run *run, const shifts_item *item) {
    shifts_row row = buried_row(run, item);
    return assign_emit_row(out, run->key->event, &row);
}

static uint8_t unfit_problem(const assign_key_run *run, const shifts_item *item) {
    shifts_row row = buried_row(run, item);
    bool fits = leaves_tombstone(&run->scope, item) ? assign_row_fits(&row)
                                                    : assign_place_fits(run->key->position, run->key->slot);
    return fits ? 0 : STAFF_SHIFT_REASON_MALFORMED;
}

static bool drop_row(ev_out *out, const assign_key_run *run) {
    staff_row_drop fact = {.position = run->key->position, .slot = run->key->slot};
    memcpy(fact.event, run->key->event, STAFF_ID_BYTES);
    return assign_emit_row_dropped(out, &fact);
}

static assign_problem remove_problem(assign_key_run *run, shifts_item *item) {
    assign_problem problem = assign_key_problem(run, item);
    if (problem.reason == 0 && item->person != 0) {
        problem.reason = STAFF_SHIFT_REASON_TAKEN;
        problem.person = item->person;
    }
    if (problem.reason == 0 && leaves_tombstone(&run->scope, item)) problem.reason = tombstone_problem(run);
    if (problem.reason == 0) problem.reason = unfit_problem(run, item);
    return problem;
}

void assign_on_remove(const ev_view *view, const ev_head *head, const staff_shift_key *event, ev_out *out) {
    assign_key_run run;
    shifts_item item;
    assign_problem problem;
    assign_result result = {.outcome = STAFF_OUTCOME_CHANGED};
    bool emitted;
    (void)head;
    if (!assign_key_open(&run, view, event, STAFF_SHIFT_COMMAND_REMOVE)) return;
    problem = remove_problem(&run, &item);
    if (problem.reason != 0) {
        (void)assign_refuse(out, &run.request, &problem);
        return;
    }
    emitted = leaves_tombstone(&run.scope, &item) ? bury_default(out, &run, &item) : drop_row(out, &run);
    result.place = (assign_problem){.position = event->position, .slot = event->slot};
    if (emitted) (void)assign_answer(out, &run.request, &result);
}
