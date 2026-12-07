#ifndef SYSTEMS_MONEY_MONEY_FORECAST_FORECAST_H
#define SYSTEMS_MONEY_MONEY_FORECAST_FORECAST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/money/catalog/money_catalog.h"

enum {
    FORECAST_CAP = 1024,
    FORECAST_RECORD_BYTES = 56,
    FORECAST_NIGHTS_BYTES = 57352,
    FORECAST_REJECT_BAD_NIGHT = 2,
    FORECAST_REJECT_BAD_AMOUNT = 3,
    FORECAST_PART_LOW = 1,
    FORECAST_PART_HIGH = 2,
    FORECAST_PART_BAR = 4,
    FORECAST_PART_DOOR = 8
};

typedef struct forecast_record {
    int32_t night;
    uint8_t has;
    uint8_t source;
    uint8_t reserved[2];
    int64_t low_cents;
    int64_t expected_cents;
    int64_t high_cents;
    int64_t bar_cents;
    int64_t door_cents;
    int64_t made_utc;
} forecast_record;

typedef struct forecast_nights {
    forecast_record record[FORECAST_CAP];
    uint32_t n_nights;
    uint32_t n_rejected;
} forecast_nights;

typedef struct forecast_state {
    forecast_nights nights;
} forecast_state;

_Static_assert(sizeof(forecast_record) == FORECAST_RECORD_BYTES, "a forecast record is 56 bytes");
_Static_assert(offsetof(forecast_record, has) == offsetof(money_forecast_set, has), "the record starts as the set fact");
_Static_assert(offsetof(forecast_record, source) == offsetof(money_forecast_set, source), "the record starts as the set fact");
_Static_assert(offsetof(forecast_record, low_cents) == offsetof(money_forecast_set, low_cents), "the record starts as the set fact");
_Static_assert(offsetof(forecast_record, door_cents) == offsetof(money_forecast_set, door_cents), "the record starts as the set fact");
_Static_assert(offsetof(forecast_record, made_utc) == sizeof(money_forecast_set), "the made time follows the set fact");
_Static_assert(sizeof(forecast_nights) == FORECAST_NIGHTS_BYTES, "the forecast table is 57,352 bytes");
_Static_assert(sizeof(forecast_state) % EV_ALIGN == 0, "the state keeps 8-byte alignment");

extern const ev_module forecast_module;

uint32_t forecast_stored(const forecast_nights *nights);
const forecast_record *forecast_find(const forecast_nights *nights, int32_t night);
bool forecast_full(const forecast_nights *nights);

#endif
