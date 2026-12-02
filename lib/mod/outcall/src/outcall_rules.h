#ifndef LIB_MOD_OUTCALL_SRC_OUTCALL_RULES_H
#define LIB_MOD_OUTCALL_SRC_OUTCALL_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evcontract/evcontract.h"

uint32_t outcall_count(const outcall_calls *calls);
bool outcall_service_known(uint16_t service);
bool outcall_want_fits(const outcall_calls *calls, const outcall_want *want);
bool outcall_find_flying(const outcall_calls *calls, uint64_t go_seq, uint32_t *index);
bool outcall_oldest_queued(const outcall_calls *calls, uint16_t service, uint32_t *index);
bool outcall_queued_for_go(const outcall_calls *calls, const outcall_go *sent, uint32_t *index);
bool outcall_service_flying(const outcall_calls *calls, uint16_t service);
bool outcall_service_paced(const outcall_service *pace, int64_t now_us);
bool outcall_slot_lost(const outcall_slot *slot, int64_t now_us);
bool outcall_repeats(const outcall_slot *slot, const outcall_result *result);
uint32_t outcall_retry_capped(uint32_t seconds);
int64_t outcall_later(int64_t base_us, int64_t span_us);
bool outcall_go_time_fits(int64_t now_us);
int64_t outcall_lost_at(const outcall_go *sent, const ev_head *head);
outcall_done outcall_done_unanswered(const outcall_slot *slot, uint8_t outcome);
outcall_done outcall_done_refused(const outcall_want *want);
outcall_done outcall_done_answered(const outcall_slot *slot, const outcall_result *result);
outcall_go outcall_go_of(const outcall_calls *calls, const outcall_slot *slot, int64_t now_us);

#endif
