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
bool outcall_next_to_go(const outcall_calls *calls, uint16_t service, uint32_t *index);
bool outcall_slot_for_go(const outcall_calls *calls, const outcall_go *sent, uint32_t *index);
bool outcall_slot_for_done(const outcall_calls *calls, const outcall_done *done, uint32_t *index);
bool outcall_service_flying(const outcall_calls *calls, uint16_t service);
uint32_t outcall_left_after(uint32_t left_s, uint8_t fresh, uint32_t missed);
bool outcall_slot_lost(const outcall_slot *slot, uint32_t missed);
bool outcall_slot_held(const outcall_slot *slot, uint32_t missed);
bool outcall_service_held(const outcall_service *hold, uint32_t missed);
bool outcall_repeats(const outcall_slot *slot, const outcall_result *result);
uint32_t outcall_hold_capped(uint32_t seconds);
uint32_t outcall_lost_left(uint32_t budget);
outcall_done outcall_done_unanswered(const outcall_slot *slot, uint8_t outcome);
outcall_done outcall_done_refused(const outcall_want *want);
outcall_done outcall_done_answered(const outcall_slot *slot, const outcall_result *result);
outcall_go outcall_go_of(const outcall_calls *calls, const outcall_slot *slot, int64_t now_us);

#endif
