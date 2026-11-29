#ifndef CAL_H
#define CAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum { CAL_EVENTS_CAP = 512, CAL_BRANDS_CAP = 8, CAL_TEXT = 56 };

enum {
    CAL_PUT_EVENT = 0x0100,
    CAL_PUT_NAME,
    CAL_PUT_SLUG,
    CAL_PUT_BRAND,
    CAL_DROP_EVENT,
    CAL_EVENT_SET = 0x0110,
    CAL_EVENT_NAMED,
    CAL_EVENT_SLUGGED,
    CAL_BRAND_SET,
    CAL_EVENT_REMOVED,
    CAL_REJECTED
};

enum { CAL_SERIES_CAP = 64, CAL_GAP_REMOVES_MAX = 8 };

enum {
    CAL_PUT_EVENT_SERIES = 0x0105,
    CAL_PUT_SERIES,
    CAL_DROP_SERIES,
    CAL_DROP_EVENT_GAP,
    CAL_DROP_SERIES_GAP,
    CAL_EVENT_SERIES_SET = 0x0116,
    CAL_SERIES_SET,
    CAL_SERIES_REMOVED
};

typedef struct {
    uint8_t id[16];
    int64_t start_utc, end_utc;
    uint8_t brand;
    uint8_t extra_brands;
    uint8_t status;
    uint8_t kind;
    uint8_t flags;
    uint8_t reserved[3];
} cal_event_core_t;

typedef struct {
    uint8_t id[16];
    char text[CAL_TEXT];
} cal_event_text_t;

typedef struct {
    uint8_t brand;
    uint8_t reserved[3];
    char name[28];
    char url_base[40];
} cal_brand_t;

typedef struct {
    uint8_t id[16];
} cal_event_id_t;

typedef struct {
    uint8_t id[16];
    uint8_t reason;
    uint8_t reserved[7];
} cal_rejected_t;

enum { CAL_REJECT_FULL = 1, CAL_REJECT_BAD_BRAND = 2, CAL_REJECT_BAD_TIME = 3, CAL_REJECT_BAD_TEXT = 4 };

enum { CAL_REJECT_BAD_SERIES = 5 };

typedef struct {
    uint8_t id[16];
    uint8_t series[16];
} cal_event_series_t;

typedef struct {
    uint8_t id[16];
    char name[CAL_TEXT];
} cal_series_t;

typedef struct {
    uint8_t id[16];
} cal_series_id_t;

enum { CAL_GAP_FROM_LOWEST = 1, CAL_GAP_TO_HIGHEST = 2 };

typedef struct {
    uint8_t after[16];
    uint8_t before[16];
    uint8_t bounds;
    uint8_t reserved[7];
} cal_gap_t;

_Static_assert(sizeof(cal_event_core_t) == 40, "CAL_PUT_EVENT / CAL_EVENT_SET payload is 40 bytes");
_Static_assert(offsetof(cal_event_core_t, start_utc) == 16, "cal_event_core_t has no implicit padding");
_Static_assert(offsetof(cal_event_core_t, end_utc) == 24, "cal_event_core_t has no implicit padding");
_Static_assert(offsetof(cal_event_core_t, brand) == 32, "cal_event_core_t has no implicit padding");
_Static_assert(offsetof(cal_event_core_t, reserved) == 37, "cal_event_core_t has no implicit padding");
_Static_assert(sizeof(cal_event_text_t) == 72, "name and slug payloads are 72 bytes");
_Static_assert(offsetof(cal_event_text_t, text) == 16, "cal_event_text_t has no implicit padding");
_Static_assert(sizeof(cal_brand_t) == 72, "CAL_PUT_BRAND / CAL_BRAND_SET payload is 72 bytes");
_Static_assert(offsetof(cal_brand_t, name) == 4, "cal_brand_t has no implicit padding");
_Static_assert(offsetof(cal_brand_t, url_base) == 32, "cal_brand_t has no implicit padding");
_Static_assert(sizeof(cal_event_id_t) == 16, "CAL_DROP_EVENT / CAL_EVENT_REMOVED payload is 16 bytes");
_Static_assert(sizeof(cal_rejected_t) == 24, "CAL_REJECTED payload is 24 bytes");
_Static_assert(offsetof(cal_rejected_t, reason) == 16, "cal_rejected_t has no implicit padding");
_Static_assert(sizeof(cal_event_text_t) <= EV_PAYLOAD_BYTES, "every payload fits an event");
_Static_assert(sizeof(cal_brand_t) <= EV_PAYLOAD_BYTES, "every payload fits an event");
_Static_assert(CAL_BRANDS_CAP <= 8, "extra_brands has one bit per brand");
_Static_assert(CAL_PUT_EVENT == CLUB_BASE_CALENDAR, "calendar commands start at the calendar base");
_Static_assert(CAL_DROP_SERIES_GAP < CAL_EVENT_SET, "calendar commands stay in 0x0100..0x010F");
_Static_assert(CAL_SERIES_REMOVED < CLUB_BASE_CALENDAR + 0x20, "calendar facts stay in 0x0110..0x011F");
_Static_assert(sizeof(cal_event_series_t) == 32, "CAL_PUT_EVENT_SERIES / CAL_EVENT_SERIES_SET payload is 32 bytes");
_Static_assert(offsetof(cal_event_series_t, series) == 16, "cal_event_series_t has no implicit padding");
_Static_assert(sizeof(cal_series_t) == 72, "CAL_PUT_SERIES / CAL_SERIES_SET payload is 72 bytes");
_Static_assert(offsetof(cal_series_t, name) == 16, "cal_series_t has no implicit padding");
_Static_assert(sizeof(cal_series_id_t) == 16, "CAL_DROP_SERIES / CAL_SERIES_REMOVED payload is 16 bytes");
_Static_assert(sizeof(cal_gap_t) == 40, "CAL_DROP_EVENT_GAP / CAL_DROP_SERIES_GAP payload is 40 bytes");
_Static_assert(offsetof(cal_gap_t, before) == 16, "cal_gap_t has no implicit padding");
_Static_assert(offsetof(cal_gap_t, bounds) == 32, "cal_gap_t has no implicit padding");
_Static_assert(offsetof(cal_gap_t, reserved) == 33, "cal_gap_t has no implicit padding");
_Static_assert(CAL_GAP_REMOVES_MAX <= RX_MAX_EMIT, "one gap command fits one emit buffer");

typedef struct {
    cal_event_core_t core;
    char name[CAL_TEXT];
    char slug[CAL_TEXT];
    bool used;
    uint8_t series[16];
} cal_entry_t;

typedef struct {
    cal_entry_t ev[CAL_EVENTS_CAP];
    cal_brand_t brand[CAL_BRANDS_CAP];
    uint32_t n_events;
    uint32_t n_rejected;
    cal_series_t series[CAL_SERIES_CAP];
    uint32_t n_series;
} cal_slice_t;

_Static_assert(offsetof(cal_entry_t, series) == 153, "the series id follows the wave 1 entry bytes");
_Static_assert(sizeof(cal_slice_t) <= 256u * 1024u, "the calendar slice stays at or under 256 KB");

extern const ev_type_t cal_types[];
extern const size_t cal_n_types;

void cal_fold(void *slice, const ev_t *e);
void cal_import_react(const void *const *slices, const ev_t *e, rx_emit_t *out);

size_t cal_upcoming(const cal_slice_t *s, int64_t now_utc, uint8_t brand, const cal_entry_t **out, size_t cap);

const cal_entry_t *cal_event(const cal_slice_t *s, const uint8_t id[16]);
size_t cal_events_between(const cal_slice_t *s, int64_t from_utc, int64_t to_utc, const cal_entry_t **out, size_t cap);
size_t cal_events_on_night(const cal_slice_t *s, int32_t night, const cal_entry_t **out, size_t cap);
int32_t cal_event_night(const cal_entry_t *e);
bool cal_event_series(const cal_slice_t *s, const uint8_t id[16], uint8_t series[16]);
core_str_t cal_series_name(const cal_slice_t *s, const uint8_t series[16]);
const cal_series_t *cal_series(const cal_slice_t *s, const uint8_t series[16]);
size_t cal_series_list(const cal_slice_t *s, const cal_series_t **out, size_t cap);
size_t cal_series_upcoming(const cal_slice_t *s, const uint8_t series[16], int64_t now_utc);

extern const club_module_t cal_module;
#endif
