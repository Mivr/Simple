#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

static const char open_line[] =
    "1 | open | invoice unpaid | for invoice 31 | night - | amount 9.99 EUR | Invoice not paid | raised 2026-12-03 "
    "09:15\n";
static char expected[512];

static int64_t now_utc(void) {
    return view_bench_local("2026-12-05", 11, 2);
}

static bool open_two(void) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, 31, view_bench_local("2026-12-03", 9, 15),
                                                 "Invoice not paid");
    raise.amount_cents = 999;
    if (!view_bench_open() || view_bench_raise_one(&raise) != 1) return false;
    raise = view_bench_numbered(NOTIFY_KIND_PAYMENT_OVERDUE, 3, view_bench_local("2026-12-04", 8, 0), "Request 3 overdue");
    return view_bench_raise_one(&raise) == 2;
}

static const char *mark(uint32_t notification, uint8_t note_given) {
    notify_answered marked = view_bench_marked(NOTIFY_OUTCOME_CHANGED, notification, note_given);
    return view_bench_ok(&marked);
}

static const char *unchanged(uint32_t notification, uint8_t note_given) {
    notify_answered marked = view_bench_marked(NOTIFY_OUTCOME_UNCHANGED, notification, note_given);
    return view_bench_ok(&marked);
}

static const char *refused(uint8_t reason, uint32_t notification) {
    notify_answered refusal = view_bench_refusal(reason, notification);
    return view_bench_error(&refusal);
}

static void t_marking_done_without_a_note_submits_one_command(ctest_t *test) {
    CHECK(test, open_two());
    CHECK(test, view_bench_close(1, VB_ANA, now_utc(), NULL));
    CHECK_EQ_STR(test, mark(1, 0),
                 "Done: notification 1.\n"
                 "1 | done | invoice unpaid | for invoice 31 | night - | amount 9.99 EUR | Invoice not paid | raised "
                 "2026-12-03 09:15 | done by Ana Petrova 2026-12-05 11:02\n"
                 "1 open notification left.\n");
    CHECK_EQ_U64(test, alerts_open_count(notify_view_bench_list()), 1);
    CHECK(test, view_bench_close(2, VB_ANA, now_utc(), NULL));
    CHECK(test, strstr(mark(2, 0), "\n0 open notifications left.\n") != NULL);
}

static void t_a_long_note_goes_in_parts_and_is_shown_whole(ctest_t *test) {
    CHECK(test, open_two());
    CHECK(test, view_bench_close(1, VB_ANA, now_utc(), notify_view_bench_repeat("\xD1\x89", 80)));
    CHECK(test, strncmp(mark(1, 1), "Done: notification 1.\n", 22) == 0);
    CHECK_EQ_U64(test, alerts_note(notify_view_bench_list(), 1).len, 160);
    CHECK(test, strstr(view_bench_line(mark(1, 1), 1), " | note: \xD1\x89\xD1\x89\xD1\x89\xD1\x89") != NULL);
}

static void t_a_part_refused_mid_note_leaves_the_notification_done(ctest_t *test) {
    CHECK(test, open_two());
    CHECK(test, view_bench_close_incomplete(1, VB_ANA, now_utc(), 110));
    CHECK_EQ_STR(test, view_bench_line(mark(1, 1), 0), "Done: notification 1; the note was not saved completely.");
    CHECK(test, strstr(view_bench_line(mark(1, 1), 1), " | done by Ana Petrova 2026-12-05 11:02 | note incomplete") != NULL);
}

static void t_a_done_notification_answers_unchanged_and_submits_nothing(ctest_t *test) {
    CHECK(test, open_two());
    CHECK(test, view_bench_close(1, VB_BORIS, view_bench_local("2026-12-04", 18, 30), NULL));
    CHECK_EQ_STR(test, unchanged(1, 0),
                 "Unchanged: notification 1 was already done by Boris Kolev 2026-12-04 18:30.\n"
                 "1 | done | invoice unpaid | for invoice 31 | night - | amount 9.99 EUR | Invoice not paid | raised "
                 "2026-12-03 09:15 | done by Boris Kolev 2026-12-04 18:30\n"
                 "1 open notification left.\n");
    CHECK_EQ_STR(test, view_bench_line(unchanged(1, 1), 2), "The note was not saved: a done notification keeps what it has.");
}

static void t_a_command_that_produces_no_fact_answers_unchanged(ctest_t *test) {
    CHECK(test, open_two());
    strcpy(expected, "Unchanged: notification 1 was already done by person 0 1970-01-01 02:00.\n");
    strcat(expected, open_line);
    strcat(expected, "The note was not saved: a done notification keeps what it has.\n");
    strcat(expected, "2 open notifications left.\n");
    CHECK_EQ_STR(test, unchanged(1, 1), expected);
}

static void t_a_full_note_pool_refuses_with_the_room_left(ctest_t *test) {
    CHECK(test, open_two());
    CHECK_EQ_STR(test, refused(NOTIFY_REJECT_NOTES_FULL, 1),
                 "Refused: there is no room left for notes (131072 bytes free); mark it done without a note or with a "
                 "shorter one. Nothing changed.\n");
    CHECK_EQ_U64(test, alerts_open_count(notify_view_bench_list()), 2);
}

static void t_the_real_reactor_refuses_a_note_larger_than_the_room(ctest_t *test) {
    CHECK(test, open_two());
    CHECK_EQ_U64(test, view_bench_raise_many(820, view_bench_local("2026-12-01", 8, 0)), 822);
    for (uint32_t notification = 3; notification < 822; notification++) {
        CHECK(test, view_bench_close_reserving(notification, 160));
    }
    CHECK(test, view_bench_close_reserving(822, 21));
    CHECK_EQ_U64(test, alerts_note_room(notify_view_bench_list()), 11);
    CHECK_EQ_STR(test, refused(NOTIFY_REJECT_NOTES_FULL, 1),
                 "Refused: there is no room left for notes (11 bytes free); mark it done without a note or with a "
                 "shorter one. Nothing changed.\n");
    CHECK(test, view_bench_close(1, VB_ANA, now_utc(), "0123456789a"));
    CHECK(test, strncmp(mark(1, 1), "Done: notification 1.\n", 22) == 0);
    CHECK(test, view_bench_close(2, VB_ANA, now_utc(), NULL));
    CHECK(test, strncmp(mark(2, 0), "Done: notification 2.\n", 22) == 0);
}

static void t_other_rejections_give_their_code(ctest_t *test) {
    CHECK(test, open_two());
    CHECK_EQ_STR(test, refused(NOTIFY_REJECT_UNKNOWN, 1), "Refused: the change is not valid (reason 2); nothing changed.\n");
    CHECK_EQ_STR(test, refused(NOTIFY_REJECT_BAD_FIELD, 1), "Refused: the change is not valid (reason 1); nothing changed.\n");
    CHECK_EQ_STR(test, refused(NOTIFY_REJECT_BAD_FIELD, 0), "Refused: the change is not valid (reason 1); nothing changed.\n");
    CHECK_EQ_U64(test, alerts_open_count(notify_view_bench_list()), 2);
}

static void t_a_failed_submit_is_reported_as_not_marked(ctest_t *test) {
    CHECK(test, open_two());
    CHECK_EQ_STR(test, refused(0, 1), "Not marked: the change could not be recorded.\n");
    CHECK_EQ_U64(test, alerts_open_count(notify_view_bench_list()), 2);
    CHECK(test, view_bench_close(1, VB_ANA, now_utc(), "called the supplier"));
    CHECK_EQ_STR(test, view_bench_line(mark(1, 1), 0), "Done: notification 1.");
}

static void t_a_failed_note_part_submit_leaves_the_note_incomplete(ctest_t *test) {
    CHECK(test, open_two());
    CHECK(test, view_bench_close_incomplete(1, VB_ANA, now_utc(), 19));
    CHECK_EQ_STR(test, view_bench_line(mark(1, 1), 0), "Done: notification 1; the note was not saved completely.");
    CHECK_EQ_U64(test, alerts_note(notify_view_bench_list(), 1).len, 0);
}

CTEST_SUITE("notify_view_mark",
            {"marking_done_without_a_note_submits_one_command", t_marking_done_without_a_note_submits_one_command},
            {"a_long_note_goes_in_parts_and_is_shown_whole", t_a_long_note_goes_in_parts_and_is_shown_whole},
            {"a_part_refused_mid_note_leaves_the_notification_done",
             t_a_part_refused_mid_note_leaves_the_notification_done},
            {"a_done_notification_answers_unchanged_and_submits_nothing",
             t_a_done_notification_answers_unchanged_and_submits_nothing},
            {"a_command_that_produces_no_fact_answers_unchanged",
             t_a_command_that_produces_no_fact_answers_unchanged},
            {"a_full_note_pool_refuses_with_the_room_left", t_a_full_note_pool_refuses_with_the_room_left},
            {"the_real_reactor_refuses_a_note_larger_than_the_room",
             t_the_real_reactor_refuses_a_note_larger_than_the_room},
            {"other_rejections_give_their_code", t_other_rejections_give_their_code},
            {"a_failed_submit_is_reported_as_not_marked", t_a_failed_submit_is_reported_as_not_marked},
            {"a_failed_note_part_submit_leaves_the_note_incomplete",
             t_a_failed_note_part_submit_leaves_the_note_incomplete})
