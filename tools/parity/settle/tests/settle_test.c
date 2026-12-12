#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/settle/settle.h"

static settle_table table;
static char entries_room[8192];
static char leftovers_room[8192];

static const char settles[] = "settles walk 1795428000:1795428000 1795428001:1795428004 1795514401:1795514401";

static bool explained(const char *old_line, const char *new_line, settle_step *match) {
    return settle_table_read(core_str_from_cstr(settles), &table) &&
           settle_explain(&table, core_str_from_cstr(old_line), core_str_from_cstr(new_line), match);
}

static void t_a_stamp_moved_to_the_settle_end_is_explained(ctest_t *test) {
    settle_step match = {0, 0};
    CHECK(test, explained("change at=1795428001 by=1", "change at=1795428004 by=1", &match));
    CHECK_EQ_U64(test, match.case_s, 1795428001u);
    CHECK_EQ_U64(test, match.landed_s, 1795428004u);
}

static void t_a_stamp_that_follows_a_moved_one_is_explained(ctest_t *test) {
    settle_step match = {0, 0};
    CHECK(test, explained("raise at=1795428003 made=1795428001", "raise at=1795428006 made=1795428004", &match));
    CHECK(test, explained("tick us=1795428002500000", "tick us=1795428005500000", &match));
}

static void t_a_stamp_moved_by_another_amount_is_not_explained(ctest_t *test) {
    settle_step match = {0, 0};
    CHECK(test, !explained("change at=1795428001", "change at=1795428005", &match));
    CHECK(test, !explained("change at=1795428001", "change at=1795428000", &match));
    CHECK(test, !explained("change at=1795514401", "change at=1795514404", &match));
    CHECK(test, !explained("change at=1795427999", "change at=1795428002", &match));
}

static void t_a_line_that_differs_otherwise_is_not_explained(ctest_t *test) {
    settle_step match = {0, 0};
    CHECK(test, !explained("change at=1795428001 by=1", "change at=1795428004 by=2", &match));
    CHECK(test, !explained("change at=1795428001 note=a", "change at=1795428004 note=b", &match));
    CHECK(test, !explained("change at=1795428001", "change at=1795428001", &match));
    CHECK(test, !explained("count 41", "count 44", &match));
    CHECK(test, !explained("change at=1795428001", "change at=1795428004 more", &match));
}

static const char log_text[] =
    "{\"id\":\"kit/one\"}\n"
    "settles walk 1795428000:1795428000 1795428001:1795428004\n"
    "dump line 7 (feedback.change): differs\n"
    "old: feedback.change at=1795428001\n"
    "new: feedback.change at=1795428004\n"
    "step 3: differs\n"
    "old: 3 0 Done at 2026-11-20 10:00:01.\n"
    "new: 3 0 Done at 2026-11-20 10:00:04.\n"
    "fail: 2 differing, 9 equal, 0 accepted\n";

static void t_the_program_writes_entries_and_lists_leftovers(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    CHECK(test, core_buf_init(&entries, entries_room, sizeof entries_room));
    CHECK(test, core_buf_init(&leftovers, leftovers_room, sizeof leftovers_room));
    CHECK_EQ_I64(test, settle_program(core_str_from_cstr(log_text), &table, &entries, &leftovers), SETTLE_EXIT_LEFTOVERS);
    CHECK_EQ_STR(test, core_buf_cstr(&entries),
                 "# settle 1795428001 to 1795428004\ncase walk dump feedback.change\n"
                 "old feedback.change at=1795428001\nnew feedback.change at=1795428004\n");
    CHECK_EQ_STR(test, core_buf_cstr(&leftovers),
                 "case walk step 3: unexplained\nold: 3 0 Done at 2026-11-20 10:00:01.\nnew: 3 0 Done at 2026-11-20 10:00:04.\n");
}

static void t_a_difference_before_any_settle_table_is_a_leftover(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    const char text[] = "dump line 1 (x): differs\nold: x at=1795428001\nnew: x at=1795428004\n";
    CHECK(test, core_buf_init(&entries, entries_room, sizeof entries_room));
    CHECK(test, core_buf_init(&leftovers, leftovers_room, sizeof leftovers_room));
    CHECK_EQ_I64(test, settle_program(core_str_from_cstr(text), &table, &entries, &leftovers), SETTLE_EXIT_LEFTOVERS);
    CHECK_EQ_U64(test, core_buf_len(&entries), 0);
}

CTEST_SUITE("settle", {"a_stamp_moved_to_the_settle_end_is_explained", t_a_stamp_moved_to_the_settle_end_is_explained},
            {"a_stamp_that_follows_a_moved_one_is_explained", t_a_stamp_that_follows_a_moved_one_is_explained},
            {"a_stamp_moved_by_another_amount_is_not_explained", t_a_stamp_moved_by_another_amount_is_not_explained},
            {"a_line_that_differs_otherwise_is_not_explained", t_a_line_that_differs_otherwise_is_not_explained},
            {"the_program_writes_entries_and_lists_leftovers", t_the_program_writes_entries_and_lists_leftovers},
            {"a_difference_before_any_settle_table_is_a_leftover", t_a_difference_before_any_settle_table_is_a_leftover})
