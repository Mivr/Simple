#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/tests/declare_bench.h"

static declare_progress before;

static void remember(void) {
    memcpy(&before, bench_progress(), sizeof before);
}

static declare_row routed(call_address address, uint8_t row_kind, uint16_t row) {
    declare_row event;
    memset(&event, 0, sizeof event);
    event.address = address;
    event.row_kind = row_kind;
    event.row = row;
    memset(event.hash, 7, sizeof event.hash);
    return event;
}

static void t_a_routed_row_of_another_system_is_not_marked_sent(ctest_t *test) {
    const call_address others[] = {{BENCH_SYSTEM + 1, BENCH_SLOT}, {BENCH_SYSTEM, BENCH_SLOT + 1}, {UINT16_MAX, UINT16_MAX},
                                   {0, 0}, {BENCH_SYSTEM, 0}, {0, BENCH_SLOT}};
    CHECK(test, bench_begin(BENCH_SMALL));
    remember();
    for (uint32_t pick = 0; pick < sizeof others / sizeof others[0]; pick++) {
        declare_row event = routed(others[pick], DECLARE_TOOL, 0);
        CHECK_EQ_I64(test, bench_routed_row(&event), EVTEST_OK);
        CHECK(test, bench_same_progress(&before));
    }
}

static void t_a_routed_row_of_the_own_address_is_marked_sent(ctest_t *test) {
    declare_row event = routed(bench_own(), DECLARE_TOOL, 40);
    CHECK(test, declare_bench_open(BENCH_SMALL, bench_own()));
    CHECK_EQ_I64(test, bench_routed_row(&event), EVTEST_OK);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 40)->sent, 1);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 40)->current, 1);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 40)->left_s, 60);
}

static void t_a_row_outside_every_table_is_not_marked_sent(ctest_t *test) {
    const uint8_t kinds[] = {0, 6, UINT8_MAX};
    CHECK(test, bench_begin(BENCH_SMALL));
    remember();
    for (uint32_t pick = 0; pick < sizeof kinds; pick++) {
        declare_row event = routed(bench_own(), kinds[pick], 0);
        CHECK_EQ_I64(test, bench_routed_row(&event), EVTEST_OK);
    }
    const struct { uint8_t kind; uint16_t row; } rows[] = {{DECLARE_TOOL, 160}, {DECLARE_FAMILY, 24}, {DECLARE_ACTION, 192},
                                                           {DECLARE_SERVER, 1}, {DECLARE_ENDPOINT, 8}, {DECLARE_TOOL, UINT16_MAX}};
    for (uint32_t pick = 0; pick < sizeof rows / sizeof rows[0]; pick++) {
        declare_row event = routed(bench_own(), rows[pick].kind, rows[pick].row);
        CHECK_EQ_I64(test, bench_routed_row(&event), EVTEST_OK);
    }
    CHECK(test, bench_same_progress(&before));
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    CHECK(test, declare_bench_open(BENCH_SMALL, bench_own()));
    remember();
    CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, 0, ENDPOINTS_ACCEPTED), EVTEST_OK);
    CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, 9, ENDPOINTS_ACCEPTED), EVTEST_OK);
    CHECK(test, bench_same_progress(&before));
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), 3);
    CHECK(test, bench_row_is(0, DECLARE_TOOL, 0));
}

static void t_a_verdict_of_another_address_changes_nothing(ctest_t *test) {
    const call_address others[] = {{BENCH_SYSTEM + 1, BENCH_SLOT}, {BENCH_SYSTEM, BENCH_SLOT + 1}, {0, 0}, {UINT16_MAX, 1}};
    CHECK(test, bench_begin(BENCH_SMALL));
    remember();
    for (uint32_t pick = 0; pick < sizeof others / sizeof others[0]; pick++) {
        declare_row event = routed(others[pick], DECLARE_TOOL, 0);
        memcpy(event.hash, bench_wait(DECLARE_TOOL, 0)->hash, DECLARE_HASH_BYTES);
        CHECK_EQ_I64(test, bench_verdict_for(&event, ENDPOINTS_ACCEPTED), EVTEST_OK);
    }
    CHECK(test, bench_same_progress(&before));
}

static void t_a_verdict_for_a_hash_never_sent_changes_nothing(ctest_t *test) {
    declare_row event = routed(bench_own(), DECLARE_TOOL, 0);
    CHECK(test, bench_begin(BENCH_SMALL));
    remember();
    CHECK_EQ_I64(test, bench_verdict_for(&event, ENDPOINTS_ACCEPTED), EVTEST_OK);
    CHECK(test, bench_same_progress(&before));
}

static void t_a_verdict_for_a_row_a_table_cannot_hold_changes_nothing(ctest_t *test) {
    const struct { uint8_t kind; uint16_t row; } rows[] = {{0, 0}, {6, 0}, {UINT8_MAX, 0}, {DECLARE_TOOL, 160}, {DECLARE_TOOL, UINT16_MAX},
                                                           {DECLARE_FAMILY, 24}, {DECLARE_ACTION, 192}, {DECLARE_SERVER, 1},
                                                           {DECLARE_ENDPOINT, 8}};
    CHECK(test, bench_begin(BENCH_SMALL));
    remember();
    for (uint32_t pick = 0; pick < sizeof rows / sizeof rows[0]; pick++) {
        declare_row event = routed(bench_own(), rows[pick].kind, rows[pick].row);
        CHECK_EQ_I64(test, bench_verdict_for(&event, ENDPOINTS_ACCEPTED), EVTEST_OK);
    }
    CHECK(test, bench_same_progress(&before));
}

CTEST_SUITE("declare_stray",
            {"a_routed_row_of_another_system_is_not_marked_sent", t_a_routed_row_of_another_system_is_not_marked_sent},
            {"a_routed_row_of_the_own_address_is_marked_sent", t_a_routed_row_of_the_own_address_is_marked_sent},
            {"a_row_outside_every_table_is_not_marked_sent", t_a_row_outside_every_table_is_not_marked_sent},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_verdict_of_another_address_changes_nothing", t_a_verdict_of_another_address_changes_nothing},
            {"a_verdict_for_a_hash_never_sent_changes_nothing", t_a_verdict_for_a_hash_never_sent_changes_nothing},
            {"a_verdict_for_a_row_a_table_cannot_hold_changes_nothing",
             t_a_verdict_for_a_row_a_table_cannot_hold_changes_nothing})
