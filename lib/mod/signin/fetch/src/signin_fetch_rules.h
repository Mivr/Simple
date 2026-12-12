#ifndef LIB_MOD_SIGNIN_FETCH_SRC_SIGNIN_FETCH_RULES_H
#define LIB_MOD_SIGNIN_FETCH_SRC_SIGNIN_FETCH_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/rt/evcontract/evcontract.h"

enum {
    SIGNIN_FETCH_DRIVER_ANSWERED = 0,
    SIGNIN_FETCH_DRIVER_OUTCOMES = 10,
    SIGNIN_FETCH_HTTPS_PREFIX_BYTES = 8,
    SIGNIN_FETCH_METHOD_MAX = 16
};

typedef struct signin_pace_ages {
    uint32_t start_age_s;
    uint32_t ok_age_s;
} signin_pace_ages;

typedef struct signin_fetch_wire {
    keyset_request_t wire;
    outcall_request fixed;
} signin_fetch_wire;

uint32_t signin_pace_backoff_s(uint8_t failures);
uint32_t signin_pace_wait_s(const signin_pace *pace);
bool signin_pace_due(const signin_pace *pace, const signin_pace_ages *ages);
signin_pace_ages signin_pace_ages_after(const signin_pace *pace, uint32_t missed);
bool signin_pace_may_trigger(const signin_pace *pace, const signin_pace_ages *ages);
uint32_t signin_pace_second_of(int64_t time_us);
signin_pace_ages signin_pace_counted(const signin_pace *pace);
signin_pace_ages signin_pace_ages_at(const signin_pace *pace, int64_t time_us);
clockwake_need fetch_need_aged(const signin_pace *pace, const signin_pace_ages *ages);
uint32_t signin_pace_age_after(uint32_t age_s, uint32_t missed);
void signin_pace_count(signin_pace *pace, uint32_t missed);
bool signin_pace_awaits(const signin_pace *pace, uint32_t call);
bool signin_pace_issuer_known(const signin_pace *pace);
bool signin_pace_host_accepted(core_str_t host);
uint32_t signin_pace_next_call(uint32_t last_call);
bool signin_pace_readable(uint16_t host_bytes, ev_bytes tail);
uint32_t signin_pace_issuer_shown(const signin_pace *pace);

uint8_t signin_fetch_driver_outcome(uint8_t driver_outcome);
uint8_t signin_fetch_known_outcome(uint8_t outcome);
signin_fetch_status signin_fetch_ended_of(const signin_pace *pace, const outcall_done *done);
bool signin_fetch_wire_of(const signin_pace *pace, const outcall_go *sent, unsigned char *scratch,
                          signin_fetch_wire *wire);
uint8_t signin_fetch_read_answer(unsigned char *scratch, core_str_t body, uint16_t status, uint8_t *done_arg);

#endif
