#ifndef LIB_MOD_SIGNIN_SRC_SIGNIN_RULES_H
#define LIB_MOD_SIGNIN_SRC_SIGNIN_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/mod/signin/signin.h"
#include "lib/rt/evcontract/evcontract.h"

enum {
    SIGNIN_VERDICT_OK = 0,
    SIGNIN_VERDICT_NO_KEYS = 5,
    SIGNIN_VERDICT_KID_UNKNOWN = 7,
    SIGNIN_MODE_LOG = 2,
    SIGNIN_IDENTITY_EMAIL = 1,
    SIGNIN_IDENTITY_READER = 2,
    SIGNIN_IDENTITY_SERVICE = 3,
    SIGNIN_TIMES_EXP = 1,
    SIGNIN_US_PER_S = 1000000
};

typedef struct signin_line_input {
    const caller_check *check;
    core_str_t kid;
    int64_t time_us;
    uint32_t suppressed;
    uint32_t reserved;
} signin_line_input;

bool signin_logged(const caller_check *check);
uint8_t signin_wanted_reason(const caller_check *check);
bool signin_limiter_take(signin_limiter *limiter, uint32_t *shown);
void signin_limiter_count(signin_limiter *limiter, uint32_t missed);
core_str_t signin_part(const unsigned char *tail, uint32_t tail_bytes, uint32_t offset, uint32_t bytes);
bool signin_issuer_readable(const signin_issuer *event, ev_bytes tail);
bool signin_issuer_held(const signin_store *state, core_str_t issuer);
bool signin_fetch_taken(const signin_store *state, const signin_keys_fetched *event, ev_bytes tail);
uint32_t signin_age_next(const signin_store *keys, const ev_head *head, uint32_t missed);
int64_t signin_whole_seconds(int64_t time_us);
bool signin_line_write(const signin_line_input *input, core_buf_t *line);

#endif
