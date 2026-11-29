#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/httpsrv/httpsrv.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char *const templates[] = {
    "",
    "GET / HTTP/1.1\r\n",
    "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n",
    "POST / HTTP/1.1\r\nHost: h\r\nContent-Length: ",
};

static char g_input[3 * HTTPSRV_MAX_HEAD];
static char g_buf[3 * HTTPSRV_MAX_HEAD];
static char g_prefix[3 * HTTPSRV_MAX_HEAD];
static httpsrv_req_t g_req;
static httpsrv_req_t g_prefix_req;

static void require(bool ok) {
    if (!ok) {
        abort();
    }
}

static void require_inside(core_str_t s, size_t len) {
    if (s.len == 0) {
        return;
    }
    require(s.ptr >= g_buf && s.ptr <= g_buf + len && s.len <= (size_t)(g_buf + len - s.ptr));
}

static void require_request_inside(size_t len, size_t max_body) {
    require(g_req.minor <= 1 && g_req.n_hdr <= HTTPSRV_MAX_HEADERS);
    require(g_req.method >= HTTPSRV_GET && g_req.method <= HTTPSRV_OTHER);
    require_inside(g_req.target, len);
    require_inside(g_req.path, len);
    require_inside(g_req.body, len);
    require(g_req.body.len <= max_body);
    for (size_t i = 0; i < g_req.n_hdr; i++) {
        require_inside(g_req.hdr[i].name, len);
        require_inside(g_req.hdr[i].value, len);
        require(g_req.hdr[i].name.len > 0);
    }
}

static size_t compose(const uint8_t *data, size_t size) {
    const char *head = templates[data[0] % (sizeof templates / sizeof templates[0])];
    size_t n = strlen(head);
    size_t rest = size - 3 < sizeof g_input - n ? size - 3 : sizeof g_input - n;
    memcpy(g_input, head, n);
    memcpy(g_input + n, data + 3, rest);
    return n + rest;
}

static void require_prefix_agrees(const char *bytes, size_t len, size_t max_body, httpsrv_rc_t rc, size_t used) {
    size_t half = len / 2;
    size_t prefix_used = SIZE_MAX;
    memcpy(g_prefix, bytes, half);
    httpsrv_rc_t prefix_rc = httpsrv_parse(g_prefix, half, max_body, &g_prefix_req, &prefix_used);
    require(prefix_rc == HTTPSRV_NEED_MORE || prefix_rc == rc);
    require(prefix_rc != HTTPSRV_DONE || prefix_used == used);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 3) {
        return 0;
    }
    size_t max_body = (size_t)data[1] | ((size_t)data[2] << 8);
    size_t len = compose(data, size);
    memcpy(g_buf, g_input, len);
    size_t consumed = SIZE_MAX;
    httpsrv_rc_t rc = httpsrv_parse(g_buf, len, max_body, &g_req, &consumed);
    require(consumed <= len);
    require(rc >= HTTPSRV_NEED_MORE && rc <= HTTPSRV_VERSION);
    require_prefix_agrees(g_input, len, max_body, rc, consumed);
    if (rc != HTTPSRV_DONE) {
        require(consumed == 0 && memcmp(g_buf, g_input, len) == 0);
        return 0;
    }
    require(consumed > 0);
    require_request_inside(len, max_body);
    return 0;
}
