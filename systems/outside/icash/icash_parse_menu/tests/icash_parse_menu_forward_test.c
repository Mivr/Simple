#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { FULL_PAGE = 100, OTHER_SYSTEM = 4 };

static icash_arg window(void) {
    icash_arg arg = menu_bench_arg();
    arg.offset = 200;
    arg.prev_id = 200;
    arg.count = 200;
    return arg;
}

static bool page_read(void) {
    icash_arg arg = window();
    bench_items_begin(NULL);
    for (uint32_t index = 0; index < 3; index++) {
        bench_item row = bench_item_row(index == 0 ? "201" : index == 1 ? "202" : "203");
        bench_items_add(&row);
    }
    return bench_items_finish(&arg).outcome == OUTCALL_OUTCOME_OK;
}

static uint64_t seq_of(uint16_t kind, uint32_t nth) {
    uint32_t index = bench_find(kind, nth);
    return index == BENCH_NO_INDEX ? 0 : menu_bench_record_at(index)->seq;
}

static bool answered_once(uint16_t operation, const icash_arg *arg) {
    icash_pull_again again;
    if (evtest_output_count(&menu_bench_kit()->bench) != 1 || !menu_bench_output(ICASH_PULL_AGAIN, &again, sizeof again)) {
        return false;
    }
    return again.operation == operation && memcmp(again.arg, arg, sizeof again.arg) == 0;
}

static bool answered_nothing(void) {
    return evtest_output_count(&menu_bench_kit()->bench) == 0;
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    icash_arg arg = window();
    CHECK(test, page_read());
    CHECK_EQ_U64(test, menu_bench_refused(seq_of(OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME, 1), BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(ICASH_OP_ITEMS, &arg));
    CHECK_EQ_U64(test, menu_bench_menu()->last.again, 1);
}

static void t_the_book_remembers_the_seqs_of_its_own_puts(ctest_t *test) {
    icash_arg arg = window();
    const icash_parse_menu_range *last;
    CHECK(test, page_read());
    last = &menu_bench_menu()->last;
    CHECK_EQ_U64(test, last->used, 1);
    CHECK_EQ_U64(test, last->low_seq, seq_of(OUTSIDE_FOREIGN_POS_PUT_GROUP, 0));
    CHECK_EQ_U64(test, last->high_seq, seq_of(OUTSIDE_FOREIGN_POS_PULL_COMPLETE, 0));
    CHECK_EQ_U64(test, last->operation, ICASH_OP_ITEMS);
    CHECK(test, memcmp(last->arg, &arg, sizeof arg) == 0);
    CHECK_EQ_U64(test, menu_bench_menu()->current.used, 0);
}

static bool walk_open(void) {
    icash_arg arg = menu_bench_arg();
    outcall_answered answered;
    uint64_t go_seq;
    if (!menu_bench_reset()) return false;
    go_seq = menu_bench_go(ICASH_OP_ITEMS, &arg);
    answered = menu_bench_answered(go_seq);
    return go_seq != 0 && menu_bench_answer_blob(&answered, bench_page(FULL_PAGE, 0)) == EVTEST_OK;
}

static void t_a_refusal_in_the_walk_in_progress_is_answered(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    const icash_parse_menu_range *current;
    CHECK(test, walk_open());
    current = &menu_bench_menu()->current;
    CHECK_EQ_U64(test, current->used, 1);
    CHECK_EQ_U64(test, current->low_seq, seq_of(OUTSIDE_FOREIGN_POS_PUT_ITEM, 0));
    CHECK_EQ_U64(test, current->high_seq, seq_of(OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME, 63));
    CHECK_EQ_U64(test, current->operation, ICASH_OP_ITEMS);
    CHECK_EQ_U64(test, menu_bench_refused(current->high_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(ICASH_OP_ITEMS, &arg));
    CHECK_EQ_U64(test, menu_bench_refused(current->low_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_refusal_outside_both_ranges_answers_nothing(ctest_t *test) {
    uint64_t low, high;
    CHECK(test, page_read());
    low = menu_bench_menu()->last.low_seq;
    high = menu_bench_menu()->last.high_seq;
    CHECK_EQ_U64(test, menu_bench_refused(low - 1u, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, menu_bench_refused(high + 1u, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, menu_bench_refused(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_refusal_from_another_system_number_answers_nothing(ctest_t *test) {
    CHECK(test, page_read());
    CHECK_EQ_U64(test, menu_bench_refused(menu_bench_menu()->last.low_seq, OTHER_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, menu_bench_refused(menu_bench_menu()->last.low_seq, 0), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_second_refusal_for_the_same_forward_answers_nothing(ctest_t *test) {
    icash_arg arg = window();
    uint64_t seq;
    CHECK(test, page_read());
    seq = menu_bench_menu()->last.low_seq;
    CHECK_EQ_U64(test, menu_bench_refused(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(ICASH_OP_ITEMS, &arg));
    CHECK_EQ_U64(test, menu_bench_refused(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK_EQ_U64(test, menu_bench_refused(seq + 1u, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_refusal_for_a_request_never_forwarded_answers_nothing(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    CHECK(test, menu_bench_reset());
    CHECK_EQ_U64(test, menu_bench_refused(1, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
    CHECK(test, menu_bench_parse(ICASH_OP_ADD, &arg, "{'status':1,'data':{'SaleItemID':9}}").ended);
    CHECK_EQ_U64(test, menu_bench_refused(seq_of(ICASH_OUTCALL_RESULT, 0), BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_nothing());
}

static void t_a_refusal_routed_back_forwards_nothing(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, page_read());
    CHECK_EQ_U64(test, menu_bench_refused(menu_bench_menu()->last.high_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&menu_bench_kit()->bench), 1);
    CHECK(test, evtest_output(&menu_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ICASH_PULL_AGAIN);
    CHECK(test, head.kind / EV_SCOPE_KINDS == ICASH_SCOPE);
}

static void t_a_groups_walk_answers_with_its_own_window(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    bench_group row = bench_group_row("5", "'Бира'", "3");
    arg.prev_id = 4;
    bench_groups_begin("1");
    bench_groups_add(&row);
    CHECK_EQ_U64(test, bench_groups_finish(&arg).outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, menu_bench_refused(menu_bench_menu()->last.low_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, answered_once(ICASH_OP_GROUPS, &arg));
}

CTEST_SUITE("icash_parse_menu_forward",
            {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"the_book_remembers_the_seqs_of_its_own_puts", t_the_book_remembers_the_seqs_of_its_own_puts},
            {"a_refusal_in_the_walk_in_progress_is_answered", t_a_refusal_in_the_walk_in_progress_is_answered},
            {"a_refusal_outside_both_ranges_answers_nothing", t_a_refusal_outside_both_ranges_answers_nothing},
            {"a_refusal_from_another_system_number_answers_nothing",
             t_a_refusal_from_another_system_number_answers_nothing},
            {"a_second_refusal_for_the_same_forward_answers_nothing",
             t_a_second_refusal_for_the_same_forward_answers_nothing},
            {"a_refusal_for_a_request_never_forwarded_answers_nothing",
             t_a_refusal_for_a_request_never_forwarded_answers_nothing},
            {"a_refusal_routed_back_forwards_nothing", t_a_refusal_routed_back_forwards_nothing},
            {"a_groups_walk_answers_with_its_own_window", t_a_groups_walk_answers_with_its_own_window})
