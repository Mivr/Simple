#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

static uint8_t lowest_free_position(const shifts_roster *roster) {
    for (uint8_t number = 1; number <= SHIFTS_POSITIONS_CAP; number++) {
        if (shifts_position_of(roster, number) == NULL) return number;
    }
    return 0;
}

static bool name_taken(const shifts_roster *roster, const staff_put_position *event) {
    core_str_t name = {event->name, shifts_text_length(event->name, sizeof event->name)};
    uint8_t other = shifts_position_by_name(roster, name);
    return other != 0 && other != event->position;
}

static uint8_t position_problem(const shifts_roster *roster, const staff_put_position *event) {
    if (event->position > SHIFTS_POSITIONS_CAP || (event->position != 0 && shifts_position_of(roster, event->position) == NULL)) {
        return STAFF_SHIFT_REASON_NO_POSITION;
    }
    if (!shifts_name_ok(event->name, sizeof event->name)) return STAFF_SHIFT_REASON_BAD_TEXT;
    if (!shifts_pay_ok(event->pay_cents)) return STAFF_SHIFT_REASON_BAD_PAY;
    if (name_taken(roster, event)) return STAFF_SHIFT_REASON_NAME_TAKEN;
    if (event->position == 0 && lowest_free_position(roster) == 0) return STAFF_SHIFT_REASON_FULL_POSITIONS;
    return 0;
}

static bool same_position(const shifts_position *held, const staff_position *fact) {
    return held->pay_cents == fact->pay_cents && memcmp(held->name, fact->name, sizeof held->name) == 0;
}

static void change_position(ev_out *out, const shifts_roster *roster, const shifts_request *request,
                            const staff_put_position *event) {
    staff_position fact = {.position = event->position, .pay_cents = event->pay_cents};
    shifts_problem problem = {0};
    memcpy(fact.name, event->name, sizeof fact.name);
    if (fact.position == 0) fact.position = lowest_free_position(roster);
    problem.position = fact.position;
    if (event->position != 0 && same_position(&roster->position[fact.position - 1u], &fact)) {
        (void)shifts_answer(out, request, STAFF_OUTCOME_UNCHANGED, &problem);
        return;
    }
    if (!shifts_emit_position_set(out, &fact)) return;
    problem.holder = event->position == 0 ? 1u : 0u;
    (void)shifts_answer(out, request, STAFF_OUTCOME_CHANGED, &problem);
}

void shifts_on_put_position(const ev_view *view, const ev_head *head, const staff_put_position *event, ev_out *out) {
    const shifts_roster *roster = shifts_read_roster(view);
    shifts_request request = {.call = &event->call, .command = STAFF_SHIFT_COMMAND_PUT_POSITION,
                              .hint = event->position};
    shifts_problem problem = {0};
    if (roster == NULL) return;
    if (!shifts_call_holds(&event->call)) {
        shifts_post_step(view, head, out);
        return;
    }
    problem.reason = position_problem(roster, event);
    if (problem.reason != 0) {
        (void)shifts_refuse(out, &request, &problem);
        return;
    }
    change_position(out, roster, &request, event);
}
