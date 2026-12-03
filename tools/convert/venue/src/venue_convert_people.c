#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

_Static_assert(sizeof(people_named) == sizeof(people_email_set), "a name and an email share one layout");
_Static_assert(offsetof(people_named, name_bytes) == offsetof(people_email_set, email_bytes), "the length is at 4");

static old_people_text_t text_of(const unsigned char *payload) {
    old_people_text_t old;
    memcpy(&old, payload, sizeof old);
    return old;
}

static bool placeable(const venue_people_people *people, uint32_t person) {
    if (person == 0 || person > PEOPLE_CAP) return false;
    return person - 1u <= venue_people_count(people);
}

bool venue_convert_joins_added(const venue_convert *venue, const convert_old *record) {
    old_people_text_t added = text_of(venue->hold.record);
    old_people_text_t email = text_of(record->payload);
    if (record->type != OLD_PEOPLE_EMAIL_SET || added.person != email.person) return false;
    return placeable(&venue->people.people, added.person) && venue_convert_zero(email.reserved, sizeof email.reserved);
}

static convert_rc emit_added(venue_convert *venue, convert *frame, core_str_t email) {
    old_people_text_t old = text_of(venue->hold.record);
    people_added event;
    memset(&event, 0, sizeof event);
    event.person = old.person;
    event.name_bytes = (uint16_t)venue_convert_length(old.text, OLD_PEOPLE_TEXT_BYTES);
    event.email_bytes = (uint16_t)email.len;
    memcpy(venue->payload, &event, sizeof event);
    memcpy(venue->payload + sizeof event, old.text, event.name_bytes);
    if (email.len > 0) memcpy(venue->payload + sizeof event + event.name_bytes, email.ptr, email.len);
    return venue_convert_rules(venue, frame, PEOPLE_ADDED, (uint32_t)sizeof event + event.name_bytes + event.email_bytes);
}

convert_rc venue_convert_flush_added(venue_convert *venue, convert *frame) {
    old_people_text_t old = text_of(venue->hold.record);
    const venue_people_people *people = &venue->people.people;
    core_str_t email = {NULL, 0};
    if (venue_people_exists(people, old.person)) {
        const venue_people_person *kept = &people->person[old.person - 1u];
        email = (core_str_t){kept->email, venue_convert_length(kept->email, PEOPLE_EMAIL_MAX)};
    }
    return emit_added(venue, frame, email);
}

static convert_rc join_email(venue_convert *venue, const convert_old *record, convert *frame) {
    old_people_text_t old = text_of(record->payload);
    core_str_t email = {old.text, venue_convert_length(old.text, OLD_PEOPLE_TEXT_BYTES)};
    convert_rc result = emit_added(venue, frame, email);
    memset(&venue->hold, 0, sizeof venue->hold);
    return result;
}

static convert_rc map_text(venue_convert *venue, const convert_old *record, convert *frame, uint16_t kind) {
    old_people_text_t old = text_of(record->payload);
    people_named event;
    if (!venue_convert_zero(old.reserved, sizeof old.reserved)) return CONVERT_MAPPING;
    memset(&event, 0, sizeof event);
    event.person = old.person;
    event.name_bytes = (uint16_t)venue_convert_length(old.text, OLD_PEOPLE_TEXT_BYTES);
    memcpy(venue->payload, &event, sizeof event);
    memcpy(venue->payload + sizeof event, old.text, event.name_bytes);
    return venue_convert_rules(venue, frame, kind, (uint32_t)sizeof event + event.name_bytes);
}

static uint8_t request_of(uint16_t command, bool called) {
    if (command == OLD_PEOPLE_ADD) return called ? PEOPLE_REQUEST_ADD : PEOPLE_REQUEST_CALLER;
    if (command == OLD_PEOPLE_RENAME || command == OLD_PEOPLE_SET_EMAIL) return PEOPLE_REQUEST_UPDATE;
    return command == OLD_PEOPLE_REMOVE ? PEOPLE_REQUEST_REMOVE : 0;
}

static convert_rc map_rejected(venue_convert *venue, const convert_old *record, convert *frame) {
    old_people_rejected_t old;
    people_rejected event;
    memcpy(&old, record->payload, sizeof old);
    memset(&event, 0, sizeof event);
    event.person = old.person;
    event.holder = old.holder;
    event.request = request_of(old.command, frame->run.called);
    event.reason = old.reason;
    event.reserved = old.reserved;
    if (event.request == 0) return CONVERT_MAPPING;
    memcpy(venue->payload, &event, sizeof event);
    return venue_convert_rules(venue, frame, PEOPLE_REJECTED, sizeof event);
}

static convert_rc hold_added(venue_convert *venue, const convert_old *record) {
    old_people_text_t old = text_of(record->payload);
    if (!venue_convert_zero(old.reserved, sizeof old.reserved)) return CONVERT_MAPPING;
    venue->hold.held = VENUE_CONVERT_HELD_ADDED;
    memcpy(venue->hold.record, record->payload, sizeof venue->hold.record);
    return CONVERT_OK;
}

convert_rc venue_convert_people(venue_convert *venue, const convert_old *record, convert *frame) {
    if (venue->hold.held == VENUE_CONVERT_HELD_ADDED) return join_email(venue, record, frame);
    if (record->type == OLD_PEOPLE_ADDED) return hold_added(venue, record);
    if (record->type == OLD_PEOPLE_NAMED) return map_text(venue, record, frame, PEOPLE_NAMED);
    if (record->type == OLD_PEOPLE_EMAIL_SET) return map_text(venue, record, frame, PEOPLE_EMAIL_SET);
    if (record->type == OLD_PEOPLE_REJECTED) return map_rejected(venue, record, frame);
    return CONVERT_UNMAPPED;
}
