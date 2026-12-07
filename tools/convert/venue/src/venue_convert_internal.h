#ifndef TOOLS_CONVERT_VENUE_SRC_VENUE_CONVERT_INTERNAL_H
#define TOOLS_CONVERT_VENUE_SRC_VENUE_CONVERT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "tools/convert/venue/old/old_calendar.h"
#include "tools/convert/venue/old/old_feedback.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/convert/venue/old/old_reservations.h"
#include "tools/convert/venue/old/old_staff.h"
#include "tools/convert/venue/venue_convert.h"

enum { VENUE_CONVERT_OLD_VERSION = 1, VENUE_CONVERT_FAMILY_MASK = 0xFF00 };

enum {
    VENUE_CONVERT_CALENDAR = 0x0100,
    VENUE_CONVERT_PEOPLE = 0x0200,
    VENUE_CONVERT_FEEDBACK = 0x0300,
    VENUE_CONVERT_RESERVATIONS = 0x0400,
    VENUE_CONVERT_STAFF = 0x0600
};

typedef struct venue_convert_row {
    uint16_t old_type;
    uint16_t old_bytes;
    uint16_t copy_kind;
} venue_convert_row;

typedef struct venue_convert_out {
    uint16_t kind;
    uint32_t bytes;
    convert_time time;
    int64_t when;
} venue_convert_out;

_Static_assert(sizeof(old_resv_part_t) == sizeof(textparts_part_t), "an old part is a textparts part");
_Static_assert(offsetof(old_resv_part_t, text) == offsetof(textparts_part_t, text), "the part text is at 20");
_Static_assert(sizeof(venue_convert) % 8u == 0, "the context keeps its alignment");

const venue_convert_row *venue_convert_row_of(uint16_t type);
uint32_t venue_convert_length(const char *text, uint32_t capacity);
bool venue_convert_zero(const unsigned char *bytes, uint32_t count);
bool venue_convert_same(const uint8_t *left, const uint8_t *right);
convert_rc venue_convert_emit(venue_convert *venue, convert *frame, const venue_convert_out *out);
convert_rc venue_convert_rules(venue_convert *venue, convert *frame, uint16_t kind, uint32_t bytes);

convert_rc venue_convert_calendar(venue_convert *venue, const convert_old *record, convert *frame);
convert_rc venue_convert_people(venue_convert *venue, const convert_old *record, convert *frame);
convert_rc venue_convert_reservations(venue_convert *venue, const convert_old *record, convert *frame);

convert_rc venue_convert_feedback(venue_convert *venue, const convert_old *record, convert *frame);
convert_rc venue_convert_staff(venue_convert *venue, const convert_old *record, convert *frame);
convert_rc venue_convert_stage_defaults(venue_convert *venue, const convert_old *record);
convert_rc venue_convert_commit_defaults(venue_convert *venue, const convert_old *record, convert *frame);
convert_rc venue_convert_contracts(venue_convert *venue, const convert_old *record, convert *frame);

bool venue_convert_request_keeps(const venue_convert *venue, const convert_old *record);
convert_rc venue_convert_request_flush(venue_convert *venue, convert *frame);
convert_rc venue_convert_request_start(venue_convert *venue, const convert_old *record, venue_convert_request_held held);
convert_rc venue_convert_request_part(venue_convert *venue, const convert_old *record);
convert_rc venue_convert_request_queue(venue_convert *venue, const feedback_rejected *event);
convert_rc venue_convert_request_stop(convert *frame, uint16_t kind, const char *field, uint64_t value);
bool venue_convert_owner_number(const uint8_t *owner, uint32_t *number);

bool venue_convert_joins_added(const venue_convert *venue, const convert_old *record);
convert_rc venue_convert_flush_added(venue_convert *venue, convert *frame);

bool venue_convert_keeps(const venue_convert *venue, const convert_old *record);
convert_rc venue_convert_flush(venue_convert *venue, convert *frame);
void venue_convert_hold_core(venue_convert *venue, const convert_old *record, venue_convert_held held);
void venue_convert_hold_companion(venue_convert *venue, uint16_t kind, const unsigned char *payload, uint16_t bytes);
bool venue_convert_hold_takes(venue_convert *venue, const uint8_t *owner, uint8_t owner_kind, core_str_t text);
core_str_t venue_convert_hold_text(const venue_convert *venue, const uint8_t *owner, uint8_t field, bool *known);

convert_rc venue_convert_part(venue_convert *venue, const convert_old *record, uint8_t owner_kind, convert *frame);
uint16_t venue_convert_text_max(uint8_t field);
uint8_t venue_convert_text_bit(uint8_t field);
core_str_t venue_convert_pool_text(const resv_book *book, const uint8_t *owner, uint8_t field);
void venue_convert_change_owner(uint8_t *owner, uint32_t change);

#endif
