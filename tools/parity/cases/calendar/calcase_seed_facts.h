#ifndef TOOLS_PARITY_CASES_CALENDAR_CALCASE_SEED_FACTS_H
#define TOOLS_PARITY_CASES_CALENDAR_CALCASE_SEED_FACTS_H

#include <stddef.h>
#include <stdint.h>

enum {
    SEED_HOUR = 3600,
    SEED_DAY = 86400,
    SEED_DEC_04_2200 = 1796414400,
    SEED_DEC_05_0100 = 1796425200,
    SEED_DEC_05_0600 = 1796443200,
    SEED_DEC_05_2300 = 1796504400,
    SEED_DEC_06_0700 = 1796533200,
    SEED_DEC_07_0400 = 1796608800,
    SEED_MAR_28_2200 = 1774728000,
    SEED_MAR_29_0600 = 1774753200,
    SEED_MAR_29_1200 = 1774774800,
    SEED_OCT_24_2200 = 1792868400,
    SEED_OCT_25_0600 = 1792900800,
    SEED_OCT_25_1200 = 1792922400
};

enum { SEED_STATUS_DRAFT = 0, SEED_STATUS_PUBLISHED = 1, SEED_STATUS_CANCELLED = 3, SEED_STATUS_UNKNOWN = 9 };

typedef struct seed_event {
    uint32_t number;
    int64_t start_utc;
    int64_t end_utc;
    uint8_t brand;
    uint8_t extra_brands;
    uint8_t status;
    uint8_t kind;
    uint8_t flags;
} seed_event;

void seed_begin(uint8_t event_tag, uint8_t series_tag);
void seed_brand(uint8_t number, const char *name, const char *url_base);
void seed_event_put(const seed_event *event, const char *name, const char *slug);
void seed_event_published(uint32_t number, int64_t start_utc, int64_t end_utc, const char *name);
void seed_event_bytes(uint32_t number, const char *bytes, size_t length);
void seed_series_put(uint32_t number, const char *name);
void seed_series_bytes(uint32_t number, const char *bytes, size_t length);
void seed_in_series(uint32_t event_number, uint32_t series_number);
void seed_series_removed(uint32_t number);
const void *seed_image_of(size_t *bytes);

#endif
