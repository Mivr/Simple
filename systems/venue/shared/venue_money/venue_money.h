#ifndef SYSTEMS_VENUE_SHARED_VENUE_MONEY_VENUE_MONEY_H
#define SYSTEMS_VENUE_SHARED_VENUE_MONEY_VENUE_MONEY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"

enum {
    VENUE_MONEY_NIGHTS_CAP = 1024,
    VENUE_MONEY_DEVICES_CAP = 8,
    VENUE_MONEY_LANES = 2,
    VENUE_MONEY_LANE_DOOR = 0,
    VENUE_MONEY_LANE_BAR = 1,
    VENUE_MONEY_LANE_HOURS = 24,
    VENUE_MONEY_NIGHT_MIN = 10957,
    VENUE_MONEY_NIGHT_MAX = 47481,
    VENUE_MONEY_SERIAL_MAX = 16,
    VENUE_MONEY_MEMORY_MAX = 16,
    VENUE_MONEY_LABEL_MAX = 16,
    VENUE_MONEY_NIGHT_BYTES = 392,
    VENUE_MONEY_STATE_BYTES = 402000
};

typedef struct venue_money_hour {
    uint16_t receipts;
    uint16_t reserved;
    int32_t cents;
} venue_money_hour;

typedef struct venue_money_night {
    int32_t night;
    uint8_t source;
    uint8_t final;
    uint8_t reserved[2];
    venue_money_hour hours[VENUE_MONEY_LANES][VENUE_MONEY_LANE_HOURS];
} venue_money_night;

typedef books_fiscal_device_set venue_money_device;

typedef struct venue_money_money {
    venue_money_night night[VENUE_MONEY_NIGHTS_CAP];
    venue_money_device device[VENUE_MONEY_DEVICES_CAP];
    uint32_t n_nights;
    uint32_t n_devices;
    uint32_t n_rejected;
    uint32_t reserved;
} venue_money_money;

typedef struct venue_money_state {
    venue_money_money money;
} venue_money_state;

_Static_assert(sizeof(venue_money_hour) == sizeof(money_sales_hour), "an hour record is the figures' record");
_Static_assert(sizeof(venue_money_hour) == 8, "an hour record is 8 bytes");
_Static_assert(offsetof(venue_money_hour, cents) == 4, "venue_money_hour has no implicit padding");
_Static_assert(sizeof(venue_money_night) == VENUE_MONEY_NIGHT_BYTES, "a night record is 392 bytes");
_Static_assert(offsetof(venue_money_night, hours) == 8, "venue_money_night has no implicit padding");
_Static_assert(sizeof(venue_money_device) == 72, "a device record is 72 bytes");
_Static_assert(sizeof(venue_money_money) == VENUE_MONEY_STATE_BYTES, "the money state is 402000 bytes");
_Static_assert(sizeof(venue_money_state) == VENUE_MONEY_STATE_BYTES, "the module state is the money state");
_Static_assert(VENUE_MONEY_LANES * VENUE_MONEY_LANE_HOURS == MONEY_FIGURE_HOURS, "48 hour records per night");
_Static_assert(VENUE_MONEY_NIGHT_MIN == MONEY_NIGHT_MIN && VENUE_MONEY_NIGHT_MAX == MONEY_NIGHT_MAX, "the night range");
_Static_assert(VENUE_MONEY_DEVICES_CAP == BOOKS_DEVICES_MAX, "the device count of the books");
_Static_assert(VENUE_MONEY_SERIAL_MAX == BOOKS_SERIAL_MAX && VENUE_MONEY_MEMORY_MAX == BOOKS_MEMORY_MAX,
               "the serial and memory texts of the books");
_Static_assert(VENUE_MONEY_LABEL_MAX == BOOKS_DEVICE_LABEL_MAX, "the label text of the books");

extern const ev_module venue_money_module;

const venue_money_night *venue_money_night_at(const venue_money_money *state, size_t index);
const venue_money_night *venue_money_night_of(const venue_money_money *state, int32_t night);
bool venue_money_night_final(const venue_money_money *state, int32_t night);
const venue_money_hour *venue_money_hour_of(const venue_money_night *night, uint32_t lane, uint32_t hour);
uint32_t venue_money_night_count(const venue_money_money *state);
const venue_money_device *venue_money_device_of(const venue_money_money *state, uint8_t device);
bool venue_money_device_active(const venue_money_money *state, uint8_t device, int32_t month_day);
core_str_t venue_money_device_label(const venue_money_device *device);
uint32_t venue_money_device_count(const venue_money_money *state);

#endif
