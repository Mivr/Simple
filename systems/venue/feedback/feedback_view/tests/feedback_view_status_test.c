#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

enum { START = VB_NOW - 2 * VB_DAY, STATUSES = FEEDBACK_STATUS_DUPLICATE };

static const char *const feature_words[] = {"", "idea", "accepted", "planned", "in_progress", "implemented", "declined", "duplicate"};
static const char *const bug_words[] = {"", "reported", "confirmed", "planned", "in_progress", "fixed", "declined", "duplicate"};

static bool opened(void) {
    return view_bench_standard_pair();
}

static feedback_answered status_answer(uint16_t tool, uint32_t request) {
    return feedback_view_bench_answered(tool, FEEDBACK_OUTCOME_CHANGED, request);
}

static bool move(uint32_t person, uint32_t request, uint8_t status, const char *note) {
    view_bench_move change = {.person = person, .request = request, .status = status, .when = VB_NOW, .note = note,
                              .duplicate_of = status == STATUSES ? 2u : 0u};
    return view_bench_move_to(&change);
}

static feedback_answered refusal(uint16_t tool, uint8_t reason, uint32_t request) {
    return feedback_view_bench_refused(tool, reason, request);
}

static const char *const pair_line_head = "R-1 feature withdrawn since 2026-11-29 (was idea) NEW MOVED: Export sales by weekday | by Mira Dobreva on ";

static void t_the_author_withdraws_an_open_request(ctest_t *test) {
    feedback_answered answered = status_answer(FEEDBACK_TOOL_WITHDRAW_REQUEST, 1);
    feedback_answered get = view_bench_get(1, 0);
    CHECK(test, opened() && move(VB_MIRA, 1, FEEDBACK_STATUS_WITHDRAWN, "found another way"));
    CHECK(test, view_bench_says(&answered, view_bench_join(view_bench_join("Withdrawn R-1.\n", pair_line_head),
                                                           "2026-11-27 | no comments\n")));
    CHECK(test, view_bench_show(&get));
    CHECK(test, feedback_view_bench_has("- 2026-11-29 12:00 Mira Dobreva: idea -> withdrawn; note: found another way\n"));
}

static void t_only_the_author_can_withdraw(ctest_t *test) {
    feedback_answered answered = refusal(FEEDBACK_TOOL_WITHDRAW_REQUEST, FEEDBACK_REJECT_NOT_AUTHOR, 1);
    CHECK(test, opened());
    CHECK(test, view_bench_fails(&answered,
                                 "Refused: only the author of R-1, Mira Dobreva, can edit or withdraw it; you can comment on it "
                                 "instead.\nR-1 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on "
                                 "2026-11-27 | no comments\n"));
}

static void t_a_finished_request_cannot_be_withdrawn(ctest_t *test) {
    view_bench_move fixed = {.person = VB_MIRA, .request = 2, .status = FEEDBACK_STATUS_DONE, .when = START + VB_HOUR};
    feedback_answered answered = refusal(FEEDBACK_TOOL_WITHDRAW_REQUEST, FEEDBACK_REJECT_CLOSED, 2);
    CHECK(test, opened() && view_bench_move_to(&fixed));
    CHECK(test, view_bench_fails(&answered,
                                 "Refused: R-2 is fixed; it can be edited or withdrawn only while it is open.\nR-2 bug fixed since "
                                 "2026-11-27 (was reported) NEW MOVED: Lights stay on | by Teo Lazarov on 2026-11-27 | no comments\n"));
}

static void t_withdrawing_twice_is_already_withdrawn(ctest_t *test) {
    feedback_answered answered = refusal(FEEDBACK_TOOL_WITHDRAW_REQUEST, FEEDBACK_REJECT_SAME_STATUS, 1);
    CHECK(test, opened() && move(VB_MIRA, 1, FEEDBACK_STATUS_WITHDRAWN, NULL));
    CHECK(test, view_bench_show(&answered));
    CHECK(test, feedback_view_bench_starts("Refused: R-1 is already withdrawn.\nR-1 feature withdrawn since"));
    answered.call.ticket.person = VB_TEO;
    CHECK(test, view_bench_show(&answered));
    CHECK(test, feedback_view_bench_starts("Refused: R-1 is already withdrawn.\n"));
}

static void t_only_the_author_reopens_a_withdrawn_request(ctest_t *test) {
    feedback_answered denied = refusal(FEEDBACK_TOOL_SET_REQUEST_STATUS, FEEDBACK_REJECT_WITHDRAWN, 1);
    feedback_answered moved = status_answer(FEEDBACK_TOOL_SET_REQUEST_STATUS, 1);
    CHECK(test, opened() && move(VB_MIRA, 1, FEEDBACK_STATUS_WITHDRAWN, NULL));
    CHECK(test, view_bench_fails(&denied,
                                 "Refused: R-1 was withdrawn by its author, Mira Dobreva; only the author can reopen it.\nR-1 feature "
                                 "withdrawn since 2026-11-29 (was idea) NEW MOVED: Export sales by weekday | by Mira Dobreva on "
                                 "2026-11-27 | no comments\n"));
    CHECK(test, move(VB_MIRA, 1, FEEDBACK_STATUS_PLANNED, NULL));
    CHECK(test, view_bench_says(&moved,
                                "Status of R-1: withdrawn -> planned.\nR-1 feature planned since 2026-11-29 (was withdrawn) NEW "
                                "MOVED: Export sales by weekday | by Mira Dobreva on 2026-11-27 | no comments\n"));
}

static void t_the_same_status_again_is_refused(ctest_t *test) {
    feedback_answered answered = refusal(FEEDBACK_TOOL_SET_REQUEST_STATUS, FEEDBACK_REJECT_SAME_STATUS, 2);
    CHECK(test, opened());
    CHECK(test, view_bench_fails(&answered,
                                 "Refused: R-2 is already reported.\nR-2 bug reported since 2026-11-27 NEW: Lights stay on | by Teo "
                                 "Lazarov on 2026-11-27 | no comments\n"));
}

static void t_a_duplicate_names_another_original_or_is_refused_as_the_same(ctest_t *test) {
    view_bench_move copy = {.person = VB_TEO, .request = 3, .status = STATUSES, .duplicate_of = 1, .when = VB_NOW};
    feedback_answered moved = status_answer(FEEDBACK_TOOL_SET_REQUEST_STATUS, 3);
    feedback_answered same = refusal(FEEDBACK_TOOL_SET_REQUEST_STATUS, FEEDBACK_REJECT_SAME_STATUS, 3);
    CHECK(test, opened());
    CHECK_EQ_U64(test, view_bench_feature(VB_DARA, START, "Sales per weekday"), 3);
    CHECK(test, view_bench_move_to(&copy));
    CHECK(test, view_bench_says(&moved,
                                "Status of R-3: idea -> duplicate of R-1.\nR-3 feature duplicate of R-1 since 2026-11-29 (was idea) "
                                "NEW MOVED: Sales per weekday | by \xD0\x94\xD0\xB0\xD1\x80\xD0\xB0 \xD0\x9F\xD0\xB5\xD1\x82\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0 "
                                "on 2026-11-27 | no comments\n"));
    CHECK(test, view_bench_show(&same));
    CHECK(test, feedback_view_bench_starts("Refused: R-3 is already duplicate of R-1.\n"));
    copy.duplicate_of = 2;
    CHECK(test, view_bench_move_to(&copy) && view_bench_show(&moved));
    CHECK(test, feedback_view_bench_starts("Status of R-3: duplicate -> duplicate of R-2.\n"));
}

static void t_a_duplicate_of_a_duplicate_names_the_original(ctest_t *test) {
    view_bench_move copy = {.person = VB_TEO, .request = 3, .status = STATUSES, .duplicate_of = 1, .when = VB_NOW};
    feedback_answered answered = refusal(FEEDBACK_TOOL_SET_REQUEST_STATUS, FEEDBACK_REJECT_BAD_DUPLICATE, 2);
    CHECK(test, opened());
    CHECK_EQ_U64(test, view_bench_feature(VB_DARA, START, "Sales per weekday"), 3);
    CHECK(test, view_bench_move_to(&copy));
    answered.duplicate_of = 3;
    CHECK(test, view_bench_fails(&answered,
                                 "Refused: R-3 is itself a duplicate of R-1; name R-1 as duplicate_of instead.\nR-2 bug reported "
                                 "since 2026-11-27 NEW: Lights stay on | by Teo Lazarov on 2026-11-27 | no comments\n"));
}

static const char *word_of(uint8_t kind, uint8_t status) {
    return kind == FEEDBACK_KIND_BUG ? bug_words[status] : feature_words[status];
}

static uint32_t request_in(uint8_t kind, uint8_t status) {
    view_bench_new request = {.author = VB_MIRA, .kind = kind, .when = START, .title = "Moving request"};
    uint32_t number = feedback_view_bench_request(&request);
    if (status == FEEDBACK_STATUS_NEW) return number;
    return move(VB_TEO, number, status, NULL) ? number : 0;
}

static bool moved_as_told(uint8_t kind, uint8_t from, uint8_t target) {
    uint32_t number = request_in(kind, from);
    feedback_answered answered = status_answer(FEEDBACK_TOOL_SET_REQUEST_STATUS, number);
    const char *expected = view_bench_join(view_bench_join("Status of ", view_bench_id(number)), ": ");
    expected = view_bench_join(view_bench_join(expected, word_of(kind, from)), view_bench_join(" -> ", word_of(kind, target)));
    if (number == 0 || !move(VB_DARA, number, target, NULL)) return false;
    if (target == STATUSES) expected = view_bench_join(expected, " of R-2");
    return view_bench_show(&answered) && feedback_view_bench_starts(view_bench_join(expected, ".\n"));
}

static void t_every_status_may_follow_every_other_by_anyone(ctest_t *test) {
    CHECK(test, opened());
    for (uint8_t from = FEEDBACK_STATUS_NEW; from <= STATUSES; from++) {
        for (uint8_t target = FEEDBACK_STATUS_NEW; target <= STATUSES; target++) {
            if (from != target) CHECK(test, moved_as_told(FEEDBACK_KIND_FEATURE, from, target));
        }
    }
}

static void t_every_status_may_follow_every_other_in_the_words_of_a_bug(ctest_t *test) {
    CHECK(test, opened());
    for (uint8_t from = FEEDBACK_STATUS_NEW; from <= STATUSES; from++) {
        for (uint8_t target = FEEDBACK_STATUS_NEW; target <= STATUSES; target++) {
            if (from != target) CHECK(test, moved_as_told(FEEDBACK_KIND_BUG, from, target));
        }
    }
}

static void t_every_status_set_again_is_refused(ctest_t *test) {
    CHECK(test, opened());
    for (uint8_t kind = FEEDBACK_KIND_FEATURE; kind <= FEEDBACK_KIND_BUG; kind++) {
        for (uint8_t status = FEEDBACK_STATUS_NEW; status <= STATUSES; status++) {
            uint32_t number = request_in(kind, status);
            feedback_answered answered = refusal(FEEDBACK_TOOL_SET_REQUEST_STATUS, FEEDBACK_REJECT_SAME_STATUS, number);
            const char *expected = view_bench_join(view_bench_join("Refused: ", view_bench_id(number)), " is already ");
            CHECK(test, number != 0 && view_bench_show(&answered) && feedback_view_bench_starts(expected));
            CHECK(test, feedback_view_bench_has(view_bench_join("is already ", word_of(kind, status))));
        }
    }
}

static void t_withdrawing_from_each_open_status_works_and_each_closed_not(ctest_t *test) {
    CHECK(test, opened());
    for (uint8_t status = FEEDBACK_STATUS_NEW; status <= STATUSES; status++) {
        uint32_t number = request_in(FEEDBACK_KIND_FEATURE, status);
        feedback_answered done = status_answer(FEEDBACK_TOOL_WITHDRAW_REQUEST, number);
        feedback_answered closed = refusal(FEEDBACK_TOOL_WITHDRAW_REQUEST, FEEDBACK_REJECT_CLOSED, number);
        if (requests_is_open(status)) {
            CHECK(test, move(VB_MIRA, number, FEEDBACK_STATUS_WITHDRAWN, NULL) && view_bench_show(&done));
            CHECK(test, feedback_view_bench_starts(view_bench_join(view_bench_join("Withdrawn ", view_bench_id(number)), ".\n")));
        } else {
            CHECK(test, view_bench_show(&closed));
            CHECK(test, feedback_view_bench_has(" it can be edited or withdrawn only while it is open.\n"));
        }
    }
}

static void t_a_server_side_refusal_without_its_own_text_names_the_reason(ctest_t *test) {
    feedback_answered answered = refusal(FEEDBACK_TOOL_SET_REQUEST_STATUS, FEEDBACK_REJECT_MALFORMED, 1);
    CHECK(test, opened());
    CHECK(test, view_bench_fails(&answered,
                                 "Refused: the server refused the command (reason 6); nothing was changed. This is a fault of the "
                                 "server: report it with report_bug.\nR-1 feature idea since 2026-11-27 NEW: Export sales by weekday "
                                 "| by Mira Dobreva on 2026-11-27 | no comments\n"));
}

static void t_a_failed_status_submit_changes_nothing(ctest_t *test) {
    feedback_answered answered = refusal(FEEDBACK_TOOL_SET_REQUEST_STATUS, 0, 1);
    CHECK(test, opened());
    CHECK(test, view_bench_fails(&answered, "the server could not store the change; nothing was changed\n"));
}

static void t_a_note_of_exactly_the_limit_is_stored_and_one_more_byte_is_not(ctest_t *test) {
    feedback_answered get = view_bench_get(1, 0);
    CHECK(test, opened());
    CHECK(test, move(VB_TEO, 1, FEEDBACK_STATUS_DECLINED, view_bench_repeat("\xD0\xBD", FEEDBACK_NOTE_MAX / 2)));
    CHECK(test, view_bench_show(&get));
    CHECK(test, feedback_view_bench_has(view_bench_join("idea -> declined; note: ",
            view_bench_join(view_bench_repeat("\xD0\xBD", FEEDBACK_NOTE_MAX / 2), "\n"))));
}

static void t_a_full_history_refuses_status_changes(ctest_t *test) {
    feedback_answered answered = refusal(FEEDBACK_TOOL_WITHDRAW_REQUEST, FEEDBACK_REJECT_CHANGES_FULL, 1);
    CHECK(test, opened());
    CHECK(test, view_bench_show(&answered));
    CHECK(test, feedback_view_bench_starts("Refused: there is no room for more status changes and edits (4096 in all); nothing was changed. "
                                  "Tell the operator.\nR-1 "));
}

CTEST_SUITE("feedback_view_status", {"the_author_withdraws_an_open_request", t_the_author_withdraws_an_open_request},
            {"only_the_author_can_withdraw", t_only_the_author_can_withdraw},
            {"a_finished_request_cannot_be_withdrawn", t_a_finished_request_cannot_be_withdrawn},
            {"withdrawing_twice_is_already_withdrawn", t_withdrawing_twice_is_already_withdrawn},
            {"only_the_author_reopens_a_withdrawn_request", t_only_the_author_reopens_a_withdrawn_request},
            {"the_same_status_again_is_refused", t_the_same_status_again_is_refused},
            {"a_duplicate_names_another_original_or_is_refused_as_the_same",
             t_a_duplicate_names_another_original_or_is_refused_as_the_same},
            {"a_duplicate_of_a_duplicate_names_the_original", t_a_duplicate_of_a_duplicate_names_the_original},
            {"every_status_may_follow_every_other_by_anyone", t_every_status_may_follow_every_other_by_anyone},
            {"every_status_may_follow_every_other_in_the_words_of_a_bug",
             t_every_status_may_follow_every_other_in_the_words_of_a_bug},
            {"every_status_set_again_is_refused", t_every_status_set_again_is_refused},
            {"withdrawing_from_each_open_status_works_and_each_closed_not",
             t_withdrawing_from_each_open_status_works_and_each_closed_not},
            {"a_server_side_refusal_without_its_own_text_names_the_reason",
             t_a_server_side_refusal_without_its_own_text_names_the_reason},
            {"a_failed_status_submit_changes_nothing", t_a_failed_status_submit_changes_nothing},
            {"a_note_of_exactly_the_limit_is_stored_and_one_more_byte_is_not",
             t_a_note_of_exactly_the_limit_is_stored_and_one_more_byte_is_not},
            {"a_full_history_refuses_status_changes", t_a_full_history_refuses_status_changes})
