#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/new/golden/notify_dump.h"
#include "tools/dump/new/tests/dumpkit.h"

static bool has_line(const char *line) {
    for (size_t index = 0; index < dumpkit_new_count(); index++) {
        if (strcmp(dumpkit_new_line(index), line) == 0) return true;
    }
    return false;
}

static bool dumped_notify(dump_new_report *report) {
    return dumpkit_prepare_notify() && dumpkit_dump_new(report) == DUMP_NEW_OK;
}

static void t_old_and_new_dumps_equal_for_notifications(ctest_t *test) {
    dump_new_report report;
    size_t difference;
    CHECK(test, dumped_notify(&report));
    difference = dumpkit_first_difference(golden_notify_dump, golden_notify_dump_len);
    if (difference != dumpkit_no_difference()) {
        CHECK_EQ_STR(test, dumpkit_new_line(difference), dumpkit_golden_line(golden_notify_dump, golden_notify_dump_len, difference));
    }
    CHECK_EQ_U64(test, dumpkit_new_count(), dumpkit_golden_count(golden_notify_dump, golden_notify_dump_len));
    CHECK_EQ_U64(test, dumpkit_initial_equal_count(), dumpkit_initial_count());
}

static void t_the_notify_records_are_pinned(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumped_notify(&report));
    CHECK_EQ_U64(test, dumpkit_count_prefix("notify.record "), 5);
    CHECK(test, has_line("notify.record id=2 kind=1539 state=2 raised=1796020787 done=1796003600 amount=4128 night=20787 done_by=1 "
                         "subject=33510000000000000000000000000000 title=\"Staffing\" note=\"\""));
    CHECK(test, has_line("notify.record id=5 kind=3585 state=2 raised=1796000000 done=1796003720 amount=4128 night=0 done_by=1 "
                         "subject=07000000000000000000000000000000 title=\"Invoice caf\\xc3\\xa9 unpaid\" note=\"Paid by transfer\""));
}

static void t_a_note_of_several_parts_is_printed_whole(ctest_t *test) {
    dump_new_report report;
    size_t found = 0;
    CHECK(test, dumped_notify(&report));
    for (size_t index = 0; index < dumpkit_new_count(); index++) {
        if (strncmp(dumpkit_new_line(index), "notify.record id=4 ", 19) != 0) continue;
        CHECK(test, strstr(dumpkit_new_line(index), "note=\"Called the supplier twice, caf\\xc3\\xa9 closed; ") != NULL);
        CHECK(test, strstr(dumpkit_new_line(index), "goes out on the first working day.\"") != NULL);
        found++;
    }
    CHECK_EQ_U64(test, found, 1);
}

static void t_the_counts_hold_open_rejected_and_ignored(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumped_notify(&report));
    CHECK(test, has_line("notify.counts records=5 open=2 rejected=2 ignored=2"));
}

static bool person_is_copied(size_t derived) {
    const char *copy = dumpkit_derived_line(derived) + strlen("front.person");
    for (size_t index = 0; index < dumpkit_new_count(); index++) {
        if (strncmp(dumpkit_new_line(index), "people.person", 13) == 0 &&
            strcmp(dumpkit_new_line(index) + strlen("people.person"), copy) == 0) {
            return true;
        }
    }
    return false;
}

static void t_the_front_copy_holds_the_owners_person_lines(ctest_t *test) {
    dump_new_report report;
    size_t copied = 0;
    CHECK(test, dumped_notify(&report));
    for (size_t index = 0; index < dumpkit_derived_count(); index++) {
        if (strncmp(dumpkit_derived_line(index), "front.person ", 13) != 0) continue;
        CHECK(test, person_is_copied(index));
        copied++;
    }
    CHECK_EQ_U64(test, copied, dumpkit_count_prefix("people.person "));
    CHECK_EQ_U64(test, copied, 4);
    CHECK(test, has_line("people.counts people=4 rejected=1"));
}

static void t_the_front_counts_are_printed_and_have_no_old_line(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumped_notify(&report));
    CHECK_EQ_U64(test, dumpkit_count_prefix("front.people_counts "), 1);
    CHECK(test, dump_new_has_no_old_line("front.people_counts people=4 rejected=0"));
    CHECK(test, dump_new_has_no_old_line("front.person id=1"));
    CHECK(test, !dump_new_has_no_old_line("notify.counts records=0"));
    CHECK(test, !dump_new_has_no_old_line("front.other"));
}

static void t_a_log_without_the_notify_family_prints_none_of_its_lines(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumpkit_prepare_notify());
    dumpkit_set_families(DUMP_NEW_VENUE);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_count_prefix("notify."), 0);
    CHECK_EQ_U64(test, dumpkit_count_prefix("front."), 0);
    dumpkit_set_families(DUMP_NEW_PHASE3);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_count_prefix("notify."), 0);
    CHECK_EQ_U64(test, dumpkit_count_prefix("front."), 0);
}

static void t_an_empty_log_prints_the_notify_counts_at_zero(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumpkit_prepare_empty());
    dumpkit_set_families(DUMP_NEW_NOTIFY);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_count_prefix("notify.record "), 0);
    CHECK(test, has_line("notify.counts records=0 open=0 rejected=0 ignored=0"));
    CHECK_EQ_U64(test, dumpkit_derived_count(), 1);
    CHECK_EQ_STR(test, dumpkit_derived_line(0), "front.people_counts people=0 rejected=0");
}

static void t_the_new_file_is_unchanged_after_a_notify_dump(ctest_t *test) {
    dump_new_report report;
    size_t before = 0;
    size_t after = 0;
    uint32_t checksum;
    CHECK(test, dumpkit_prepare_notify());
    checksum = dumpkit_new_checksum(&before);
    CHECK(test, before > 0);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_new_checksum(&after), checksum);
    CHECK_EQ_U64(test, after, before);
}

CTEST_SUITE("dump_new_notify",
            {"old_and_new_dumps_equal_for_notifications", t_old_and_new_dumps_equal_for_notifications},
            {"the_notify_records_are_pinned", t_the_notify_records_are_pinned},
            {"a_note_of_several_parts_is_printed_whole", t_a_note_of_several_parts_is_printed_whole},
            {"the_counts_hold_open_rejected_and_ignored", t_the_counts_hold_open_rejected_and_ignored},
            {"the_front_copy_holds_the_owners_person_lines", t_the_front_copy_holds_the_owners_person_lines},
            {"the_front_counts_are_printed_and_have_no_old_line", t_the_front_counts_are_printed_and_have_no_old_line},
            {"a_log_without_the_notify_family_prints_none_of_its_lines",
             t_a_log_without_the_notify_family_prints_none_of_its_lines},
            {"an_empty_log_prints_the_notify_counts_at_zero", t_an_empty_log_prints_the_notify_counts_at_zero},
            {"the_new_file_is_unchanged_after_a_notify_dump", t_the_new_file_is_unchanged_after_a_notify_dump})
