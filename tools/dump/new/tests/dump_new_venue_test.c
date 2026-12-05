#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/new/golden/venue_dump.h"
#include "tools/dump/new/tests/dumpkit.h"

static bool has_line(const char *line) {
    for (size_t index = 0; index < dumpkit_new_count(); index++) {
        if (strcmp(dumpkit_new_line(index), line) == 0) return true;
    }
    return false;
}

static bool dumped_venue(dump_new_report *report) {
    return dumpkit_prepare_venue() && dumpkit_dump_new(report) == DUMP_NEW_OK;
}

static void t_old_and_new_dumps_equal_for_feedback_shifts_and_contracts(ctest_t *test) {
    dump_new_report report;
    size_t difference;
    CHECK(test, dumped_venue(&report));
    difference = dumpkit_first_difference(golden_venue_dump, golden_venue_dump_len);
    if (difference != dumpkit_no_difference()) {
        CHECK_EQ_STR(test, dumpkit_new_line(difference), dumpkit_golden_line(golden_venue_dump, golden_venue_dump_len, difference));
    }
    CHECK_EQ_U64(test, dumpkit_new_count(), dumpkit_golden_count(golden_venue_dump, golden_venue_dump_len));
    CHECK_EQ_U64(test, dumpkit_initial_equal_count(), dumpkit_initial_count());
}

static void t_the_feedback_lines_are_pinned(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumped_venue(&report));
    CHECK_EQ_U64(test, dumpkit_count_prefix("feedback.request "), 4);
    CHECK_EQ_U64(test, dumpkit_count_prefix("feedback.comment "), 2);
    CHECK_EQ_U64(test, dumpkit_count_prefix("feedback.change "), 3);
    CHECK(test, has_line("feedback.comment id=1 request=2 author=5 at=1796000301 complete=1 text=\"Same here\""));
    CHECK(test, has_line("feedback.change index=2 request=1 at=1796000200 by=7 from=1 status=2 duplicate_of=0 edits=0 note=\"ok\""));
    CHECK(test, has_line("feedback.counts requests=4 comments=2 changes=3 rejected=1"));
}

static void t_the_cut_text_prints_incomplete_and_empty(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumped_venue(&report));
    CHECK(test, dumpkit_count_prefix("feedback.request id=4 kind=2 status=1 prev_status=0 author=6 changed_by=6 duplicate_of=0 ") == 1);
    CHECK(test, has_line("feedback.request id=4 kind=2 status=1 prev_status=0 author=6 changed_by=6 duplicate_of=0 "
                         "created=1796000004 changed=1796000004 edited=0 commented=0 comments=0 title_complete=1 title=\"Cut\" "
                         "body_complete=0 body=\"\""));
}

static void t_the_shifts_lines_are_pinned(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumped_venue(&report));
    CHECK_EQ_U64(test, dumpkit_count_prefix("shifts.position "), 2);
    CHECK_EQ_U64(test, dumpkit_count_prefix("shifts.defaults "), 2);
    CHECK_EQ_U64(test, dumpkit_count_prefix("shifts.line "), 5);
    CHECK_EQ_U64(test, dumpkit_count_prefix("shifts.event "), 3);
    CHECK_EQ_U64(test, dumpkit_count_prefix("shifts.row "), 8);
    CHECK_EQ_U64(test, dumpkit_count_prefix("shifts.note "), 2);
    CHECK(test, has_line("shifts.position number=2 pay_cents=6500 name=\"door \\xc3\\xa9\""));
    CHECK(test, has_line("shifts.defaults series=a5000000000000000000000000000004 since=1796000000 lines=2 heads=4"));
    CHECK(test, has_line("shifts.counts events=3 series=2 notes=2 rejected=1 unapplied=0"));
}

static void t_the_contracts_lines_are_pinned(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumped_venue(&report));
    CHECK_EQ_U64(test, dumpkit_count_prefix("contracts.contract "), 2);
    CHECK_EQ_U64(test, dumpkit_count_prefix("contracts.role "), 2);
    CHECK_EQ_U64(test, dumpkit_count_prefix("contracts.approval "), 2);
    CHECK_EQ_U64(test, dumpkit_count_prefix("contracts.row "), 3);
    CHECK_EQ_U64(test, dumpkit_count_prefix("contracts.staged "), 1);
    CHECK(test, has_line("contracts.approval month=20819 person=1 shifts=1 minutes=450 hash=1311768467294920514 late=0 approved_on=20790"));
    CHECK(test, has_line("contracts.counts contracts=2 approvals=2 rows=3 rejected=1 approvals_made=2 staged=1 staging_month=20850"));
}

static void t_a_log_without_venue_families_prints_none_of_their_lines(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumpkit_prepare_venue());
    dumpkit_set_families(DUMP_NEW_PHASE3);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_count_prefix("feedback."), 0);
    CHECK_EQ_U64(test, dumpkit_count_prefix("shifts."), 0);
    CHECK_EQ_U64(test, dumpkit_count_prefix("contracts."), 0);
    CHECK_EQ_U64(test, dumpkit_derived_count(), 0);
}

static void t_an_empty_log_prints_the_venue_counts_at_zero(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumpkit_prepare_empty());
    dumpkit_set_families(DUMP_NEW_VENUE);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK(test, has_line("feedback.counts requests=0 comments=0 changes=0 rejected=0"));
    CHECK(test, has_line("shifts.counts events=0 series=0 notes=0 rejected=0 unapplied=0"));
    CHECK(test, has_line("contracts.counts contracts=0 approvals=0 rows=0 rejected=0 approvals_made=0 staged=0 staging_month=0"));
    CHECK_EQ_U64(test, dumpkit_derived_count(), 2);
    CHECK_EQ_STR(test, dumpkit_derived_line(0), "labour.counts raised=0 pending=0 raised_full=0 pending_full=0 ignored=0");
    CHECK_EQ_STR(test, dumpkit_derived_line(1), "money.venue_counts nights=0 devices=0 rejected=0");
}

static bool derived_lines_are_listed(void) {
    for (size_t index = 0; index < dumpkit_derived_count(); index++) {
        if (!dump_new_has_no_old_line(dumpkit_derived_line(index))) return false;
    }
    return dumpkit_derived_count() > 0;
}

static bool compared_lines_are_not_listed(void) {
    for (size_t index = 0; index < dumpkit_new_count(); index++) {
        if (dump_new_has_no_old_line(dumpkit_new_line(index))) return false;
    }
    return true;
}

static void t_only_lines_classed_without_an_old_line_are_left_out(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumped_venue(&report));
    CHECK(test, derived_lines_are_listed());
    CHECK(test, compared_lines_are_not_listed());
    CHECK(test, !dump_new_has_no_old_line("money.other x=1"));
    CHECK(test, !dump_new_has_no_old_line("labour.other"));
    CHECK(test, !dump_new_has_no_old_line("money.venue_counts_more x=1"));
    CHECK(test, !dump_new_has_no_old_line("labour.raise"));
    CHECK(test, dump_new_has_no_old_line("labour.raised kind=1"));
    CHECK(test, !dump_new_has_no_old_line(NULL));
}

CTEST_SUITE("dump_new_venue",
            {"old_and_new_dumps_equal_for_feedback_shifts_and_contracts",
             t_old_and_new_dumps_equal_for_feedback_shifts_and_contracts},
            {"the_feedback_lines_are_pinned", t_the_feedback_lines_are_pinned},
            {"the_cut_text_prints_incomplete_and_empty", t_the_cut_text_prints_incomplete_and_empty},
            {"the_shifts_lines_are_pinned", t_the_shifts_lines_are_pinned},
            {"the_contracts_lines_are_pinned", t_the_contracts_lines_are_pinned},
            {"a_log_without_venue_families_prints_none_of_their_lines", t_a_log_without_venue_families_prints_none_of_their_lines},
            {"only_lines_classed_without_an_old_line_are_left_out", t_only_lines_classed_without_an_old_line_are_left_out},
            {"an_empty_log_prints_the_venue_counts_at_zero", t_an_empty_log_prints_the_venue_counts_at_zero})
