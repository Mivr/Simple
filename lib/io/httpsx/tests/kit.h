#ifndef HTTPSX_TESTS_KIT_H
#define HTTPSX_TESTS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/io/httpsx/httpsx.h"

typedef enum kit_conn_t {
    KIT_ACCEPT = 0,
    KIT_ACCEPT_AT_ONCE,
    KIT_REFUSE,
    KIT_STALL,
    KIT_MUTE,
    KIT_SLOW
} kit_conn_t;

typedef enum kit_end_t {
    KIT_END_CLOSE_NOTIFY = 0,
    KIT_END_EOF,
    KIT_END_HANG
} kit_end_t;

typedef enum kit_identity_t {
    KIT_ID_VALID = 0,
    KIT_ID_WRONG_HOST,
    KIT_ID_UNKNOWN_CA
} kit_identity_t;

enum {
    KIT_T0 = 1000,
    KIT_BUDGET = 10000,
    KIT_SLOW_MS = 6000,
    KIT_ADDRS = 16,
    KIT_ATTEMPTS = 32,
    KIT_BODY_MAX = 200000
};

void kit_reset(void);
void kit_net_reset(void);
const pnet_sys_t *kit_net(void);

void kit_dns(core_str_t host, const uint8_t *octets, size_t n);
void kit_dns_cstr(const char *host, uint8_t octet);
void kit_addr(uint8_t octet, kit_conn_t how, kit_identity_t identity);
void kit_answer(const char *bytes, size_t len, kit_end_t end);
void kit_answer_cstr(const char *bytes, kit_end_t end);
void kit_stall_writes(void);
void kit_stall_every_write(void);

httpsx_config_t kit_config(void);
bool kit_init(httpsx_t *x);
httpsx_t *kit_x(void);

httpsx_request_t kit_get(const char *host, const char *path);
httpsx_rc_t kit_exchange(const httpsx_request_t *rq, size_t cap, httpsx_response_t *rs);
const char *kit_body(void);

uint64_t kit_now(void);
uint64_t kit_deadline(void);
uint32_t kit_lookups(void);
uint32_t kit_attempts(void);
uint8_t kit_attempt(uint32_t i);
uint32_t kit_open_fds(void);
const char *kit_request(size_t *len);
bool kit_peer_got_close_notify(void);

const unsigned char *kit_heap(void);
const char *kit_out(void);
const char *kit_in(void);
bool kit_all_zero(const void *p, size_t n);
bool kit_holds(const void *hay, size_t n, const char *needle);
#endif
