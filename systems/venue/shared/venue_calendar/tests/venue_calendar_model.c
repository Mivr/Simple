#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/shared/venue_calendar/tests/venue_calendar_model.h"

enum { OFFSET = VENUE_CALENDAR_UTC_OFFSET_S, ID_BYTES = VENUE_CALENDAR_ID_BYTES };

static void reject(venue_calendar_calendar *model) {
    if (model->rejected_count != UINT32_MAX) model->rejected_count += 1;
}

static bool zero_id(const uint8_t *identity) {
    static const uint8_t zero[ID_BYTES];
    return memcmp(identity, zero, ID_BYTES) == 0;
}

static venue_calendar_entry *find_event(venue_calendar_calendar *model, const uint8_t *identity) {
    for (unsigned slot = 0; slot < VENUE_CALENDAR_EVENTS_CAP; slot++) {
        if (model->events[slot].used && memcmp(model->events[slot].core.event_id, identity, ID_BYTES) == 0) return &model->events[slot];
    }
    return NULL;
}

static venue_calendar_entry *find_or_claim(venue_calendar_calendar *model, const uint8_t *identity) {
    venue_calendar_entry *found = find_event(model, identity);
    if (found != NULL) return found;
    if (model->event_count >= VENUE_CALENDAR_EVENTS_CAP) return NULL;
    for (unsigned slot = 0; slot < VENUE_CALENDAR_EVENTS_CAP; slot++) {
        if (model->events[slot].used) continue;
        memset(&model->events[slot], 0, sizeof model->events[slot]);
        memcpy(model->events[slot].core.event_id, identity, ID_BYTES);
        model->events[slot].used = 1;
        model->event_count += 1;
        return &model->events[slot];
    }
    return NULL;
}

static void put_text(char *place, size_t cap, const unsigned char *text, size_t bytes) {
    memset(place, 0, cap);
    memcpy(place, text, bytes);
}

static void apply_name(venue_calendar_calendar *model, bool slug, const unsigned char *payload, uint32_t length) {
    calendar_put_name head;
    venue_calendar_entry *entry;
    memcpy(&head, payload, sizeof head);
    if (head.text_bytes > VENUE_CALENDAR_TEXT || head.text_bytes > length - sizeof head) {
        reject(model);
        return;
    }
    entry = find_or_claim(model, head.event_id);
    if (entry == NULL) {
        reject(model);
        return;
    }
    put_text(slug ? entry->slug : entry->name, VENUE_CALENDAR_TEXT, payload + sizeof head, head.text_bytes);
}

static void apply_brand(venue_calendar_calendar *model, const unsigned char *payload, uint32_t length) {
    calendar_brand_set head;
    venue_calendar_brand *brand;
    memcpy(&head, payload, sizeof head);
    if (head.brand < 1 || head.brand > VENUE_CALENDAR_BRANDS_CAP) {
        reject(model);
        return;
    }
    if (head.name_bytes > VENUE_CALENDAR_BRAND_NAME || head.url_bytes > VENUE_CALENDAR_BRAND_URL) {
        reject(model);
        return;
    }
    if ((uint32_t)head.name_bytes + head.url_bytes > length - sizeof head) {
        reject(model);
        return;
    }
    brand = &model->brands[head.brand - 1];
    memset(brand, 0, sizeof *brand);
    brand->brand = head.brand;
    memcpy(brand->name, payload + sizeof head, head.name_bytes);
    memcpy(brand->url_base, payload + sizeof head + head.name_bytes, head.url_bytes);
}

static int find_series(const venue_calendar_calendar *model, const uint8_t *identity) {
    if (zero_id(identity)) return -1;
    for (int slot = 0; slot < VENUE_CALENDAR_SERIES_CAP; slot++) {
        if (memcmp(model->series[slot].series_id, identity, ID_BYTES) == 0) return slot;
    }
    return -1;
}

static int free_series(const venue_calendar_calendar *model) {
    for (int slot = 0; slot < VENUE_CALENDAR_SERIES_CAP; slot++) {
        if (zero_id(model->series[slot].series_id)) return slot;
    }
    return -1;
}

static void apply_series(venue_calendar_calendar *model, const unsigned char *payload, uint32_t length) {
    calendar_put_series head;
    int slot;
    memcpy(&head, payload, sizeof head);
    if (zero_id(head.series_id) || head.name_bytes > VENUE_CALENDAR_TEXT || head.name_bytes > length - sizeof head) {
        reject(model);
        return;
    }
    slot = find_series(model, head.series_id);
    if (slot < 0) slot = free_series(model);
    if (slot < 0) {
        reject(model);
        return;
    }
    if (zero_id(model->series[slot].series_id) && model->series_count != UINT32_MAX) model->series_count += 1;
    memset(&model->series[slot], 0, sizeof model->series[slot]);
    memcpy(model->series[slot].series_id, head.series_id, ID_BYTES);
    memcpy(model->series[slot].name, payload + sizeof head, head.name_bytes);
}

static void apply_removals(venue_calendar_calendar *model, uint16_t kind, const unsigned char *payload) {
    venue_calendar_entry *entry = kind == CALENDAR_EVENT_REMOVED ? find_event(model, payload) : NULL;
    int slot = kind == CALENDAR_SERIES_REMOVED ? find_series(model, payload) : -1;
    if (entry != NULL) {
        memset(entry, 0, sizeof *entry);
        if (model->event_count > 0) model->event_count -= 1;
    }
    if (slot >= 0) {
        memset(&model->series[slot], 0, sizeof model->series[slot]);
        if (model->series_count > 0) model->series_count -= 1;
    }
}

static void apply_event_fact(venue_calendar_calendar *model, uint16_t kind, const unsigned char *payload) {
    venue_calendar_entry *entry = find_or_claim(model, payload);
    if (entry == NULL) {
        reject(model);
        return;
    }
    if (kind == CALENDAR_EVENT_SET) memcpy(&entry->core, payload, sizeof entry->core);
    else memcpy(entry->series, payload + ID_BYTES, ID_BYTES);
}

void model_apply(venue_calendar_calendar *model, uint16_t kind, const unsigned char *payload, uint32_t length) {
    if (kind == CALENDAR_EVENT_SET || kind == CALENDAR_EVENT_SERIES_SET) apply_event_fact(model, kind, payload);
    if (kind == CALENDAR_EVENT_NAMED || kind == CALENDAR_EVENT_SLUGGED) apply_name(model, kind == CALENDAR_EVENT_SLUGGED, payload, length);
    if (kind == CALENDAR_BRAND_SET) apply_brand(model, payload, length);
    if (kind == CALENDAR_SERIES_SET) apply_series(model, payload, length);
    if (kind == CALENDAR_EVENT_REMOVED || kind == CALENDAR_SERIES_REMOVED) apply_removals(model, kind, payload);
    if (kind == CALENDAR_REJECTED) reject(model);
}

static bool event_in_ranges(const unsigned char *payload) {
    calendar_event_set core;
    memcpy(&core, payload, sizeof core);
    return core.brand >= 1 && core.brand <= 8 && core.status <= 4 && core.kind <= 3 && core.flags <= 1;
}

bool model_in_ranges(uint16_t kind, const unsigned char *payload) {
    switch (kind) {
    case CALENDAR_EVENT_SET: return event_in_ranges(payload);
    case CALENDAR_BRAND_SET: return payload[0] >= 1 && payload[0] <= VENUE_CALENDAR_BRANDS_CAP;
    case CALENDAR_REJECTED: return payload[16] >= 1 && payload[16] <= 5;
    default: return true;
    }
}

void model_fill(venue_calendar_calendar *calendar, unsigned events, unsigned series) {
    memset(calendar, 0, sizeof *calendar);
    for (unsigned number = 0; number < events; number++) {
        venue_calendar_entry *entry = &calendar->events[number];
        entry->used = 1;
        entry->core.event_id[0] = 0xC0;
        entry->core.event_id[14] = (uint8_t)(number >> 8);
        entry->core.event_id[15] = (uint8_t)number;
        entry->core.start_utc = (int64_t)number * 3600;
        entry->core.end_utc = entry->core.start_utc + 7200;
        entry->core.brand = (uint8_t)(1 + number % 8);
        entry->core.status = (uint8_t)(number % 5);
    }
    calendar->event_count = events;
    for (unsigned number = 1; number <= series; number++) {
        calendar->series[number - 1].series_id[0] = 0x5E;
        calendar->series[number - 1].series_id[15] = (uint8_t)number;
    }
    calendar->series_count = series;
}

size_t model_between(const venue_calendar_calendar *calendar, int64_t from_utc, int64_t to_utc) {
    size_t count = 0;
    for (unsigned slot = 0; slot < VENUE_CALENDAR_EVENTS_CAP && from_utc < to_utc; slot++) {
        const calendar_event_set *core = &calendar->events[slot].core;
        int32_t first = eutime_night(core->start_utc, OFFSET);
        int32_t last = core->end_utc > core->start_utc ? eutime_night(core->end_utc - 1, OFFSET) : first;
        if (!calendar->events[slot].used || core->brand == 0) continue;
        if (eutime_night_start_utc(first, OFFSET) < to_utc && eutime_night_start_utc(last + 1, OFFSET) > from_utc) count++;
    }
    return count;
}

size_t model_upcoming(const venue_calendar_calendar *calendar, int64_t now_utc, uint8_t brand) {
    size_t count = 0;
    for (unsigned slot = 0; slot < VENUE_CALENDAR_EVENTS_CAP; slot++) {
        const calendar_event_set *core = &calendar->events[slot].core;
        bool member = brand == 0 || core->brand == brand;
        if (brand >= 1 && brand <= 8 && (core->extra_brands & (1u << (brand - 1))) != 0) member = true;
        if (calendar->events[slot].used && core->status == 1 && core->end_utc >= now_utc && member) count++;
    }
    return count;
}

size_t model_series_upcoming(const venue_calendar_calendar *calendar, const uint8_t series[16], int64_t now_utc) {
    size_t count = 0;
    for (unsigned slot = 0; slot < VENUE_CALENDAR_EVENTS_CAP && !zero_id(series); slot++) {
        const venue_calendar_entry *entry = &calendar->events[slot];
        if (entry->used && entry->core.brand != 0 && entry->core.status == 1 && entry->core.end_utc >= now_utc &&
            memcmp(entry->series, series, ID_BYTES) == 0) {
            count++;
        }
    }
    return count;
}

size_t model_series_count(const venue_calendar_calendar *calendar) {
    size_t count = 0;
    for (unsigned slot = 0; slot < VENUE_CALENDAR_SERIES_CAP; slot++) count += zero_id(calendar->series[slot].series_id) ? 0 : 1;
    return count;
}
