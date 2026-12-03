#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

_Static_assert(sizeof(calendar_put_series) == sizeof(calendar_put_name), "a series name is laid out as an event text");
_Static_assert(offsetof(calendar_put_series, name_bytes) == offsetof(calendar_put_name, text_bytes),
               "the length follows the 16-byte id");
_Static_assert(sizeof(old_cal_series_t) == sizeof(old_cal_event_text_t), "an old series is laid out as an old text");

static convert_rc map_text(venue_convert *venue, const convert_old *record, convert *frame, uint16_t kind) {
    old_cal_event_text_t old;
    calendar_put_name event;
    memcpy(&old, record->payload, sizeof old);
    memset(&event, 0, sizeof event);
    memcpy(event.event_id, old.identity, sizeof event.event_id);
    event.text_bytes = (uint16_t)venue_convert_length(old.text, OLD_CAL_TEXT);
    memcpy(venue->payload, &event, sizeof event);
    memcpy(venue->payload + sizeof event, old.text, event.text_bytes);
    return venue_convert_rules(venue, frame, kind, (uint32_t)sizeof event + event.text_bytes);
}

static convert_rc map_brand(venue_convert *venue, const convert_old *record, convert *frame) {
    old_cal_brand_t old;
    calendar_brand_set event;
    memcpy(&old, record->payload, sizeof old);
    memset(&event, 0, sizeof event);
    event.brand = old.brand;
    event.name_bytes = (uint8_t)venue_convert_length(old.name, OLD_CAL_BRAND_NAME);
    event.url_bytes = (uint8_t)venue_convert_length(old.url_base, OLD_CAL_BRAND_URL);
    memcpy(event.reserved, old.reserved, sizeof old.reserved);
    memcpy(venue->payload, &event, sizeof event);
    memcpy(venue->payload + sizeof event, old.name, event.name_bytes);
    memcpy(venue->payload + sizeof event + event.name_bytes, old.url_base, event.url_bytes);
    return venue_convert_rules(venue, frame, CALENDAR_BRAND_SET,
                               (uint32_t)sizeof event + event.name_bytes + event.url_bytes);
}

convert_rc venue_convert_calendar(venue_convert *venue, const convert_old *record, convert *frame) {
    if (record->type == OLD_CAL_EVENT_NAMED) return map_text(venue, record, frame, CALENDAR_EVENT_NAMED);
    if (record->type == OLD_CAL_EVENT_SLUGGED) return map_text(venue, record, frame, CALENDAR_EVENT_SLUGGED);
    if (record->type == OLD_CAL_SERIES_SET) return map_text(venue, record, frame, CALENDAR_SERIES_SET);
    if (record->type == OLD_CAL_BRAND_SET) return map_brand(venue, record, frame);
    return CONVERT_UNMAPPED;
}
