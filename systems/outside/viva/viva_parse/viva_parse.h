#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_VIVA_PARSE_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_VIVA_PARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/viva/catalog/viva_catalog.h"

enum {
    VIVA_PARSE_CALLS = 4,
    VIVA_PARSE_KIND_MOST = 64,
    VIVA_PARSE_SLICE_ROWS = 64,
    VIVA_PARSE_SLICES_MAX = 13,
    VIVA_PARSE_ROWS_MAX = VIVA_PARSE_SLICE_ROWS * VIVA_PARSE_SLICES_MAX,
    VIVA_PARSE_PAYEES_MAX = 128,
    VIVA_PARSE_PAYEES_SLICE = 32,
    VIVA_PARSE_TERMINALS_MAX = 16,
    VIVA_PARSE_TXN_PAGE_ROWS = 500,
    VIVA_PARSE_UTC_OFFSET_S = 7200,
    VIVA_PARSE_CURRENCY_EUR = 978,
    VIVA_PARSE_DEFAULT_HISTORY_S = 604800,
    VIVA_PARSE_START_SECOND_OF_DAY = 43200,
    VIVA_PARSE_START_WINDOW_S = 1800,
    VIVA_PARSE_WINDOW_LIMIT_S = 259200,
    VIVA_PARSE_PLAIN_EXPIRES_IN = 0,
    VIVA_PARSE_HTTP_OK = 200,
    VIVA_PARSE_SCRATCH_BYTES = 40960
};

enum { VIVA_PARSE_PHASE_ROWS = 0, VIVA_PARSE_PHASE_PAYEES = 1 };

enum {
    VIVA_PARSE_DRIVER_ANSWERED = 0,
    VIVA_PARSE_DRIVER_UNREACHABLE = 1,
    VIVA_PARSE_DRIVER_TLS = 2,
    VIVA_PARSE_DRIVER_TIMEOUT = 3,
    VIVA_PARSE_DRIVER_TOO_LARGE = 4,
    VIVA_PARSE_DRIVER_BAD_ANSWER = 5,
    VIVA_PARSE_DRIVER_NO_SECRET = 6,
    VIVA_PARSE_DRIVER_BUSY = 7,
    VIVA_PARSE_DRIVER_NO_ROOM = 8,
    VIVA_PARSE_DRIVER_AGAIN = 9
};

typedef struct viva_parse_book {
    uint64_t go_seq;
    uint32_t call;
    uint32_t retry_after_s;
    uint16_t operation;
    uint8_t answered;
    uint8_t reserved[5];
    uint8_t arg[VIVA_ARG_BYTES];
} viva_parse_book;

typedef struct viva_parse_range {
    uint64_t first_seq;
    uint64_t last_seq;
    uint16_t operation;
    uint8_t held;
    uint8_t answered;
    uint8_t reserved[4];
    uint8_t arg[VIVA_ARG_BYTES];
} viva_parse_range;

typedef struct viva_parse_walk {
    viva_parse_book calls[VIVA_PARSE_CALLS];
    uint64_t active;
    uint64_t step_first;
    viva_parse_next next;
    uint8_t walking;
    uint8_t slices;
    uint8_t reserved[2];
    uint32_t wake_s;
    viva_parse_range current;
    viva_parse_range ended;
    uint32_t tick_at_s;
    uint32_t tick_reserved;
} viva_parse_walk;

typedef struct viva_parse_config {
    uint32_t terminals[VIVA_PARSE_TERMINALS_MAX];
    int32_t start_day;
    uint8_t terminal_count;
    uint8_t start_set;
    uint8_t reserved[2];
} viva_parse_config;

typedef struct viva_parse_scratch {
    _Alignas(16) unsigned char bytes[VIVA_PARSE_SCRATCH_BYTES];
} viva_parse_scratch;

typedef struct viva_parse_state {
    viva_parse_walk walk;
    viva_parse_config config;
} viva_parse_state;

_Static_assert(sizeof(viva_parse_book) == 80, "a book is 80 bytes");
_Static_assert(sizeof(viva_parse_range) == 80, "a range is 80 bytes");
_Static_assert(sizeof(viva_parse_walk) == 672, "the walk is 672 bytes");
_Static_assert(sizeof(viva_parse_config) == 72, "the config is 72 bytes");
_Static_assert(VIVA_PARSE_TERMINALS_MAX == VIVA_CONFIG_TERMINALS, "the config holds every terminal of viva.config_set");

void viva_parse_config_from(const viva_config_set *event, viva_parse_config *config);
clockwake_need viva_parse_need(const viva_parse_walk *walk, int64_t time_us);
clockwake_need viva_parse_need_view(const ev_view *view, int64_t time_us);

extern const clockwake_probe viva_parse_clock_probe;

extern const ev_module viva_parse_module;

#endif
