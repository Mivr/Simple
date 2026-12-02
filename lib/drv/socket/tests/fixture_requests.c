#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/socket/tests/fixture.h"

enum { PLAN_DIGITS = 6 };

static unsigned char expected[NET_OUT_BYTES];

uint32_t fx_request_body(const char *body, uint32_t body_len, char *into, uint32_t room) {
    core_buf_t request;
    if (!core_buf_init(&request, into, room)) return 0;
    core_buf_put_str(&request, core_str_from_cstr("POST /mcp HTTP/1.1\r\nHost: club.example.test\r\n"));
    core_buf_put_str(&request, core_str_from_cstr("Content-Type: application/json\r\nContent-Length: "));
    core_buf_put_u64(&request, body_len);
    core_buf_put_str(&request, core_str_from_cstr("\r\n\r\n"));
    core_buf_put(&request, body, body_len);
    return core_buf_overflow(&request) ? 0 : (uint32_t)core_buf_len(&request);
}

uint32_t fx_request(char plan, uint32_t size, char *into, uint32_t room) {
    char body[1 + PLAN_DIGITS];
    body[0] = plan;
    for (uint32_t digit = 0; digit < PLAN_DIGITS; digit++) {
        body[PLAN_DIGITS - digit] = (char)('0' + size % 10u);
        size /= 10u;
    }
    return fx_request_body(body, sizeof body, into, room);
}

net_conn *fx_client(uint64_t at_ms, const char *bytes, uint32_t len) {
    net_conn *conn = net_arrive(at_ms);
    if (conn != NULL) net_give(conn, bytes, len);
    return conn;
}

net_conn *fx_client_plan(char plan, uint32_t size) {
    char request[256];
    uint32_t len = fx_request(plan, size, request, sizeof request);
    return fx_client(fx_now(), request, len);
}

uint64_t fx_conn_of(uint32_t counter) {
    return fx_starts() << 32 | counter;
}

bool fx_reply_is(const net_conn *conn, const unsigned char *bytes, uint32_t len) {
    return conn != NULL && conn->out_len == len && memcmp(conn->out, bytes, len) == 0;
}

bool fx_answer_is(const net_conn *conn, uint32_t counter, uint32_t size) {
    if (size > sizeof expected) return false;
    fx_answer_bytes(fx_conn_of(counter), size, 0, size, expected);
    return fx_reply_is(conn, expected, size);
}

bool fx_status_is(const net_conn *conn, const char *line) {
    size_t len = strlen(line);
    return conn != NULL && conn->out_len >= len && memcmp(conn->out, line, len) == 0;
}

static bool all_zero(const unsigned char *bytes, size_t len) {
    for (size_t index = 0; index < len; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

bool fx_driver_zero(void) {
    if (!all_zero(fx_sock.held, sizeof fx_sock.held) || !all_zero(fx_sock.event, sizeof fx_sock.event)) return false;
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        const sock_connection *slot = &fx_sock.connections[index];
        if (!all_zero(slot->read, sizeof slot->read) || !all_zero(slot->send, sizeof slot->send)) return false;
    }
    return true;
}

bool fx_driver_holds(const unsigned char *needle, uint32_t len) {
    const unsigned char *bytes = (const unsigned char *)&fx_sock;
    if (len == 0 || len > sizeof fx_sock) return false;
    for (size_t start = 0; start + len <= sizeof fx_sock; start++) {
        if (bytes[start] == needle[0] && memcmp(bytes + start, needle, len) == 0) return true;
    }
    return false;
}
