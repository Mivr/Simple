#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_SRC_ICASH_SYNC_PART_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_SRC_ICASH_SYNC_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_glue.h"

typedef struct icash_sync_plan {
    icash_arg arg;
    uint16_t operation;
    uint8_t reserved[6];
} icash_sync_plan;

int64_t icash_sync_seconds(int64_t time_us);
uint32_t icash_sync_add(uint32_t total, uint32_t more);
uint8_t icash_sync_up(uint8_t count);
void icash_sync_set_count(icash_sync_sync *sync, uint32_t count, uint32_t seconds);
bool icash_sync_count_over(const icash_sync_sync *sync, uint32_t count, uint32_t step_s);
void icash_sync_count_down(icash_sync_sync *sync, uint32_t step_s);
uint32_t icash_sync_step_of(uint32_t missed);
uint8_t icash_sync_outcome_of(uint8_t outcome);
void icash_sync_stamp(int64_t *stamp, int64_t seconds);

bool icash_sync_is_list(uint16_t operation);
bool icash_sync_is_group_write(uint16_t operation);
bool icash_sync_is_change_write(uint16_t operation);
bool icash_sync_is_write(uint16_t operation);
bool icash_sync_operation_known(uint16_t operation);

bool icash_sync_is_queued(const icash_sync_sync *sync, uint32_t receipt);
uint32_t icash_sync_queue_at(const icash_sync_sync *sync, uint32_t index);
void icash_sync_queue_push(icash_sync_sync *sync, uint32_t receipt);
void icash_sync_queue_pop(icash_sync_sync *sync);
void icash_sync_remember(icash_sync_sync *sync, uint32_t receipt, uint8_t status);

bool icash_sync_detail_due(const icash_sync_sync *sync, const icash_sync_clock *clock);
bool icash_sync_pick_push(const icash_sync_sync *sync, const outside_money_money *money, icash_sync_plan *pick);
bool icash_sync_pick_category(const icash_sync_sync *sync, const outside_money_money *money, icash_sync_plan *pick);
bool icash_sync_pull_first_page(icash_sync_plan *pick);
bool icash_sync_push_moved_on(const outside_money_money *money, uint16_t operation, const icash_arg *arg);

void icash_sync_fail(icash_sync_sync *sync, const icash_ended *ended, uint8_t outcome, int64_t seconds);
void icash_sync_succeed(icash_sync_sync *sync, const icash_done *done, int64_t seconds);
void icash_sync_book_forward(icash_sync_sync *sync, const ev_head *head, uint32_t change, uint16_t kind);

#endif
