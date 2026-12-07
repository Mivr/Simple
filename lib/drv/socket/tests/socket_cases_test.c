#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

enum { TURNS_MAX = 400, SPLIT_LATER_MS = 50 };

typedef enum { SHAPE_RAW = 0, SHAPE_INITIALIZE, SHAPE_FILLER, SHAPE_PADDED, SHAPE_MCP, SHAPE_MANY, SHAPE_ORIGIN } pinned_shape;

typedef struct pinned_case {
    const char *name;
    const char *text;
    pinned_shape shape;
    uint32_t size;
    uint32_t cut;
    uint32_t window;
    bool ends;
    bool resets;
    uint32_t end_ms;
    uint32_t reset_ms;
    const char *extra;
    uint32_t extra_ms;
    bool unsynced;
    const char *reply;
    uint32_t reply_len;
    uint64_t after;
} pinned_case;

static const char answer[] = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 2\r\n"
                             "Connection: close\r\n\r\n{}";
static const char bad[] = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
static const char too_large[] = "HTTP/1.1 413 Content Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
static const char head_large[] =
    "HTTP/1.1 431 Request Header Fields Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
static const char bare_lf[] = "POST /mcp HTTP/1.1\nHost: a\n\n";
static const char huge_length[] = "POST /mcp HTTP/1.1\r\nHost: a\r\nContent-Length: 70000\r\n\r\n";

static const pinned_case cases[] = {
    {.name = "bare_line_feed", .text = bare_lf, .reply = bad, .after = 2000},
    {.name = "length_required", .text = "POST /mcp HTTP/1.1\r\nHost: a\r\n\r\n",
     .reply = "HTTP/1.1 411 Length Required\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", .after = 2000},
    {.name = "length_too_large", .text = huge_length, .reply = too_large, .after = 2000},
    {.name = "unknown_coding", .text = "POST /mcp HTTP/1.1\r\nHost: a\r\nTransfer-Encoding: gzip\r\n\r\n",
     .reply = "HTTP/1.1 501 Not Implemented\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", .after = 2000},
    {.name = "bad_version", .text = "POST /mcp HTTP/2.0\r\nHost: a\r\nContent-Length: 0\r\n\r\n",
     .reply = "HTTP/1.1 505 HTTP Version Not Supported\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", .after = 2000},
    {.name = "no_host", .text = "POST /mcp HTTP/1.1\r\nContent-Length: 0\r\n\r\n", .reply = bad, .after = 2000},
    {.name = "head_too_large", .shape = SHAPE_PADDED, .size = 9000, .reply = head_large, .after = 2000},
    {.name = "forty_nine_headers", .shape = SHAPE_MANY, .size = 46, .reply = head_large, .after = 2000},
    {.name = "unknown_path", .text = "POST /other HTTP/1.1\r\nHost: a\r\nContent-Length: 0\r\n\r\n",
     .reply = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {.name = "wrong_method", .text = "GET /mcp HTTP/1.1\r\nHost: a\r\n\r\n",
     .reply = "HTTP/1.1 405 Method Not Allowed\r\nAllow: POST\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {.name = "origin_refused", .shape = SHAPE_ORIGIN, .text = "Origin: https://other.example.test\r\n",
     .reply = "HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {.name = "origin_allowed", .shape = SHAPE_ORIGIN, .text = "Origin: https://app.club.example.test\r\n"},
    {.name = "unsynced_clock", .shape = SHAPE_INITIALIZE, .unsynced = true,
     .reply = "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {.name = "one_request", .shape = SHAPE_INITIALIZE},
    {.name = "request_then_extra_bytes", .shape = SHAPE_INITIALIZE, .extra = "GET / HTTP/1.1\r\n\r\n"},
    {.name = "end_before_complete", .shape = SHAPE_INITIALIZE, .cut = 30, .ends = true, .end_ms = 0, .reply = bad},
    {.name = "reset_before_complete", .shape = SHAPE_INITIALIZE, .cut = 10, .resets = true, .reset_ms = 20, .reply = "", .after = 20},
    {.name = "end_after_request", .shape = SHAPE_INITIALIZE, .ends = true, .end_ms = 0},
    {.name = "reset_before_the_reply", .shape = SHAPE_INITIALIZE, .resets = true, .reset_ms = 0, .reply = ""},
    {.name = "reset_in_the_middle_of_the_reply", .shape = SHAPE_INITIALIZE, .window = 40, .resets = true, .reset_ms = 5000,
     .reply_len = 40, .after = 5000},
    {.name = "client_never_reads", .shape = SHAPE_INITIALIZE, .window = 40, .reply_len = 40, .after = 10000},
    {.name = "stalled_request", .shape = SHAPE_INITIALIZE, .cut = 40, .reply = "", .after = 10000},
    {.name = "drain_until_the_client_ends", .text = bare_lf, .extra = "more bytes", .extra_ms = 500, .ends = true, .end_ms = 1000,
     .reply = bad, .after = 1000},
    {.name = "refusal_after_the_client_ended", .text = "POST /mcp HTTP/1.1\r\nHost: a\r\n", .ends = true, .end_ms = 0, .reply = bad},
    {.name = "length_too_large_with_body_following", .text = huge_length, .extra = "body bytes", .extra_ms = 100,
     .reply = too_large, .after = 2000},
    {.name = "body_at_61440", .shape = SHAPE_FILLER, .size = 61440},
    {.name = "body_at_61441_is_413", .shape = SHAPE_FILLER, .size = 61441, .reply = too_large, .after = 2000},
    {.name = "body_at_65537", .shape = SHAPE_FILLER, .size = 65537, .reply = too_large, .after = 2000},
    {.name = "mcp_headers_at_3328", .shape = SHAPE_MCP, .size = 3328},
    {.name = "mcp_headers_at_3329_are_431", .shape = SHAPE_MCP, .size = 3329, .reply = head_large, .after = 2000},
};

static uint32_t build(const pinned_case *item) {
    switch (item->shape) {
    case SHAPE_INITIALIZE:
        return kit_initialize();
    case SHAPE_FILLER:
        return kit_filler(item->size);
    case SHAPE_PADDED:
        return kit_padded(item->size);
    case SHAPE_MCP:
        return kit_mcp_headers(item->size);
    case SHAPE_MANY:
        return kit_many_headers(item->size);
    case SHAPE_ORIGIN:
        return kit_post("/mcp", item->text, "{}", 2);
    default:
        return kit_raw(item->text);
    }
}

static net_conn *schedule(const pinned_case *item, uint64_t now) {
    uint32_t len = build(item);
    net_conn *conn = net_arrive(now);
    if (item->cut > 0 && item->cut < len) len = item->cut;
    net_give_at(conn, now, kit_built, len);
    if (item->extra != NULL) net_give_at(conn, now + item->extra_ms, item->extra, (uint32_t)strlen(item->extra));
    conn->window = item->window;
    if (item->ends) net_end_at(conn, now + item->end_ms);
    if (item->resets) net_reset_at(conn, now + item->reset_ms);
    return conn;
}

static bool reply_right(const pinned_case *item, const net_conn *conn) {
    if (item->reply_len > 0) return conn->out_len == item->reply_len && memcmp(conn->out, answer, item->reply_len) == 0;
    if (item->reply == NULL) return kit_reply_is(conn, (const unsigned char *)answer, sizeof answer - 1u);
    return kit_reply_is(conn, (const unsigned char *)item->reply, (uint32_t)strlen(item->reply));
}

static bool run_case(const pinned_case *item) {
    net_conn *conn;
    socket_kit_reset();
    if (!kit_start()) return false;
    kit_wall_synced = !item->unsynced;
    kit_override = (const unsigned char *)answer;
    kit_override_len = sizeof answer - 1u;
    conn = schedule(item, socket_kit_now());
    for (uint32_t turn = 0; turn < TURNS_MAX && !conn->closed; turn++) (void)kit_turn();
    return conn->closed && conn->closed_ms - conn->accepted_ms == item->after && reply_right(item, conn);
}

static void every_pinned_case_gives_todays_bytes_and_close(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_STR(test, run_case(&cases[index]) ? "same" : cases[index].name, "same");
    }
}

static void a_request_split_at_every_byte_gets_the_same_answer(ctest_t *test) {
    uint32_t len = kit_initialize();
    uint32_t right = 0;
    for (uint32_t cut = 1; cut < len; cut++) {
        net_conn *conn;
        socket_kit_reset();
        CHECK(test, kit_start());
        kit_override = (const unsigned char *)answer;
        kit_override_len = sizeof answer - 1u;
        conn = net_arrive(socket_kit_now());
        len = kit_initialize();
        net_give_at(conn, socket_kit_now(), kit_built, cut);
        net_give_at(conn, socket_kit_now() + SPLIT_LATER_MS, kit_built + cut, len - cut);
        for (uint32_t turn = 0; turn < TURNS_MAX && !conn->closed; turn++) (void)kit_turn();
        right += kit_reply_is(conn, (const unsigned char *)answer, sizeof answer - 1u) && kit_front.received == 1 ? 1u : 0u;
    }
    CHECK_EQ_U64(test, right, len - 1u);
}

CTEST_SUITE("socket_cases", {"every_pinned_case_gives_todays_bytes_and_close", every_pinned_case_gives_todays_bytes_and_close},
            {"a_request_split_at_every_byte_gets_the_same_answer", a_request_split_at_every_byte_gets_the_same_answer})
