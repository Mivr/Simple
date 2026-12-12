#ifndef SYSTEMS_OUTSIDE_D1_D1_PARSE_D1_PARSE_H
#define SYSTEMS_OUTSIDE_D1_D1_PARSE_D1_PARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/d1/catalog/d1_catalog.h"

enum {
    D1_PARSE_EVENTS_PAGE = 50, D1_PARSE_SERIES_PAGE = 200, D1_PARSE_RESV_PAGE = 25, D1_PARSE_MISSING_PAGE = 128,
    D1_PARSE_MISSING_DROP_MAX = 32, D1_PARSE_PUSH_ROUNDS_MAX = 5, D1_PARSE_SLICE_ROWS = 63, D1_PARSE_SLICES_MAX = 13,
    D1_PARSE_KIND_MOST = 64, D1_PARSE_BRANDS_MAX = 8, D1_PARSE_BRAND_NAME_MAX = 28, D1_PARSE_BRAND_URL_MAX = 40,
    D1_PARSE_REASON_BYTES = 40, D1_PARSE_UTC_OFFSET_S = 7200, D1_PARSE_HTTP_OK = 200, D1_PARSE_SCRATCH_BYTES = 20480,
    D1_PARSE_CALLS = 4
};

enum {
    D1_PARSE_DRIVER_ANSWERED, D1_PARSE_DRIVER_UNREACHABLE, D1_PARSE_DRIVER_TLS, D1_PARSE_DRIVER_TIMEOUT,
    D1_PARSE_DRIVER_TOO_LARGE, D1_PARSE_DRIVER_BAD_ANSWER, D1_PARSE_DRIVER_NO_SECRET, D1_PARSE_DRIVER_BUSY,
    D1_PARSE_DRIVER_NO_ROOM, D1_PARSE_DRIVER_AGAIN
};

typedef struct d1_parse_brand {
    uint8_t outside[D1_ID_BYTES];
    uint8_t brand, name_bytes, url_bytes;
    uint8_t reserved[5];
    char name[D1_PARSE_BRAND_NAME_MAX];
    char url[D1_PARSE_BRAND_URL_MAX];
    uint8_t reserved_tail[4];
} d1_parse_brand;

typedef struct d1_parse_brands {
    d1_parse_brand brand[D1_PARSE_BRANDS_MAX];
    uint8_t count;
    uint8_t reserved[7];
} d1_parse_brands;

typedef struct d1_parse_book {
    uint64_t go_seq;
    uint32_t call, retry_after_s;
    uint16_t operation;
    uint8_t answered;
    uint8_t reserved[5];
    uint8_t arg[D1_ARG_BYTES];
} d1_parse_book;

typedef struct d1_parse_range {
    uint64_t first_seq, last_seq;
    uint16_t operation;
    uint8_t held, answered;
    uint8_t reserved[4];
    uint8_t arg[D1_ARG_BYTES];
} d1_parse_range;

typedef struct d1_parse_walk {
    d1_parse_book calls[D1_PARSE_CALLS];
    uint64_t active, step_first;
    d1_parse_next next;
    uint8_t walking;
    uint8_t reserved[3];
    uint32_t wake_s;
    d1_parse_range current;
    d1_parse_range ended;
    uint32_t tick_at_s;
    uint32_t tick_reserved;
} d1_parse_walk;

typedef struct d1_parse_scratch {
    _Alignas(16) unsigned char bytes[D1_PARSE_SCRATCH_BYTES];
} d1_parse_scratch;

typedef struct d1_parse_state {
    d1_parse_walk walk;
    d1_parse_brands brands;
} d1_parse_state;

_Static_assert(sizeof(d1_parse_brand) == 96, "a brand is 96 bytes");
_Static_assert(sizeof(d1_parse_brands) == 776, "the brands are 776 bytes");
_Static_assert(sizeof(d1_parse_book) == 80, "the book is 80 bytes");
_Static_assert(sizeof(d1_parse_range) == 80, "a range is 80 bytes");
_Static_assert(sizeof(d1_parse_walk) == 672, "the walk is 672 bytes");
_Static_assert(D1_PARSE_REASON_BYTES == D1_DONE_CHANGE_TAIL_BYTES, "a reason fills the tail of a change result");
_Static_assert(sizeof(d1_parse_brand) == sizeof(d1_brand_row), "a brand is one record of d1.brands_set");

void d1_parse_brands_from(const d1_brands_set *event, ev_bytes rows, d1_parse_brands *brands);
clockwake_need d1_parse_need(const d1_parse_walk *walk, int64_t time_us);
clockwake_need d1_parse_need_view(const ev_view *view, int64_t time_us);

extern const clockwake_probe d1_parse_clock_probe;

extern const ev_module d1_parse_module;

#endif
