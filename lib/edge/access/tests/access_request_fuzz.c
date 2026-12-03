#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/edge/access/tests/edgekit.h"

enum { HEAD_BYTES = 2, LOG_BIT = 1, UNSYNCED_BIT = 2, DONE_BIT = 4, FULL_BIT = 8, LINES_SHIFT = 4, LINES_MASK = 7 };

static const char *const empty_lines[3] = {"MCP-Protocol-Version:\r\n", "Mcp-Method:\r\n", "Mcp-Name:\r\n"};
static const uint8_t line_bits[3] = {HTTP_HEADER_VERSION, HTTP_HEADER_METHOD, HTTP_HEADER_NAME};

static const edgekit_token passing[] = {EDGEKIT_PERSON, EDGEKIT_READER, EDGEKIT_BOTH, EDGEKIT_RESERVED};

static unsigned char g_copy[EDGEKIT_READ_BYTES];
static edgekit_outcome g_outcome;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static size_t put(size_t used, const void *bytes, size_t len) {
    size_t room = EDGEKIT_READ_BYTES - used;
    size_t take = len < room ? len : room;
    memcpy(g_copy + used, bytes, take);
    return used + take;
}

static size_t put_empty_lines(size_t used, uint8_t lines) {
    size_t total = used;
    for (int index = 0; index < 3; index++) {
        if ((lines & line_bits[index]) != 0) {
            total = put(total, empty_lines[index], strlen(empty_lines[index]));
        }
    }
    return total;
}

static uint8_t lines_of(const uint8_t *data) {
    core_str_t token = edgekit_token_text((edgekit_token)(data[1] % (EDGEKIT_TOKENS + 3)));
    if (data[1] % (EDGEKIT_TOKENS + 3) >= EDGEKIT_TOKENS || token.ptr == NULL) {
        return 0;
    }
    return (uint8_t)(data[0] >> LINES_SHIFT & LINES_MASK);
}

static size_t compose(const uint8_t *data, size_t size) {
    core_str_t token = edgekit_token_text((edgekit_token)(data[1] % (EDGEKIT_TOKENS + 3)));
    size_t used = 0;
    memset(g_copy, 0, sizeof g_copy);
    if (data[1] % (EDGEKIT_TOKENS + 3) < EDGEKIT_TOKENS && token.ptr != NULL) {
        used = put(used, "POST /mcp HTTP/1.1\r\nHost: h\r\nCf-Access-Jwt-Assertion: ", 55);
        used = put(used, token.ptr, token.len);
        used = put(used, "\r\n", 2);
        used = put_empty_lines(used, lines_of(data));
    }
    return put(used, data + HEAD_BYTES, size - HEAD_BYTES);
}

static bool part_has_its_bit(uint16_t bytes, uint8_t bit) {
    return bytes == 0 || (g_outcome.received.headers & bit) != 0;
}

static bool written_lines_empty(const http_received *fixed, uint8_t lines) {
    return ((lines & HTTP_HEADER_VERSION) == 0 || fixed->version_bytes == 0) &&
           ((lines & HTTP_HEADER_METHOD) == 0 || fixed->method_bytes == 0) &&
           ((lines & HTTP_HEADER_NAME) == 0 || fixed->name_bytes == 0);
}

static bool headers_true(const uint8_t *data) {
    const http_received *fixed = &g_outcome.received;
    uint8_t lines = lines_of(data);
    if (g_outcome.returned != EDGE_RECEIVED) {
        return true;
    }
    if (!part_has_its_bit(fixed->version_bytes, HTTP_HEADER_VERSION) ||
        !part_has_its_bit(fixed->method_bytes, HTTP_HEADER_METHOD) || !part_has_its_bit(fixed->name_bytes, HTTP_HEADER_NAME)) {
        return false;
    }
    return (fixed->headers & lines) == lines && written_lines_empty(fixed, lines);
}

static bool holds_passing_token(size_t len) {
    for (size_t index = 0; index < sizeof passing / sizeof passing[0]; index++) {
        if (edgekit_contains(g_copy, len, edgekit_token_text(passing[index]))) {
            return true;
        }
    }
    return false;
}

static bool pass_earned(size_t len) {
    const caller_check *check = &g_outcome.check;
    uint8_t kind = g_outcome.admission.kind;
    if (g_outcome.returned != EDGE_RECEIVED || (kind != CALLER_ADMIT_EMAIL && kind != CALLER_ADMIT_SERVICE)) {
        return true;
    }
    if (check->verdict == 0) {
        return check->checked == 1 && holds_passing_token(len);
    }
    return check->mode == EDGEKIT_MODE_LOG && g_outcome.claim.len > 0 && g_outcome.email.len == 0;
}

static bool secrets_kept(const uint8_t *data, size_t size) {
    core_str_t token = edgekit_token_text((edgekit_token)(data[1] % (EDGEKIT_TOKENS + 3)));
    if (token.ptr == NULL || !edgekit_secret_absent(token, data + HEAD_BYTES, size - HEAD_BYTES)) {
        return true;
    }
    return edgekit_secret_absent(token, edgekit_event(), g_outcome.len);
}

static void check_outcome(const uint8_t *data, size_t size, size_t len) {
    const edge_frame *frame = edgekit_frame();
    require((unsigned int)g_outcome.returned <= EDGE_REFUSED && edgekit_valid(&g_outcome));
    require(edgekit_zero(edgekit_event() + g_outcome.len, EDGEKIT_EVENT_BYTES - g_outcome.len));
    if (g_outcome.returned == EDGE_NEED_MORE) {
        require(memcmp(frame->bytes, g_copy, frame->len) == 0);
    } else {
        require(edgekit_zero(frame->bytes, EDGEKIT_READ_BYTES));
    }
    require(g_outcome.email.len == 0 || g_outcome.claim.len == 0);
    require(pass_earned(len));
    require(secrets_kept(data, size));
    require(headers_true(data));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    edge_frame *frame = edgekit_frame();
    size_t len;
    if (size < HEAD_BYTES) {
        return 0;
    }
    require(edgekit_setup((data[0] & UNSYNCED_BIT) != 0 ? EDGEKIT_UNSYNCED : EDGEKIT_NORMAL,
                          (data[0] & LOG_BIT) != 0 ? EDGEKIT_MODE_LOG : EDGEKIT_MODE_ENFORCE));
    len = compose(data, size);
    memset(frame->bytes, 0, EDGEKIT_READ_BYTES);
    memcpy(frame->bytes, g_copy, len);
    frame->len = (uint32_t)len;
    frame->capacity = (data[0] & FULL_BIT) != 0 && len > 0 ? (uint32_t)len : EDGEKIT_READ_BYTES;
    frame->peer_done = (data[0] & DONE_BIT) != 0;
    (void)edgekit_run(&g_outcome);
    check_outcome(data, size, len);
    return 0;
}
