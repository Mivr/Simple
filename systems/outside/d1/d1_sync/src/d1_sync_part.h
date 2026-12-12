#ifndef SYSTEMS_OUTSIDE_D1_D1_SYNC_SRC_D1_SYNC_PART_H
#define SYSTEMS_OUTSIDE_D1_D1_SYNC_SRC_D1_SYNC_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_glue.h"

enum { D1_SYNC_NO_STREAM = D1_SYNC_STREAMS, D1_SYNC_HOLD_LIMIT_S = (D1_SYNC_BURST_CALLS - 1) * D1_SYNC_CALL_COST_S };

typedef struct d1_sync_turn {
    d1_sync_sync *sync;
    uint8_t stream_at;
    uint8_t reserved[7];
} d1_sync_turn;

int64_t d1_sync_seconds(int64_t time_us);
uint16_t d1_sync_add_count(uint16_t count, uint16_t more);
void d1_sync_set_count(d1_sync_sync *sync, uint32_t count, uint32_t seconds);
bool d1_sync_count_over(const d1_sync_sync *sync, uint32_t count, uint32_t step_s);
void d1_sync_count_down(d1_sync_sync *sync, uint32_t step_s);
uint32_t d1_sync_step_of(uint32_t missed);
uint8_t d1_sync_outcome_of(uint8_t outcome);
bool d1_sync_operation_known(uint16_t operation);
bool d1_sync_is_change(uint16_t operation);
uint8_t d1_sync_stream_of(uint16_t operation);
uint16_t d1_sync_operation_of(uint8_t stream);
uint32_t d1_sync_period_s(uint8_t stream);
int64_t d1_sync_retry_s(uint8_t rounds);
uint32_t d1_sync_budget_of(uint16_t operation);

bool d1_sync_pick_push(const d1_sync_sync *sync, const outside_venue_venue *venue, const d1_sync_clock *clock,
                       d1_started *chosen);
bool d1_sync_pick_pull(const d1_sync_sync *sync, const outside_venue_venue *venue, const d1_sync_clock *clock,
                       d1_started *chosen);

void d1_sync_start(d1_sync_sync *sync, const d1_started *started);
void d1_sync_end(d1_sync_turn *turn, const d1_ended *ended);
void d1_sync_failure(d1_sync_turn *turn, uint32_t retry_after_s);
void d1_sync_verdict(d1_sync_turn *turn, const uint8_t done[D1_DONE_BYTES]);
void d1_sync_complete(d1_sync_turn *turn);
void d1_sync_book_forward(d1_sync_sync *sync, const ev_head *head, uint32_t change);

#endif
