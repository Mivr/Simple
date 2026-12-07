#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_host.h"

enum { RECORD_SEQ_AT = 24, PADDING_BYTES = 7 };

static evreplay_report report;
static bool blob_seen;
static bool blob_state_clear;

static evreplay_rc replay_with(const ev_application *application) {
    evreplay_config config = evreplay_kit_config(application);
    return replay_kit_replay(&config, &report);
}

static bool noted_file(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask noted = kit_ask_of(NOTE_KEY + 2u, 40, ASK_FORWARD);
    if (!replay_kit_start() || !host_open(&setup) || !host_push(&noted) || !host_run_idle()) return false;
    host_close();
    return true;
}

static bool noted_reply(rawfile_record *reply) {
    rawfile_record mark;
    kit_wanted wanted = {RAWFILE_RECEIVED, FRONT + 1u, FRONT_MARK, 0};
    for (wanted.nth = 0; kit_find_record(wanted, &mark); wanted.nth++) {
        if (!kit_record_at(mark.offset + mark.size, 0, reply, NULL)) continue;
        if (reply->head.kind == DESK_REPLY) return true;
    }
    return false;
}

static void check_no_state(ctest_t *test, const evreplay *replay) {
    CHECK(test, !replay->unrouted_step);
    CHECK(test, !replay->refused);
    CHECK(test, !replay->in_step);
}

static void t_unrouted_step_is_true_while_a_removed_routes_step_is_folded(ctest_t *test) {
    rawfile_record reply;
    CHECK(test, noted_file());
    CHECK(test, noted_reply(&reply));
    CHECK(test, kit_seal_change(reply.offset + RECORD_SEQ_AT, 0x01));
    CHECK_EQ_I64(test, replay_with(&replay_app_unmarked), EVREPLAY_SEQUENCE);
    CHECK(test, kit_replayed()->unrouted_step);
    CHECK(test, !kit_replayed()->refused);
    CHECK(test, !kit_replayed()->in_step);
    CHECK_EQ_U64(test, report.unrouted, 2);
}

static void t_unrouted_step_is_false_after_the_step_is_folded(ctest_t *test) {
    CHECK(test, noted_file());
    CHECK_EQ_I64(test, replay_with(&replay_app_unmarked), EVREPLAY_SAME);
    CHECK(test, report.unrouted > 0);
    check_no_state(test, kit_replayed());
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    check_no_state(test, kit_replayed());
}

static const unsigned char *watch_blobs(void *context, const unsigned char *hash, uint32_t *bytes) {
    const evreplay *replay = kit_replayed();
    blob_seen = true;
    blob_state_clear = !replay->unrouted_step && !replay->refused && !replay->in_step;
    return kit_blob_window(context, hash, bytes);
}

static bool noted_then_blob_file(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask noted = kit_ask_of(NOTE_KEY + 2u, 40, ASK_FORWARD);
    kit_ask blob = kit_blob_ask(9);
    uint32_t index;
    setup.blobs = kit_blob_window;
    setup.blob_context = kit_blob_bytes();
    for (index = 0; index < KIT_BLOB_BYTES; index++) kit_blob_bytes()[index] = (unsigned char)(index * 7u + 3u);
    if (!replay_kit_start() || !host_open(&setup) || !host_push(&noted) || !host_push(&blob)) return false;
    if (!host_run_idle()) return false;
    host_close();
    return true;
}

static void t_unrouted_step_is_false_when_the_next_step_is_re_run(ctest_t *test) {
    evreplay_config config = evreplay_kit_config(&replay_app_unmarked);
    CHECK(test, noted_then_blob_file());
    config.blobs = watch_blobs;
    config.blob_context = kit_blob_bytes();
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
    CHECK(test, blob_seen);
    CHECK(test, blob_state_clear);
    CHECK(test, report.unrouted > 0);
}

static void check_padding_zero(ctest_t *test, const evreplay *replay) {
    unsigned char zero[PADDING_BYTES];
    memset(zero, 0, sizeof zero);
    CHECK(test, !replay->unrouted_step);
    CHECK_EQ_MEM(test, replay->unrouted_reserved, sizeof replay->unrouted_reserved, zero, sizeof zero);
}

static void dirty(evreplay *replay) {
    memset(replay, 0xA5, sizeof *replay);
    replay->unrouted_step = true;
}

static void t_unrouted_step_is_zero_after_a_run_that_ends_same(ctest_t *test) {
    dirty(kit_replayed());
    CHECK(test, kit_clean_file());
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    check_padding_zero(test, kit_replayed());
}

static void t_unrouted_step_is_zero_after_a_run_refused_for_memory(ctest_t *test) {
    evreplay_config config = evreplay_kit_config(&replay_app);
    config.memory_bytes = evreplay_memory_bytes(&config) - 1u;
    dirty(kit_replayed());
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_MEMORY);
    check_padding_zero(test, kit_replayed());
}

static void t_unrouted_step_is_zero_after_a_run_on_a_missing_file(ctest_t *test) {
    CHECK(test, replay_kit_start());
    dirty(kit_replayed());
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_MISSING);
    check_padding_zero(test, kit_replayed());
}

static void t_unrouted_step_is_zero_after_a_run_refused_for_wiring(ctest_t *test) {
    CHECK(test, kit_clean_file());
    dirty(kit_replayed());
    CHECK_EQ_I64(test, replay_with(&replay_app_broken), EVREPLAY_WIRING);
    check_padding_zero(test, kit_replayed());
}

static void t_unrouted_step_is_zero_when_a_dirty_handle_is_run_again(ctest_t *test) {
    CHECK(test, noted_file());
    CHECK_EQ_I64(test, replay_with(&replay_app_unmarked), EVREPLAY_SAME);
    kit_replayed()->unrouted_step = true;
    kit_replayed()->unrouted_reserved[0] = 1;
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    check_padding_zero(test, kit_replayed());
}

CTEST_SUITE("evreplay_unrouted_flag",
            {"unrouted_step_is_true_while_a_removed_routes_step_is_folded",
             t_unrouted_step_is_true_while_a_removed_routes_step_is_folded},
            {"unrouted_step_is_false_after_the_step_is_folded", t_unrouted_step_is_false_after_the_step_is_folded},
            {"unrouted_step_is_false_when_the_next_step_is_re_run",
             t_unrouted_step_is_false_when_the_next_step_is_re_run},
            {"unrouted_step_is_zero_after_a_run_that_ends_same", t_unrouted_step_is_zero_after_a_run_that_ends_same},
            {"unrouted_step_is_zero_after_a_run_refused_for_memory",
             t_unrouted_step_is_zero_after_a_run_refused_for_memory},
            {"unrouted_step_is_zero_after_a_run_on_a_missing_file",
             t_unrouted_step_is_zero_after_a_run_on_a_missing_file},
            {"unrouted_step_is_zero_after_a_run_refused_for_wiring",
             t_unrouted_step_is_zero_after_a_run_refused_for_wiring},
            {"unrouted_step_is_zero_when_a_dirty_handle_is_run_again",
             t_unrouted_step_is_zero_when_a_dirty_handle_is_run_again})
