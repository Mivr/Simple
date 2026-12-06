#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"

static rawfile g_file;
static fixture_visits g_visits;
static _Alignas(8) unsigned char g_image[1024];

static rawfile_rc reopen(rawfile_guard *guard, rawfile_opened *opened) {
    return fixture_open(&g_file, guard, &g_visits, opened);
}

static uint64_t little(const unsigned char *where, unsigned count) {
    uint64_t value = 0;
    unsigned index;
    for (index = count; index > 0; index--) value = (value << 8) | where[index - 1];
    return value;
}

static void t_commit_appends_records_then_commit_and_moves_the_synced_end(ctest_t *test) {
    rawfile_opened opened;
    rawfile_guard guard = {false};
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 0, 0));
    CHECK_EQ_U64(test, fixture_commit(&g_file, 1, 3), RAWFILE_OK);
    CHECK_EQ_U64(test, rawfile_synced_end(&g_file), 64 + 3 * FIXTURE_EVENT_BYTES + 40);
    CHECK_EQ_U64(test, fixture_size(), rawfile_synced_end(&g_file));
    CHECK(test, fixture_read(64, g_image, 3 * FIXTURE_EVENT_BYTES + 40));
    CHECK_EQ_MEM(test, g_image, 3 * FIXTURE_EVENT_BYTES, fixture_group_area(), 3 * FIXTURE_EVENT_BYTES);
    CHECK_EQ_MEM(test, g_image + 3 * FIXTURE_EVENT_BYTES, 40, fixture_group_area() + 3 * FIXTURE_EVENT_BYTES, 40);
    CHECK(test, rawfile_is_open(&g_file));
    CHECK_EQ_U64(test, reopen(&guard, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.records, 3);
}

static void t_commit_writes_two_syncs(ctest_t *test) {
    uint64_t fsyncs;
    uint64_t steps;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 1, 1));
    fsyncs = simfs_fsyncs(fixture_fs());
    steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, fixture_commit(&g_file, 2, 4), RAWFILE_OK);
    CHECK_EQ_U64(test, simfs_fsyncs(fixture_fs()), fsyncs + 2);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps + 4);
}

static void t_commit_of_nothing_is_a_no_op(ctest_t *test) {
    uint64_t steps;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 1, 1));
    steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), 0, 40), RAWFILE_OK);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps);
    CHECK(test, rawfile_is_open(&g_file));
}

static void t_commit_refuses_a_closed_or_read_only_file(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, NULL);
    uint32_t used;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 1, 1));
    used = fixture_put_events(fixture_group_area(), FIXTURE_BUFFER_BYTES, 2, 1);
    rawfile_close(&g_file);
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), used, FIXTURE_BUFFER_BYTES), RAWFILE_CLOSED);
    args.read_only = true;
    CHECK_EQ_U64(test, rawfile_open(&g_file, &args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), used, FIXTURE_BUFFER_BYTES), RAWFILE_CLOSED);
    CHECK_EQ_U64(test, rawfile_commit(NULL, fixture_group_area(), used, FIXTURE_BUFFER_BYTES), RAWFILE_ARG);
    CHECK_EQ_U64(test, fixture_size(), 64 + FIXTURE_EVENT_BYTES + 40);
}

static void t_commit_refuses_a_cap_without_room_for_the_commit(ctest_t *test) {
    uint32_t used;
    uint64_t steps;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 0, 0));
    used = fixture_put_events(fixture_group_area(), FIXTURE_BUFFER_BYTES, 1, 2);
    steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), used, used + 39), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_commit(&g_file, NULL, used, used + 40), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area() + 4, used, used + 40), RAWFILE_ARG);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps);
    CHECK(test, rawfile_is_open(&g_file));
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), used, used + 40), RAWFILE_OK);
}

static void t_group_above_group_max_is_refused(ctest_t *test) {
    uint64_t steps;
    uint32_t used = FIXTURE_GROUP_MAX + 8;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 1, 1));
    steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), used, FIXTURE_BUFFER_BYTES), RAWFILE_ARG);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps);
    CHECK(test, rawfile_is_open(&g_file));
}

static void t_group_of_exactly_group_max_is_committed(ctest_t *test) {
    uint32_t used = 0;
    uint32_t size;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 0, 0));
    size = fixture_put_sized(fixture_group_area(), FIXTURE_BUFFER_BYTES, 1, FIXTURE_GROUP_MAX - 96);
    used += size;
    size = fixture_put_sized(fixture_group_area() + used, FIXTURE_BUFFER_BYTES, 2, 0);
    used += size;
    CHECK_EQ_U64(test, used, FIXTURE_GROUP_MAX);
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), used, FIXTURE_BUFFER_BYTES), RAWFILE_OK);
    CHECK_EQ_U64(test, rawfile_synced_end(&g_file), 64 + FIXTURE_GROUP_MAX + 40);
}

static void t_damaged_record_in_group_is_not_written(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    uint64_t steps;
    uint32_t used;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 2, 2));
    used = fixture_put_events(fixture_group_area(), FIXTURE_BUFFER_BYTES, 5, 3);
    fixture_group_area()[60] ^= 0x04u;
    steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), used, FIXTURE_BUFFER_BYTES), RAWFILE_DAMAGED);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps);
    CHECK(test, !rawfile_is_open(&g_file));
    CHECK(test, !g_file.guard->poisoned);
    CHECK(test, !fixture_exists(core_str_from_cstr("events.poisoned")));
    CHECK_EQ_U64(test, reopen(&guard, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.records, 4);
    CHECK_EQ_U64(test, opened.torn_bytes, 0);
}

static void t_commit_refuses_a_commit_record_or_a_partial_record_in_the_group(ctest_t *test) {
    uint32_t used;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 1, 2));
    used = 2 * FIXTURE_EVENT_BYTES + 40;
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), used, FIXTURE_BUFFER_BYTES), RAWFILE_DAMAGED);
    CHECK(test, !rawfile_is_open(&g_file));
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 1, 2));
    used = fixture_put_events(fixture_group_area(), FIXTURE_BUFFER_BYTES, 3, 2) - 8;
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), used, FIXTURE_BUFFER_BYTES), RAWFILE_DAMAGED);
    CHECK_EQ_U64(test, fixture_size(), 64 + 2 * FIXTURE_EVENT_BYTES + 40);
}

static void t_commit_takes_received_open_and_import_records(ctest_t *test) {
    rawfile_origin origin = {2, 9, 64, 0};
    rawfile_event event;
    ev_bytes body = {g_image, 13, 0};
    rawfile_opened opened;
    rawfile_guard guard = {false};
    uint32_t used;
    memset(&event, 0, sizeof event);
    event.system = 1;
    event.origin = &origin;
    event.head.seq = 4;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 0, 0));
    used = rawfile_put_event(fixture_group_area(), 1024, &event);
    CHECK(test, rawfile_seal(fixture_group_area(), used));
    used += rawfile_put_body(fixture_group_area() + used, 1024, RAWFILE_OPEN, body);
    used += rawfile_put_body(fixture_group_area() + used, 1024, RAWFILE_IMPORT, body);
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), used, FIXTURE_BUFFER_BYTES), RAWFILE_OK);
    CHECK_EQ_U64(test, reopen(&guard, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, g_visits.count, 3);
    CHECK_EQ_U64(test, g_visits.visits[0].type, RAWFILE_RECEIVED);
    CHECK_EQ_U64(test, g_visits.visits[1].type, RAWFILE_OPEN);
    CHECK_EQ_U64(test, g_visits.visits[2].type, RAWFILE_IMPORT);
}

static void read_value(unsigned char *value) {
    if (!fixture_read(24, value, 8)) memset(value, 0, 8);
}

static void check_commits_carry(ctest_t *test, const unsigned char *value, uint32_t groups) {
    unsigned char commit[40];
    uint32_t index;
    for (index = 0; index < groups; index++) {
        CHECK(test, fixture_read(64 + index * (FIXTURE_EVENT_BYTES + 40) + FIXTURE_EVENT_BYTES, commit, 40));
        CHECK_EQ_MEM(test, commit + 32, 8, value, 8);
        CHECK_EQ_U64(test, little(commit + 24, 8), index + 1);
    }
}

static void seed_value(uint64_t seed, unsigned char *value) {
    simrng_t rng;
    ports_random_t random;
    simrng_seed(&rng, seed);
    random = simrng_port(&rng);
    if (random.ops->fill(random.ctx, value, 8) != PORTS_RANDOM_OK) memset(value, 0, 8);
}

static rawfile_rc open_with_seed(uint64_t seed) {
    static rawfile_guard guard;
    simrng_t rng;
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, NULL);
    simrng_seed(&rng, seed);
    args.random = simrng_port(&rng);
    return rawfile_open(&g_file, &args, &opened);
}

static void t_file_value_is_random_and_kept(ctest_t *test) {
    unsigned char first[8];
    unsigned char second[8];
    unsigned char expected[8];
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 3, 1));
    read_value(first);
    seed_value(1, expected);
    CHECK_EQ_MEM(test, first, 8, expected, 8);
    check_commits_carry(test, first, 3);
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_with_seed(2), RAWFILE_OK);
    CHECK_EQ_U64(test, fixture_commit(&g_file, 1, 1), RAWFILE_OK);
    read_value(second);
    seed_value(2, expected);
    CHECK_EQ_MEM(test, second, 8, expected, 8);
    CHECK(test, memcmp(first, second, 8) != 0);
    check_commits_carry(test, second, 1);
}

CTEST_SUITE("rawfile_commit",
            {"commit_appends_records_then_commit_and_moves_the_synced_end",
             t_commit_appends_records_then_commit_and_moves_the_synced_end},
            {"commit_writes_two_syncs", t_commit_writes_two_syncs},
            {"commit_of_nothing_is_a_no_op", t_commit_of_nothing_is_a_no_op},
            {"commit_refuses_a_closed_or_read_only_file", t_commit_refuses_a_closed_or_read_only_file},
            {"commit_refuses_a_cap_without_room_for_the_commit", t_commit_refuses_a_cap_without_room_for_the_commit},
            {"group_above_group_max_is_refused", t_group_above_group_max_is_refused},
            {"group_of_exactly_group_max_is_committed", t_group_of_exactly_group_max_is_committed},
            {"damaged_record_in_group_is_not_written", t_damaged_record_in_group_is_not_written},
            {"commit_refuses_a_commit_record_or_a_partial_record_in_the_group",
             t_commit_refuses_a_commit_record_or_a_partial_record_in_the_group},
            {"commit_takes_received_open_and_import_records", t_commit_takes_received_open_and_import_records},
            {"file_value_is_random_and_kept", t_file_value_is_random_and_kept})
