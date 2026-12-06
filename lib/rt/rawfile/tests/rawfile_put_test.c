#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"

enum { AREA_BYTES = RAWFILE_MAX_RECORD_BYTES + 64, FILL = 0xEE };

static _Alignas(8) unsigned char g_area[AREA_BYTES];
static _Alignas(8) unsigned char g_body[RAWFILE_MAX_BODY_BYTES + 8];

static rawfile_event event_of(uint16_t system, uint32_t len) {
    rawfile_event event;
    memset(&event, 0, sizeof event);
    event.system = system;
    event.head.len = len;
    event.head.kind = 7;
    event.head.seq = 1;
    return event;
}

static bool untouched(unsigned from, unsigned until) {
    unsigned index;
    for (index = from; index < until; index++) {
        if (g_area[index] != FILL) return false;
    }
    return true;
}

static void t_put_event_refuses_null_and_unaligned_pointers(ctest_t *test) {
    rawfile_event event = event_of(1, 8);
    memset(g_area, FILL, sizeof g_area);
    CHECK_EQ_U64(test, rawfile_put_event(NULL, AREA_BYTES, &event), 0);
    CHECK_EQ_U64(test, rawfile_put_event(g_area, AREA_BYTES, NULL), 0);
    CHECK_EQ_U64(test, rawfile_put_event(g_area + 4, AREA_BYTES - 8, &event), 0);
    CHECK(test, untouched(0, 128));
}

static void t_put_event_refuses_a_len_above_the_payload_cap(ctest_t *test) {
    rawfile_event event = event_of(1, EV_MAX_PAYLOAD_BYTES + 1);
    memset(g_area, FILL, sizeof g_area);
    CHECK_EQ_U64(test, rawfile_put_event(g_area, AREA_BYTES, &event), 0);
    event.head.len = UINT32_MAX;
    CHECK_EQ_U64(test, rawfile_put_event(g_area, AREA_BYTES, &event), 0);
    CHECK(test, untouched(0, 128));
    event.head.len = EV_MAX_PAYLOAD_BYTES;
    CHECK_EQ_U64(test, rawfile_put_event(g_area, AREA_BYTES, &event), 48 + EV_MAX_PAYLOAD_BYTES);
}

static void t_put_event_refuses_a_size_above_cap(ctest_t *test) {
    rawfile_event event = event_of(1, 9);
    memset(g_area, FILL, sizeof g_area);
    CHECK_EQ_U64(test, rawfile_put_event(g_area, 63, &event), 0);
    CHECK(test, untouched(0, 128));
    CHECK_EQ_U64(test, rawfile_put_event(g_area, 64, &event), 64);
    CHECK(test, untouched(64, 128));
}

static void t_put_received_refuses_a_size_above_cap(ctest_t *test) {
    rawfile_origin origin = {2, 5, 640, 0};
    rawfile_event event = event_of(1, 0);
    event.origin = &origin;
    memset(g_area, FILL, sizeof g_area);
    CHECK_EQ_U64(test, rawfile_put_event(g_area, 63, &event), 0);
    CHECK(test, untouched(0, 128));
    CHECK_EQ_U64(test, rawfile_put_event(g_area, 64, &event), 64);
}

static void t_put_event_refuses_a_record_parse_would_refuse(ctest_t *test) {
    rawfile_origin origin = {0, 5, 640, 0};
    rawfile_event event = event_of(0, 8);
    memset(g_area, FILL, sizeof g_area);
    CHECK_EQ_U64(test, rawfile_put_event(g_area, AREA_BYTES, &event), 0);
    event = event_of(1, 8);
    event.head.reserved = 1;
    CHECK_EQ_U64(test, rawfile_put_event(g_area, AREA_BYTES, &event), 0);
    event = event_of(1, 8);
    event.origin = &origin;
    CHECK_EQ_U64(test, rawfile_put_event(g_area, AREA_BYTES, &event), 0);
    origin.system = 1;
    CHECK_EQ_U64(test, rawfile_put_event(g_area, AREA_BYTES, &event), 0);
    CHECK(test, untouched(0, 128));
}

static void t_put_event_zeroes_payload_and_does_not_seal(ctest_t *test) {
    rawfile_event event = event_of(1, 3);
    rawfile_record record;
    memset(g_area, FILL, sizeof g_area);
    CHECK_EQ_U64(test, rawfile_put_event(g_area, AREA_BYTES, &event), 56);
    CHECK_EQ_U64(test, g_area[0] | g_area[1] | g_area[2] | g_area[3], 0);
    CHECK(test, !rawfile_parse(g_area, 56, 64, &record));
    CHECK(test, rawfile_seal(g_area, 56));
    CHECK(test, rawfile_parse(g_area, 56, 64, &record));
    CHECK_EQ_U64(test, record.payload[0] | record.payload[1] | record.payload[2], 0);
}

static void t_put_body_refuses_other_types(ctest_t *test) {
    ev_bytes body = {g_body, 8, 0};
    memset(g_area, FILL, sizeof g_area);
    CHECK_EQ_U64(test, rawfile_put_body(g_area, AREA_BYTES, RAWFILE_EVENT, body), 0);
    CHECK_EQ_U64(test, rawfile_put_body(g_area, AREA_BYTES, RAWFILE_RECEIVED, body), 0);
    CHECK_EQ_U64(test, rawfile_put_body(g_area, AREA_BYTES, RAWFILE_COMMIT, body), 0);
    CHECK_EQ_U64(test, rawfile_put_body(g_area, AREA_BYTES, (rawfile_type)9, body), 0);
    CHECK(test, untouched(0, 128));
}

static void t_put_body_refuses_a_body_above_the_cap(ctest_t *test) {
    ev_bytes body = {g_body, RAWFILE_MAX_BODY_BYTES + 1, 0};
    memset(g_area, FILL, sizeof g_area);
    memset(g_body, 0x11, sizeof g_body);
    CHECK_EQ_U64(test, rawfile_put_body(g_area, AREA_BYTES, RAWFILE_OPEN, body), 0);
    CHECK(test, untouched(0, 128));
    body.len = RAWFILE_MAX_BODY_BYTES;
    CHECK_EQ_U64(test, rawfile_put_body(g_area, AREA_BYTES, RAWFILE_OPEN, body), 16 + RAWFILE_MAX_BODY_BYTES);
}

static void t_put_body_refuses_a_size_above_cap(ctest_t *test) {
    ev_bytes body = {g_body, 9, 0};
    memset(g_area, FILL, sizeof g_area);
    CHECK_EQ_U64(test, rawfile_put_body(g_area, 31, RAWFILE_IMPORT, body), 0);
    CHECK(test, untouched(0, 128));
    CHECK_EQ_U64(test, rawfile_put_body(g_area, 32, RAWFILE_IMPORT, body), 32);
    CHECK(test, untouched(32, 128));
}

static void t_put_body_refuses_null_and_unaligned_pointers(ctest_t *test) {
    ev_bytes missing = {NULL, 4, 0};
    ev_bytes body = {g_body, 4, 0};
    memset(g_area, FILL, sizeof g_area);
    CHECK_EQ_U64(test, rawfile_put_body(g_area, AREA_BYTES, RAWFILE_OPEN, missing), 0);
    CHECK_EQ_U64(test, rawfile_put_body(NULL, AREA_BYTES, RAWFILE_OPEN, body), 0);
    CHECK_EQ_U64(test, rawfile_put_body(g_area + 2, AREA_BYTES - 8, RAWFILE_OPEN, body), 0);
    CHECK(test, untouched(0, 128));
}

static void t_put_body_takes_an_empty_body(ctest_t *test) {
    ev_bytes empty = {NULL, 0, 0};
    rawfile_record record;
    CHECK_EQ_U64(test, rawfile_put_body(g_area, AREA_BYTES, RAWFILE_OPEN, empty), 16);
    CHECK(test, rawfile_parse(g_area, 16, 64, &record));
    CHECK_EQ_U64(test, record.body_bytes, 0);
}

static void t_seal_refuses_bad_sizes_and_writes_nothing(ctest_t *test) {
    memset(g_area, FILL, sizeof g_area);
    g_area[4] = 8;
    g_area[5] = g_area[6] = g_area[7] = 0;
    CHECK(test, !rawfile_seal(g_area, AREA_BYTES));
    g_area[4] = 20;
    CHECK(test, !rawfile_seal(g_area, AREA_BYTES));
    g_area[4] = 48;
    CHECK(test, !rawfile_seal(g_area, 40));
    CHECK(test, !rawfile_seal(g_area, 8));
    CHECK(test, untouched(0, 4));
    CHECK(test, rawfile_seal(g_area, 48));
    CHECK_EQ_U64(test, (uint32_t)g_area[0] | ((uint32_t)g_area[1] << 8) | ((uint32_t)g_area[2] << 16) |
                           ((uint32_t)g_area[3] << 24),
                 rawfile_crc32c(g_area + 4, 44));
}

static void t_seal_refuses_null_and_unaligned_records(ctest_t *test) {
    memset(g_area, 0, sizeof g_area);
    g_area[16] = 16;
    CHECK(test, !rawfile_seal(NULL, 64));
    CHECK(test, !rawfile_seal(g_area + 12, 64));
    CHECK_EQ_U64(test, g_area[12] | g_area[13] | g_area[14] | g_area[15], 0);
    CHECK_EQ_U64(test, g_area[16], 16);
}

CTEST_SUITE("rawfile_put",
            {"put_event_refuses_null_and_unaligned_pointers", t_put_event_refuses_null_and_unaligned_pointers},
            {"put_event_refuses_a_len_above_the_payload_cap", t_put_event_refuses_a_len_above_the_payload_cap},
            {"put_event_refuses_a_size_above_cap", t_put_event_refuses_a_size_above_cap},
            {"put_received_refuses_a_size_above_cap", t_put_received_refuses_a_size_above_cap},
            {"put_event_refuses_a_record_parse_would_refuse", t_put_event_refuses_a_record_parse_would_refuse},
            {"put_event_zeroes_payload_and_does_not_seal", t_put_event_zeroes_payload_and_does_not_seal},
            {"put_body_refuses_other_types", t_put_body_refuses_other_types},
            {"put_body_refuses_a_body_above_the_cap", t_put_body_refuses_a_body_above_the_cap},
            {"put_body_refuses_a_size_above_cap", t_put_body_refuses_a_size_above_cap},
            {"put_body_refuses_null_and_unaligned_pointers", t_put_body_refuses_null_and_unaligned_pointers},
            {"put_body_takes_an_empty_body", t_put_body_takes_an_empty_body},
            {"seal_refuses_bad_sizes_and_writes_nothing", t_seal_refuses_bad_sizes_and_writes_nothing},
            {"seal_refuses_null_and_unaligned_records", t_seal_refuses_null_and_unaligned_records})
