#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/assign/src/assign_glue.h"

static shifts_row opened_row(const assign_key_run *run, const shifts_item *item) {
    shifts_row row = shifts_row_for(&run->scope, item);
    row.person = 0;
    return row;
}

static bool open_shift(ev_out *out, const assign_key_run *run, const shifts_item *item) {
    shifts_row row = opened_row(run, item);
    return assign_emit_row(out, run->key->event, &row);
}

static bool row_unfit(const assign_key_run *run, const shifts_item *item) {
    shifts_row row = opened_row(run, item);
    return item->person != 0 && !assign_row_fits(&row);
}

static assign_problem unassign_problem(assign_key_run *run, shifts_item *item) {
    assign_problem problem = assign_key_problem(run, item);
    if (problem.reason == 0 && row_unfit(run, item)) problem.reason = STAFF_SHIFT_REASON_MALFORMED;
    return problem;
}

void assign_on_unassign(const ev_view *view, const ev_head *head, const staff_shift_key *event, ev_out *out) {
    assign_key_run run;
    shifts_item item;
    assign_problem problem;
    assign_result result = {.outcome = STAFF_OUTCOME_UNCHANGED};
    (void)head;
    if (!assign_key_open(&run, view, event, STAFF_SHIFT_COMMAND_UNASSIGN)) return;
    problem = unassign_problem(&run, &item);
    if (problem.reason != 0) {
        (void)assign_refuse(out, &run.request, &problem);
        return;
    }
    result.place = (assign_problem){.position = event->position, .slot = event->slot};
    if (item.person != 0) {
        if (!open_shift(out, &run, &item)) return;
        result.outcome = STAFF_OUTCOME_CHANGED;
        result.place.person = item.person;
    }
    (void)assign_answer(out, &run.request, &result);
}
