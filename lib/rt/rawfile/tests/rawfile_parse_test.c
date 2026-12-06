#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"

enum { AREA_BYTES = RAWFILE_MAX_RECORD_BYTES + 64, RECORD_OFFSET = 4096 };

static _Alignas(8) unsigned char g_area[AREA_BYTES];

static void store32(unsigned char *where, uint32_t value) {
    where[0] = (unsigned char)(value & 0xFFu);
    where[1] = (unsigned char)((value >> 8) & 0xFFu);
    where[2] = (unsigned char)((value >> 16) & 0xFFu);
    where[3] = (unsigned char)(value >> 24);
}

static uint32_t put_event(uint16_t system, const rawfile_origin *origin, uint32_t len) {
    rawfile_event event;
    uint32_t size;
    memset(&event, 0, sizeof event);
    event.system = system;
    event.origin = origin;
    event.head.len = len;
    event.head.kind = 9;
    event.head.seq = 77;
    event.head.cause = 5;
    event.head.time_us = INT64_MIN;
    memset(g_area, 0, sizeof g_area);
    size = rawfile_put_event(g_area, AREA_BYTES, &event);
    memset(g_area + (origin != NULL ? 64 : 48), 0xC3, len);
    return rawfile_seal(g_area, size) ? size : 0;
}

static uint32_t put_body(rawfile_type type, uint32_t len) {
    static unsigned char body[RAWFILE_MAX_BODY_BYTES];
    ev_bytes bytes = {body, len, 0};
    memset(body, 0x3C, sizeof body);
    memset(g_area, 0, sizeof g_area);
    return rawfile_put_body(g_area, AREA_BYTES, type, bytes);
}

static uint32_t put_commit(uint64_t value) {
    memset(g_area, 0, 64);
    store32(g_area + 4, 40);
    g_area[10] = RAWFILE_COMMIT;
    store32(g_area + 16, 72);
    store32(g_area + 20, 1);
    g_area[24] = 3;
    memcpy(g_area + 32, &value, sizeof value);
    return rawfile_seal(g_area, 40) ? 40 : 0;
}

static bool parses(uint32_t available) {
    rawfile_record record;
    return rawfile_parse(g_area, available, RECORD_OFFSET, &record);
}

static void reseal(void) {
    uint32_t size = (uint32_t)g_area[4] | ((uint32_t)g_area[5] << 8) | ((uint32_t)g_area[6] << 16) |
                    ((uint32_t)g_area[7] << 24);
    if (size >= 4 && size <= AREA_BYTES) store32(g_area, rawfile_crc32c(g_area + 4, size - 4));
}

static bool parses_with(uint32_t where, unsigned char value) {
    g_area[where] = value;
    reseal();
    return parses(AREA_BYTES);
}

static void t_parse_reads_an_event_record(ctest_t *test) {
    rawfile_record record;
    uint32_t size = put_event(2, NULL, 11);
    CHECK_EQ_U64(test, size, 64);
    CHECK(test, rawfile_parse(g_area, size, RECORD_OFFSET, &record));
    CHECK_EQ_U64(test, record.type, RAWFILE_EVENT);
    CHECK_EQ_U64(test, record.system, 2);
    CHECK_EQ_U64(test, record.size, 64);
    CHECK_EQ_U64(test, record.offset, RECORD_OFFSET);
    CHECK_EQ_U64(test, record.group, RECORD_OFFSET);
    CHECK_EQ_U64(test, record.origin.system, 0);
    CHECK_EQ_U64(test, record.head.len, 11);
    CHECK_EQ_U64(test, record.head.kind, 9);
    CHECK_EQ_U64(test, record.head.seq, 77);
    CHECK_EQ_U64(test, record.head.cause, 5);
    CHECK(test, record.head.time_us == INT64_MIN);
    CHECK(test, record.payload == g_area + 48);
    CHECK_EQ_U64(test, record.payload[10], 0xC3);
    CHECK(test, record.body == NULL && record.body_bytes == 0);
    CHECK(test, record.bytes == g_area);
}

static void t_parse_reads_a_received_record(ctest_t *test) {
    rawfile_origin origin = {4, 123, 4567, 0};
    rawfile_record record;
    uint32_t size = put_event(2, &origin, 3);
    CHECK_EQ_U64(test, size, 72);
    CHECK(test, rawfile_parse(g_area, size, RECORD_OFFSET, &record));
    CHECK_EQ_U64(test, record.type, RAWFILE_RECEIVED);
    CHECK_EQ_U64(test, record.origin.system, 4);
    CHECK_EQ_U64(test, record.origin.seq, 123);
    CHECK_EQ_U64(test, record.origin.offset, 4567);
    CHECK_EQ_U64(test, record.head.len, 3);
    CHECK(test, record.payload == g_area + 64);
}

static void t_parse_reads_open_and_import_bodies(ctest_t *test) {
    rawfile_record record;
    uint32_t size = put_body(RAWFILE_OPEN, 13);
    CHECK(test, rawfile_parse(g_area, size, RECORD_OFFSET, &record));
    CHECK_EQ_U64(test, record.type, RAWFILE_OPEN);
    CHECK(test, record.body == g_area + 16);
    CHECK_EQ_U64(test, record.body_bytes, 13);
    CHECK(test, record.payload == NULL);
    size = put_body(RAWFILE_IMPORT, 8);
    CHECK(test, rawfile_parse(g_area, size, RECORD_OFFSET, &record));
    CHECK_EQ_U64(test, record.type, RAWFILE_IMPORT);
    CHECK_EQ_U64(test, record.body_bytes, 8);
}

static void t_parse_gives_a_commits_bytes_16_to_40_whatever_its_value(ctest_t *test) {
    rawfile_record record;
    uint32_t size = put_commit(0x0123456789ABCDEFu);
    CHECK(test, rawfile_parse(g_area, size, RECORD_OFFSET, &record));
    CHECK_EQ_U64(test, record.type, RAWFILE_COMMIT);
    CHECK(test, record.body == g_area + 16);
    CHECK_EQ_U64(test, record.body_bytes, 24);
    size = put_commit(0);
    CHECK(test, rawfile_parse(g_area, size, RECORD_OFFSET, &record));
}

static void t_parse_refuses_a_wrong_crc(ctest_t *test) {
    uint32_t size = put_event(1, NULL, 8);
    CHECK(test, parses(size));
    g_area[50] ^= 0x01u;
    CHECK(test, !parses(size));
    g_area[50] ^= 0x01u;
    g_area[0] ^= 0x80u;
    CHECK(test, !parses(size));
}

static void t_parse_refuses_bad_sizes(ctest_t *test) {
    uint32_t size = put_event(1, NULL, 8);
    CHECK(test, !parses(size - 8));
    CHECK(test, !parses(15));
    CHECK(test, !parses(0));
    CHECK(test, !parses_with(4, 8));
    CHECK(test, !parses_with(4, 52));
    CHECK(test, parses_with(4, 56));
    CHECK(test, !parses_with(4, 64));
    store32(g_area + 4, 0x80000000u);
    reseal();
    CHECK(test, !parses(AREA_BYTES));
}

static void t_parse_refuses_unknown_types_and_a_nonzero_byte_11(ctest_t *test) {
    CHECK(test, put_event(1, NULL, 8) == 56 && !parses_with(10, 0));
    CHECK(test, !parses_with(10, 6));
    CHECK(test, parses_with(10, RAWFILE_EVENT));
    CHECK(test, !parses_with(11, 1));
}

static bool event_refused_with(uint32_t len, uint32_t where, unsigned char value) {
    return put_event(1, NULL, len) == 56 && !parses_with(where, value);
}

static bool body_refused_with(rawfile_type type, uint32_t len, uint32_t where, unsigned char value) {
    return put_body(type, len) == 32 && !parses_with(where, value);
}

static void t_parse_refuses_bad_event_fields(ctest_t *test) {
    CHECK(test, event_refused_with(8, 12, 1));
    CHECK(test, event_refused_with(8, 8, 0));
    CHECK(test, event_refused_with(8, 22, 1));
    CHECK(test, event_refused_with(8, 16, 16));
    CHECK(test, event_refused_with(8, 16, 0));
    CHECK(test, event_refused_with(5, 55, 1));
    CHECK(test, !event_refused_with(5, 52, 1));
}

static void t_parse_refuses_a_len_above_the_payload_cap(ctest_t *test) {
    uint32_t size = put_event(1, NULL, EV_MAX_PAYLOAD_BYTES);
    CHECK(test, parses(size));
    store32(g_area + 16, EV_MAX_PAYLOAD_BYTES + 1);
    store32(g_area + 4, 48 + EV_MAX_PAYLOAD_BYTES + 8);
    reseal();
    CHECK(test, !parses(AREA_BYTES));
    store32(g_area + 16, UINT32_MAX - 3);
    reseal();
    CHECK(test, !parses(AREA_BYTES));
}

static void t_parse_refuses_bad_received_origins(ctest_t *test) {
    rawfile_origin origin = {4, 1, 64, 0};
    CHECK(test, put_event(2, &origin, 0) == 64 && parses(64));
    CHECK(test, !parses_with(12, 0));
    CHECK(test, !parses_with(12, 2));
    CHECK(test, parses_with(12, 3));
    CHECK(test, !parses_with(14, 1));
    CHECK(test, put_event(2, &origin, 0) == 64 && !parses_with(8, 0));
}

static void t_parse_refuses_bad_body_records(ctest_t *test) {
    CHECK(test, body_refused_with(RAWFILE_OPEN, 13, 8, 1));
    CHECK(test, body_refused_with(RAWFILE_OPEN, 13, 12, 21));
    CHECK(test, body_refused_with(RAWFILE_OPEN, 13, 30, 1));
    CHECK(test, !body_refused_with(RAWFILE_OPEN, 13, 28, 1));
    CHECK(test, put_body(RAWFILE_IMPORT, 16) == 32);
    store32(g_area + 12, RAWFILE_MAX_BODY_BYTES + 1);
    reseal();
    CHECK(test, !parses(AREA_BYTES));
}

static void t_parse_refuses_bad_commit_frames(ctest_t *test) {
    CHECK(test, put_commit(1) == 40 && parses(40));
    CHECK(test, !parses_with(8, 1));
    CHECK(test, put_commit(1) == 40 && !parses_with(12, 1));
    CHECK(test, put_commit(1) == 40 && !parses_with(4, 48));
    CHECK(test, put_commit(1) == 40 && !parses_with(4, 32));
}

static void t_parse_refuses_null_unaligned_and_short_input(ctest_t *test) {
    rawfile_record record;
    uint32_t size = put_event(1, NULL, 8);
    CHECK(test, !rawfile_parse(NULL, size, RECORD_OFFSET, &record));
    CHECK(test, !rawfile_parse(g_area, size, RECORD_OFFSET, NULL));
    memmove(g_area + 4, g_area, size);
    CHECK(test, !rawfile_parse(g_area + 4, size, RECORD_OFFSET, &record));
    CHECK(test, !rawfile_parse(g_area, 8, RECORD_OFFSET, &record));
}

CTEST_SUITE("rawfile_parse",
            {"parse_reads_an_event_record", t_parse_reads_an_event_record},
            {"parse_reads_a_received_record", t_parse_reads_a_received_record},
            {"parse_reads_open_and_import_bodies", t_parse_reads_open_and_import_bodies},
            {"parse_gives_a_commits_bytes_16_to_40_whatever_its_value",
             t_parse_gives_a_commits_bytes_16_to_40_whatever_its_value},
            {"parse_refuses_a_wrong_crc", t_parse_refuses_a_wrong_crc},
            {"parse_refuses_bad_sizes", t_parse_refuses_bad_sizes},
            {"parse_refuses_unknown_types_and_a_nonzero_byte_11", t_parse_refuses_unknown_types_and_a_nonzero_byte_11},
            {"parse_refuses_bad_event_fields", t_parse_refuses_bad_event_fields},
            {"parse_refuses_a_len_above_the_payload_cap", t_parse_refuses_a_len_above_the_payload_cap},
            {"parse_refuses_bad_received_origins", t_parse_refuses_bad_received_origins},
            {"parse_refuses_bad_body_records", t_parse_refuses_bad_body_records},
            {"parse_refuses_bad_commit_frames", t_parse_refuses_bad_commit_frames},
            {"parse_refuses_null_unaligned_and_short_input", t_parse_refuses_null_unaligned_and_short_input})
