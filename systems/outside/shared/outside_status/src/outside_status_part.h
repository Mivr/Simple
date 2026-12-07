#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STATUS_SRC_OUTSIDE_STATUS_PART_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STATUS_SRC_OUTSIDE_STATUS_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/shared/outside_status/outside_status.h"

enum { OUTSIDE_STATUS_MICROSECONDS = 1000000 };

typedef struct outside_status_verdict {
    bool succeeded;
    bool failed;
    uint8_t outcome;
    uint32_t skipped;
} outside_status_verdict;

int64_t outside_status_seconds_of(int64_t time_us);
void outside_status_open(outside_status_adapter *adapter, const ev_head *head, uint32_t call);
void outside_status_close(outside_status_adapter *adapter, const ev_head *head, uint32_t call,
                          const outside_status_verdict *verdict);
void outside_status_restart(outside_status_status *state);

void outside_status_judge_icash(const icash_ended *ended, outside_status_verdict *verdict);
void outside_status_judge_viva(const viva_ended *ended, outside_status_verdict *verdict);
void outside_status_judge_d1(const d1_ended *ended, outside_status_verdict *verdict);
void outside_status_judge_fetch(const signin_fetch_status *event, outside_status_verdict *verdict);

#endif
