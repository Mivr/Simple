#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/bench/phase3/phase3_new.h"
#include "tools/bench/phase3/small_raw.h"

enum {
    SMALL_RECORDS = 1924,
    SMALL_FOLDED = 1923,
    PREFIX_BYTES = 260000,
    PREFIX_RECORDS = 517,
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

static void t_a_verifying_replay_of_a_club_file_is_same(ctest_t *test) {
    uint64_t verified;
    CHECK(test, phase3_replay_run(&room, small_file(), PHASE3_VERIFY, 1));
    CHECK_EQ_U64(test, room.result, EVREPLAY_SAME);
    CHECK_EQ_U64(test, room.bytes, phase3_small_raw_len);
    CHECK_EQ_U64(test, room.records, SMALL_RECORDS);
    CHECK(test, core_str_eq(printed(), core_str_from_cstr("replay verify rounds 1 bytes 424464 records 1924 result 0\n")));
    verified = room.records;
    CHECK(test, PREFIX_BYTES < phase3_small_raw_len);
    CHECK(test, phase3_replay_run(&room, small_prefix(), PHASE3_VERIFY, 1));
    CHECK_EQ_U64(test, room.result, EVREPLAY_SAME);
    CHECK_EQ_U64(test, room.records, PREFIX_RECORDS);
    CHECK(test, core_str_eq(printed(), core_str_from_cstr("replay verify rounds 1 bytes 260000 records 517 result 0\n")));
    CHECK(test, phase3_replay_run(&room, small_file(), PHASE3_FOLD_ONLY, 1));
    CHECK_EQ_U64(test, room.records, verified);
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
    CHECK(test, core_str_eq(printed(), core_str_from_cstr("replay verify rounds 0 bytes 424464 records 0 result 0\n")));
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
            {"a_verifying_replay_of_a_club_file_is_same", t_a_verifying_replay_of_a_club_file_is_same},
            {"a_fold_only_replay_reads_every_record", t_a_fold_only_replay_reads_every_record},
            {"a_refold_opens_the_same_file_every_round", t_a_refold_opens_the_same_file_every_round},
            {"zero_rounds_only_load_the_file", t_zero_rounds_only_load_the_file},
            {"a_damaged_file_is_refused", t_a_damaged_file_is_refused},
            {"too_many_rounds_are_refused", t_too_many_rounds_are_refused})
