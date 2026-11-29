#ifndef FORECAST_H
#define FORECAST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    FORECAST_NIGHTS_CAP = 1024,
    FORECAST_NIGHT_MIN = 10957,
    FORECAST_NIGHT_MAX = 47481,
    FORECAST_MAX_CENTS = 100000000,
    FORECAST_TYPE_VERSION = 1,
    FORECAST_IDS_AT = 0x10,
    FORECAST_SLICE = CLUB_SLICE_MONEY + 1
};

enum {
    FORECAST_PUT = CLUB_BASE_MONEY + CLUB_COMMANDS_AT + FORECAST_IDS_AT,
    FORECAST_DROP,
    FORECAST_SET = CLUB_BASE_MONEY + CLUB_FACTS_AT + FORECAST_IDS_AT,
    FORECAST_CLEARED,
    FORECAST_REJECTED
};

enum { FORECAST_HAS_LOW = 1, FORECAST_HAS_HIGH = 2, FORECAST_HAS_BAR = 4, FORECAST_HAS_DOOR = 8 };

typedef enum { FORECAST_SOURCE_IMPORT = 1, FORECAST_SOURCE_HAND = 2 } forecast_source_t;

typedef enum {
    FORECAST_REJECT_BAD_FIELD = 1,
    FORECAST_REJECT_BAD_NIGHT = 2,
    FORECAST_REJECT_BAD_AMOUNT = 3,
    FORECAST_REJECT_OLDER = 4,
    FORECAST_REJECT_FULL = 5
} forecast_reject_t;

typedef struct {
    int32_t night;
    uint8_t has;
    uint8_t source;
    uint8_t reserved[2];
    int64_t made_utc;
    int64_t low_cents;
    int64_t expected_cents;
    int64_t high_cents;
    int64_t bar_cents;
    int64_t door_cents;
} forecast_t;

typedef struct {
    int32_t night;
    uint32_t reserved;
} forecast_night_id_t;

typedef struct {
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
} forecast_rejected_t;

_Static_assert(sizeof(forecast_t) == 56, "FORECAST_PUT / FORECAST_SET payload is 56 bytes");
_Static_assert(offsetof(forecast_t, has) == 4, "forecast_t has no implicit padding");
_Static_assert(offsetof(forecast_t, source) == 5, "forecast_t has no implicit padding");
_Static_assert(offsetof(forecast_t, made_utc) == 8, "forecast_t has no implicit padding");
_Static_assert(offsetof(forecast_t, low_cents) == 16, "forecast_t has no implicit padding");
_Static_assert(offsetof(forecast_t, expected_cents) == 24, "forecast_t has no implicit padding");
_Static_assert(offsetof(forecast_t, high_cents) == 32, "forecast_t has no implicit padding");
_Static_assert(offsetof(forecast_t, bar_cents) == 40, "forecast_t has no implicit padding");
_Static_assert(offsetof(forecast_t, door_cents) == 48, "forecast_t has no implicit padding");
_Static_assert(sizeof(forecast_night_id_t) == 8, "FORECAST_DROP / FORECAST_CLEARED payload is 8 bytes");
_Static_assert(sizeof(forecast_rejected_t) == 8, "FORECAST_REJECTED payload is 8 bytes");
_Static_assert(offsetof(forecast_rejected_t, command) == 4, "forecast_rejected_t has no implicit padding");
_Static_assert(offsetof(forecast_rejected_t, reason) == 6, "forecast_rejected_t has no implicit padding");
_Static_assert(sizeof(forecast_t) <= EV_PAYLOAD_BYTES, "every payload fits an event");

typedef struct {
    forecast_t nights[FORECAST_NIGHTS_CAP];
    uint32_t n_nights;
    uint32_t n_rejected;
} forecast_slice_t;

_Static_assert(sizeof(forecast_slice_t) == 57352, "the forecast slice is 57,352 bytes");

extern const ev_type_t forecast_types[];
extern const size_t forecast_n_types;
extern const club_module_t forecast_module;

void forecast_fold(void *slice, const ev_t *e);
void forecast_react(const void *const *slices, const ev_t *e, rx_emit_t *out);

const forecast_t *forecast_night(const forecast_slice_t *s, int32_t night);
bool forecast_full(const forecast_slice_t *s);
#endif
