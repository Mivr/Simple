#include <string.h>

#include "systems/venue/reservations/resv_change/src/resv_change_glue.h"

void resv_change_decide(const resv_change_world *world, const resv_change_ask *ask, resv_change_plan *plan) {
    plan->reason = resv_change_shape_problem(ask);
    if (plan->reason == 0) plan->reason = resv_change_state_problem(world->book, ask, plan);
    if (plan->reason == 0) plan->reason = resv_change_value_problem(ask);
    if (plan->reason == 0) plan->reason = resv_change_event_problem(world, ask, plan);
    if (plan->reason == 0) plan->reason = resv_change_table_problem(world->book, ask, plan);
    if (plan->reason == 0) plan->reason = resv_change_room_problem(world->book, ask, plan);
    if (plan->reason == 0) plan->reason = resv_change_text_problem(world->book, ask, plan);
}

void resv_change_run(const ev_view *view, const resv_change_ask *ask, ev_out *out) {
    resv_change_world world = {.book = resv_change_read_book(view), .calendar = resv_change_read_calendar(view)};
    resv_change_plan plan;
    if (world.book == NULL || world.calendar == NULL || !resv_change_call_holds(ask->call)) return;
    memset(&plan, 0, sizeof plan);
    resv_change_decide(&world, ask, &plan);
    if (plan.reason != 0) {
        (void)resv_change_refuse(out, ask, &plan);
        return;
    }
    (void)resv_change_accept(out, ask, &plan);
}
