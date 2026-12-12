#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { FULL_PAGE = 100, TWO_GROUPS = 2, LONGEST_WALK = 832 };

static uint64_t walk_go;
static icash_parse_menu_menu before;

static bool first_slice(uint32_t rows, uint32_t groups) {
    icash_arg arg = menu_bench_arg();
    outcall_answered answered;
    if (!menu_bench_reset()) return false;
    walk_go = menu_bench_go(ICASH_OP_ITEMS, &arg);
    answered = menu_bench_answered(walk_go);
    return walk_go != 0 && menu_bench_answer_blob(&answered, bench_page(rows, groups)) == EVTEST_OK;
}

static bool next_is(uint32_t rows) {
    icash_parse_next next;
    return menu_bench_output(ICASH_PARSE_NEXT, &next, sizeof next) && next.rows == rows && next.go_seq == walk_go &&
           next.operation == ICASH_OP_ITEMS;
}

static bool expect_row(uint32_t *command, uint32_t pos_id, uint32_t groups) {
    pos_put_item item = menu_bench_put_item(pos_id, pos_id - 1u, 650, "1041");
    pos_put_name name = menu_bench_put_name(pos_id, "Лимонада", 0);
    bool same = true;
    for (uint32_t index = 0; index < groups; index++) {
        char label[16];
        uint32_t group = (pos_id - 1u) * groups + index + 1u;
        snprintf(label, sizeof label, "G%u", (unsigned)group);
        pos_group put = menu_bench_put_group(group, label, 0);
        same = bench_command_is((*command)++, OUTSIDE_FOREIGN_POS_PUT_GROUP, &put, sizeof put) && same;
        if (index < POS_ITEM_GROUPS) item.groups[index] = group;
    }
    item.n_groups = (uint8_t)groups;
    same = bench_command_is((*command)++, OUTSIDE_FOREIGN_POS_PUT_ITEM, &item, sizeof item) && same;
    return bench_command_is((*command)++, OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME, &name, sizeof name) && same;
}

static bool one_pass_records(uint32_t rows, uint32_t groups) {
    pos_pull_complete complete = {rows, rows};
    uint32_t command = 0;
    bool same = true;
    for (uint32_t pos_id = 1; pos_id <= rows; pos_id++) same = expect_row(&command, pos_id, groups) && same;
    same = bench_command_is(command++, OUTSIDE_FOREIGN_POS_PULL_COMPLETE, &complete, sizeof complete) && same;
    return same && command == menu_bench_count();
}

static void t_a_page_of_100_items_takes_two_steps(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, first_slice(FULL_PAGE, 0));
    CHECK(test, next_is(64));
    CHECK_EQ_U64(test, menu_bench_count(), 128);
    CHECK_EQ_U64(test, menu_bench_menu()->walk.open, 1);
    parsed = menu_bench_walk();
    CHECK_EQ_U64(test, parsed.steps, 2);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.rows, FULL_PAGE);
    CHECK_EQ_U64(test, parsed.done.put, FULL_PAGE);
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END);
    CHECK_EQ_U64(test, parsed.commands, 201);
    CHECK_EQ_U64(test, menu_bench_menu()->walk.open, 0);
}

static void t_same_records_as_one_pass(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, first_slice(FULL_PAGE, TWO_GROUPS));
    CHECK(test, next_is(32));
    parsed = menu_bench_walk();
    CHECK_EQ_U64(test, parsed.steps, 4);
    CHECK(test, one_pass_records(FULL_PAGE, TWO_GROUPS));
    CHECK_EQ_U64(test, parsed.commands, menu_bench_count());
    CHECK(test, first_slice(FULL_PAGE, 0));
    parsed = menu_bench_walk();
    CHECK(test, one_pass_records(FULL_PAGE, 0));
    CHECK(test, first_slice(5, POS_ITEM_GROUPS));
    parsed = menu_bench_walk();
    CHECK_EQ_U64(test, parsed.steps, 1);
    CHECK(test, one_pass_records(5, POS_ITEM_GROUPS));
}

static void t_the_page_is_read_through_one_window_per_call(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, first_slice(FULL_PAGE, TWO_GROUPS));
    parsed = menu_bench_walk();
    CHECK_EQ_U64(test, parsed.steps, 4);
    CHECK_EQ_U64(test, menu_bench_blob_reads(), 4);
    CHECK_EQ_U64(test, menu_bench_blob_reads_most(), 1);
}

static void t_a_walk_open_at_a_restart_is_dropped(ctest_t *test) {
    outcall_answered answered = menu_bench_answered(0);
    CHECK(test, first_slice(FULL_PAGE, 0));
    CHECK_EQ_U64(test, evtest_kit_start(menu_bench_kit(), 2, menu_bench_now() * 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, menu_bench_menu()->walk.open, 0);
    CHECK_EQ_U64(test, menu_bench_menu()->last.used, 1);
    menu_bench_clear();
    CHECK_EQ_U64(test, menu_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
    answered.go_seq = walk_go;
    CHECK_EQ_U64(test, menu_bench_answer_blob(&answered, bench_page(3, 0)), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
}

static bool failed_read(void) {
    outcall_result result;
    icash_done done;
    if (!menu_bench_output(ICASH_OUTCALL_RESULT, &result, sizeof result)) return false;
    memcpy(&done, result.done_arg, sizeof done);
    return result.outcome == OUTCALL_OUTCOME_BAD_ANSWER && result.exchanged == 1 &&
           done.answer == ICASH_ANSWER_MALFORMED && result.go_seq == walk_go;
}

static void t_a_missing_blob_ends_the_walk_as_a_failed_read(ctest_t *test) {
    uint16_t kinds[] = {ICASH_PARSE_SLICE, ICASH_OUTCALL_RESULT};
    CHECK(test, first_slice(FULL_PAGE, 0));
    menu_bench_blob_missing(true);
    menu_bench_clear();
    CHECK_EQ_U64(test, menu_bench_tick(), EVTEST_OK);
    CHECK(test, menu_bench_step_outputs(kinds, 2));
    CHECK(test, failed_read());
    CHECK_EQ_U64(test, menu_bench_menu()->walk.open, 0);
    CHECK(test, menu_bench_reset());
    walk_go = menu_bench_go(ICASH_OP_GROUPS, &(icash_arg){0});
    menu_bench_blob_missing(true);
    CHECK_EQ_U64(test, menu_bench_answer_blob(&(outcall_answered){.go_seq = walk_go, .status = 200, .exchanged = 1}, "{}"),
                 EVTEST_OK);
    CHECK(test, failed_read());
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, first_slice(FULL_PAGE, TWO_GROUPS));
    CHECK_EQ_U64(test, menu_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, menu_bench_menu()->walk.rows, 64);
    before = *menu_bench_menu();
    CHECK_EQ_U64(test, before.wake_s, 1);
    before.wake_s = 0;
    menu_bench_refusing(true);
    CHECK_EQ_U64(test, menu_bench_tick(), EVTEST_REFUSED);
    CHECK(test, memcmp(menu_bench_menu(), &before, sizeof before) == 0);
    menu_bench_refusing(false);
    parsed = menu_bench_walk();
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, one_pass_records(FULL_PAGE, TWO_GROUPS));
}

static void t_a_refused_first_slice_leaves_no_walk(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    outcall_answered answered;
    CHECK(test, menu_bench_reset());
    walk_go = menu_bench_go(ICASH_OP_ITEMS, &arg);
    answered = menu_bench_answered(walk_go);
    menu_bench_refusing(true);
    CHECK_EQ_U64(test, menu_bench_answer_blob(&answered, bench_page(FULL_PAGE, 0)), EVTEST_REFUSED);
    CHECK_EQ_U64(test, menu_bench_menu()->walk.open, 0);
    menu_bench_refusing(false);
    CHECK_EQ_U64(test, menu_bench_answer_blob(&answered, bench_page(FULL_PAGE, 0)), EVTEST_OK);
    CHECK_EQ_U64(test, menu_bench_walk().outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, one_pass_records(FULL_PAGE, 0));
}

static void t_a_page_past_thirteen_slices_is_malformed(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, first_slice(LONGEST_WALK, 0));
    parsed = menu_bench_walk();
    CHECK_EQ_U64(test, parsed.steps, ICASH_PARSE_MENU_SLICES_MAX);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.rows, LONGEST_WALK);
    CHECK(test, first_slice(LONGEST_WALK + 1u, 0));
    parsed = menu_bench_walk();
    CHECK_EQ_U64(test, parsed.steps, ICASH_PARSE_MENU_SLICES_MAX);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parsed.done.answer, ICASH_ANSWER_MALFORMED);
}

static void t_a_slice_not_of_the_open_walk_is_not_read(ctest_t *test) {
    icash_parse_slice slice;
    evtest_event event = {.kind = ICASH_PARSE_SLICE, .len = sizeof slice, .payload = &slice};
    CHECK(test, first_slice(FULL_PAGE, 0));
    memset(&slice, 0, sizeof slice);
    slice.go_seq = walk_go;
    memcpy(slice.hash, menu_bench_menu()->walk.hash, sizeof slice.hash);
    slice.offset = menu_bench_menu()->walk.offset + 1u;
    slice.rows = menu_bench_menu()->walk.rows;
    CHECK_EQ_U64(test, evtest_kit_deliver(menu_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&menu_bench_kit()->bench), 0);
    slice.offset = menu_bench_menu()->walk.offset;
    slice.go_seq = walk_go + 1u;
    CHECK_EQ_U64(test, evtest_kit_deliver(menu_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&menu_bench_kit()->bench), 0);
    slice.go_seq = walk_go;
    CHECK_EQ_U64(test, evtest_kit_deliver(menu_bench_kit(), &event), EVTEST_OK);
    CHECK(test, evtest_output_count(&menu_bench_kit()->bench) > 0);
}

CTEST_SUITE("icash_parse_menu_walk",
            {"a_page_of_100_items_takes_two_steps", t_a_page_of_100_items_takes_two_steps},
            {"same_records_as_one_pass", t_same_records_as_one_pass},
            {"the_page_is_read_through_one_window_per_call", t_the_page_is_read_through_one_window_per_call},
            {"a_walk_open_at_a_restart_is_dropped", t_a_walk_open_at_a_restart_is_dropped},
            {"a_missing_blob_ends_the_walk_as_a_failed_read", t_a_missing_blob_ends_the_walk_as_a_failed_read},
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refused_first_slice_leaves_no_walk", t_a_refused_first_slice_leaves_no_walk},
            {"a_page_past_thirteen_slices_is_malformed", t_a_page_past_thirteen_slices_is_malformed},
            {"a_slice_not_of_the_open_walk_is_not_read", t_a_slice_not_of_the_open_walk_is_not_read})
