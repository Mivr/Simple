#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/assign/src/assign_glue.h"

static uint8_t room_problem(const assign_put_run *run) {
    uint8_t reason;
    if (shifts_count_shifts(&run->scope) >= SHIFTS_PER_EVENT) return STAFF_SHIFT_REASON_FULL_EVENT;
    reason = shifts_room_problem(&run->scope);
    if (reason != 0) return reason;
    return shifts_top_slot(&run->scope, run->put->position) >= ASSIGN_SLOT_MAX ? STAFF_SHIFT_REASON_FULL_EVENT : 0;
}

static void default_offsets(const shifts_scope *scope, uint8_t position, shifts_row *row) {
    const shifts_series *defaults = scope->defaults;
    for (unsigned index = 0; defaults != NULL && index < defaults->n_lines && index < SHIFTS_LINES_CAP; index++) {
        if (defaults->line[index].position != position) continue;
        row->start_offset = defaults->line[index].start_offset;
        row->end_offset = defaults->line[index].end_offset;
        return;
    }
}

static shifts_row added_row(const assign_put_run *run) {
    shifts_row row;
    memset(&row, 0, sizeof row);
    row.position = run->put->position;
    row.slot = (uint8_t)(shifts_top_slot(&run->scope, row.position) + 1u);
    row.flags = STAFF_ROW_ADDED;
    row.person = run->put->person;
    row.pay_cents = STAFF_PAY_NONE;
    default_offsets(&run->scope, row.position, &row);
    assign_apply_fixed(&row, run->put);
    return row;
}

static uint8_t row_problem(const assign_put_run *run) {
    shifts_row row = added_row(run);
    return assign_row_fits(&row) ? 0 : STAFF_SHIFT_REASON_MALFORMED;
}

static assign_problem add_problem(assign_put_run *run) {
    assign_problem problem = assign_event_problem(run, true);
    if (problem.reason == 0) problem = assign_twice_problem(run);
    if (problem.reason == 0) problem.reason = assign_fixed_problem(run);
    if (problem.reason == 0) problem.reason = room_problem(run);
    if (problem.reason == 0) problem.reason = row_problem(run);
    return problem;
}

void assign_on_add(const ev_view *view, const ev_head *head, const staff_put_shift *event, ev_out *out) {
    assign_put_run run;
    assign_problem problem;
    shifts_row row;
    assign_result result = {.outcome = STAFF_OUTCOME_CHANGED};
    (void)head;
    if (!assign_put_open(&run, view, event, STAFF_SHIFT_COMMAND_ADD)) return;
    problem = add_problem(&run);
    if (problem.reason != 0) {
        (void)assign_refuse(out, &run.request, &problem);
        return;
    }
    row = added_row(&run);
    if (!assign_emit_row(out, event->event, &row)) return;
    result.place = (assign_problem){.position = row.position, .slot = row.slot, .person = event->person};
    (void)assign_conclude(out, &run, &result);
}
