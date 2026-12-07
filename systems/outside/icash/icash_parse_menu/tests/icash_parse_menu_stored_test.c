#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { FULL_PAGE = 100, LONG_PAGE = 200 };

static icash_parse_menu_menu image;
static icash_parse_menu_menu expected;
static icash_parse_menu_menu before;

static bool walk_open(void) {
    icash_arg arg = menu_bench_arg();
    outcall_answered answered;
    uint64_t go_seq;
    if (!menu_bench_reset()) return false;
    go_seq = menu_bench_go(ICASH_OP_ITEMS, &arg);
    answered = menu_bench_answered(go_seq);
    if (go_seq == 0 || menu_bench_answer_blob(&answered, bench_page(LONG_PAGE, 0)) != EVTEST_OK) return false;
    image = *menu_bench_menu();
    return true;
}

static bool save(void) {
    return evtest_kit_preset(menu_bench_kit(), "icash.menu", &image, sizeof image) == EVTEST_OK;
}

static bool walk_failed(void) {
    outcall_result result;
    icash_done done;
    if (bench_find(ICASH_PARSE_NEXT, 0) != BENCH_NO_INDEX) return false;
    if (!menu_bench_output(ICASH_OUTCALL_RESULT, &result, sizeof result)) return false;
    memcpy(&done, result.done_arg, sizeof done);
    return result.outcome == OUTCALL_OUTCOME_BAD_ANSWER && done.answer == ICASH_ANSWER_MALFORMED;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    CHECK(test, menu_bench_reset());
    memset(&image, 0, sizeof image);
    for (uint32_t index = 0; index < ICASH_PARSE_MENU_GOS; index++) {
        image.gos[index].go_seq = 1000u + index;
        image.gos[index].used = 1;
        image.gos[index].operation = ICASH_OP_ADD;
    }
    image.go_next = UINT32_MAX;
    CHECK(test, save());
    expected = image;
    CHECK(test, menu_bench_go(ICASH_OP_UPDATE, &arg) != 0);
    CHECK_EQ_U64(test, menu_bench_menu()->go_next, 0);
    CHECK_EQ_U64(test, menu_bench_menu()->gos[3].operation, ICASH_OP_UPDATE);
    expected.gos[3] = menu_bench_menu()->gos[3];
    expected.go_next = 0;
    CHECK(test, memcmp(menu_bench_menu(), &expected, sizeof expected) == 0);
}

static void t_slices_on_a_stored_count_past_the_limit_is_refused(ctest_t *test) {
    icash_parse_next next;
    evtest_event event = {.kind = ICASH_PARSE_NEXT, .len = sizeof next, .payload = &next, .stored = true};
    CHECK(test, walk_open());
    image.walk.slices = UINT32_MAX;
    CHECK(test, save());
    menu_bench_clear();
    CHECK_EQ_U64(test, menu_bench_tick(), EVTEST_OK);
    CHECK(test, walk_failed());
    CHECK(test, walk_open());
    image.walk.slices = UINT32_MAX;
    CHECK(test, save());
    memset(&next, 0, sizeof next);
    next.go_seq = image.walk.go_seq;
    next.operation = ICASH_OP_ITEMS;
    CHECK_EQ_U64(test, evtest_kit_fold(menu_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, menu_bench_menu()->walk.slices, UINT32_MAX);
}

static void t_rows_on_a_stored_walk_past_the_page_is_refused(ctest_t *test) {
    CHECK(test, walk_open());
    image.walk.rows = ICASH_WALK_BYTES_MAX;
    CHECK(test, save());
    menu_bench_clear();
    CHECK_EQ_U64(test, menu_bench_tick(), EVTEST_OK);
    CHECK(test, walk_failed());
    CHECK(test, walk_open());
    image.walk.offset += 1u;
    CHECK(test, save());
    menu_bench_clear();
    CHECK_EQ_U64(test, menu_bench_tick(), EVTEST_OK);
    CHECK(test, walk_failed());
}

static void t_a_stored_walk_past_the_record_ranges_asks_no_slice(ctest_t *test) {
    CHECK(test, walk_open());
    image.walk.offset = ICASH_WALK_BYTES_MAX + 1u;
    CHECK(test, save());
    menu_bench_clear();
    CHECK_EQ_U64(test, menu_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
    image.walk.offset = 0;
    image.walk.phase = ICASH_WALK_PHASE_MAX + 1u;
    CHECK(test, save());
    CHECK_EQ_U64(test, menu_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
}

static void t_a_stored_walk_of_another_operation_is_not_read(ctest_t *test) {
    CHECK(test, walk_open());
    image.walk.operation = ICASH_OP_RECEIPT;
    CHECK(test, save());
    menu_bench_clear();
    CHECK_EQ_U64(test, menu_bench_tick(), EVTEST_OK);
    CHECK(test, walk_failed());
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    CHECK(test, walk_open());
    CHECK_EQ_U64(test, menu_bench_tick(), EVTEST_OK);
    CHECK(test, menu_bench_go(ICASH_OP_ADD, &arg) != 0);
    CHECK_EQ_U64(test, menu_bench_refused(menu_bench_menu()->current.low_seq, BENCH_SYSTEM), EVTEST_OK);
    before = *menu_bench_menu();
    CHECK_EQ_U64(test, evtest_kit_refold(menu_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(menu_bench_menu(), &before, sizeof before) == 0);
}

CTEST_SUITE("icash_parse_menu_stored",
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"slices_on_a_stored_count_past_the_limit_is_refused", t_slices_on_a_stored_count_past_the_limit_is_refused},
            {"rows_on_a_stored_walk_past_the_page_is_refused", t_rows_on_a_stored_walk_past_the_page_is_refused},
            {"a_stored_walk_past_the_record_ranges_asks_no_slice", t_a_stored_walk_past_the_record_ranges_asks_no_slice},
            {"a_stored_walk_of_another_operation_is_not_read", t_a_stored_walk_of_another_operation_is_not_read},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state})
