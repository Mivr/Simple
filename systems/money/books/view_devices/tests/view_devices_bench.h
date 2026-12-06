#ifndef SYSTEMS_MONEY_BOOKS_VIEW_DEVICES_TESTS_VIEW_DEVICES_BENCH_H
#define SYSTEMS_MONEY_BOOKS_VIEW_DEVICES_TESTS_VIEW_DEVICES_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/books/view_devices/view_devices.h"

enum {
    DEVICES_SYSTEM = 2,
    DEVICES_SLOT = 5,
    DEVICES_CAPTURE_BYTES = 70000,
    DEVICES_BAR = 1,
    DEVICES_DOOR = 2,
    DEVICES_TAIL_MAX = 4096
};

extern const char devices_not_available[];

typedef struct devices_capture {
    unsigned char bytes[DEVICES_CAPTURE_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint16_t spare;
    uint32_t reserves;
    uint32_t commits;
} devices_capture;

typedef struct devices_direct {
    const unsigned char *tail;
    uint32_t tail_bytes;
    bool without_fiscal;
    bool without_months;
    bool without_sales;
} devices_direct;

typedef struct devices_device_seed {
    const char *label;
    const char *serial;
    const char *memory;
    uint8_t vendor;
    uint8_t register_kind;
    uint8_t mirror;
    uint8_t pos_register;
    const char *from;
    const char *until;
} devices_device_seed;

typedef struct devices_report_seed {
    uint8_t device;
    uint8_t kind;
    uint8_t source;
    uint8_t flags;
    uint8_t review;
    uint16_t currency;
    const char *month;
    int64_t amounts[BOOKS_AMOUNTS];
    uint16_t rates[BOOKS_RATES];
    uint32_t file;
    uint32_t first_z;
    uint32_t last_z;
    uint8_t z_count;
} devices_report_seed;

typedef struct devices_sale {
    const char *night;
    uint8_t register_kind;
    bool refund;
    int32_t cash;
    int32_t card;
    int32_t tip;
} devices_sale;

bool devices_open(void);
evtest_kit *devices_kit(void);
fiscal_book *devices_book(void);
monthend_months *devices_months(void);
money_sales_shared_sales *devices_sales(void);
int32_t devices_day(const char *text);
uint8_t devices_device(const devices_device_seed *seed);
bool devices_report(const devices_report_seed *seed);
bool devices_receipt(const devices_sale *sale);
bool devices_waive(const char *month, uint8_t subject, uint8_t report);
const char *devices_joined(const char *const *parts, size_t count);
bool devices_door(void);
bool devices_november(void);

books_answered devices_answered(uint16_t tool, uint8_t outcome);
books_answered devices_read(uint16_t tool, const char *month, bool given);

evtest_rc devices_deliver(const books_answered *answered, const void *tail, uint32_t tail_bytes, bool stored);
bool devices_rendered(core_str_t *text, bool *is_error);
bool devices_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error);
uint32_t devices_outputs(void);
const char *devices_text(const books_answered *answered, bool *is_error);
const char *devices_says(const books_answered *answered);
bool devices_error_is(const books_answered *answered, const char *tail, const char *expected);
bool devices_broken_reply(const books_answered *answered, const char *tail, bool stored);
void devices_direct_run(const books_answered *answered, const devices_direct *given, devices_capture *capture);

#endif
