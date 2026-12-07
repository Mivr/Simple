#ifndef HTTPSX_SRC_INTERNAL_H
#define HTTPSX_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpdef/httpdef.h"
#include "lib/io/httpsx/httpsx.h"
#include "lib/io/tls_stream/tls_stream.h"

typedef struct httpsx_memo_t {
    char host[HTTPSX_HOST_MAX];
    size_t host_len;
    pnet_addr_t addr;
    uint64_t last_use;
} httpsx_memo_t;

typedef struct httpsx_obj_t {
    uint32_t magic;
    httpsx_config_t cfg;
    tls_stream_t tls;
    pnet_t pnet;
    http_parser_t parser;
    httpsx_memo_t memo[HTTPSX_HOSTS];
    uint64_t uses;
    const httpsx_memo_t *hint;
    pnet_addr_t tried;
    int tried_fd;
    bool reached;
    bool connect_began;
    pnet_addr_t reached_addr;
    uint64_t deadline_ms;
    char *body;
    size_t cap;
    size_t body_len;
    uint16_t status;
    uint16_t retry_after_lines;
    uint32_t retry_after_s;
} httpsx_obj_t;

const pnet_sys_t *httpsx_memo_net(void);
httpsx_memo_t *httpsx_memo_find(httpsx_obj_t *o, core_str_t host);
void httpsx_memo_keep(httpsx_obj_t *o, core_str_t host, const pnet_addr_t *addr);
void httpsx_memo_forget(httpsx_memo_t *m);

bool httpsx_field_ok(core_str_t value);
bool httpsx_request_ok(const httpsx_request_t *rq);
bool httpsx_head_write(core_buf_t *out, const httpsx_request_t *rq, core_str_t user_agent);

bool httpsx_late(const httpsx_obj_t *o);
httpsx_rc_t httpsx_open(httpsx_obj_t *o, ports_stream_t port, core_str_t host);
httpsx_rc_t httpsx_answer_read(httpsx_obj_t *o, ports_stream_t port);
void httpsx_retry_after_take(httpsx_obj_t *obj, core_str_t name, core_str_t value);
uint32_t httpsx_retry_after_s(const httpsx_obj_t *obj);
#endif
