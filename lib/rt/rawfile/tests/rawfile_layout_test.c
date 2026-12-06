#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"

enum { RECORD_CAP = 256 };

static _Alignas(8) unsigned char g_record[RECORD_CAP];
static _Alignas(8) unsigned char g_file[256];

static uint64_t little(const unsigned char *where, unsigned count) {
    uint64_t value = 0;
    unsigned index;
    for (index = count; index > 0; index--) value = (value << 8) | where[index - 1];
    return value;
}

static bool all_zero(const unsigned char *where, unsigned from, unsigned until) {
    unsigned index;
    for (index = from; index < until; index++) {
        if (where[index] != 0) return false;
    }
    return true;
}

static rawfile_event sample_event(const rawfile_origin *origin) {
    rawfile_event event;
    memset(&event, 0, sizeof event);
    event.system = 3;
    event.origin = origin;
    event.head.len = 5;
    event.head.kind = 0x1234;
    event.head.seq = 0x0102030405060708u;
    event.head.cause = 0x1112131415161718u;
    event.head.time_us = -2;
    return event;
}

static void check_head(ctest_t *test, const unsigned char *head) {
    CHECK_EQ_U64(test, little(head, 4), 5);
    CHECK_EQ_U64(test, little(head + 4, 2), 0x1234);
    CHECK_EQ_U64(test, little(head + 6, 2), 0);
    CHECK_EQ_U64(test, little(head + 8, 8), 0x0102030405060708u);
    CHECK_EQ_U64(test, little(head + 16, 8), 0x1112131415161718u);
    CHECK_EQ_U64(test, little(head + 24, 8), UINT64_MAX - 1);
}

static void t_event_record_layout_is_byte_exact(ctest_t *test) {
    rawfile_event event = sample_event(NULL);
    memset(g_record, 0xEE, sizeof g_record);
    CHECK_EQ_U64(test, rawfile_put_event(g_record, RECORD_CAP, &event), 56);
    CHECK_EQ_U64(test, little(g_record, 4), 0);
    CHECK_EQ_U64(test, little(g_record + 4, 4), 56);
    CHECK_EQ_U64(test, little(g_record + 8, 2), 3);
    CHECK_EQ_U64(test, g_record[10], RAWFILE_EVENT);
    CHECK_EQ_U64(test, g_record[11], 0);
    CHECK_EQ_U64(test, little(g_record + 12, 4), 0);
    check_head(test, g_record + 16);
    CHECK(test, all_zero(g_record, 48, 56));
    CHECK_EQ_U64(test, g_record[56], 0xEE);
    CHECK(test, rawfile_seal(g_record, RECORD_CAP));
    CHECK_EQ_U64(test, little(g_record, 4), rawfile_crc32c(g_record + 4, 52));
}

static void t_received_record_layout_is_byte_exact(ctest_t *test) {
    rawfile_origin origin = {2, 0x2122232425262728u, 0x3132333435363738u, 0};
    rawfile_event event = sample_event(&origin);
    memset(g_record, 0xEE, sizeof g_record);
    CHECK_EQ_U64(test, rawfile_put_event(g_record, RECORD_CAP, &event), 72);
    CHECK_EQ_U64(test, little(g_record + 4, 4), 72);
    CHECK_EQ_U64(test, little(g_record + 8, 2), 3);
    CHECK_EQ_U64(test, g_record[10], RAWFILE_RECEIVED);
    CHECK_EQ_U64(test, g_record[11], 0);
    CHECK_EQ_U64(test, little(g_record + 12, 4), 2);
    CHECK_EQ_U64(test, little(g_record + 16, 8), 0x2122232425262728u);
    CHECK_EQ_U64(test, little(g_record + 24, 8), 0x3132333435363738u);
    check_head(test, g_record + 32);
    CHECK(test, all_zero(g_record, 64, 72));
    CHECK_EQ_U64(test, g_record[72], 0xEE);
}

static void t_open_record_layout_is_byte_exact(ctest_t *test) {
    unsigned char body[13];
    ev_bytes bytes = {body, sizeof body, 0};
    memset(body, 0xA5, sizeof body);
    memset(g_record, 0xEE, sizeof g_record);
    CHECK_EQ_U64(test, rawfile_put_body(g_record, RECORD_CAP, RAWFILE_OPEN, bytes), 32);
    CHECK_EQ_U64(test, little(g_record + 4, 4), 32);
    CHECK_EQ_U64(test, little(g_record + 8, 2), 0);
    CHECK_EQ_U64(test, g_record[10], RAWFILE_OPEN);
    CHECK_EQ_U64(test, g_record[11], 0);
    CHECK_EQ_U64(test, little(g_record + 12, 4), 13);
    CHECK_EQ_MEM(test, g_record + 16, 13, body, 13);
    CHECK(test, all_zero(g_record, 29, 32));
    CHECK_EQ_U64(test, little(g_record, 4), rawfile_crc32c(g_record + 4, 28));
    CHECK_EQ_U64(test, g_record[32], 0xEE);
}

static void t_import_record_layout_is_byte_exact(ctest_t *test) {
    unsigned char body[8] = {0, 0, 1, 0, 0, 0, 0, 0};
    ev_bytes bytes = {body, sizeof body, 0};
    CHECK_EQ_U64(test, rawfile_put_body(g_record, RECORD_CAP, RAWFILE_IMPORT, bytes), 24);
    CHECK_EQ_U64(test, little(g_record + 4, 4), 24);
    CHECK_EQ_U64(test, little(g_record + 8, 2), 0);
    CHECK_EQ_U64(test, g_record[10], RAWFILE_IMPORT);
    CHECK_EQ_U64(test, little(g_record + 12, 4), 8);
    CHECK_EQ_MEM(test, g_record + 16, 8, body, 8);
    CHECK_EQ_U64(test, little(g_record, 4), rawfile_crc32c(g_record + 4, 20));
}

static void check_header(ctest_t *test, const unsigned char *header, const unsigned char *value) {
    CHECK_EQ_MEM(test, header, 8, "SIMPLEEV", 8);
    CHECK_EQ_U64(test, little(header + 8, 4), 1);
    CHECK_EQ_U64(test, little(header + 12, 4), 64);
    CHECK_EQ_U64(test, little(header + 16, 4), FIXTURE_GROUP_MAX);
    CHECK_EQ_U64(test, little(header + 20, 4), 16);
    CHECK_EQ_MEM(test, header + 24, 8, value, 8);
    CHECK(test, all_zero(header, 32, 60));
    CHECK_EQ_U64(test, little(header + 60, 4), rawfile_crc32c(header, 60));
}

static void expected_value(unsigned char *value) {
    simrng_t rng;
    ports_random_t random;
    simrng_seed(&rng, FIXTURE_SEED);
    random = simrng_port(&rng);
    memset(value, 0, 8);
    if (random.ops->fill(random.ctx, value, 8) != PORTS_RANDOM_OK) memset(value, 0, 8);
}

static void t_header_layout_is_byte_exact(ctest_t *test) {
    static rawfile file;
    rawfile_guard guard = {false};
    rawfile_opened opened;
    unsigned char value[8];
    expected_value(value);
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, fixture_open(&file, &guard, NULL, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, fixture_size(), 64);
    CHECK(test, fixture_read(0, g_file, 64));
    check_header(test, g_file, value);
    CHECK(test, !all_zero(value, 0, 8));
}

typedef struct commit_want {
    uint32_t group_bytes;
    uint32_t records;
    uint64_t number;
} commit_want;

static void check_commit(ctest_t *test, const unsigned char *commit, commit_want want) {
    CHECK_EQ_U64(test, little(commit, 4), rawfile_crc32c(commit + 4, 36));
    CHECK_EQ_U64(test, little(commit + 4, 4), 40);
    CHECK_EQ_U64(test, little(commit + 8, 2), 0);
    CHECK_EQ_U64(test, commit[10], RAWFILE_COMMIT);
    CHECK_EQ_U64(test, commit[11], 0);
    CHECK_EQ_U64(test, little(commit + 12, 4), 0);
    CHECK_EQ_U64(test, little(commit + 16, 4), want.group_bytes);
    CHECK_EQ_U64(test, little(commit + 20, 4), want.records);
    CHECK_EQ_U64(test, little(commit + 24, 8), want.number);
    CHECK_EQ_MEM(test, commit + 32, 8, g_file + 24, 8);
}

static void t_commit_record_layout_is_byte_exact(ctest_t *test) {
    static rawfile file;
    unsigned char commit[40];
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&file, 2, 3));
    CHECK(test, fixture_read(0, g_file, 64));
    CHECK_EQ_U64(test, fixture_size(), 64 + 2 * (3 * FIXTURE_EVENT_BYTES + 40));
    CHECK(test, fixture_read(64 + 3 * FIXTURE_EVENT_BYTES, commit, 40));
    check_commit(test, commit, (commit_want){.group_bytes = 3 * FIXTURE_EVENT_BYTES, .records = 3, .number = 1});
    CHECK(test, fixture_read(64 + 2 * (3 * FIXTURE_EVENT_BYTES) + 40, commit, 40));
    check_commit(test, commit, (commit_want){.group_bytes = 3 * FIXTURE_EVENT_BYTES, .records = 3, .number = 2});
}

static void t_converted_file_starts_with_the_begun_group(ctest_t *test) {
    static rawfile file;
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, NULL);
    const unsigned char begun[8] = {0, 0, 1, 0, 0, 0, 0, 0};
    args.import = true;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, rawfile_open(&file, &args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, fixture_size(), 128);
    CHECK(test, fixture_read(0, g_file, 128));
    CHECK_EQ_U64(test, little(g_file + 64, 4), rawfile_crc32c(g_file + 68, 20));
    CHECK_EQ_U64(test, little(g_file + 68, 4), 24);
    CHECK_EQ_U64(test, little(g_file + 72, 2), 0);
    CHECK_EQ_U64(test, g_file[74], RAWFILE_IMPORT);
    CHECK_EQ_U64(test, little(g_file + 76, 4), 8);
    CHECK_EQ_MEM(test, g_file + 80, 8, begun, 8);
    check_commit(test, g_file + 88, (commit_want){.group_bytes = 24, .records = 1, .number = 1});
}

static void t_event_bytes_follows_the_formula(ctest_t *test) {
    CHECK_EQ_U64(test, rawfile_event_bytes(RAWFILE_EVENT, 0), 48);
    CHECK_EQ_U64(test, rawfile_event_bytes(RAWFILE_EVENT, 1), 56);
    CHECK_EQ_U64(test, rawfile_event_bytes(RAWFILE_EVENT, 8), 56);
    CHECK_EQ_U64(test, rawfile_event_bytes(RAWFILE_RECEIVED, 0), 64);
    CHECK_EQ_U64(test, rawfile_event_bytes(RAWFILE_RECEIVED, 9), 80);
    CHECK_EQ_U64(test, rawfile_event_bytes(RAWFILE_RECEIVED, EV_MAX_PAYLOAD_BYTES), RAWFILE_MAX_RECORD_BYTES);
    CHECK_EQ_U64(test, rawfile_event_bytes(RAWFILE_EVENT, EV_MAX_PAYLOAD_BYTES + 1), 0);
    CHECK_EQ_U64(test, rawfile_event_bytes(RAWFILE_EVENT, UINT32_MAX), 0);
    CHECK_EQ_U64(test, rawfile_event_bytes(RAWFILE_OPEN, 0), 0);
    CHECK_EQ_U64(test, rawfile_event_bytes(RAWFILE_COMMIT, 8), 0);
    CHECK_EQ_U64(test, rawfile_event_bytes(RAWFILE_IMPORT, 8), 0);
}

static void t_constants_match_the_format(ctest_t *test) {
    CHECK_EQ_U64(test, RAWFILE_MAX_RECORD_BYTES, 65568);
    CHECK_EQ_U64(test, RAWFILE_MIN_GROUP_BYTES, 65568);
    CHECK_EQ_U64(test, RAWFILE_MIN_WINDOW_BYTES, 65568);
    CHECK_EQ_U64(test, RAWFILE_MAX_GROUP_BYTES, 64u * 1024u * 1024u);
    CHECK_EQ_U64(test, RAWFILE_EVENT_HEAD_AT, 16);
    CHECK_EQ_U64(test, RAWFILE_RECEIVED_HEAD_AT, 32);
    CHECK_EQ_U64(test, RAWFILE_FILE_MODE, 384);
    CHECK_EQ_U64(test, RAWFILE_MAX_NAME_BYTES + 9, PORTS_KFS_NAME_MAX);
}

CTEST_SUITE("rawfile_layout",
            {"event_record_layout_is_byte_exact", t_event_record_layout_is_byte_exact},
            {"received_record_layout_is_byte_exact", t_received_record_layout_is_byte_exact},
            {"open_record_layout_is_byte_exact", t_open_record_layout_is_byte_exact},
            {"import_record_layout_is_byte_exact", t_import_record_layout_is_byte_exact},
            {"header_layout_is_byte_exact", t_header_layout_is_byte_exact},
            {"commit_record_layout_is_byte_exact", t_commit_record_layout_is_byte_exact},
            {"converted_file_starts_with_the_begun_group", t_converted_file_starts_with_the_begun_group},
            {"event_bytes_follows_the_formula", t_event_bytes_follows_the_formula},
            {"constants_match_the_format", t_constants_match_the_format})
