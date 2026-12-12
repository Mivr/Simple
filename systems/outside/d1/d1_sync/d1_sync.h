#ifndef SYSTEMS_OUTSIDE_D1_D1_SYNC_D1_SYNC_H
#define SYSTEMS_OUTSIDE_D1_D1_SYNC_D1_SYNC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"

enum {
    D1_SYNC_SERVICE = 1,
    D1_SYNC_ATTEMPTS = 1,
    D1_SYNC_BUDGET_READ_MS = 10000,
    D1_SYNC_BUDGET_WRITE_MS = 15000,
    D1_SYNC_RESV_PERIOD_S = 60,
    D1_SYNC_CALENDAR_PERIOD_S = 600,
    D1_SYNC_RECONCILE_PERIOD_S = 3600,
    D1_SYNC_RETRY_FIRST_S = 60,
    D1_SYNC_RETRY_MAX_S = 900,
    D1_SYNC_UNAUTHORIZED_WAIT_S = 900,
    D1_SYNC_LIMITED_WAIT_S = 360,
    D1_SYNC_RETRY_AFTER_MAX_S = 3600,
    D1_SYNC_OVERLAP_MS = 120000,
    D1_SYNC_GIVE_UP_S = 120,
    D1_SYNC_CALL_COST_S = 6,
    D1_SYNC_BURST_CALLS = 20,
    D1_SYNC_EVENTS_PAGE = 50,
    D1_SYNC_SERIES_PAGE = 200,
    D1_SYNC_RESV_PAGE = 25,
    D1_SYNC_MISSING_PAGE = 128,
    D1_SYNC_EVENTS_PAGES_MAX = 16,
    D1_SYNC_SERIES_PAGES_MAX = 4,
    D1_SYNC_RESV_PAGES_MAX = 128,
    D1_SYNC_MISSING_PAGES_MAX = 32,
    D1_SYNC_BOOK_CAP = 8,
    D1_SYNC_STREAK_MAX = 255,
    D1_SYNC_COUNT_MAX = 65535,
    D1_SYNC_SCRATCH_BYTES = 640
};

enum {
    D1_SYNC_STREAM_RESV_CHANGED = 0,
    D1_SYNC_STREAM_EVENTS = 1,
    D1_SYNC_STREAM_SERIES = 2,
    D1_SYNC_STREAM_RESV_ALL = 3,
    D1_SYNC_STREAM_RESV_MISSING = 4,
    D1_SYNC_STREAMS = 5
};

enum {
    D1_SYNC_COUNT_CALL = 0,
    D1_SYNC_COUNT_RETRY = 1,
    D1_SYNC_COUNT_HOLD = 2,
    D1_SYNC_COUNT_PUSH = 3,
    D1_SYNC_COUNT_DUE = 4,
    D1_SYNC_COUNTS = D1_SYNC_COUNT_DUE + D1_SYNC_STREAMS
};

enum { D1_SYNC_GOING_NO = 0, D1_SYNC_GOING_PAGES = 1, D1_SYNC_GOING_WHOLE_TABLE = 2 };

enum { D1_SYNC_PHASE_CHECK = 0, D1_SYNC_PHASE_PUSH = 1, D1_SYNC_OPERATION_NONE = 0 };

typedef struct d1_sync_stream {
    uint8_t next[D1_ARG_BYTES];
    uint16_t pages;
    uint16_t skipped;
    uint16_t skipped_last;
    uint8_t going;
    uint8_t reserved;
} d1_sync_stream;

typedef struct d1_sync_sent {
    uint64_t seq;
    uint32_t change;
    uint16_t operation;
    uint8_t rounds;
    uint8_t open;
} d1_sync_sent;

typedef struct d1_sync_sync {
    int64_t cursor_ms;
    uint8_t cursor_id[D1_ID_BYTES];
    uint8_t arg[D1_ARG_BYTES];
    uint32_t left_s[D1_SYNC_COUNTS];
    uint16_t fresh;
    uint16_t operation;
    uint32_t call;
    uint32_t push_change;
    uint32_t book_next;
    uint8_t push_rounds;
    uint8_t push_phase;
    uint8_t streak;
    uint8_t configured;
    uint8_t not_configured;
    uint8_t reserved[7];
    d1_sync_sent book[D1_SYNC_BOOK_CAP];
    d1_sync_stream stream[D1_SYNC_STREAMS];
    uint32_t wake_s;
    uint32_t wake_reserved;
} d1_sync_sync;

typedef struct d1_sync_state {
    d1_sync_sync sync;
} d1_sync_state;

typedef struct d1_sync_clock {
    int64_t now_utc;
    uint32_t step_s;
    uint32_t reserved;
} d1_sync_clock;

_Static_assert(sizeof(d1_sync_stream) == 64, "a stream is 64 bytes");
_Static_assert(offsetof(d1_sync_stream, pages) == 56, "d1_sync_stream has no implicit padding");
_Static_assert(sizeof(d1_sync_sent) == 16, "a book entry is 16 bytes");
_Static_assert(offsetof(d1_sync_sync, arg) == 24, "d1_sync_sync has no implicit padding");
_Static_assert(offsetof(d1_sync_sync, left_s) == 80, "d1_sync_sync has no implicit padding");
_Static_assert(offsetof(d1_sync_sync, fresh) == 116, "d1_sync_sync has no implicit padding");
_Static_assert(offsetof(d1_sync_sync, call) == 120, "d1_sync_sync has no implicit padding");
_Static_assert(offsetof(d1_sync_sync, push_rounds) == 132, "d1_sync_sync has no implicit padding");
_Static_assert(offsetof(d1_sync_sync, book) == 144, "d1_sync_sync has no implicit padding");
_Static_assert(offsetof(d1_sync_sync, stream) == 272, "d1_sync_sync has no implicit padding");
_Static_assert(offsetof(d1_sync_sync, wake_s) == 592, "d1_sync_sync has no implicit padding");
_Static_assert(sizeof(d1_sync_sync) == 600, "the sync selector is 600 bytes");
_Static_assert(sizeof(d1_sync_state) == 600, "the module state is the selector");
_Static_assert(D1_SYNC_COUNTS <= 16, "every count has a fresh bit");

extern const ev_module d1_sync_module;
extern const clockwake_probe d1_sync_clock_probe;

uint32_t d1_sync_left_after(const d1_sync_sync *sync, uint32_t count, uint32_t step_s);
bool d1_sync_pick(const d1_sync_sync *sync, const outside_venue_venue *venue, const d1_sync_clock *clock,
                  d1_started *chosen);
bool d1_sync_change_arg(const outside_venue_outbound *change, uint8_t rounds, d1_arg_change *made);
int64_t d1_sync_wait_s(uint8_t streak, uint32_t retry_after_s);
clockwake_need d1_sync_need(const d1_sync_sync *sync, const outside_venue_venue *venue, int64_t time_us);
clockwake_need d1_sync_need_view(const ev_view *view, int64_t time_us);

#endif
