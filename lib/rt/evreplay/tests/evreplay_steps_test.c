#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

enum { PAYLOAD_AT = 48, TOTAL_AT = PAYLOAD_AT + 8, TIME_AT = 40 };

static evreplay_report report;
static kit_model model;

static bool run_asks(host_setup *setup, const kit_ask *asks, uint32_t count) {
    uint32_t index;
    if (!kit_start() || !host_open(setup)) return false;
    for (index = 0; index < count; index++) {
        if (!host_push(&asks[index])) return false;
    }
    if (!host_run_idle()) return false;
    host_close();
    return true;
}

static int64_t stored_time(rawfile_type type, uint16_t system, uint16_t kind, uint32_t nth) {
    rawfile_record record;
    if (!kit_find_record((kit_wanted){type, system, kind, nth}, &record)) return 0;
    return record.head.time_us;
}

static void t_refused_steps_replay_the_same(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    evreplay_config config = kit_config(&replay_app);
    static kit_ask asks[5];
    asks[0] = kit_ask_of(1, 10, ASK_REFUSE);
    asks[1] = kit_ask_of(2, 20, ASK_FORWARD);
    asks[2] = kit_ask_of(3, 30, ASK_REFUSE_THERE);
    asks[3] = kit_ask_of(4, 40, ASK_FORWARD);
    asks[4] = kit_ask_of(5, 50, ASK_REFUSE);
    CHECK(test, run_asks(&setup, asks, 5));
    CHECK_EQ_I64(test, kit_replay(&config, &report), EVREPLAY_SAME);
    CHECK(test, kit_model_fold(&model));
    CHECK_EQ_U64(test, model.book.refused, 3);
    CHECK_EQ_U64(test, model.totals.refused, 1);
    CHECK_EQ_U64(test, model.book.asks, 5);
    CHECK(test, kit_states_match(&model));
}

static void t_refold_after_a_refusal_rebuilds_state(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    evreplay_config config = kit_config(&replay_app);
    rawfile_record add;
    count_add fixed;
    kit_ask asks[2];
    asks[0] = kit_ask_of(1, 10, ASK_REFUSE);
    asks[1] = kit_ask_of(2, 20, ASK_FORWARD);
    CHECK(test, run_asks(&setup, asks, 2));
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, FRONT_ADD, 0}, &add));
    memcpy(&fixed, add.payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.serial, 1);
    CHECK_EQ_I64(test, kit_replay(&config, &report), EVREPLAY_SAME);
}

static void t_stamps_going_back_in_time_replay_the_same(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    evreplay_config config = kit_config(&replay_app);
    static kit_ask asks[4];
    asks[0] = kit_ask_of(1, 10, ASK_FORWARD);
    asks[1] = kit_ask_of(2, 20, ASK_FORWARD);
    asks[2] = kit_ask_of(3, 30, ASK_FORWARD);
    asks[3] = kit_ask_of(4, 40, ASK_FORWARD);
    setup.clock_step = -7000;
    CHECK(test, run_asks(&setup, asks, 4));
    CHECK(test, stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 1) < stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 0));
    CHECK_EQ_I64(test, kit_replay(&config, &report), EVREPLAY_SAME);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, kit_states_match(&model));
    setup.time_unknown = true;
    CHECK(test, run_asks(&setup, asks, 4));
    CHECK_EQ_I64(test, stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 0), INT64_MIN);
    CHECK_EQ_I64(test, kit_replay(&config, &report), EVREPLAY_SAME);
}

static void t_routed_step_carries_the_origin_stamp_and_replays(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    evreplay_config config = kit_config(&replay_app);
    kit_ask asks[1];
    asks[0] = kit_ask_of(1, 10, ASK_FORWARD);
    setup.clock_step = 100000;
    CHECK(test, run_asks(&setup, asks, 1));
    CHECK_EQ_I64(test, stored_time(RAWFILE_RECEIVED, TALLY + 1u, COUNT_ADD, 0),
                 stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 0));
    CHECK_EQ_I64(test, stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_REPLY, 0),
                 stored_time(RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 0));
    CHECK_EQ_I64(test, kit_replay(&config, &report), EVREPLAY_SAME);
}

static bool blob_file(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask asks[3];
    uint32_t index;
    for (index = 0; index < KIT_BLOB_BYTES; index++) kit_blob_bytes()[index] = (unsigned char)(index * 7u + 3u);
    asks[0] = kit_blob_ask(1);
    asks[1] = kit_ask_of(2, 20, ASK_FORWARD);
    asks[2] = kit_blob_ask(3);
    setup.blobs = kit_blob_window;
    setup.blob_context = kit_blob_bytes();
    return run_asks(&setup, asks, 3);
}

static void t_step_that_read_a_blob_replays_the_same_with_the_same_window(ctest_t *test) {
    evreplay_config config = kit_config(&replay_app);
    rawfile_record reply;
    desk_reply fixed;
    CHECK(test, blob_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, DESK_REPLY, 0}, &reply));
    memcpy(&fixed, reply.payload, sizeof fixed);
    CHECK_EQ_I64(test, fixed.total, app_blob_total(kit_blob_bytes(), KIT_BLOB_BYTES));
    config.blobs = kit_blob_window;
    config.blob_context = kit_blob_bytes();
    CHECK_EQ_I64(test, kit_replay(&config, &report), EVREPLAY_SAME);
    kit_blob_bytes()[0] ^= 0x01;
    CHECK_EQ_I64(test, kit_replay(&config, &report), EVREPLAY_DIFFERENT);
    CHECK_EQ_U64(test, report.offset, reply.offset);
    CHECK_EQ_U64(test, report.byte, TOTAL_AT);
    kit_blob_bytes()[0] ^= 0x01;
    config.blobs = NULL;
    config.blob_context = NULL;
    CHECK_EQ_I64(test, kit_replay(&config, &report), EVREPLAY_DIFFERENT);
    CHECK_EQ_U64(test, report.offset, reply.offset);
}

CTEST_SUITE("evreplay_steps", {"refused_steps_replay_the_same", t_refused_steps_replay_the_same},
            {"refold_after_a_refusal_rebuilds_state", t_refold_after_a_refusal_rebuilds_state},
            {"stamps_going_back_in_time_replay_the_same", t_stamps_going_back_in_time_replay_the_same},
            {"routed_step_carries_the_origin_stamp_and_replays", t_routed_step_carries_the_origin_stamp_and_replays},
            {"step_that_read_a_blob_replays_the_same_with_the_same_window",
             t_step_that_read_a_blob_replays_the_same_with_the_same_window})
