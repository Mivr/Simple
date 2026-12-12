#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_SRC_PEOPLE_GLUE_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_SRC_PEOPLE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/people/people/people.h"
#include "systems/venue/shared/venue_people/venue_people.h"

typedef struct people_texts {
    core_str_t first;
    core_str_t second;
} people_texts;

typedef struct people_request {
    const call_request *call;
    core_str_t text;
    uint8_t kind;
    uint8_t name_given;
    uint8_t email_given;
} people_request;

typedef struct people_problem {
    uint32_t person;
    uint32_t holder;
    uint8_t reason;
} people_problem;

const people_seed *people_read_seed(const ev_view *view);
const venue_people_people *people_read_people(const ev_view *view);

unsigned char *people_emit_people_added(ev_out *out, const people_added *event, uint32_t tail_bytes);
unsigned char *people_emit_people_named(ev_out *out, const people_named *event, uint32_t tail_bytes);
unsigned char *people_emit_people_email_set(ev_out *out, const people_email_set *event, uint32_t tail_bytes);
bool people_emit_people_removed(ev_out *out, const people_removed *event);
bool people_emit_people_rejected(ev_out *out, const people_rejected *event);
unsigned char *people_emit_people_answered(ev_out *out, const people_answered *event, uint32_t tail_bytes);
bool people_emit_people_seed_next(ev_out *out, const people_seed_next *event);
unsigned char *people_emit_caller_known(ev_out *out, const caller_known *event, uint32_t tail_bytes);
bool people_emit_caller_gone(ev_out *out, const caller_gone *event);
unsigned char *people_emit_caller_refused(ev_out *out, const caller_refused *event, uint32_t tail_bytes);

void people_on_add(const ev_view *view, const ev_head *head, const people_add *event, ev_out *out);
void people_on_update(const ev_view *view, const ev_head *head, const people_update *event, ev_out *out);
void people_on_remove(const ev_view *view, const ev_head *head, const people_remove *event, ev_out *out);
void people_on_caller_ask(const ev_view *view, const ev_head *head, const caller_ask *event, ev_out *out);
void people_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void people_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void people_on_added(const ev_view *view, const ev_head *head, const people_added *event, ev_out *out);
void people_on_email_set(const ev_view *view, const ev_head *head, const people_email_set *event, ev_out *out);
void people_on_removed(const ev_view *view, const ev_head *head, const people_removed *event, ev_out *out);
void people_seed_on_started(people_seed *state, const ev_head *head, const ev_started *event);
void people_seed_on_seed_next(people_seed *state, const ev_head *head, const people_seed_next *event);
void people_seed_on_clock_tick(people_seed *state, const ev_head *head, const clock_tick *event);
void people_seed_on_clock_wake(people_seed *state, const ev_head *head, const clock_wake *event);

core_str_t people_local_part(core_str_t email);
bool people_same_text(core_str_t left, core_str_t right);
bool people_call_holds(const call_request *call);
bool people_split(const ev_view *view, uint32_t first_bytes, uint32_t second_bytes, people_texts *texts);
bool people_texts_fit(uint32_t name_bytes, uint32_t email_bytes);

uint8_t people_add_problem(const venue_people_people *people, core_str_t name, core_str_t email, uint32_t *holder);
bool people_emit_new_person(ev_out *out, uint32_t person, core_str_t name, core_str_t email);
bool people_reject(ev_out *out, const people_request *request, const people_problem *problem);
bool people_refuse(ev_out *out, const people_request *request, const people_problem *problem);
bool people_answer(ev_out *out, const people_request *request, uint8_t outcome, const people_problem *problem);
bool people_known(ev_out *out, uint64_t conn, uint32_t person, core_str_t email);
bool people_gone(ev_out *out, uint32_t person);
bool people_announceable(const venue_people_people *people, uint32_t person, core_str_t email);
uint32_t people_limit(const venue_people_people *people);

#endif
