#ifndef HTTPSX_H
#define HTTPSX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_net/posix_net.h"

enum {
    HTTPSX_STATE_BYTES = 15360,
    HTTPSX_HEAP_BYTES = 786448,
    HTTPSX_OUT_BYTES = 16384,
    HTTPSX_IN_BYTES = 16384,
    HTTPSX_IN_MIN = 512,
    HTTPSX_HOSTS = 8,
    HTTPSX_HOST_MAX = 253,
    HTTPSX_PRODUCT_MAX = 128,
    HTTPSX_PORT = 443,
    HTTPSX_RETRY_AFTER_MAX_S = 86400
};

typedef enum {
    HTTPSX_OK = 0,
    HTTPSX_E_UNREACHABLE,
    HTTPSX_E_TLS,
    HTTPSX_E_TIMEOUT,
    HTTPSX_E_TOO_LARGE,
    HTTPSX_E_BAD_ANSWER,
    HTTPSX_E_REQUEST
} httpsx_rc_t;

typedef struct httpsx_request_t {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t authorization;
    core_str_t body;
} httpsx_request_t;

typedef struct httpsx_response_t {
    uint16_t status;
    size_t body_len;
    uint32_t retry_after_s;
} httpsx_response_t;

typedef struct httpsx_config_t {
    const pnet_sys_t *net;
    void *net_ctx;
    ports_clock_t clock;
    ports_wall_t wall;
    core_str_t ca_pem;
    core_str_t user_agent;
    void *heap;
    size_t heap_size;
    char *out;
    size_t out_cap;
    char *in;
    size_t in_cap;
} httpsx_config_t;

typedef struct httpsx_t {
    union {
        max_align_t align;
        unsigned char bytes[HTTPSX_STATE_BYTES];
    } opaque;
} httpsx_t;

bool httpsx_init(httpsx_t *x, const httpsx_config_t *cfg);

httpsx_rc_t httpsx_exchange(httpsx_t *x, const httpsx_request_t *rq, uint64_t deadline_ms, char *body, size_t cap,
                            httpsx_response_t *rs);
bool httpsx_connect_began(httpsx_t *client);
#endif
