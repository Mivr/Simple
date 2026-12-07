#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

static const char k_reason[] = "Account opened late, checked by hand";
static const char k_full[] = "Forty-eight bytes of reasons, typed by a person.";

static int32_t october(void) {
    return world_month("2026-10");
}

static uint8_t fresh(world_mark mark) {
    if (!monthend_bench_open()) return BENCH_ODD;
    return world_mark_outcome(&mark);
}

static uint8_t again(world_mark mark) {
    return world_mark_outcome(&mark);
}

static world_mark waiver_of(uint8_t item, uint8_t subject, uint8_t report, const char *note) {
    world_mark mark = world_waiver(october(), item, subject, note);
    mark.request.report = report;
    return mark;
}

static uint8_t fresh_waiver(uint8_t item, uint8_t subject, uint8_t report, const char *note) {
    return fresh(waiver_of(item, subject, report, note));
}

static uint8_t again_waiver(uint8_t item, uint8_t subject, uint8_t report, const char *note) {
    return again(waiver_of(item, subject, report, note));
}

static uint8_t fresh_mark(uint8_t item, uint8_t action, const char *note) {
    return fresh(world_confirm(october(), item, action, note));
}

static void t_a_confirmation_is_marked_and_held_live(ctest_t *test) {
    world_mark mark = world_confirm(october(), BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_CONFIRM, NULL);
    books_monthend_marked fact = world_marked(&mark);
    const monthend_mark_row *held;
    uint32_t length = 0;
    CHECK_EQ_U64(test, fresh(mark), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, monthend_bench_kind(0), BOOKS_MONTHEND_MARKED);
    CHECK_EQ_MEM(test, monthend_bench_payload(0, &length), sizeof fact, &fact, sizeof fact);
    held = world_held(october(), BOOKS_ITEM_PAPER_INVOICES_SCANNED, 0, 0);
    CHECK(test, held != NULL);
    CHECK_EQ_U64(test, held->person, WORLD_PERSON);
    CHECK_EQ_I64(test, held->decided_utc, mark.seconds);
    CHECK_EQ_U64(test, held->action, BOOKS_MARK_CONFIRM);
    CHECK_EQ_U64(test, bench_months()->n_marks, 1);
    CHECK(test, world_held(october(), BOOKS_ITEM_UNDOCUMENTED_REVIEWED, 0, 0) == NULL);
}

static void t_the_same_mark_again_gives_nothing_and_a_new_note_replaces_it(ctest_t *test) {
    world_mark mark = world_confirm(october(), BOOKS_ITEM_UNDOCUMENTED_REVIEWED, BOOKS_MARK_CONFIRM, "Looked");
    CHECK_EQ_U64(test, fresh(mark), BENCH_ACCEPTED);
    mark.request.call.ticket.person = WORLD_OTHER_PERSON;
    mark.seconds += 60;
    CHECK_EQ_U64(test, again(mark), BENCH_NOTHING);
    world_set_note(&mark, "Looked twice");
    CHECK_EQ_U64(test, again(mark), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_months()->n_marks, 1);
    CHECK_EQ_U64(test, world_held(october(), BOOKS_ITEM_UNDOCUMENTED_REVIEWED, 0, 0)->person, WORLD_OTHER_PERSON);
    CHECK_EQ_U64(test, again_waiver(BOOKS_ITEM_CASH, 0, 0, k_reason), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(BOOKS_ITEM_CASH, 0, 0, k_reason), BENCH_NOTHING);
    CHECK_EQ_U64(test, bench_months()->n_marks, 2);
}

static void t_waivers_per_subject_and_report_are_separate_marks(ctest_t *test) {
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_STATEMENTS, 0, 0, k_reason), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(BOOKS_ITEM_STATEMENTS, 3, 0, k_reason), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(BOOKS_ITEM_STATEMENTS, 16, 0, k_reason), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(BOOKS_ITEM_FISCAL, 2, 0, k_reason), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(BOOKS_ITEM_FISCAL, 2, 1, k_reason), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, again_waiver(BOOKS_ITEM_FISCAL, 8, 2, k_full), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_months()->n_marks, 6);
    CHECK(test, world_held(october(), BOOKS_ITEM_STATEMENTS, 0, 0) != NULL);
    CHECK(test, world_held(october(), BOOKS_ITEM_STATEMENTS, 3, 0) != NULL);
    CHECK(test, world_held(october(), BOOKS_ITEM_STATEMENTS, 4, 0) == NULL);
    CHECK(test, world_held(october(), BOOKS_ITEM_FISCAL, 2, 1) != NULL);
    CHECK(test, world_held(october(), BOOKS_ITEM_FISCAL, 2, 2) == NULL);
    CHECK(test, memcmp(world_held(october(), BOOKS_ITEM_FISCAL, 8, 2)->note, k_full, MONTHEND_NOTE_BYTES) == 0);
    CHECK(test, world_held(world_month("2026-09"), BOOKS_ITEM_STATEMENTS, 0, 0) == NULL);
}

static void t_a_withdraw_ends_the_live_mark_and_a_second_one_is_not_marked(ctest_t *test) {
    world_mark withdraw = world_confirm(october(), BOOKS_ITEM_FISCAL, BOOKS_MARK_WITHDRAW, NULL);
    withdraw.request.subject = 5;
    withdraw.request.report = BOOKS_REPORT_VAT;
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_FISCAL, 5, 2, k_reason), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, again(withdraw), BENCH_ACCEPTED);
    CHECK(test, world_held(october(), BOOKS_ITEM_FISCAL, 5, 2) == NULL);
    CHECK_EQ_U64(test, bench_months()->n_marks, 1);
    CHECK_EQ_U64(test, bench_months()->marks[0].action, BOOKS_MARK_WITHDRAW);
    CHECK_EQ_U64(test, again(withdraw), BOOKS_MONTHEND_REJECT_NOT_MARKED);
    CHECK_EQ_U64(test, again_waiver(BOOKS_ITEM_FISCAL, 5, 2, k_reason), BENCH_ACCEPTED);
    CHECK(test, world_held(october(), BOOKS_ITEM_FISCAL, 5, 2) != NULL);
    CHECK_EQ_U64(test, bench_months()->n_marks, 1);
}

static void t_a_withdraw_without_a_mark_is_not_marked(ctest_t *test) {
    world_mark withdraw = world_confirm(october(), BOOKS_ITEM_UNDOCUMENTED_REVIEWED, BOOKS_MARK_WITHDRAW, NULL);
    books_monthend_rejected rejected;
    uint32_t length = 0;
    CHECK_EQ_U64(test, fresh(withdraw), BOOKS_MONTHEND_REJECT_NOT_MARKED);
    CHECK_EQ_U64(test, monthend_bench_kind(0), BOOKS_MONTHEND_REJECTED);
    memcpy(&rejected, monthend_bench_payload(0, &length), sizeof rejected);
    CHECK_EQ_I64(test, rejected.month_day, october());
    CHECK_EQ_U64(test, rejected.request, BOOKS_REQUEST_MONTHEND_CONFIRM);
    CHECK_EQ_U64(test, rejected.item, BOOKS_ITEM_UNDOCUMENTED_REVIEWED);
    CHECK_EQ_U64(test, bench_months()->n_marks, 0);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 1);
    CHECK_EQ_U64(test, fresh_mark(BOOKS_ITEM_SHIFTS, BOOKS_MARK_WITHDRAW, NULL), BOOKS_MONTHEND_REJECT_NOT_MARKED);
}

static void t_items_and_actions_out_of_their_rules_are_bad_fields(ctest_t *test) {
    CHECK_EQ_U64(test, fresh_waiver(0, 0, 0, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(MONTHEND_ITEMS + 1, 0, 0, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_mark(BOOKS_ITEM_CASH, 0, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_mark(BOOKS_ITEM_CASH, 4, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_mark(BOOKS_ITEM_SHIFTS, BOOKS_MARK_CONFIRM, NULL), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_mark(BOOKS_ITEM_STATEMENTS, BOOKS_MARK_CONFIRM, NULL), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_PAPER_INVOICES_SCANNED, 0, 0, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_UNDOCUMENTED_REVIEWED, 0, 0, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_SHIFTS, 0, 0, k_reason), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, fresh_mark(BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_CONFIRM, NULL), BENCH_ACCEPTED);
}

static void t_subjects_and_reports_out_of_their_rules_are_bad_fields(ctest_t *test) {
    world_mark confirm = world_confirm(october(), BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_CONFIRM, NULL);
    confirm.request.subject = 1;
    CHECK_EQ_U64(test, fresh(confirm), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_INVOICES, 1, 0, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_STATEMENTS, 17, 0, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_FISCAL, 9, 0, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_FISCAL, 0, 1, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_STATEMENTS, 2, 1, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_FISCAL, 2, 3, k_reason), BOOKS_MONTHEND_REJECT_BAD_FIELD);
}

static void t_notes_out_of_their_rules_are_bad_fields(ctest_t *test) {
    world_mark mark = waiver_of(BOOKS_ITEM_CASH, 0, 0, k_reason);
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_CASH, 0, 0, NULL), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_mark(BOOKS_ITEM_CASH, BOOKS_MARK_WITHDRAW, "why"), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    mark.request.note[3] = (char)0xC3;
    mark.request.note[4] = (char)0x28;
    CHECK_EQ_U64(test, fresh(mark), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    mark = waiver_of(BOOKS_ITEM_CASH, 0, 0, k_reason);
    mark.request.note[2] = '\n';
    CHECK_EQ_U64(test, fresh(mark), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    mark = waiver_of(BOOKS_ITEM_CASH, 0, 0, "short");
    mark.request.note[20] = 'x';
    CHECK_EQ_U64(test, fresh(mark), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh_waiver(BOOKS_ITEM_CASH, 0, 0, "Касата е броена"), BENCH_ACCEPTED);
}

static void t_person_time_and_reserved_are_checked(ctest_t *test) {
    world_mark mark = waiver_of(BOOKS_ITEM_CASH, 0, 0, k_reason);
    mark.request.call.ticket.person = 0;
    CHECK_EQ_U64(test, fresh(mark), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    mark = waiver_of(BOOKS_ITEM_CASH, 0, 0, k_reason);
    mark.seconds = 0;
    CHECK_EQ_U64(test, fresh(mark), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    mark = waiver_of(BOOKS_ITEM_CASH, 0, 0, k_reason);
    mark.request.reserved[0] = 1;
    CHECK_EQ_U64(test, fresh(mark), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bench_direct_folds(), 1);
}

static void t_a_month_that_is_not_a_first_day_in_range_and_past_is_a_bad_month(ctest_t *test) {
    world_mark mark = waiver_of(BOOKS_ITEM_CASH, 0, 0, k_reason);
    mark.request.month_day = october() + 1;
    CHECK_EQ_U64(test, fresh(mark), BOOKS_MONTHEND_REJECT_BAD_MONTH);
    mark.request.month_day = BOOKS_DAY_MIN - 31;
    CHECK_EQ_U64(test, fresh(mark), BOOKS_MONTHEND_REJECT_BAD_MONTH);
    mark = waiver_of(BOOKS_ITEM_CASH, 0, 0, k_reason);
    mark.request.month_day = world_month("2026-12");
    CHECK_EQ_U64(test, fresh(mark), BOOKS_MONTHEND_REJECT_BAD_MONTH);
    mark.request.month_day = world_month("2026-11");
    CHECK_EQ_U64(test, fresh(mark), BENCH_ACCEPTED);
    mark = waiver_of(BOOKS_ITEM_CASH, 0, 0, k_reason);
    mark.request.month_day = world_month("2000-01");
    CHECK_EQ_U64(test, fresh(mark), BENCH_ACCEPTED);
}

static void t_a_closed_month_takes_only_the_package_mark(ctest_t *test) {
    world_mark sent = world_confirm(october(), BOOKS_ITEM_PACKAGE_SENT, BOOKS_MARK_CONFIRM, NULL);
    world_mark withdraw = world_confirm(october(), BOOKS_ITEM_CASH, BOOKS_MARK_WITHDRAW, NULL);
    CHECK_EQ_U64(test, fresh(sent), BOOKS_MONTHEND_REJECT_NOT_CLOSED);
    CHECK_EQ_U64(test, again_waiver(BOOKS_ITEM_CASH, 0, 0, k_reason), BENCH_ACCEPTED);
    CHECK(test, world_close_month(october()));
    CHECK_EQ_U64(test, again_waiver(BOOKS_ITEM_SHIFTS, 0, 0, k_reason), BOOKS_MONTHEND_REJECT_CLOSED);
    CHECK_EQ_U64(test, again(withdraw), BOOKS_MONTHEND_REJECT_CLOSED);
    CHECK_EQ_U64(test, again(sent), BENCH_ACCEPTED);
    CHECK(test, world_held(october(), BOOKS_ITEM_PACKAGE_SENT, 0, 0) != NULL);
    sent.request.action = BOOKS_MARK_WITHDRAW;
    CHECK_EQ_U64(test, again(sent), BENCH_ACCEPTED);
    CHECK(test, world_held(october(), BOOKS_ITEM_PACKAGE_SENT, 0, 0) == NULL);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 3);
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
