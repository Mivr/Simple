#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/people/people/src/people_glue.h"

uint32_t people_limit(const venue_people_people *people) {
    uint32_t count = venue_people_count(people);
    return count < PEOPLE_CAP ? count : PEOPLE_CAP;
}

static bool people_send_person(ev_out *out, const venue_people_people *people, uint32_t person) {
    core_str_t email = venue_people_email(people, person);
    if (!people_announceable(people, person, email)) return true;
    return people_known(out, 0, person, email);
}

static uint32_t people_batch_end(uint32_t from, uint32_t limit) {
    if (from >= limit) return limit;
    return limit - from > PEOPLE_BATCH ? from + PEOPLE_BATCH : limit;
}

static clockwake_need people_resend(ev_out *out, const venue_people_people *people, uint32_t from) {
    clockwake_need more = {.seconds = 1, .data_time = false};
    uint32_t limit = people_limit(people);
    uint32_t end = people_batch_end(from, limit);
    people_seed_next next = {.next = end, .done = end >= limit};
    for (uint32_t index = from < limit ? from : limit; index < end; index++) {
        if (!people_send_person(out, people, index + 1u)) return more;
    }
    bool emitted = people_emit_people_seed_next(out, &next);
    if (emitted && next.done != 0u) more.seconds = 0;
    return more;
}

void people_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const venue_people_people *people = people_read_people(view);
    (void)head;
    (void)event;
    if (people != NULL) (void)clockwake_after_start(out, PEOPLE_CLOCK_WAKE, people_resend(out, people, 0));
}

void people_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const venue_people_people *people = people_read_people(view);
    const people_seed *seed = people_read_seed(view);
    (void)head;
    if (people == NULL || seed == NULL || seed->done != 0u) return;
    (void)clockwake_after_tick(out, PEOPLE_CLOCK_WAKE, people_resend(out, people, seed->next), event);
}

void people_seed_on_started(people_seed *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(state, 0, sizeof *state);
}

void people_seed_on_seed_next(people_seed *state, const ev_head *head, const people_seed_next *event) {
    (void)head;
    state->next = event->next;
    state->done = event->done;
}

void people_seed_on_clock_tick(people_seed *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void people_seed_on_clock_wake(people_seed *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
