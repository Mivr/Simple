#ifndef D1SYNC_H
#define D1SYNC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/d1/d1wire/d1wire.h"

enum { D1_STARTED = CLUB_BASE_D1 + CLUB_SIGNALS_AT, D1_ENDED, D1_COUNTS, D1_WAKE };

enum { D1SYNC_SLICE = CLUB_SLICE_D1 };

enum {
    D1_RESV_PERIOD_S = 60,
    D1_CALENDAR_PERIOD_S = 600,
    D1_RECONCILE_PERIOD_S = 3600,
    D1_RETRY_FIRST_S = 60,
    D1_RETRY_MAX_S = 900,
    D1_UNAUTHORIZED_WAIT_S = 900,
    D1_LIMITED_WAIT_S = 360,
    D1_OVERLAP_MS = 120000,
    D1_STALE_S = 120,
    D1_CALL_COST_S = 6,
    D1_BURST_CALLS = 20,
    D1_EVENTS_PAGES_MAX = 16,
    D1_SERIES_PAGES_MAX = 4,
    D1_RESV_PAGES_MAX = 128,
    D1_MISSING_PAGES_MAX = 32,
    D1_RETRY_AFTER_MAX_S = 3600,
    D1SYNC_TICK_MAX_EMIT = 3,
    D1SYNC_DONE_MAX_EMIT = 3
};

enum {
    D1_STREAM_RESV_CHANGED = 0,
    D1_STREAM_EVENTS = 1,
    D1_STREAM_SERIES = 2,
    D1_STREAM_RESV_ALL = 3,
    D1_STREAM_RESV_MISSING = 4,
    D1_STREAMS = 5
};

enum { D1_PHASE_CHECK = 0, D1_PHASE_PUSH = 1 };

typedef struct {
    uint32_t waiting;
    uint32_t failed;
} d1_counts_t;

typedef struct {
    int64_t k_ms;
    uint8_t id[16];
} d1_cursor_t;

typedef struct {
    uint32_t call;
    uint16_t op;
    uint16_t reserved;
    int64_t now_utc;
    uint8_t arg[CLUB_NET_ARG_BYTES];
} d1_started_t;

typedef struct {
    uint8_t reserved[8];
} d1_wake_t;

typedef struct {
    int64_t due_utc;
    int64_t done_utc;
    uint8_t next[CLUB_NET_ARG_BYTES];
    uint16_t pages;
    uint16_t skipped;
    uint16_t skipped_last;
    uint8_t going;
    uint8_t reserved;
} d1sync_stream_t;

typedef struct {
    uint32_t change;
    uint8_t rounds;
    uint8_t phase;
    uint8_t reserved[2];
    int64_t next_utc;
} d1sync_push_t;

typedef struct {
    int64_t now_utc;
    int64_t since_utc;
    int64_t tat_utc;
    int64_t backoff_utc;
    int64_t last_ok_utc;
    int64_t last_failure_utc;
    uint32_t call;
    uint32_t last_call;
    uint16_t op;
    uint8_t outcome;
    uint8_t streak;
    uint8_t not_configured;
    uint8_t configured;
    uint8_t reserved[2];
    d1sync_push_t push;
    d1sync_stream_t stream[D1_STREAMS];
} d1sync_run_t;

typedef struct {
    d1_cursor_t cursor;
    d1_counts_t counts;
    d1sync_run_t run;
} d1sync_slice_t;

_Static_assert(sizeof(d1_counts_t) == 8, "D1_COUNTS payload is 8 bytes");
_Static_assert(sizeof(d1_cursor_t) == 24, "d1_cursor_t is 24 bytes");
_Static_assert(sizeof(d1_started_t) == 72, "D1_STARTED payload is 72 bytes");
_Static_assert(offsetof(d1_started_t, now_utc) == 8, "d1_started_t has no implicit padding");
_Static_assert(offsetof(d1_started_t, arg) == 16, "d1_started_t has no implicit padding");
_Static_assert(sizeof(club_net_done_t) == 72, "D1_ENDED payload is a club_net_done_t");
_Static_assert(sizeof(d1_wake_t) == 8, "D1_WAKE payload is 8 bytes");
_Static_assert(offsetof(d1_cursor_t, id) == 8, "d1_cursor_t has no implicit padding");
_Static_assert(sizeof(d1sync_stream_t) == 80, "d1sync_stream_t has no implicit padding");
_Static_assert(offsetof(d1sync_stream_t, next) == 16, "d1sync_stream_t has no implicit padding");
_Static_assert(offsetof(d1sync_stream_t, pages) == 72, "d1sync_stream_t has no implicit padding");
_Static_assert(sizeof(d1sync_push_t) == 16, "d1sync_push_t has no implicit padding");
_Static_assert(offsetof(d1sync_push_t, next_utc) == 8, "d1sync_push_t has no implicit padding");
_Static_assert(offsetof(d1sync_run_t, call) == 48, "d1sync_run_t has no implicit padding");
_Static_assert(offsetof(d1sync_run_t, push) == 64, "d1sync_run_t has no implicit padding");
_Static_assert(offsetof(d1sync_run_t, stream) == 80, "d1sync_run_t has no implicit padding");
_Static_assert(sizeof(d1sync_run_t) == 480, "the run state is 480 bytes");
_Static_assert(offsetof(d1sync_slice_t, counts) == 24, "d1sync_slice_t has no implicit padding");
_Static_assert(offsetof(d1sync_slice_t, run) == 32, "d1sync_slice_t has no implicit padding");
_Static_assert(sizeof(d1sync_slice_t) == 512, "the sync slice is 512 bytes");
_Static_assert(D1SYNC_TICK_MAX_EMIT <= 3 && D1SYNC_DONE_MAX_EMIT <= 3, "a sync reactor emits at most 3 events");

extern const ev_type_t d1sync_types[];
extern const size_t d1sync_n_types;
extern const club_module_t d1sync_module;
extern const club_adapter_t d1_adapter;

void d1sync_fold(void *slice, const ev_t *e);
void d1sync_tick_react(const void *const *slices, const ev_t *e, rx_emit_t *out);
void d1sync_done_react(const void *const *slices, const ev_t *e, rx_emit_t *out);

bool d1sync_status(const void *sync_slice, club_sync_status_t *out);
#endif
