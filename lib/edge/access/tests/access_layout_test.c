#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/edgekit.h"

enum { ENFORCE = EDGEKIT_MODE_ENFORCE, LOG = EDGEKIT_MODE_LOG, EMAIL_BYTES = 15, KID_BYTES = 8 };

static edgekit_outcome g_outcome;

static const unsigned char *run(const char *form, edgekit_token token, edgekit_variant variant, uint8_t mode) {
    edgekit_case item = edgekit_named(form, token, variant, mode);
    if (!edgekit_run_case(&item, &g_outcome)) {
        memset(&g_outcome, 0, sizeof g_outcome);
    }
    return edgekit_event();
}

static uint64_t field_at(const unsigned char *event, size_t offset, size_t bytes) {
    uint64_t value = 0;
    memcpy(&value, event + offset, bytes);
    return value;
}

static void t_a_received_event_has_its_fields_and_parts_in_order(ctest_t *test) {
    const unsigned char *event = run("mcp_headers_short", EDGEKIT_PERSON, EDGEKIT_NORMAL, ENFORCE);
    size_t tail = HTTP_RECEIVED_BYTES;
    CHECK_EQ_U64(test, field_at(event, 0, 8), edgekit_conn);
    CHECK_EQ_U64(test, field_at(event, 8, 8), 0x0003010100000101u);
    CHECK_EQ_U64(test, field_at(event, 16, 8), EDGEKIT_EXP);
    CHECK_EQ_U64(test, field_at(event, 24, 8), EDGEKIT_NBF);
    CHECK_EQ_U64(test, field_at(event, 32, 8), (uint64_t)KID_BYTES << 16 | 4u | (uint64_t)EMAIL_BYTES << 32);
    CHECK_EQ_U64(test, field_at(event, 40, 8), 10u | 11u << 16 | (uint64_t)12u << 32 | (uint64_t)1u << 48 | (uint64_t)7u << 56);
    CHECK_EQ_U64(test, field_at(event, 48, 8), 40u);
    CHECK_EQ_MEM(test, event + tail, 4, "/mcp", 4);
    CHECK_EQ_MEM(test, event + tail + 4, KID_BYTES, edgekit_kid, KID_BYTES);
    CHECK_EQ_MEM(test, event + tail + 12, EMAIL_BYTES, edgekit_email, EMAIL_BYTES);
    CHECK_EQ_MEM(test, event + tail + 27, 10, "vvvvvvvvvv", 10);
    CHECK_EQ_MEM(test, event + tail + 37, 11, "mmmmmmmmmmm", 11);
    CHECK_EQ_MEM(test, event + tail + 48, 12, "nnnnnnnnnnnn", 12);
    CHECK_EQ_U64(test, g_outcome.len, tail + 60 + 40);
    CHECK(test, edgekit_valid(&g_outcome));
}

static void t_a_refused_event_has_its_fields_and_parts_in_order(ctest_t *test) {
    const unsigned char *event = run("post_other", EDGEKIT_PERSON_BAD, EDGEKIT_NORMAL, LOG);
    CHECK_EQ_U64(test, field_at(event, 0, 8), edgekit_conn);
    CHECK_EQ_U64(test, field_at(event, 8, 8), 0x0000000201080101u);
    CHECK_EQ_U64(test, field_at(event, 32, 2), 6);
    CHECK_EQ_U64(test, field_at(event, 34, 2), 0);
    CHECK_EQ_U64(test, field_at(event, 36, 4), HTTP_REFUSED_ENDPOINT | KID_BYTES << 8 | 1u << 16);
    CHECK_EQ_U64(test, field_at(event, 44, 4), 40);
    CHECK(test, field_at(event, 40, 4) > 100 && field_at(event, 40, 4) < 1000);
    CHECK_EQ_MEM(test, event + HTTP_REFUSED_BYTES, 6, "/other", 6);
    CHECK_EQ_MEM(test, event + HTTP_REFUSED_BYTES + 6, KID_BYTES, edgekit_kid, KID_BYTES);
    CHECK_EQ_U64(test, g_outcome.len, HTTP_REFUSED_BYTES + 6 + KID_BYTES);
    CHECK(test, edgekit_valid(&g_outcome));
}

static void t_a_framing_refusal_counts_the_bytes_it_read(ctest_t *test) {
    const unsigned char *event = run("post_without_length", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE);
    CHECK_EQ_U64(test, field_at(event, 34, 2), 411);
    CHECK_EQ_U64(test, field_at(event, 36, 1), HTTP_REFUSED_FRAME);
    CHECK_EQ_U64(test, field_at(event, 38, 1), 0);
    CHECK_EQ_U64(test, field_at(event, 40, 4), strlen("POST /mcp HTTP/1.1\r\nHost: club.example.net\r\n\r\n"));
    CHECK_EQ_U64(test, field_at(event, 44, 4), 0);
    CHECK_EQ_U64(test, g_outcome.len, HTTP_REFUSED_BYTES);
    event = run("chunked_at_cap", EDGEKIT_NONE, EDGEKIT_NORMAL, ENFORCE);
    CHECK_EQ_U64(test, field_at(event, 48, 4), 61440);
    CHECK(test, edgekit_valid(&g_outcome));
}

CTEST_SUITE("access_layout",
            {"a_received_event_has_its_fields_and_parts_in_order",
             t_a_received_event_has_its_fields_and_parts_in_order},
            {"a_refused_event_has_its_fields_and_parts_in_order", t_a_refused_event_has_its_fields_and_parts_in_order},
            {"a_framing_refusal_counts_the_bytes_it_read", t_a_framing_refusal_counts_the_bytes_it_read})
