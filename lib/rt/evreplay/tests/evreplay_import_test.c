#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

enum { IMPORTED_RECORDS = 5 };

static evreplay_report report;
static kit_model model;

static evreplay_rc replay_mode(bool fold_only) {
    evreplay_config config = evreplay_kit_config(&replay_app);
    config.fold_only = fold_only;
    return replay_kit_replay(&config, &report);
}

static bool imported_groups(void) {
    desk_ask ask = {1, 50, ASK_FORWARD, 0};
    desk_reply reply = {1, 999999};
    count_add add = {1, 50, ASK_FORWARD, 3};
    rawfile_origin origin = {FRONT + 1u, 0, 0, 0};
    if (!conv_event(FRONT, DESK_ASK, 0, kit_bytes(&ask, sizeof ask))) return false;
    if (!conv_event(FRONT, DESK_REPLY, 1, kit_bytes(&reply, sizeof reply))) return false;
    if (!conv_event(FRONT, DESK_REPLY, 77, kit_bytes(&reply, sizeof reply))) return false;
    origin.offset = conv_offset();
    origin.seq = conv_seq(FRONT);
    if (!conv_event(FRONT, FRONT_ADD, 1, kit_bytes(&add, sizeof add)) || !conv_commit()) return false;
    if (!conv_received(TALLY, COUNT_ADD, &origin, kit_bytes(&add, sizeof add))) return false;
    return conv_commit();
}

static bool converted_file(bool ended) {
    if (!replay_kit_start() || !conv_create() || !imported_groups()) return false;
    if (ended && !conv_end_import(2)) return false;
    conv_close();
    return true;
}

static bool served_after_import(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask first = kit_ask_of(31, 5, ASK_FORWARD);
    kit_ask second = kit_ask_of(32, 6, ASK_REFUSE_THERE);
    if (!converted_file(true) || !host_open(&setup)) return false;
    if (!host_push(&first) || !host_push(&second) || !host_run_idle()) return false;
    host_close();
    return true;
}

static void t_imported_range_is_folded_and_not_rerun(ctest_t *test) {
    CHECK(test, served_after_import());
    CHECK_EQ_I64(test, replay_mode(false), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.imported, IMPORTED_RECORDS);
    CHECK(test, report.steps > 4);
    CHECK_EQ_U64(test, report.pending, 0);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, model.book.totals > 999999);
    CHECK(test, evreplay_kit_states_match(&model));
}

static void t_unfinished_import_is_import(ctest_t *test) {
    CHECK(test, converted_file(false));
    CHECK_EQ_I64(test, replay_mode(false), EVREPLAY_IMPORT);
    CHECK_EQ_I64(test, report.links, EVLINK_IMPORT);
    CHECK_EQ_U64(test, report.imported, IMPORTED_RECORDS);
    CHECK_EQ_U64(test, report.offset, RAWFILE_HEADER_BYTES);
    CHECK(test, replay_kit_start());
    CHECK(test, conv_create());
    conv_close();
    CHECK_EQ_I64(test, replay_mode(false), EVREPLAY_IMPORT);
}

static void t_fold_only_states_also_on_an_unfinished_import(ctest_t *test) {
    CHECK(test, converted_file(false));
    CHECK_EQ_I64(test, replay_mode(true), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.imported, IMPORTED_RECORDS);
    CHECK_EQ_U64(test, report.steps, 0);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, evreplay_kit_states_match(&model));
}

static void t_fold_only_states_equal_the_fold_of_the_file(ctest_t *test) {
    CHECK(test, served_after_import());
    CHECK_EQ_I64(test, replay_mode(true), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.steps, 0);
    CHECK_EQ_U64(test, report.imported, IMPORTED_RECORDS);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, evreplay_kit_states_match(&model));
    CHECK(test, kit_clean_file());
    CHECK_EQ_I64(test, replay_mode(true), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.imported, 0);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, evreplay_kit_states_match(&model));
}

static bool ended_body_group(void) {
    unsigned char body[8] = {0, 0, 2, 0, 0, 0, 0, 0};
    return conv_body(RAWFILE_IMPORT, body, sizeof body) && conv_commit();
}

static bool begun_body_group(void) {
    unsigned char body[8] = {0, 0, 1, 0, 0, 0, 0, 0};
    return conv_body(RAWFILE_IMPORT, body, sizeof body) && conv_commit();
}

static void check_order(ctest_t *test) {
    CHECK_EQ_I64(test, replay_mode(false), EVREPLAY_SEQUENCE);
    CHECK_EQ_I64(test, report.links, EVLINK_ORDER);
    CHECK_EQ_I64(test, replay_mode(true), EVREPLAY_SEQUENCE);
}

static void t_import_marks_out_of_order_are_sequence(ctest_t *test) {
    CHECK(test, kit_clean_file());
    CHECK(test, conv_reopen());
    CHECK(test, ended_body_group());
    check_order(test);
    CHECK(test, converted_file(true));
    CHECK(test, conv_reopen());
    CHECK(test, ended_body_group());
    check_order(test);
    CHECK(test, converted_file(false));
    CHECK(test, conv_reopen());
    CHECK(test, begun_body_group());
    check_order(test);
}

static void t_ended_mark_with_other_last_seqs_is_sequence(ctest_t *test) {
    unsigned char body[24];
    memset(body, 0, sizeof body);
    body[0] = 2;
    body[2] = 2;
    body[8] = 4;
    body[16] = 2;
    CHECK(test, converted_file(false));
    CHECK(test, conv_reopen());
    CHECK(test, conv_body(RAWFILE_IMPORT, body, sizeof body));
    CHECK(test, conv_commit());
    CHECK_EQ_I64(test, replay_mode(false), EVREPLAY_SEQUENCE);
    CHECK_EQ_I64(test, report.links, EVLINK_OK);
    body[16] = 1;
    CHECK(test, converted_file(false));
    CHECK(test, conv_reopen());
    CHECK(test, conv_body(RAWFILE_IMPORT, body, sizeof body));
    CHECK(test, conv_commit());
    CHECK_EQ_I64(test, replay_mode(false), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.imported, IMPORTED_RECORDS);
}

CTEST_SUITE("evreplay_import", {"imported_range_is_folded_and_not_rerun", t_imported_range_is_folded_and_not_rerun},
            {"unfinished_import_is_import", t_unfinished_import_is_import},
            {"fold_only_states_also_on_an_unfinished_import", t_fold_only_states_also_on_an_unfinished_import},
            {"fold_only_states_equal_the_fold_of_the_file", t_fold_only_states_equal_the_fold_of_the_file},
            {"import_marks_out_of_order_are_sequence", t_import_marks_out_of_order_are_sequence},
            {"ended_mark_with_other_last_seqs_is_sequence", t_ended_mark_with_other_last_seqs_is_sequence})
