#ifndef TOOLS_CONVERT_VENUE_OLD_OLD_CALENDAR_H
#define TOOLS_CONVERT_VENUE_OLD_OLD_CALENDAR_H

#include <stddef.h>
#include <stdint.h>

enum { OLD_CAL_ID_BYTES = 16, OLD_CAL_TEXT = 56, OLD_CAL_BRAND_NAME = 28, OLD_CAL_BRAND_URL = 40, OLD_CAL_VERSION = 1 };

enum {
    OLD_CAL_EVENT_SET = 0x0110,
    OLD_CAL_EVENT_NAMED = 0x0111,
    OLD_CAL_EVENT_SLUGGED = 0x0112,
    OLD_CAL_BRAND_SET = 0x0113,
    OLD_CAL_EVENT_REMOVED = 0x0114,
    OLD_CAL_REJECTED = 0x0115,
    OLD_CAL_EVENT_SERIES_SET = 0x0116,
    OLD_CAL_SERIES_SET = 0x0117,
    OLD_CAL_SERIES_REMOVED = 0x0118
};

typedef struct old_cal_event_core_t {
    uint8_t identity[OLD_CAL_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    uint8_t brand;
    uint8_t extra_brands;
    uint8_t status;
    uint8_t kind;
    uint8_t flags;
    uint8_t reserved[3];
} old_cal_event_core_t;

typedef struct old_cal_event_text_t {
    uint8_t identity[OLD_CAL_ID_BYTES];
    char text[OLD_CAL_TEXT];
} old_cal_event_text_t;

typedef struct old_cal_brand_t {
    uint8_t brand;
    uint8_t reserved[3];
    char name[OLD_CAL_BRAND_NAME];
    char url_base[OLD_CAL_BRAND_URL];
} old_cal_brand_t;

typedef struct old_cal_event_id_t {
    uint8_t identity[OLD_CAL_ID_BYTES];
} old_cal_event_id_t;

typedef struct old_cal_rejected_t {
    uint8_t identity[OLD_CAL_ID_BYTES];
    uint8_t reason;
    uint8_t reserved[7];
} old_cal_rejected_t;

typedef struct old_cal_event_series_t {
    uint8_t identity[OLD_CAL_ID_BYTES];
    uint8_t series[OLD_CAL_ID_BYTES];
} old_cal_event_series_t;

typedef struct old_cal_series_t {
    uint8_t identity[OLD_CAL_ID_BYTES];
    char name[OLD_CAL_TEXT];
} old_cal_series_t;

typedef struct old_cal_series_id_t {
    uint8_t identity[OLD_CAL_ID_BYTES];
} old_cal_series_id_t;

_Static_assert(sizeof(old_cal_event_core_t) == 40, "the old event core is 40 bytes");
_Static_assert(offsetof(old_cal_event_core_t, start_utc) == 16, "old_cal_event_core_t.start_utc is at 16");
_Static_assert(offsetof(old_cal_event_core_t, end_utc) == 24, "old_cal_event_core_t.end_utc is at 24");
_Static_assert(offsetof(old_cal_event_core_t, brand) == 32, "old_cal_event_core_t.brand is at 32");
_Static_assert(offsetof(old_cal_event_core_t, reserved) == 37, "old_cal_event_core_t.reserved is at 37");
_Static_assert(sizeof(old_cal_event_text_t) == 72, "the old name and slug payloads are 72 bytes");
_Static_assert(offsetof(old_cal_event_text_t, text) == 16, "old_cal_event_text_t.text is at 16");
_Static_assert(sizeof(old_cal_brand_t) == 72, "the old brand payload is 72 bytes");
_Static_assert(offsetof(old_cal_brand_t, name) == 4, "old_cal_brand_t.name is at 4");
_Static_assert(offsetof(old_cal_brand_t, url_base) == 32, "old_cal_brand_t.url_base is at 32");
_Static_assert(sizeof(old_cal_event_id_t) == 16, "the old event id payload is 16 bytes");
_Static_assert(sizeof(old_cal_rejected_t) == 24, "the old calendar rejection is 24 bytes");
_Static_assert(offsetof(old_cal_rejected_t, reason) == 16, "old_cal_rejected_t.reason is at 16");
_Static_assert(sizeof(old_cal_event_series_t) == 32, "the old event series payload is 32 bytes");
_Static_assert(offsetof(old_cal_event_series_t, series) == 16, "old_cal_event_series_t.series is at 16");
_Static_assert(sizeof(old_cal_series_t) == 72, "the old series payload is 72 bytes");
_Static_assert(offsetof(old_cal_series_t, name) == 16, "old_cal_series_t.name is at 16");
_Static_assert(sizeof(old_cal_series_id_t) == 16, "the old series id payload is 16 bytes");

#endif
