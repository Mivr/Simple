#ifndef D1SYNC_INTERNAL_H
#define D1SYNC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/calendar/cal/cal.h"
#include "systems/club/d1/d1sync/d1sync.h"
#include "systems/club/reservations/resv/resv.h"

enum { D1_GOING_NO = 0, D1_GOING_PAGES = 1, D1_GOING_WHOLE_TABLE = 2 };

enum { D1_SIDE_NONE = 0, D1_SIDE_MISSING_DUE = 1, D1_SIDE_ALL_DONE = 2 };

enum { D1_NO_STREAM = D1_STREAMS, D1_STREAK_MAX = 255, D1_COUNT_MAX = 65535 };

typedef struct {
    d1sync_stream_t stream;
    d1_cursor_t cursor;
    d1sync_push_t push;
    int64_t now_utc;
    int64_t since_utc;
    int64_t tat_utc;
    int64_t backoff_utc;
    int64_t last_ok_utc;
    int64_t last_failure_utc;
    uint32_t call;
    uint32_t last_call;
    uint16_t operation;
    uint8_t outcome;
    uint8_t streak;
    uint8_t not_configured;
    uint8_t configured;
    uint8_t stream_at;
    uint8_t side;
} d1_step_t;

typedef struct {
    uint16_t operation;
    uint8_t arg[CLUB_NET_ARG_BYTES];
} d1_call_t;

typedef struct {
    const d1sync_slice_t *sync;
    const cal_slice_t *cal;
    const resv_slice_t *resv;
    const resv_texts_t *texts;
} d1_world_t;

uint8_t d1_stream_of(uint16_t operation);
uint16_t d1_op_of(uint8_t stream);
int64_t d1_period_s(uint8_t stream);
int64_t d1_retry_s(uint8_t rounds);
int64_t d1_wait_s(uint8_t streak, uint16_t retry_after_s);

void d1_step_load(d1_step_t *step, const d1sync_slice_t *sync, uint8_t stream_at);
void d1_step_store(const d1_step_t *step, d1sync_slice_t *sync);
void d1_step_view(const d1_step_t *step, const d1sync_slice_t *sync, uint8_t stream, d1sync_stream_t *out);
void d1_side_apply(uint8_t side, uint8_t stream, int64_t now_utc, d1sync_stream_t *out);
void d1_complete(d1_step_t *step);

void d1_step_end(d1_step_t *step, const club_net_done_t *done);
void d1_step_verdict(d1_step_t *step, const club_net_done_t *done);
void d1_step_failure(d1_step_t *step, uint8_t outcome, uint16_t retry_after_s);

void d1_slice_start(d1sync_slice_t *sync, const d1_started_t *started);
void d1_slice_end(d1sync_slice_t *sync, const club_net_done_t *done);

bool d1_next(const d1_world_t *world, const d1_step_t *step, d1_call_t *call);
bool d1_change_arg(const resv_outbound_t *change, uint8_t rounds, uint8_t arg[CLUB_NET_ARG_BYTES]);

#endif
