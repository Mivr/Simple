#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"

enum {
    IMAGE_BYTES = 256 * 1024,
    GROUP_ONE_END = 64 + 2 * FIXTURE_EVENT_BYTES + 40,
    PAGE = 4096,
    FORGED_LEN = 48,
    TAIL_BYTES = 2 * FIXTURE_EVENT_BYTES
};

static rawfile g_file;
static fixture_visits g_visits;
static _Alignas(8) unsigned char g_tail[IMAGE_BYTES];
static unsigned char g_image[IMAGE_BYTES + GROUP_ONE_END];

static void store32(unsigned char *where, uint32_t value) {
    uint32_t index;
    for (index = 0; index < 4; index++) where[index] = (unsigned char)((value >> (8 * index)) & 0xFFu);
}

static void store64(unsigned char *where, uint64_t value) {
    store32(where, (uint32_t)(value & 0xFFFFFFFFu));
    store32(where + 4, (uint32_t)(value >> 32));
}

static uint64_t file_value(void) {
    unsigned char bytes[8];
    uint64_t value = 0;
    unsigned index;
    if (!fixture_read(24, bytes, 8)) return 0;
    for (index = 8; index > 0; index--) value = (value << 8) | bytes[index - 1];
    return value;
}

static uint64_t seed_value(uint64_t seed) {
    simrng_t rng;
    simrng_seed(&rng, seed);
    return simrng_u64(&rng);
}

static uint32_t put_commit(unsigned char *where, uint32_t group_bytes, uint32_t records, uint64_t value) {
    memset(where, 0, 40);
    store32(where + 4, 40);
    where[10] = RAWFILE_COMMIT;
    store32(where + 16, group_bytes);
    store32(where + 20, records);
    store64(where + 24, 2);
    store64(where + 32, value);
    return rawfile_seal(where, 40) ? 40 : 0;
}

static rawfile_rc reopen(rawfile_opened *opened) {
    rawfile_guard fresh = {false};
    return fixture_open(&g_file, &fresh, &g_visits, opened);
}

static bool one_group_then(const unsigned char *tail, uint32_t count) {
    if (!fixture_start() || !fixture_make_file(&g_file, 1, 2) || !fixture_read(0, g_image, GROUP_ONE_END)) return false;
    memcpy(g_image + GROUP_ONE_END, tail, count);
    return fixture_replace_raw(g_image, GROUP_ONE_END + count);
}

static void check_cut(ctest_t *test, uint64_t torn) {
    rawfile_opened opened;
    CHECK_EQ_U64(test, fixture_size(), GROUP_ONE_END + torn);
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.torn_bytes, torn);
    CHECK_EQ_U64(test, opened.records, 2);
    CHECK_EQ_U64(test, opened.end, GROUP_ONE_END);
    CHECK_EQ_U64(test, fixture_size(), GROUP_ONE_END);
}

static void check_corrupt(ctest_t *test) {
    rawfile_opened opened;
    uint64_t size = fixture_size();
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, fixture_size(), size);
    CHECK(test, !rawfile_is_open(&g_file));
}

static void t_parse_checks_structure_and_walk_checks_value(ctest_t *test) {
    rawfile_record record;
    uint32_t used = fixture_put_events(g_tail, IMAGE_BYTES, 3, 2);
    CHECK_EQ_U64(test, put_commit(g_tail + used, used, 2, seed_value(2)), 40);
    CHECK(test, rawfile_parse(g_tail + used, 40, GROUP_ONE_END + used, &record));
    CHECK_EQ_U64(test, record.type, RAWFILE_COMMIT);
    CHECK(test, record.body == g_tail + used + 16);
    CHECK_EQ_U64(test, record.body_bytes, 24);
    CHECK(test, one_group_then(g_tail, used + 40));
    check_cut(test, used + 40);
}

static uint32_t forged_group(uint64_t guess) {
    uint32_t used = fixture_put_events(g_tail, IMAGE_BYTES, 3, 1);
    uint32_t size = fixture_put_sized(g_tail + used, IMAGE_BYTES - used, 4, FORGED_LEN);
    unsigned char *forged = g_tail + used + 48;
    if (put_commit(forged, used + 48, 1, guess) != 40) return 0;
    return rawfile_seal(g_tail + used, size) ? used + size : 0;
}

static void t_forged_commit_in_payload_of_torn_group_is_cut(ctest_t *test) {
    uint32_t used = forged_group(0);
    CHECK(test, used > 0 && one_group_then(g_tail, used));
    check_cut(test, used);
    used = forged_group(seed_value(2));
    CHECK(test, used > 0 && one_group_then(g_tail, used));
    check_cut(test, used);
}

static void t_forged_commit_carrying_the_files_own_value_would_count(ctest_t *test) {
    uint32_t used;
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 1, 2));
    used = forged_group(file_value());
    CHECK(test, used > 0 && fixture_append_raw(g_tail, used));
    check_corrupt(test);
}

static void t_commit_with_another_files_value_is_invalid(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, NULL);
    simrng_t rng;
    uint32_t used = 2 * FIXTURE_EVENT_BYTES;
    simrng_seed(&rng, 2);
    args.random = simrng_port(&rng);
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, rawfile_open(&g_file, &args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, fixture_commit(&g_file, 1, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, fixture_commit(&g_file, 3, 2), RAWFILE_OK);
    CHECK(test, fixture_read(GROUP_ONE_END, g_tail, used + 40));
    CHECK(test, one_group_then(g_tail, used + 40));
    CHECK(test, memcmp(g_tail + used + 32, fixture_group_area() + used + 32, 8) != 0);
    CHECK_EQ_MEM(test, g_tail + used + 16, 8, fixture_group_area() + used + 16, 8);
    check_cut(test, used + 40);
}

static void t_lost_page_inside_uncommitted_group_is_cut(ctest_t *test) {
    uint32_t used = 0;
    uint32_t index;
    for (index = 0; index < 3; index++) {
        used += fixture_put_sized(g_tail + used, IMAGE_BYTES - used, 3 + index, 4000);
    }
    CHECK_EQ_U64(test, used, 3 * 4048);
    memset(g_tail + (PAGE - GROUP_ONE_END), 0, PAGE);
    CHECK(test, one_group_then(g_tail, used));
    check_cut(test, used);
    memset(g_tail, 0, PAGE);
    CHECK(test, one_group_then(g_tail, PAGE));
    check_cut(test, PAGE);
}

static void t_whole_records_without_commit_are_cut(ctest_t *test) {
    uint32_t used = fixture_put_events(g_tail, IMAGE_BYTES, 3, 3);
    CHECK(test, one_group_then(g_tail, used));
    check_cut(test, used);
}

static void t_valid_commit_over_damaged_group_is_corrupt(ctest_t *test) {
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 3, 2));
    CHECK(test, fixture_flip(GROUP_ONE_END + 2 * (2 * FIXTURE_EVENT_BYTES + 40) - 40 - 30));
    check_corrupt(test);
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 3, 2));
    CHECK(test, fixture_flip(64 + 5));
    check_corrupt(test);
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 3, 2));
    CHECK(test, fixture_flip(GROUP_ONE_END - 1));
    check_corrupt(test);
}

static void t_damaged_group_then_torn_group_is_corrupt(ctest_t *test) {
    uint32_t used = fixture_put_events(g_tail, IMAGE_BYTES, 3, 3);
    CHECK(test, one_group_then(g_tail, used - 10));
    CHECK(test, fixture_flip(64 + 100));
    CHECK(test, fixture_size() - 64 < FIXTURE_GROUP_MAX + 40);
    check_corrupt(test);
}

static bool commit_tail(uint32_t group_bytes, uint32_t records, uint64_t number) {
    uint32_t used = fixture_put_events(g_tail, IMAGE_BYTES, 3, 2);
    if (!fixture_start() || !fixture_make_file(&g_file, 1, 2)) return false;
    if (put_commit(g_tail + used, group_bytes, records, file_value()) != 40) return false;
    store64(g_tail + used + 24, number);
    return rawfile_seal(g_tail + used, 40) && fixture_append_raw(g_tail, used + 40);
}

static void t_mismatched_commit_is_corrupt(ctest_t *test) {
    rawfile_opened opened;
    CHECK(test, commit_tail(TAIL_BYTES, 3, 2));
    check_corrupt(test);
    CHECK(test, commit_tail(TAIL_BYTES - 8, 2, 2));
    check_corrupt(test);
    CHECK(test, commit_tail(TAIL_BYTES, 2, 3));
    check_corrupt(test);
    CHECK(test, commit_tail(TAIL_BYTES, 2, 2));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.records, 4);
}

static uint32_t tail_of(uint32_t first_len, uint32_t second_len) {
    uint32_t used = fixture_put_sized(g_tail, IMAGE_BYTES, 3, first_len);
    return used + fixture_put_sized(g_tail + used, IMAGE_BYTES - used, 4, second_len);
}

static void t_long_uncommitted_tail_is_corrupt(ctest_t *test) {
    uint32_t used = tail_of(EV_MAX_PAYLOAD_BYTES, 16);
    CHECK_EQ_U64(test, used, FIXTURE_GROUP_MAX + 48);
    CHECK(test, one_group_then(g_tail, used));
    check_corrupt(test);
    used = tail_of(EV_MAX_PAYLOAD_BYTES, 8);
    CHECK_EQ_U64(test, used, FIXTURE_GROUP_MAX + 40);
    CHECK(test, one_group_then(g_tail, used));
    check_cut(test, used);
}

CTEST_SUITE("rawfile_tail",
            {"parse_checks_structure_and_walk_checks_value", t_parse_checks_structure_and_walk_checks_value},
            {"forged_commit_in_payload_of_torn_group_is_cut", t_forged_commit_in_payload_of_torn_group_is_cut},
            {"forged_commit_carrying_the_files_own_value_would_count",
             t_forged_commit_carrying_the_files_own_value_would_count},
            {"commit_with_another_files_value_is_invalid", t_commit_with_another_files_value_is_invalid},
            {"lost_page_inside_uncommitted_group_is_cut", t_lost_page_inside_uncommitted_group_is_cut},
            {"whole_records_without_commit_are_cut", t_whole_records_without_commit_are_cut},
            {"valid_commit_over_damaged_group_is_corrupt", t_valid_commit_over_damaged_group_is_corrupt},
            {"damaged_group_then_torn_group_is_corrupt", t_damaged_group_then_torn_group_is_corrupt},
            {"mismatched_commit_is_corrupt", t_mismatched_commit_is_corrupt},
            {"long_uncommitted_tail_is_corrupt", t_long_uncommitted_tail_is_corrupt})
