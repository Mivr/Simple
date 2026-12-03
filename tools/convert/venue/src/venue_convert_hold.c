#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

enum {
    PHONE_AT = RESERVATIONS_NAME_MAX,
    EMAIL_AT = PHONE_AT + RESERVATIONS_PHONE_MAX,
    NOTES_AT = EMAIL_AT + RESERVATIONS_EMAIL_MAX,
    REASON_AT = NOTES_AT + RESERVATIONS_NOTES_MAX
};

static const uint16_t TEXT_AT[VENUE_CONVERT_TEXT_FIELDS] = {0, PHONE_AT, EMAIL_AT, NOTES_AT, REASON_AT};

_Static_assert(REASON_AT + RESERVATIONS_REASON_MAX == VENUE_CONVERT_TEXTS_BYTES, "the held texts sit back to back");
_Static_assert(offsetof(reservations_core, name_bytes) == sizeof(old_resv_core_t), "the old core leads the new one");
_Static_assert(offsetof(reservations_core, reserved_core) == offsetof(old_resv_core_t, reserved), "the core is kept");
_Static_assert(offsetof(reservations_core, texts) == offsetof(old_resv_core_t, texts), "the core is kept");
_Static_assert(offsetof(reservations_core, created_utc) == offsetof(old_resv_core_t, created_utc), "the core is kept");

static old_resv_core_t core_of(const venue_convert_hold *hold) {
    old_resv_core_t core;
    memcpy(&core, hold->record, sizeof core);
    return core;
}

static old_resv_request_t request_of(const venue_convert_hold *hold) {
    old_resv_request_t request;
    memcpy(&request, hold->record, sizeof request);
    return request;
}

static uint8_t declared(const venue_convert_hold *hold) {
    if (hold->held == VENUE_CONVERT_HELD_SET) return core_of(hold).texts;
    return hold->held == VENUE_CONVERT_HELD_REQUESTED ? request_of(hold).texts : 0;
}

static bool owns(const venue_convert_hold *hold, const uint8_t *owner, uint8_t owner_kind) {
    uint8_t change[RESERVATIONS_ID_BYTES];
    if (hold->held == VENUE_CONVERT_HELD_SET) {
        return owner_kind == RESV_OWNER_RECORD && venue_convert_same(core_of(hold).identity, owner);
    }
    if (hold->held != VENUE_CONVERT_HELD_REQUESTED || owner_kind != RESV_OWNER_CHANGE) return false;
    venue_convert_change_owner(change, request_of(hold).change);
    return venue_convert_same(change, owner);
}

static bool companion(const venue_convert *venue, const convert_old *record) {
    old_resv_outside_t outside;
    if (venue->hold.companion_count >= VENUE_CONVERT_COMPANIONS) return false;
    if (record->type == OLD_RESV_REJECTED) return true;
    memcpy(&outside, record->payload, sizeof outside);
    return record->type == OLD_RESV_CHANGED_OUTSIDE && owns(&venue->hold, outside.identity, RESV_OWNER_RECORD);
}

bool venue_convert_keeps(const venue_convert *venue, const convert_old *record) {
    venue_convert_held held = venue->hold.held;
    if (!venue_convert_request_keeps(venue, record)) return false;
    if (held == VENUE_CONVERT_HELD_NONE) return true;
    if (held == VENUE_CONVERT_HELD_ADDED) return venue_convert_joins_added(venue, record);
    if (record->type == OLD_RESV_TEXT_SET || record->type == OLD_RESV_REQUEST_TEXT_SET) return true;
    return companion(venue, record);
}

void venue_convert_hold_core(venue_convert *venue, const convert_old *record, venue_convert_held held) {
    memset(&venue->hold, 0, sizeof venue->hold);
    venue->hold.held = held;
    memcpy(venue->hold.record, record->payload, sizeof venue->hold.record);
}

void venue_convert_hold_companion(venue_convert *venue, uint16_t kind, const unsigned char *payload, uint16_t bytes) {
    venue_convert_companion *slot = &venue->hold.companions[venue->hold.companion_count];
    slot->kind = kind;
    slot->bytes = bytes;
    memcpy(slot->payload, payload, bytes);
    venue->hold.companion_count++;
}

bool venue_convert_hold_takes(venue_convert *venue, const uint8_t *owner, uint8_t owner_kind, core_str_t text) {
    venue_convert_hold *hold = &venue->hold;
    uint8_t field = venue->stage.field;
    uint8_t bit = venue_convert_text_bit(field);
    if (!owns(hold, owner, owner_kind) || (declared(hold) & bit) == 0) return false;
    if (text.len > venue_convert_text_max(field)) return false;
    memcpy(hold->texts + TEXT_AT[field - 1u], text.ptr, text.len);
    hold->lengths[field - 1u] = (uint16_t)text.len;
    hold->complete = (uint8_t)(hold->complete | bit);
    return true;
}

core_str_t venue_convert_hold_text(const venue_convert *venue, const uint8_t *owner, uint8_t field, bool *known) {
    const venue_convert_hold *hold = &venue->hold;
    uint8_t bit = venue_convert_text_bit(field);
    core_str_t none = {NULL, 0};
    *known = owns(hold, owner, RESV_OWNER_RECORD);
    if (!*known || (declared(hold) & bit) == 0) return none;
    if ((hold->complete & bit) == 0) {
        *known = false;
        return none;
    }
    return (core_str_t){hold->texts + TEXT_AT[field - 1u], hold->lengths[field - 1u]};
}

static uint32_t put_texts(const venue_convert_hold *hold, unsigned char *tail) {
    uint32_t used = 0;
    for (uint8_t field = 0; field < VENUE_CONVERT_TEXT_FIELDS; field++) {
        memcpy(tail + used, hold->texts + TEXT_AT[field], hold->lengths[field]);
        used += hold->lengths[field];
    }
    return used;
}

static convert_rc flush_set(venue_convert *venue, convert *frame) {
    old_resv_core_t old = core_of(&venue->hold);
    const uint16_t *lengths = venue->hold.lengths;
    reservations_core event;
    memset(&event, 0, sizeof event);
    memcpy(&event, &old, sizeof old);
    event.name_bytes = lengths[0];
    event.phone_bytes = lengths[1];
    event.email_bytes = lengths[2];
    event.notes_bytes = lengths[3];
    event.reason_bytes = lengths[4];
    memcpy(venue->payload, &event, sizeof event);
    return venue_convert_rules(venue, frame, RESERVATIONS_SET,
                               (uint32_t)sizeof event + put_texts(&venue->hold, venue->payload + sizeof event));
}

static void request_fields(const old_resv_request_t *old, reservations_requested *event) {
    memcpy(event->resv, old->resv, sizeof event->resv);
    memcpy(event->event, old->event, sizeof event->event);
    memcpy(event->table, old->table, sizeof event->table);
    event->person = old->person;
    event->change = old->change;
    event->arrival_min = old->arrival_min;
    event->kind = old->kind;
    event->fields = old->fields;
    event->party = old->party;
    event->texts = old->texts;
    memcpy(event->lang, old->lang, sizeof event->lang);
}

static convert_rc flush_requested(venue_convert *venue, convert *frame) {
    old_resv_request_t old = request_of(&venue->hold);
    const uint16_t *lengths = venue->hold.lengths;
    reservations_requested event;
    venue_convert_out out = {RESERVATIONS_REQUESTED, sizeof event, CONVERT_TIME_WHEN, old.at_utc};
    memset(&event, 0, sizeof event);
    request_fields(&old, &event);
    event.name_bytes = lengths[0];
    event.phone_bytes = lengths[1];
    event.email_bytes = lengths[2];
    event.notes_bytes = lengths[3];
    event.reason_bytes = lengths[4];
    memcpy(venue->payload, &event, sizeof event);
    out.bytes += put_texts(&venue->hold, venue->payload + sizeof event);
    return venue_convert_emit(venue, frame, &out);
}

static convert_rc flush_held(venue_convert *venue, convert *frame) {
    if (venue->hold.held == VENUE_CONVERT_HELD_ADDED) return venue_convert_flush_added(venue, frame);
    if (venue->hold.held == VENUE_CONVERT_HELD_SET) return flush_set(venue, frame);
    if (venue->hold.held == VENUE_CONVERT_HELD_REQUESTED) return flush_requested(venue, frame);
    return CONVERT_OK;
}

convert_rc venue_convert_flush(venue_convert *venue, convert *frame) {
    convert_rc result = venue_convert_request_flush(venue, frame);
    if (result == CONVERT_OK) result = flush_held(venue, frame);
    for (uint16_t index = 0; index < venue->hold.companion_count && result == CONVERT_OK; index++) {
        const venue_convert_companion *slot = &venue->hold.companions[index];
        memcpy(venue->payload, slot->payload, slot->bytes);
        result = venue_convert_rules(venue, frame, slot->kind, slot->bytes);
    }
    memset(&venue->hold, 0, sizeof venue->hold);
    return result;
}
