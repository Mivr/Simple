#include "tools/parity/cases/calendar/calcase_seed_facts.h"

#include <string.h>

#include "tools/convert/venue/old/old_calendar.h"
#include "tools/dump/new/fixture/dumpfixture.h"

static uint8_t event_tag_now;
static uint8_t series_tag_now;

static void fill_id(uint8_t *identity, uint8_t tag, uint32_t number) {
    memset(identity, 0, OLD_CAL_ID_BYTES);
    identity[0] = tag;
    identity[12] = (uint8_t)(number >> 24);
    identity[13] = (uint8_t)(number >> 16);
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

static void copy_text(char *into, size_t capacity, const char *from, size_t length) {
    memcpy(into, from, length < capacity ? length : capacity);
}

void seed_begin(uint8_t event_tag, uint8_t series_tag) {
    event_tag_now = event_tag;
    series_tag_now = series_tag;
    dump_fixture_start();
}

const void *seed_image_of(size_t *bytes) {
    return fixture_image(bytes);
}

void seed_brand(uint8_t number, const char *name, const char *url_base) {
    old_cal_brand_t payload;
    memset(&payload, 0, sizeof payload);
    payload.brand = number;
    copy_text(payload.name, sizeof payload.name, name, strlen(name));
    copy_text(payload.url_base, sizeof payload.url_base, url_base, strlen(url_base));
    fixture_fact(OLD_CAL_BRAND_SET, &payload, sizeof payload);
}

static void put_text(uint16_t type, uint32_t number, const char *bytes, size_t length) {
    old_cal_event_text_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.identity, event_tag_now, number);
    copy_text(payload.text, sizeof payload.text, bytes, length);
    fixture_fact(type, &payload, sizeof payload);
}

void seed_event_bytes(uint32_t number, const char *bytes, size_t length) {
    put_text(OLD_CAL_EVENT_NAMED, number, bytes, length);
}

void seed_event_put(const seed_event *event, const char *name, const char *slug) {
    old_cal_event_core_t core;
    memset(&core, 0, sizeof core);
    fill_id(core.identity, event_tag_now, event->number);
    core.start_utc = event->start_utc;
    core.end_utc = event->end_utc;
    core.brand = event->brand;
    core.extra_brands = event->extra_brands;
    core.status = event->status;
    core.kind = event->kind;
    core.flags = event->flags;
    fixture_fact(OLD_CAL_EVENT_SET, &core, sizeof core);
    if (name != NULL) {
        put_text(OLD_CAL_EVENT_NAMED, event->number, name, strlen(name));
    }
    if (slug != NULL && slug[0] != 0) {
        put_text(OLD_CAL_EVENT_SLUGGED, event->number, slug, strlen(slug));
    }
}

void seed_event_published(uint32_t number, int64_t start_utc, int64_t end_utc, const char *name) {
    seed_event event = {number, start_utc, end_utc, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event_put(&event, name, NULL);
}

void seed_series_bytes(uint32_t number, const char *bytes, size_t length) {
    old_cal_series_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.identity, series_tag_now, number);
    copy_text(payload.name, sizeof payload.name, bytes, length);
    fixture_fact(OLD_CAL_SERIES_SET, &payload, sizeof payload);
}

void seed_series_put(uint32_t number, const char *name) {
    seed_series_bytes(number, name, strlen(name));
}

void seed_in_series(uint32_t event_number, uint32_t series_number) {
    old_cal_event_series_t payload;
    fill_id(payload.identity, event_tag_now, event_number);
    fill_id(payload.series, series_tag_now, series_number);
    fixture_fact(OLD_CAL_EVENT_SERIES_SET, &payload, sizeof payload);
}

void seed_series_removed(uint32_t number) {
    old_cal_series_id_t payload;
    fill_id(payload.identity, series_tag_now, number);
    fixture_fact(OLD_CAL_SERIES_REMOVED, &payload, sizeof payload);
}
