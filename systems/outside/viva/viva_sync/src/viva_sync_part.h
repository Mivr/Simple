#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_SYNC_SRC_VIVA_SYNC_PART_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_SYNC_SRC_VIVA_SYNC_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/viva/viva_sync/src/viva_sync_glue.h"

typedef struct viva_sync_view {
    const viva_sync_sync *sync;
    const viva_sync_world *world;
    const viva_sync_clock *clock;
    int64_t mark;
} viva_sync_view;

typedef struct viva_sync_plan {
    uint16_t operation;
    uint16_t reserved[3];
    viva_arg arg;
} viva_sync_plan;

int64_t viva_sync_seconds(int64_t time_us);
uint32_t viva_sync_add(uint32_t total, uint32_t more);
uint8_t viva_sync_up(uint8_t streak);
void viva_sync_set_count(viva_sync_sync *sync, uint32_t count, uint32_t seconds);
void viva_sync_set_plain(viva_sync_sync *sync, uint32_t count, uint32_t seconds);
bool viva_sync_count_over(const viva_sync_sync *sync, uint32_t count, uint32_t step_s);
void viva_sync_count_down(viva_sync_sync *sync, uint32_t step_s);
uint32_t viva_sync_step_of(uint32_t missed);
uint8_t viva_sync_outcome_of(uint8_t outcome);
bool viva_sync_operation_known(uint16_t operation);
uint32_t viva_sync_next_call(uint32_t call);
int64_t viva_sync_window_s(const viva_sync_sync *sync);
int64_t viva_sync_plus(int64_t time_utc, int64_t seconds);
uint32_t viva_sync_doubling(uint32_t base_s, uint8_t streak);

bool viva_sync_token_due(const viva_sync_sync *sync, uint32_t step_s);
bool viva_sync_pass_due(const viva_sync_view *look, bool *possible);
int64_t viva_sync_pass_end(const viva_sync_view *look);
int64_t viva_sync_settled_at(int64_t mark);
int64_t viva_sync_account_start(const outside_money_money *money);
bool viva_sync_asked_full(const viva_sync_sync *sync);

void viva_sync_end(viva_sync_sync *sync, const ev_head *head, uint16_t operation, const viva_ended *ended);
void viva_sync_raise_if_due(const viva_sync_sync *sync, uint8_t note, const outcall_done *done, ev_out *out);
bool viva_sync_pair_ours(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES], int32_t *night);

#endif
