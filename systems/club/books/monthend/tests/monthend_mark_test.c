#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthend/tests/mefx.h"

static monthend_slice_t g_slice;
static ev_t g_out[MEFX_FACTS_CAP];

static const char k_reason[] = "Account opened late, checked by hand";
static const char k_full[] = "Forty-eight bytes of reasons, typed by a person.";

static int32_t october(void) {
    return mefx_month("2026-10");
}

static uint8_t fresh(monthend_mark_t mark) {
    memset(&g_slice, 0, sizeof g_slice);
    return mefx_mark_outcome(&g_slice, &mark);
}

static uint8_t again(monthend_mark_t mark) {
    return mefx_mark_outcome(&g_slice, &mark);
}

static uint8_t fresh_waiver(uint8_t item, uint8_t subject, uint8_t report, const char *note) {
    monthend_mark_t mark = mefx_waiver(october(), item, subject, report, note);
    return fresh(mark);
}

static uint8_t again_waiver(uint8_t item, uint8_t subject, uint8_t report, const char *note) {
    monthend_mark_t mark = mefx_waiver(october(), item, subject, report, note);
    return again(mark);
}

static uint8_t fresh_mark(uint8_t item, uint8_t action, const char *note) {
    monthend_mark_t mark = mefx_mark(october(), item, action, note);
    return fresh(mark);
}

static monthend_mark_t waiver(uint8_t item) {
    return mefx_waiver(october(), item, 0, MONTHEND_REPORT_BOTH, k_reason);
}

static void t_a_confirmation_is_marked_and_held_live(ctest_t *test) {
    monthend_mark_t mark = mefx_mark(october(), MONTHEND_ITEM_PAPER_INVOICES_SCANNED, MONTHEND_CONFIRM, NULL);
    const monthend_mark_t *held;
    monthend_mark_t marked;
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(test, mefx_emitted(mefx_run(&g_slice, MONTHEND_MARK, &mark, sizeof mark, g_out), g_out, MONTHEND_MARKED));
    CHECK(test, ev_get(&g_out[0], &monthend_types[4], &marked, sizeof marked));
    CHECK_EQ_MEM(test, &marked, sizeof marked, &mark, sizeof mark);
    held = monthend_mark(&g_slice, october(), MONTHEND_ITEM_PAPER_INVOICES_SCANNED, 0, 0);
    CHECK(test, held != NULL);
    CHECK_EQ_MEM(test, held, sizeof *held, &mark, sizeof mark);
    CHECK_EQ_U64(test, g_slice.n_marks, 1);
    CHECK(test, monthend_mark(&g_slice, october(), MONTHEND_ITEM_UNDOCUMENTED_REVIEWED, 0, 0) == NULL);
}

static void t_the_same_mark_again_gives_nothing_and_a_new_note_replaces_it(ctest_t *test) {
    monthend_mark_t mark = mefx_mark(october(), MONTHEND_ITEM_UNDOCUMENTED_REVIEWED, MONTHEND_CONFIRM, "Looked");
    CHECK_EQ_U64(test, fresh(mark), MEFX_ACCEPTED);
    mark.person = MEFX_OTHER_PERSON;
    mark.decided_utc += 60;
    CHECK_EQ_U64(test, again(mark), MEFX_NOTHING);
    memcpy(mark.note, "Looked twice", sizeof "Looked twice");
    CHECK_EQ_U64(test, again(mark), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, g_slice.n_marks, 1);
    CHECK_EQ_U64(test, monthend_mark(&g_slice, october(), MONTHEND_ITEM_UNDOCUMENTED_REVIEWED, 0, 0)->person,
                 MEFX_OTHER_PERSON);
    CHECK_EQ_U64(test, again_waiver(MONTHEND_ITEM_CASH, 0, 0, k_reason), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(MONTHEND_ITEM_CASH, 0, 0, k_reason), MEFX_NOTHING);
    CHECK_EQ_U64(test, g_slice.n_marks, 2);
}

static void t_waivers_per_subject_and_report_are_separate_marks(ctest_t *test) {
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_STATEMENTS, 0, 0, k_reason), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(MONTHEND_ITEM_STATEMENTS, 3, 0, k_reason), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(MONTHEND_ITEM_STATEMENTS, 16, 0, k_reason), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(MONTHEND_ITEM_FISCAL, 2, 0, k_reason), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(MONTHEND_ITEM_FISCAL, 2, 1, k_reason), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(MONTHEND_ITEM_FISCAL, 8, 2, k_full), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, g_slice.n_marks, 6);
    CHECK(test, monthend_mark(&g_slice, october(), MONTHEND_ITEM_STATEMENTS, 0, 0) != NULL);
    CHECK(test, monthend_mark(&g_slice, october(), MONTHEND_ITEM_STATEMENTS, 3, 0) != NULL);
    CHECK(test, monthend_mark(&g_slice, october(), MONTHEND_ITEM_STATEMENTS, 4, 0) == NULL);
    CHECK(test, monthend_mark(&g_slice, october(), MONTHEND_ITEM_FISCAL, 2, 1) != NULL);
    CHECK(test, monthend_mark(&g_slice, october(), MONTHEND_ITEM_FISCAL, 2, 2) == NULL);
    CHECK(test, memcmp(monthend_mark(&g_slice, october(), MONTHEND_ITEM_FISCAL, 8, 2)->note, k_full,
                       MONTHEND_NOTE_BYTES) == 0);
    CHECK(test, monthend_mark(&g_slice, mefx_month("2026-09"), MONTHEND_ITEM_STATEMENTS, 0, 0) == NULL);
}

static void t_a_withdraw_ends_the_live_mark_and_a_second_one_is_not_marked(ctest_t *test) {
    monthend_mark_t withdraw = mefx_mark(october(), MONTHEND_ITEM_FISCAL, MONTHEND_WITHDRAW, NULL);
    withdraw.subject = 5;
    withdraw.report = MONTHEND_REPORT_VAT;
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_FISCAL, 5, 2, k_reason), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, again(withdraw), MEFX_ACCEPTED);
    CHECK(test, monthend_mark(&g_slice, october(), MONTHEND_ITEM_FISCAL, 5, 2) == NULL);
    CHECK_EQ_U64(test, g_slice.n_marks, 1);
    CHECK_EQ_U64(test, g_slice.marks[0].action, MONTHEND_WITHDRAW);
    CHECK(test, mefx_refused_with(mefx_run(&g_slice, MONTHEND_MARK, &withdraw, sizeof withdraw, g_out), g_out,
                                  MONTHEND_REJECT_NOT_MARKED));
    CHECK_EQ_U64(test, again_waiver(MONTHEND_ITEM_FISCAL, 5, 2, k_reason), MEFX_ACCEPTED);
    CHECK(test, monthend_mark(&g_slice, october(), MONTHEND_ITEM_FISCAL, 5, 2) != NULL);
    CHECK_EQ_U64(test, g_slice.n_marks, 1);
}

static void t_a_withdraw_without_a_mark_is_not_marked(ctest_t *test) {
    monthend_mark_t withdraw = mefx_mark(october(), MONTHEND_ITEM_UNDOCUMENTED_REVIEWED, MONTHEND_WITHDRAW, NULL);
    monthend_rejected_t rejected;
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(test, mefx_refused_with(mefx_run(&g_slice, MONTHEND_MARK, &withdraw, sizeof withdraw, g_out), g_out,
                                  MONTHEND_REJECT_NOT_MARKED));
    rejected = mefx_rejected(&g_out[0]);
    CHECK_EQ_I64(test, rejected.month_day, october());
    CHECK_EQ_U64(test, rejected.command, MONTHEND_MARK);
    CHECK_EQ_U64(test, rejected.item, MONTHEND_ITEM_UNDOCUMENTED_REVIEWED);
    CHECK_EQ_U64(test, g_slice.n_marks, 0);
    CHECK_EQ_U64(test, g_slice.n_rejected, 1);
    CHECK_EQ_U64(test, fresh_mark(MONTHEND_ITEM_SHIFTS, MONTHEND_WITHDRAW, NULL),
                 MONTHEND_REJECT_NOT_MARKED);
}

static void t_items_and_actions_out_of_their_rules_are_bad_fields(ctest_t *test) {
    CHECK_EQ_U64(test, fresh_waiver(0, 0, 0, k_reason), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEMS + 1, 0, 0, k_reason), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_mark(MONTHEND_ITEM_CASH, 0, k_reason), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_mark(MONTHEND_ITEM_CASH, 4, k_reason), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_mark(MONTHEND_ITEM_SHIFTS, MONTHEND_CONFIRM, NULL),
                 MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_mark(MONTHEND_ITEM_STATEMENTS, MONTHEND_CONFIRM, NULL),
                 MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_PAPER_INVOICES_SCANNED, 0, 0, k_reason), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_UNDOCUMENTED_REVIEWED, 0, 0, k_reason), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_SHIFTS, 0, 0, k_reason), MEFX_ACCEPTED);
    CHECK_EQ_U64(test, fresh_mark(MONTHEND_ITEM_PAPER_INVOICES_SCANNED, MONTHEND_CONFIRM, NULL),
                 MEFX_ACCEPTED);
}

static void t_subjects_and_reports_out_of_their_rules_are_bad_fields(ctest_t *test) {
    monthend_mark_t confirm = mefx_mark(october(), MONTHEND_ITEM_PAPER_INVOICES_SCANNED, MONTHEND_CONFIRM, NULL);
    confirm.subject = 1;
    CHECK_EQ_U64(test, fresh(confirm), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_INVOICES, 1, 0, k_reason),
                 MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_STATEMENTS, 17, 0, k_reason),
                 MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_FISCAL, 9, 0, k_reason),
                 MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_FISCAL, 0, 1, k_reason),
                 MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_STATEMENTS, 2, 1, k_reason),
                 MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_FISCAL, 2, 3, k_reason),
                 MONTHEND_REJECT_BAD_FIELD);
}

static void t_notes_out_of_their_rules_are_bad_fields(ctest_t *test) {
    monthend_mark_t mark = waiver(MONTHEND_ITEM_CASH);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_CASH, 0, 0, NULL), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_mark(MONTHEND_ITEM_CASH, MONTHEND_WITHDRAW, "why"),
                 MONTHEND_REJECT_BAD_FIELD);
    mark.note[3] = (char)0xC3;
    mark.note[4] = (char)0x28;
    CHECK_EQ_U64(test, fresh(mark), MONTHEND_REJECT_BAD_FIELD);
    mark = waiver(MONTHEND_ITEM_CASH);
    mark.note[2] = '\n';
    CHECK_EQ_U64(test, fresh(mark), MONTHEND_REJECT_BAD_FIELD);
    mark = mefx_waiver(october(), MONTHEND_ITEM_CASH, 0, 0, "short");
    mark.note[20] = 'x';
    CHECK_EQ_U64(test, fresh(mark), MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEM_CASH, 0, 0, "Касата е броена"), MEFX_ACCEPTED);
}

static void t_person_time_and_reserved_are_checked(ctest_t *test) {
    monthend_mark_t mark = waiver(MONTHEND_ITEM_CASH);
    mark.person = 0;
    CHECK_EQ_U64(test, fresh(mark), MONTHEND_REJECT_BAD_FIELD);
    mark = waiver(MONTHEND_ITEM_CASH);
    mark.decided_utc = 0;
    CHECK_EQ_U64(test, fresh(mark), MONTHEND_REJECT_BAD_FIELD);
    mark = waiver(MONTHEND_ITEM_CASH);
    mark.reserved2 = 1;
    CHECK_EQ_U64(test, fresh(mark), MONTHEND_REJECT_BAD_FIELD);
}

static void t_a_month_that_is_not_a_first_day_in_range_and_past_is_a_bad_month(ctest_t *test) {
    monthend_mark_t mark = waiver(MONTHEND_ITEM_CASH);
    mark.month_day = october() + 1;
    CHECK_EQ_U64(test, fresh(mark), MONTHEND_REJECT_BAD_MONTH);
    mark.month_day = MONTHEND_DAY_MIN - 31;
    CHECK_EQ_U64(test, fresh(mark), MONTHEND_REJECT_BAD_MONTH);
    mark = waiver(MONTHEND_ITEM_CASH);
    mark.month_day = mefx_month("2026-12");
    CHECK_EQ_U64(test, fresh(mark), MONTHEND_REJECT_BAD_MONTH);
    mark.month_day = mefx_month("2026-11");
    CHECK_EQ_U64(test, fresh(mark), MEFX_ACCEPTED);
    mark = waiver(MONTHEND_ITEM_CASH);
    mark.month_day = mefx_month("2000-01");
    CHECK_EQ_U64(test, fresh(mark), MEFX_ACCEPTED);
}

static void t_a_closed_month_takes_only_the_package_mark(ctest_t *test) {
    monthend_mark_t sent = mefx_mark(october(), MONTHEND_ITEM_PACKAGE_SENT, MONTHEND_CONFIRM, NULL);
    monthend_mark_t withdraw = mefx_mark(october(), MONTHEND_ITEM_CASH, MONTHEND_WITHDRAW, NULL);
    CHECK_EQ_U64(test, fresh(sent), MONTHEND_REJECT_NOT_CLOSED);
    CHECK_EQ_U64(test, again_waiver(MONTHEND_ITEM_CASH, 0, 0, k_reason), MEFX_ACCEPTED);
    CHECK(test, mefx_close_month(&g_slice, october()));
    CHECK_EQ_U64(test, again_waiver(MONTHEND_ITEM_SHIFTS, 0, 0, k_reason), MONTHEND_REJECT_CLOSED);
    CHECK_EQ_U64(test, again(withdraw), MONTHEND_REJECT_CLOSED);
    CHECK_EQ_U64(test, again(sent), MEFX_ACCEPTED);
    CHECK(test, monthend_mark(&g_slice, october(), MONTHEND_ITEM_PACKAGE_SENT, 0, 0) != NULL);
    sent.action = MONTHEND_WITHDRAW;
    CHECK_EQ_U64(test, again(sent), MEFX_ACCEPTED);
    CHECK(test, monthend_mark(&g_slice, october(), MONTHEND_ITEM_PACKAGE_SENT, 0, 0) == NULL);
    CHECK_EQ_U64(test, g_slice.n_rejected, 3);
}

CTEST_SUITE("monthend_mark",
    {"a_confirmation_is_marked_and_held_live", t_a_confirmation_is_marked_and_held_live},
    {"the_same_mark_again_gives_nothing_and_a_new_note_replaces_it",
     t_the_same_mark_again_gives_nothing_and_a_new_note_replaces_it},
    {"waivers_per_subject_and_report_are_separate_marks", t_waivers_per_subject_and_report_are_separate_marks},
    {"a_withdraw_ends_the_live_mark_and_a_second_one_is_not_marked",
     t_a_withdraw_ends_the_live_mark_and_a_second_one_is_not_marked},
    {"a_withdraw_without_a_mark_is_not_marked", t_a_withdraw_without_a_mark_is_not_marked},
    {"items_and_actions_out_of_their_rules_are_bad_fields", t_items_and_actions_out_of_their_rules_are_bad_fields},
    {"subjects_and_reports_out_of_their_rules_are_bad_fields",
     t_subjects_and_reports_out_of_their_rules_are_bad_fields},
    {"notes_out_of_their_rules_are_bad_fields", t_notes_out_of_their_rules_are_bad_fields},
    {"person_time_and_reserved_are_checked", t_person_time_and_reserved_are_checked},
    {"a_month_that_is_not_a_first_day_in_range_and_past_is_a_bad_month",
     t_a_month_that_is_not_a_first_day_in_range_and_past_is_a_bad_month},
    {"a_closed_month_takes_only_the_package_mark", t_a_closed_month_takes_only_the_package_mark})
