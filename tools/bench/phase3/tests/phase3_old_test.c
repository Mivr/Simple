#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/bench/phase3/phase3_old.h"
#include "tools/bench/phase3/small_dlog.h"

enum { SMALL_RECORDS = 8, LINE_BYTES = 256, LOG_HEADER_BYTES = 32 };

static phase3_old_room room;
static char copy_room[4096];
static char line_room[LINE_BYTES];

static core_str_t small_log(void) {
    return (core_str_t){(const char *)phase3_small_dlog, phase3_small_dlog_len};
}

static core_str_t printed(void) {
    core_buf_t out;
    if (!core_buf_init(&out, line_room, sizeof line_room) || !phase3_old_print(&room, &out)) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&out);
}

static void t_the_old_log_of_a_case_replays_every_record(ctest_t *test) {
    CHECK(test, phase3_old_replay(&room, small_log(), 3));
    CHECK_EQ_U64(test, room.report.events, SMALL_RECORDS);
    CHECK_EQ_U64(test, room.report.torn_bytes, 0);
    CHECK(test, core_str_eq(printed(), core_str_from_cstr("replay old rounds 3 bytes 864 records 8 torn 0 result 3\n")));
}

static void t_an_empty_log_replays_no_record(ctest_t *test) {
    CHECK(test, phase3_old_replay(&room, (core_str_t){(const char *)phase3_small_dlog, LOG_HEADER_BYTES}, 2));
    CHECK_EQ_U64(test, room.report.events, 0);
}

static void t_zero_rounds_only_load_the_log(ctest_t *test) {
    CHECK(test, phase3_old_replay(&room, small_log(), 0));
    CHECK_EQ_U64(test, room.report.events, 0);
}

static void t_a_damaged_log_is_refused(ctest_t *test) {
    memcpy(copy_room, phase3_small_dlog, phase3_small_dlog_len);
    copy_room[LOG_HEADER_BYTES + 40] ^= 0x5A;
    CHECK(test, !phase3_old_replay(&room, (core_str_t){copy_room, phase3_small_dlog_len}, 1));
}

static void t_a_missing_log_is_refused(ctest_t *test) {
    CHECK(test, !phase3_old_replay(&room, (core_str_t){NULL, 0}, 1));
    CHECK(test, !phase3_old_replay(&room, small_log(), PHASE3_OLD_ROUNDS_MAX + 1u));
}

CTEST_SUITE("phase3_old",
            {"the_old_log_of_a_case_replays_every_record", t_the_old_log_of_a_case_replays_every_record},
            {"an_empty_log_replays_no_record", t_an_empty_log_replays_no_record},
            {"zero_rounds_only_load_the_log", t_zero_rounds_only_load_the_log},
            {"a_damaged_log_is_refused", t_a_damaged_log_is_refused},
            {"a_missing_log_is_refused", t_a_missing_log_is_refused})
