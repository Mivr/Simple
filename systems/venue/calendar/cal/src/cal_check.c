#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/calendar/cal/src/cal_glue.h"

enum { UTF8_ASCII_END = 0x80, UTF8_LAST_CONTINUATION = 0xBF, STATUS_LAST = 4, KIND_LAST = 3, FLAGS_KNOWN = 0x01 };

bool cal_all_zero(const void *bytes, size_t count) {
    const uint8_t *place = bytes;
    for (size_t index = 0; index < count; index++) {
        if (place[index] != 0) return false;
    }
    return true;
}

static size_t lead_length(uint8_t first) {
    if (first >= 0xC2 && first <= 0xDF) return 2;
    if (first >= 0xE0 && first <= 0xEF) return 3;
    if (first >= 0xF0 && first <= 0xF4) return 4;
    return 0;
}

static uint8_t second_low(uint8_t first) {
    return first == 0xE0 ? 0xA0 : (first == 0xF0 ? 0x90 : UTF8_ASCII_END);
}

static uint8_t second_high(uint8_t first) {
    return first == 0xED ? 0x9F : (first == 0xF4 ? 0x8F : UTF8_LAST_CONTINUATION);
}

static size_t sequence_length(const uint8_t *bytes, size_t count) {
    size_t length = lead_length(bytes[0]);
    if (bytes[0] < UTF8_ASCII_END) return 1;
    if (length == 0 || length > count) return 0;
    if (bytes[1] < second_low(bytes[0]) || bytes[1] > second_high(bytes[0])) return 0;
    for (size_t index = 2; index < length; index++) {
        if (bytes[index] < UTF8_ASCII_END || bytes[index] > UTF8_LAST_CONTINUATION) return 0;
    }
    return length;
}

static bool utf8_valid(const uint8_t *bytes, size_t count) {
    size_t offset = 0;
    while (offset < count) {
        size_t length = sequence_length(bytes + offset, count - offset);
        if (length == 0) return false;
        offset += length;
    }
    return true;
}

bool cal_text_valid(core_str_t text) {
    const uint8_t *bytes = (const uint8_t *)text.ptr;
    size_t length = 0;
    if (text.len == 0) return true;
    while (length < text.len && bytes[length] != 0) length++;
    return cal_all_zero(bytes + length, text.len - length) && utf8_valid(bytes, length);
}

static bool brand_is_set(const venue_calendar_calendar *calendar, uint8_t brand) {
    const venue_calendar_brand *stored = venue_calendar_brand_of(calendar, brand);
    return stored != NULL && stored->brand == brand;
}

static bool co_organizers_are_set(const venue_calendar_calendar *calendar, uint8_t extra) {
    for (uint8_t brand = 1; brand <= VENUE_CALENDAR_BRANDS_CAP; brand++) {
        bool co_organizes = ((extra >> (brand - 1u)) & 1u) != 0;
        if (co_organizes && !brand_is_set(calendar, brand)) return false;
    }
    return true;
}

uint8_t cal_core_problem(const venue_calendar_calendar *calendar, const calendar_put_event *event) {
    if (!brand_is_set(calendar, event->brand) || !co_organizers_are_set(calendar, event->extra_brands)) {
        return CALENDAR_REJECTED_BAD_BRAND;
    }
    if (event->end_utc < event->start_utc) return CALENDAR_REJECTED_BAD_TIME;
    if (!cal_all_zero(event->reserved, sizeof event->reserved)) return CALENDAR_REJECTED_BAD_TEXT;
    if (event->status > STATUS_LAST || event->kind > KIND_LAST || (event->flags & ~FLAGS_KNOWN) != 0) {
        return CALENDAR_REJECTED_BAD_TEXT;
    }
    return CAL_NO_PROBLEM;
}

uint8_t cal_brand_problem(const calendar_put_brand *event, core_str_t name, core_str_t url) {
    if (event->brand == 0 || event->brand > VENUE_CALENDAR_BRANDS_CAP) return CALENDAR_REJECTED_BAD_BRAND;
    if (!cal_all_zero(event->reserved, sizeof event->reserved)) return CALENDAR_REJECTED_BAD_TEXT;
    if (!cal_text_valid(name) || !cal_text_valid(url)) return CALENDAR_REJECTED_BAD_TEXT;
    return CAL_NO_PROBLEM;
}

bool cal_events_full(const venue_calendar_calendar *calendar) {
    return calendar->n_events >= VENUE_CALENDAR_EVENTS_CAP;
}

bool cal_series_full(const venue_calendar_calendar *calendar) {
    return calendar->n_series >= VENUE_CALENDAR_SERIES_CAP;
}

bool cal_padded_equal(const char *stored, size_t cap, core_str_t text) {
    if (text.len > cap) return false;
    if (text.len > 0 && memcmp(stored, text.ptr, text.len) != 0) return false;
    return cal_all_zero(stored + text.len, cap - text.len);
}
