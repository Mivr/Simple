#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/people/people_view/src/people_view_glue.h"

static void people_view_put_email(rows *builder, core_str_t email) {
    if (email.len > 0) {
        rows_literal(builder, "; email ");
        rows_text(builder, PEOPLE_VIEW_KEY_EMAIL, email);
    } else {
        rows_literal(builder, "; no email");
    }
}

void people_view_put_person(rows *builder, const venue_people_people *people, uint32_t person) {
    if (!venue_people_exists(people, person)) return;
    rows_begin(builder, PEOPLE_VIEW_SHAPE_PERSON);
    rows_literal(builder, "person ");
    rows_unsigned(builder, PEOPLE_VIEW_KEY_PERSON, person);
    rows_literal(builder, ": ");
    rows_text(builder, PEOPLE_VIEW_KEY_NAME, venue_people_name(people, person));
    people_view_put_email(builder, venue_people_email(people, person));
    rows_literal(builder, venue_people_active(people, person) ? "; active\n" : "; removed\n");
}

uint32_t people_view_listed(const venue_people_people *people) {
    uint32_t count = venue_people_count(people);
    return count < PEOPLE_CAP ? count : PEOPLE_CAP;
}

static uint32_t people_view_active(const venue_people_people *people, uint32_t count) {
    uint32_t active = 0;
    for (uint32_t person = 1; person <= count; person++) {
        if (venue_people_active(people, person)) active++;
    }
    return active;
}

static void people_view_put_head(rows *builder, uint32_t all, uint32_t active, bool include_removed) {
    rows_begin(builder, PEOPLE_VIEW_SHAPE_HEAD);
    if (!include_removed) {
        rows_literal(builder, "Active people: ");
        rows_unsigned(builder, PEOPLE_VIEW_KEY_ACTIVE, active);
        rows_literal(builder, ".\n");
        return;
    }
    rows_literal(builder, "People: ");
    rows_unsigned(builder, PEOPLE_VIEW_KEY_COUNT, all);
    rows_literal(builder, " (");
    rows_unsigned(builder, PEOPLE_VIEW_KEY_ACTIVE, active);
    rows_literal(builder, " active, ");
    rows_unsigned(builder, PEOPLE_VIEW_KEY_REMOVED, all - active);
    rows_literal(builder, " removed).\n");
}

void people_view_fill_list(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    uint32_t count = people_view_listed(view_subject->people);
    bool include_removed = view_subject->answered->include_removed != 0;
    people_view_put_head(builder, count, people_view_active(view_subject->people, count), include_removed);
    for (uint32_t person = 1; person <= count; person++) {
        if (include_removed || venue_people_active(view_subject->people, person)) {
            people_view_put_person(builder, view_subject->people, person);
        }
    }
}

void people_view_fill_headed(rows *builder, const void *subject) {
    const people_view_subject *view_subject = subject;
    rows_begin(builder, PEOPLE_VIEW_SHAPE_HEAD);
    rows_literal(builder, view_subject->head);
    people_view_put_person(builder, view_subject->people, view_subject->answered->person);
}
