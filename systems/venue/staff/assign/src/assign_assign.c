#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/assign/src/assign_glue.h"

static bool changed_row(const assign_put_run *run, const shifts_item *item, shifts_row *row) {
    uint32_t index = shifts_row_index(run->scope.entry, (shifts_place){item->position, item->slot});
    *row = shifts_row_for(&run->scope, item);
    row->person = run->put->person;
    assign_apply_fixed(row, run->put);
    return index == SHIFTS_NOT_FOUND || memcmp(row, &run->scope.entry->row[index], sizeof *row) != 0;
}

static bool row_fits(const assign_put_run *run, const shifts_item *item) {
    shifts_row row;
    return !changed_row(run, item, &row) || assign_row_fits(&row);
}

static assign_problem shift_problem(const assign_put_run *run, shifts_item *item) {
    const staff_put_shift *put = run->put;
    assign_problem problem = {.position = put->position, .slot = put->slot, .person = put->person};
    shifts_place place = {put->position, put->slot};
    if (!shifts_find_shift(&run->scope, place, item)) {
        problem.reason = STAFF_SHIFT_REASON_NO_SHIFT;
    } else if (item->person != 0 && item->person != put->person) {
        problem.reason = STAFF_SHIFT_REASON_TAKEN;
        problem.person = item->person;
    } else {
        problem = assign_twice_problem(run);
    }
    if (problem.reason == 0) problem.reason = assign_fixed_problem(run);
    if (problem.reason == 0 && shifts_row_index(run->scope.entry, place) == SHIFTS_NOT_FOUND) {
        problem.reason = shifts_room_problem(&run->scope);
    }
    if (problem.reason == 0 && !row_fits(run, item)) problem.reason = STAFF_SHIFT_REASON_MALFORMED;
    return problem;
}

static bool settle_change(ev_out *out, const assign_put_run *run, const shifts_item *item, assign_result *result) {
    shifts_row row;
    if (!changed_row(run, item, &row)) return true;
    result->outcome = STAFF_OUTCOME_CHANGED;
    return assign_emit_row(out, run->put->event, &row);
}

void assign_on_assign(const ev_view *view, const ev_head *head, const staff_put_shift *event, ev_out *out) {
    assign_put_run run;
    shifts_item item;
    assign_problem problem;
    assign_result result = {.outcome = STAFF_OUTCOME_UNCHANGED};
    (void)head;
    if (!assign_put_open(&run, view, event, STAFF_SHIFT_COMMAND_ASSIGN)) return;
    problem = assign_event_problem(&run, false);
    if (problem.reason == 0) problem = shift_problem(&run, &item);
    if (problem.reason != 0) {
        (void)assign_refuse(out, &run.request, &problem);
        return;
    }
    result.place = (assign_problem){.position = event->position, .slot = event->slot, .person = event->person};
    if (settle_change(out, &run, &item, &result)) (void)assign_conclude(out, &run, &result);
}
