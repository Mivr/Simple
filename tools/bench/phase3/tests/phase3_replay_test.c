#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/bench/phase3/phase3_new.h"
#include "tools/bench/phase3/small_raw.h"

enum {
    SMALL_RECORDS = 1628,
    SMALL_FOLDED = 1627,
    PREFIX_BYTES = 260000,
    PREFIX_RECORDS = 471,
    PREFIX_TAIL_FROM = 240000,
    ROUND_2_FROM = 136000,
    ROUND_3_FROM = 272000,
    LINE_BYTES = 256,
    DAMAGE_AT = 20000,
    COPY_BYTES = 524288
};

static phase3_replay_room room;
static char copy_room[COPY_BYTES];
static char line_room[LINE_BYTES];

static core_str_t small_file(void) {
    return (core_str_t){(const char *)phase3_small_raw, phase3_small_raw_len};
}

static core_str_t printed(void) {
    core_buf_t out;
    if (!core_buf_init(&out, line_room, sizeof line_room) || !phase3_replay_print(&room, &out)) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&out);
}

static core_str_t small_prefix(void) {
    return (core_str_t){(const char *)phase3_small_raw, PREFIX_BYTES};
}

static bool verified_between(uint64_t from, uint64_t to, core_str_t file) {
    room.verify_from = from;
    room.verify_to = to;
    return phase3_replay_run(&room, file, PHASE3_VERIFY, 1) && room.result == (int)EVREPLAY_SAME;
}

static void t_round_1_of_3_verifies_the_first_third_of_a_club_file(ctest_t *test) {
    CHECK(test, verified_between(0, ROUND_2_FROM, small_file()));
    CHECK_EQ_U64(test, room.bytes, phase3_small_raw_len);
    CHECK_EQ_U64(test, room.records, SMALL_RECORDS);
    CHECK(test, core_str_eq(printed(), core_str_from_cstr("replay verify rounds 1 bytes 407848 records 1628 result 0\n")));
    room.verify_from = 0;
    room.verify_to = 0;
    CHECK(test, phase3_replay_run(&room, small_file(), PHASE3_FOLD_ONLY, 1));
    CHECK_EQ_U64(test, room.records, SMALL_RECORDS);
}

static void t_round_2_of_3_verifies_the_second_third(ctest_t *test) {
    CHECK(test, verified_between(ROUND_2_FROM, ROUND_3_FROM, small_file()));
    CHECK_EQ_U64(test, room.records, SMALL_RECORDS);
}

static void t_round_3_of_3_verifies_the_rest(ctest_t *test) {
    CHECK(test, ROUND_3_FROM < phase3_small_raw_len);
    CHECK(test, verified_between(ROUND_3_FROM, 0, small_file()));
    CHECK_EQ_U64(test, room.records, SMALL_RECORDS);
}

static void t_a_cut_file_replays_to_its_last_whole_commit_twice_in_one_room(ctest_t *test) {
    CHECK(test, PREFIX_BYTES < phase3_small_raw_len);
    CHECK(test, verified_between(PREFIX_TAIL_FROM, 0, small_prefix()));
    CHECK_EQ_U64(test, room.records, PREFIX_RECORDS);
    CHECK(test, verified_between(PREFIX_TAIL_FROM, 0, small_prefix()));
    CHECK_EQ_U64(test, room.records, PREFIX_RECORDS);
    CHECK(test, core_str_eq(printed(), core_str_from_cstr("replay verify rounds 1 bytes 260000 records 471 result 0\n")));
}

static void t_a_fold_only_replay_reads_every_record(ctest_t *test) {
    CHECK(test, phase3_replay_run(&room, small_file(), PHASE3_FOLD_ONLY, 3));
    CHECK_EQ_U64(test, room.records, SMALL_RECORDS);
    CHECK(test, core_str_starts_with(printed(), core_str_from_cstr("replay fold rounds 3 ")));
}

static size_t bytes_at(uint64_t offset) {
    ports_kfs_t port = simfs_port(&room.files);
    char byte = 0;
    size_t read = 0;
    if (port.ops->read_at(port.ctx, phase3_file_name(), offset, &byte, 1, &read) != PORTS_KFS_OK) {
        return SIZE_MAX;
    }
    return read;
}

static void t_a_refold_opens_the_same_file_every_round(ctest_t *test) {
    CHECK(test, phase3_replay_run(&room, small_file(), PHASE3_REFOLD, 3));
    CHECK_EQ_U64(test, room.result, EVHOST_OK);
    CHECK_EQ_U64(test, room.records, SMALL_FOLDED);
    CHECK_EQ_U64(test, bytes_at(phase3_small_raw_len - 1u), 1);
    CHECK_EQ_U64(test, bytes_at(phase3_small_raw_len), 0);
}

static void t_zero_rounds_only_load_the_file(ctest_t *test) {
    CHECK(test, phase3_replay_run(&room, small_file(), PHASE3_VERIFY, 0));
    CHECK_EQ_U64(test, room.records, 0);
    CHECK(test, core_str_eq(printed(), core_str_from_cstr("replay verify rounds 0 bytes 407848 records 0 result 0\n")));
}

static void t_a_damaged_file_is_refused(ctest_t *test) {
    size_t length = phase3_small_raw_len <= sizeof copy_room ? phase3_small_raw_len : sizeof copy_room;
    CHECK_EQ_U64(test, length, phase3_small_raw_len);
    memcpy(copy_room, phase3_small_raw, length);
    copy_room[DAMAGE_AT] ^= 0x5A;
    CHECK(test, !phase3_replay_run(&room, (core_str_t){copy_room, length}, PHASE3_VERIFY, 1));
    CHECK(test, room.result != (int)EVREPLAY_SAME);
    CHECK(test, !phase3_replay_run(&room, (core_str_t){copy_room, length}, PHASE3_REFOLD, 1));
}

static void t_too_many_rounds_are_refused(ctest_t *test) {
    CHECK(test, !phase3_replay_run(&room, small_file(), PHASE3_FOLD_ONLY, PHASE3_ROUNDS_MAX + 1u));
}

CTEST_SUITE("phase3_replay",
            {"round_1_of_3_verifies_the_first_third_of_a_club_file", t_round_1_of_3_verifies_the_first_third_of_a_club_file},
            {"round_2_of_3_verifies_the_second_third", t_round_2_of_3_verifies_the_second_third},
            {"round_3_of_3_verifies_the_rest", t_round_3_of_3_verifies_the_rest},
            {"a_cut_file_replays_to_its_last_whole_commit_twice_in_one_room",
             t_a_cut_file_replays_to_its_last_whole_commit_twice_in_one_room},
            {"a_fold_only_replay_reads_every_record", t_a_fold_only_replay_reads_every_record},
            {"a_refold_opens_the_same_file_every_round", t_a_refold_opens_the_same_file_every_round},
            {"zero_rounds_only_load_the_file", t_zero_rounds_only_load_the_file},
            {"a_damaged_file_is_refused", t_a_damaged_file_is_refused},
            {"too_many_rounds_are_refused", t_too_many_rounds_are_refused})
