#include "systems/money/shared/money_venue/src/money_venue_glue.h"
#include "systems/money/shared/money_venue/src/money_venue_part.h"

void money_venue_venue_on_calendar_event_set(money_venue_venue *state, const ev_head *head, const calendar_event_set *event) {
    (void)head;
    money_venue_apply_event_set(&state->calendar, event);
}

void money_venue_venue_on_calendar_event_named(money_venue_venue *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    (void)head;
    money_venue_apply_event_named(&state->calendar, event, tail);
}

void money_venue_venue_on_calendar_event_slugged(money_venue_venue *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    (void)head;
    money_venue_apply_event_slugged(&state->calendar, event, tail);
}

void money_venue_venue_on_calendar_event_removed(money_venue_venue *state, const ev_head *head, const calendar_drop_event *event) {
    (void)head;
    money_venue_apply_event_removed(&state->calendar, event);
}

void money_venue_venue_on_calendar_event_series_set(money_venue_venue *state, const ev_head *head, const calendar_put_event_series *event) {
    (void)head;
    money_venue_apply_event_series_set(&state->calendar, event);
}

void money_venue_venue_on_people_added(money_venue_venue *state, const ev_head *head, const people_added *event, ev_bytes tail) {
    (void)head;
    money_venue_apply_person_added(&state->people, event, tail);
}

void money_venue_venue_on_people_named(money_venue_venue *state, const ev_head *head, const people_named *event, ev_bytes tail) {
    (void)head;
    money_venue_apply_person_named(&state->people, event, tail);
}

void money_venue_venue_on_people_email_set(money_venue_venue *state, const ev_head *head, const people_email_set *event, ev_bytes tail) {
    (void)head;
    money_venue_apply_person_email_set(&state->people, event, tail);
}

void money_venue_venue_on_people_removed(money_venue_venue *state, const ev_head *head, const people_removed *event) {
    (void)head;
    money_venue_apply_person_removed(&state->people, event);
}

void money_venue_venue_on_shifts_position_set(money_venue_venue *state, const ev_head *head, const staff_position *event) {
    (void)head;
    money_venue_apply_position_set(&state->roster, event);
}

void money_venue_venue_on_shifts_defaults_set(money_venue_venue *state, const ev_head *head, const staff_defaults *event, ev_bytes tail) {
    money_venue_apply_defaults_set(&state->roster, head, event, tail);
}

void money_venue_venue_on_shifts_row_set(money_venue_venue *state, const ev_head *head, const staff_shift_row *event) {
    (void)head;
    money_venue_apply_row_set(&state->roster, event);
}

void money_venue_venue_on_shifts_row_dropped(money_venue_venue *state, const ev_head *head, const staff_row_drop *event) {
    (void)head;
    money_venue_apply_row_dropped(&state->roster, event);
}

void money_venue_venue_on_shifts_event_frozen(money_venue_venue *state, const ev_head *head, const staff_frozen *event) {
    (void)head;
    money_venue_apply_event_frozen(&state->roster, event);
}
