#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/requests/requests.h"
#include "tools/dump/old/tests/dumpfx.h"

static const char long_title[] = "A title that is long enough to need two parts of the text pool";

static dump_old_rc print_feedback(void) {
    dump_old_writer *writer = fx_writer();
    dump_old_feedback(writer);
    return dump_old_status(writer);
}

static void t_an_empty_feedback_book_dumps_its_counts_only(ctest_t *test) {
    dump_old_fx_reset();
    CHECK_EQ_I64(test, print_feedback(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line(0), "feedback.counts requests=0 comments=0 changes=0 rejected=0");
}

static void t_a_request_line_holds_every_stored_field(ctest_t *test) {
    dump_old_fx_reset();
    fx_request_open(1, 3, "Dark mode", "Please add a dark mode.");
    print_feedback();
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 2);
    CHECK_EQ_STR(test, fx_line(0),
                 "feedback.request id=1 kind=1 status=1 prev_status=0 author=3 changed_by=3 duplicate_of=0 "
                 "created=1796000001 changed=1796000001 edited=0 commented=0 comments=0 title_complete=1 "
                 "title=\"Dark mode\" body_complete=1 body=\"Please add a dark mode.\"");
}

static void t_requests_print_in_the_order_of_their_number(ctest_t *test) {
    dump_old_fx_reset();
    fx_request_open(1, 3, "First idea", "");
    fx_request_open(2, 4, "Second idea", "");
    fx_request_open(3, 3, "Third idea", "");
    print_feedback();
    CHECK_EQ_U64(test, fx_count("feedback.request "), 3);
    CHECK(test, fx_ordered("feedback.request id=1 ", "feedback.request id=2 "));
    CHECK(test, fx_ordered("feedback.request id=2 ", "feedback.request id=3 "));
    CHECK(test, fx_has("feedback.counts requests=3 comments=0 changes=0 rejected=0"));
}

static void t_a_status_change_moves_the_request_and_is_listed(ctest_t *test) {
    dump_old_fx_reset();
    fx_request_open(1, 3, "Dark mode", "");
    fx_request_status(1, REQUESTS_STATUS_NEW, REQUESTS_STATUS_PLANNED, "next month");
    print_feedback();
    CHECK(test, fx_count("feedback.request id=1 kind=1 status=3 prev_status=1 author=3 changed_by=7 ") == 1);
    CHECK(test, fx_has("feedback.change index=1 request=1 at=1796000200 by=7 from=1 status=3 duplicate_of=0 "
                       "edits=0 note=\"next month\""));
}

static void t_a_comment_is_listed_with_its_text(ctest_t *test) {
    dump_old_fx_reset();
    fx_request_open(1, 3, "Dark mode", "");
    fx_request_comment(1, 1, "Yes please");
    print_feedback();
    CHECK(test, fx_has("feedback.comment id=1 request=1 author=5 at=1796000300 complete=1 text=\"Yes please\""));
    CHECK(test, fx_has("feedback.counts requests=1 comments=1 changes=0 rejected=0"));
    CHECK_EQ_U64(test, fx_count("feedback.request id=1 kind=1 status=1 prev_status=0 author=3 changed_by=3 duplicate_of=0 "
                                "created=1796000001 changed=1796000001 edited=0 commented=1796000300 comments=1 "), 1);
}

static void t_a_retitled_request_keeps_one_history_entry(ctest_t *test) {
    dump_old_fx_reset();
    fx_request_open(1, 3, "Dark mode", "");
    fx_request_retitle(1, 3, "Night mode");
    print_feedback();
    CHECK(test, fx_has("feedback.change index=1 request=1 at=1796000100 by=3 from=0 status=0 duplicate_of=0 edits=1 note=\"\""));
    CHECK_EQ_U64(test, fx_count("feedback.request id=1 kind=1 status=1 prev_status=0 author=3 changed_by=3 duplicate_of=0 "
                                "created=1796000001 changed=1796000001 edited=1796000100 commented=0 comments=0 "
                                "title_complete=1 title=\"Night mode\" "), 1);
}

static void t_a_cut_title_prints_as_incomplete_and_empty(ctest_t *test) {
    dump_old_fx_reset();
    fx_cut_texts(true);
    fx_request_open(1, 3, long_title, "Body text");
    print_feedback();
    CHECK_EQ_U64(test, fx_count("feedback.request id=1 "), 1);
    CHECK(test, strstr(fx_line(0), " title_complete=0 title=\"\" ") != NULL);
    CHECK(test, strstr(fx_line(0), " body_complete=0 body=\"\"") != NULL);
}

static void t_a_rejected_fact_is_counted_not_listed(ctest_t *test) {
    dump_old_fx_reset();
    fx_feedback_rejected(0);
    fx_feedback_rejected(0);
    print_feedback();
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line(0), "feedback.counts requests=0 comments=0 changes=0 rejected=2");
}

static void t_a_missing_feedback_slice_fails_the_dump(ctest_t *test) {
    dump_old_fx_reset();
    fx_forget_slice(REQUESTS_SLICE_HISTORY);
    CHECK_EQ_I64(test, print_feedback(), DUMP_OLD_SLICE);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 0);
}

CTEST_SUITE("dump_old_feedback",
            {"an_empty_feedback_book_dumps_its_counts_only", t_an_empty_feedback_book_dumps_its_counts_only},
            {"a_request_line_holds_every_stored_field", t_a_request_line_holds_every_stored_field},
            {"requests_print_in_the_order_of_their_number", t_requests_print_in_the_order_of_their_number},
            {"a_status_change_moves_the_request_and_is_listed", t_a_status_change_moves_the_request_and_is_listed},
            {"a_comment_is_listed_with_its_text", t_a_comment_is_listed_with_its_text},
            {"a_retitled_request_keeps_one_history_entry", t_a_retitled_request_keeps_one_history_entry},
            {"a_cut_title_prints_as_incomplete_and_empty", t_a_cut_title_prints_as_incomplete_and_empty},
            {"a_rejected_fact_is_counted_not_listed", t_a_rejected_fact_is_counted_not_listed},
            {"a_missing_feedback_slice_fails_the_dump", t_a_missing_feedback_slice_fails_the_dump})
