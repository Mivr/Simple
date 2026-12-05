#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/planner/tests/planner_world.h"

static void t_the_scene_builds_what_the_planner_reads(ctest_t *test) {
    CHECK(test, scene_open() && scene_match_world());
    CHECK_EQ_U64(test, scene_line(1, "2026-11-06", -500, SCENE_KIND_FEE), 1);
    CHECK_EQ_U64(test, scene_settle(1, BOOKS_REASON_FEE), 1);
    CHECK_EQ_I64(test, recon_line_allocated(scene_matches(), 1), -500);
    CHECK_EQ_U64(test, scene_line(1, "2026-11-07", -700, SCENE_KIND_FEE), 2);
    CHECK(test, scene_void(BOOKS_VOID_LINE, 2, BOOKS_VOID_DUPLICATE));
    CHECK_EQ_U64(test, bankbook_line_of(scene_book(), 2)->void_reason, BOOKS_VOID_DUPLICATE);
    CHECK(test, scene_close_month("2026-10-01"));
    CHECK(test, monthend_month_closed(scene_months(), scene_day("2026-10-15")));
    CHECK(test, bankbook_month_closed(scene_book(), scene_day("2026-10-15")));
}

static void t_a_note_travels_on_the_first_member(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_member(BOOKS_MEMBER_REASON, 0)};
    scene_why other = scene_reason(BOOKS_REASON_OTHER);
    other.note = "gift card";
    CHECK(test, scene_open() && scene_match_world());
    CHECK_EQ_U64(test, scene_line(1, "2026-11-03", -1250, SCENE_KIND_FEE), 1);
    CHECK_EQ_U64(test, direct_match(members, 2, &other)->refusal, 0);
    CHECK_EQ_U64(test, direct_answer()->reopens, 0);
    CHECK_EQ_U64(test, direct_answer()->item, 0);
}

CTEST_SUITE("planner_world", {"the_scene_builds_what_the_planner_reads", t_the_scene_builds_what_the_planner_reads},
            {"a_note_travels_on_the_first_member", t_a_note_travels_on_the_first_member})
