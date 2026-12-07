#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/changes/tests/changes_bench.h"
#include "systems/money/pos/changes/tests/changes_direct.h"

static items_menu before;
static direct_sink sink;

static bool open_change(void) {
    pos_request_change request = bench_reprice(2, 220);
    return bench_open_menu() && bench_request(&request) == 1;
}

static bool open_category(void) {
    pos_request_category_change request = bench_category_rename(BENCH_HOT, "Топли");
    return bench_open_listed() && bench_category_change(&request) == 1;
}

static unsigned count_of(uint16_t kind) {
    unsigned count = 0;
    for (uint32_t index = 0; index < changes_bench_outputs(); index++) count += bench_kind(index) == kind ? 1u : 0u;
    return count;
}

static void check_same(ctest_t *test) {
    CHECK_EQ_MEM(test, bench_menu(), sizeof before, &before, sizeof before);
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    CHECK(test, open_change());
    memcpy(&before, bench_menu(), sizeof before);
    changes_bench_refusing(POS_CHANGE_APPLIED);
    CHECK_EQ_I64(test, bench_step(POS_CHANGE_DONE, &(pos_change_done){.change = 1, .rev = 1}, sizeof(pos_change_done)), EVTEST_REFUSED);
    CHECK_EQ_U64(test, changes_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_kind(0), EV_KIND_STEP_REFUSED);
    check_same(test);
    CHECK_EQ_U64(test, bench_change(2)->state, POS_STATE_WAITING);
    changes_bench_refusing(0);
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 0), 1);
    CHECK_EQ_U64(test, bench_applied_fact(0)->outcome, POS_APPLIED_DONE);
    CHECK_EQ_U64(test, bench_menu()->n_changes, 0);
}

static void t_a_refused_refusal_leaves_the_change_waiting(ctest_t *test) {
    CHECK(test, open_change());
    memcpy(&before, bench_menu(), sizeof before);
    changes_bench_refusing(POS_CHANGE_FAILED);
    CHECK_EQ_I64(test, changes_bench_refused(1, 1, "Item is locked"), UINT32_MAX);
    check_same(test);
    changes_bench_refusing(0);
    CHECK_EQ_U64(test, changes_bench_refused(1, 1, "Item is locked"), 1);
    CHECK_EQ_U64(test, bench_change(2)->state, POS_STATE_FAILED);
}

static void t_a_refused_category_result_leaves_the_conversation_open(ctest_t *test) {
    CHECK(test, open_category());
    memcpy(&before, bench_menu(), sizeof before);
    changes_bench_refusing(POS_CATEGORY_APPLIED);
    CHECK_EQ_I64(test, bench_category_done(1, 1, 0), UINT32_MAX);
    check_same(test);
    changes_bench_refusing(POS_CATEGORY_FAILED);
    CHECK_EQ_I64(test, bench_category_refused(1, 1, "Locked"), UINT32_MAX);
    check_same(test);
    changes_bench_refusing(0);
    CHECK_EQ_U64(test, bench_category_done(1, 1, 0), 1);
    CHECK_EQ_U64(test, bench_category(BENCH_HOT)->sync, ITEMS_SYNC_ON_POS);
}

static void t_a_refused_request_step_records_no_change(ctest_t *test) {
    pos_request_change request = bench_reprice(2, 220);
    pos_request_category_change rename = bench_category_rename(BENCH_HOT, "Топли");
    CHECK(test, bench_open_listed());
    memcpy(&before, bench_menu(), sizeof before);
    changes_bench_refusing(POS_CHANGE_SET);
    CHECK_EQ_I64(test, bench_request(&request), UINT32_MAX);
    check_same(test);
    changes_bench_refusing(POS_CATEGORY_CHANGE_SET);
    CHECK_EQ_I64(test, bench_category_change(&rename), UINT32_MAX);
    check_same(test);
    changes_bench_refusing(0);
    CHECK_EQ_U64(test, bench_request(&request), 1);
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, bench_menu()->n_changes, 1);
    CHECK_EQ_U64(test, bench_menu()->categories.n_changes, 1);
}

static void t_a_first_reply_for_an_open_request_is_answered(ctest_t *test) {
    CHECK(test, open_change());
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 0), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CHANGE_APPLIED);
    CHECK(test, open_change());
    CHECK_EQ_U64(test, changes_bench_refused(1, 1, "Item is locked"), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CHANGE_FAILED);
    CHECK(test, open_category());
    CHECK_EQ_U64(test, bench_category_done(1, 1, 0), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_APPLIED);
    CHECK(test, open_category());
    CHECK_EQ_U64(test, bench_category_refused(1, 1, "Locked"), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_FAILED);
}

static void check_only_rejected(ctest_t *test, unsigned count, uint8_t reason) {
    CHECK_EQ_U64(test, count, 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_REJECTED);
    CHECK_EQ_U64(test, bench_reason(0), reason);
    CHECK_EQ_U64(test, count_of(POS_CHANGE_APPLIED) + count_of(POS_CHANGE_FAILED), 0);
    CHECK_EQ_U64(test, count_of(POS_CATEGORY_APPLIED) + count_of(POS_CATEGORY_FAILED), 0);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    CHECK(test, open_change());
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 0), 1);
    check_only_rejected(test, changes_bench_done(1, 1, 0), POS_REJECT_UNKNOWN_CHANGE);
    CHECK(test, open_change());
    CHECK_EQ_U64(test, changes_bench_refused(1, 1, "Item is locked"), 1);
    check_only_rejected(test, changes_bench_refused(1, 1, "Item is locked"), POS_REJECT_UNKNOWN_CHANGE);
    CHECK(test, open_category());
    CHECK_EQ_U64(test, bench_category_done(1, 1, 0), 1);
    check_only_rejected(test, bench_category_done(1, 1, 0), POS_REJECT_UNKNOWN_CHANGE);
    CHECK(test, open_category());
    CHECK_EQ_U64(test, bench_category_refused(1, 1, "Locked"), 1);
    check_only_rejected(test, bench_category_refused(1, 1, "Locked"), POS_REJECT_UNKNOWN_CHANGE);
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    CHECK(test, bench_open_listed());
    check_only_rejected(test, changes_bench_done(9, 1, 0), POS_REJECT_UNKNOWN_CHANGE);
    check_only_rejected(test, changes_bench_refused(9, 1, "x"), POS_REJECT_UNKNOWN_CHANGE);
    check_only_rejected(test, bench_category_done(9, 1, 0), POS_REJECT_UNKNOWN_CHANGE);
    check_only_rejected(test, bench_category_refused(9, 1, "x"), POS_REJECT_UNKNOWN_CHANGE);
    check_only_rejected(test, changes_bench_done(0, 1, 0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_menu()->n_rejected, 5);
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    pos_change_applied applied = {.change = 1, .rev = 1, .key = 2, .pos_id = BENCH_ESPRESSO, .outcome = POS_APPLIED_DONE};
    pos_failure failed = {.change = 1, .rev = 1};
    CHECK(test, open_change());
    CHECK(test, changes_bench_fold(POS_CHANGE_APPLIED, &applied, sizeof applied));
    check_only_rejected(test, changes_bench_done(1, 1, 0), POS_REJECT_UNKNOWN_CHANGE);
    CHECK(test, open_change());
    CHECK(test, changes_bench_fold(POS_CHANGE_FAILED, &failed, sizeof failed));
    check_only_rejected(test, changes_bench_refused(1, 1, "again"), POS_REJECT_UNKNOWN_CHANGE);
    CHECK(test, open_category());
    CHECK(test, changes_bench_fold(POS_CATEGORY_FAILED, &failed, sizeof failed));
    check_only_rejected(test, bench_category_done(1, 1, 0), POS_REJECT_UNKNOWN_CHANGE);
    check_only_rejected(test, bench_category_refused(1, 1, "again"), POS_REJECT_UNKNOWN_CHANGE);
}

static unsigned reserved_reply(uint16_t kind, const void *payload, uint32_t bytes) {
    direct_call call = {.kind = kind, .payload = payload, .payload_bytes = bytes, .menu = bench_menu()};
    changes_direct_run(&call, &sink);
    return sink.commits;
}

static void t_a_reply_it_does_not_know_still_completes_the_conversation(ctest_t *test) {
    pos_change_done done = {.change = 1, .rev = 1, .reserved = 3};
    pos_category_done category = {.change = 1, .rev = 1, .reserved = 3};
    pos_failure failed;
    CHECK(test, open_change());
    CHECK_EQ_U64(test, reserved_reply(POS_CHANGE_DONE, &done, sizeof done), 2);
    CHECK_EQ_U64(test, direct_rejected(&sink, 0).reason, POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, direct_kind(&sink, 1), POS_CHANGE_FAILED);
    memcpy(&failed, sink.bytes[1], sizeof failed);
    CHECK(test, changes_bench_fold(POS_CHANGE_FAILED, &failed, sizeof failed));
    CHECK_EQ_U64(test, bench_change(2)->state, POS_STATE_FAILED);
    CHECK(test, open_category());
    CHECK_EQ_U64(test, reserved_reply(POS_CATEGORY_DONE, &category, sizeof category), 2);
    CHECK_EQ_U64(test, direct_kind(&sink, 1), POS_CATEGORY_FAILED);
    memcpy(&failed, sink.bytes[1], sizeof failed);
    CHECK(test, changes_bench_fold(POS_CATEGORY_FAILED, &failed, sizeof failed));
    CHECK_EQ_U64(test, bench_category(BENCH_HOT)->sync, ITEMS_SYNC_FAILED);
}

static void t_a_request_on_a_stored_rev_past_the_limit_is_refused(ctest_t *test) {
    pos_request_change request = bench_reprice(2, 230);
    pos_request_category_change rename = bench_category_rename(BENCH_HOT, "Топли");
    CHECK(test, open_change());
    memcpy(changes_bench_image(), bench_menu(), sizeof(items_menu));
    changes_bench_image()->changes[0].rev = UINT32_MAX;
    CHECK(test, changes_bench_preset_image());
    CHECK_EQ_U64(test, bench_request(&request), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_CHANGES_FULL);
    CHECK(test, open_category());
    memcpy(changes_bench_image(), bench_menu(), sizeof(items_menu));
    changes_bench_image()->categories.entries[1].rev = UINT32_MAX;
    CHECK(test, changes_bench_preset_image());
    rename = bench_category_rename(BENCH_HOT, "Топли напитки");
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_CHANGES_FULL);
}

static void t_a_stored_group_count_past_the_limit_is_read_as_four(ctest_t *test) {
    pos_request_add add = changes_bench_add("Гин тоник", 650, BENCH_COCKTAILS);
    pos_request_change regroup = bench_regroup(1, BENCH_HOT);
    CHECK(test, bench_open_menu());
    memcpy(changes_bench_image(), bench_menu(), sizeof(items_menu));
    changes_bench_image()->items[0].n_groups = UINT8_MAX;
    changes_bench_image()->items[2].n_groups = UINT8_MAX;
    CHECK(test, changes_bench_preset_image());
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    CHECK_EQ_U64(test, bench_request(&regroup), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CHANGE_SET);
    CHECK_EQ_U64(test, bench_menu()->items[0].n_groups, UINT8_MAX);
}

static void t_a_waiting_change_for_a_missing_item_is_not_waiting(ctest_t *test) {
    CHECK(test, open_change());
    memcpy(changes_bench_image(), bench_menu(), sizeof(items_menu));
    changes_bench_image()->changes[0].key = 400;
    CHECK(test, changes_bench_preset_image());
    check_only_rejected(test, changes_bench_done(1, 1, 0), POS_REJECT_UNKNOWN_CHANGE);
    check_only_rejected(test, changes_bench_refused(1, 1, "x"), POS_REJECT_UNKNOWN_CHANGE);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    pos_request_category_change rename = bench_category_rename(BENCH_HOT, "Топли");
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 60), 1);
    CHECK_EQ_U64(test, bench_category_refused(1, 1, "Locked"), 1);
    memcpy(&before, bench_menu(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(changes_bench_kit()), EVTEST_OK);
    check_same(test);
}

CTEST_SUITE("changes_open",
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refused_refusal_leaves_the_change_waiting", t_a_refused_refusal_leaves_the_change_waiting},
            {"a_refused_category_result_leaves_the_conversation_open",
             t_a_refused_category_result_leaves_the_conversation_open},
            {"a_refused_request_step_records_no_change", t_a_refused_request_step_records_no_change},
            {"a_first_reply_for_an_open_request_is_answered", t_a_first_reply_for_an_open_request_is_answered},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_reply_after_a_stored_answer_is_not_answered", t_a_reply_after_a_stored_answer_is_not_answered},
            {"a_reply_it_does_not_know_still_completes_the_conversation",
             t_a_reply_it_does_not_know_still_completes_the_conversation},
            {"a_request_on_a_stored_rev_past_the_limit_is_refused", t_a_request_on_a_stored_rev_past_the_limit_is_refused},
            {"a_stored_group_count_past_the_limit_is_read_as_four", t_a_stored_group_count_past_the_limit_is_read_as_four},
            {"a_waiting_change_for_a_missing_item_is_not_waiting", t_a_waiting_change_for_a_missing_item_is_not_waiting},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state})
