#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_VIEW_SRC_PEOPLE_VIEW_GLUE_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_VIEW_SRC_PEOPLE_VIEW_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/people/people_view/people_view.h"
#include "systems/venue/shared/venue_people/venue_people.h"

typedef struct people_view_subject {
    const people_answered *answered;
    const venue_people_people *people;
    core_str_t text;
    const char *head;
} people_view_subject;

typedef struct people_view_plan {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
    const char *head;
} people_view_plan;

const venue_people_people *people_view_read_people(const ev_view *view);
unsigned char *people_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void people_view_on_people_answered(const ev_view *view, const ev_head *head, const people_answered *event, ev_out *out);

people_view_plan people_view_plan_for(const people_answered *event, uint32_t tail_bytes);

void people_view_fill_headed(rows *builder, const void *subject);
void people_view_fill_list(rows *builder, const void *subject);
void people_view_fill_bad_arguments(rows *builder, const void *subject);
void people_view_fill_broken(rows *builder, const void *subject);
void people_view_fill_internal(rows *builder, const void *subject);
void people_view_fill_full(rows *builder, const void *subject);
void people_view_fill_email_taken(rows *builder, const void *subject);
void people_view_fill_no_person(rows *builder, const void *subject);
void people_view_fill_removed(rows *builder, const void *subject);
void people_view_fill_bad_name(rows *builder, const void *subject);
void people_view_fill_bad_email(rows *builder, const void *subject);
void people_view_fill_not_understood(rows *builder, const void *subject);

void people_view_put_person(rows *builder, const venue_people_people *people, uint32_t person);
uint32_t people_view_listed(const venue_people_people *people);

#endif
