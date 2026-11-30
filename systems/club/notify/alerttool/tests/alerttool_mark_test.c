#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerttool/tests/atfx.h"

static const char mark_one[] = "{\"notification_id\":1}";
static const char mark_one_noted[] = "{\"notification_id\":1,\"note\":\"called the supplier\"}";
static const char open_line[] =
    "1 | open | invoice unpaid | for invoice 31 | night - | amount 9.99 EUR | Invoice not paid | raised 2026-12-03 "
    "09:15\n";
static char g_args[512];
static char expected[512];

static bool open_two(void) {
    atfx_raise_t raise = atfx_numbered(NOTIFY_KIND_INVOICE_UNPAID, 31, atfx_local("2026-12-03", 9, 15),
                                       "Invoice not paid");
    raise.amount_cents = 999;
    if (!atfx_open(atfx_local("2026-12-05", 11, 2))) return false;
    if (atfx_raise(&raise) != 1) return false;
    raise = atfx_numbered(NOTIFY_KIND_PAYMENT_OVERDUE, 3, atfx_local("2026-12-04", 8, 0), "Request 3 overdue");
    return atfx_raise(&raise) == 2;
}

static const char *mark(const char *arguments) {
    return atfx_ok("mark_notification_done", arguments);
}

static const char *refused(const char *arguments) {
    return atfx_error("mark_notification_done", arguments);
}

static void t_marking_done_without_a_note_submits_one_command(ctest_t *t) {
    CHECK(t, open_two());
    CHECK_EQ_STR(t, mark(mark_one),
                 "Done: notification 1.\n"
                 "1 | done | invoice unpaid | for invoice 31 | night - | amount 9.99 EUR | Invoice not paid | raised "
                 "2026-12-03 09:15 | done by Ana Petrova 2026-12-05 11:02\n"
                 "1 open notification left.\n");
    CHECK_EQ_U64(t, atfx_submits(), 1);
    CHECK_EQ_U64(t, atfx_log_size(), 1);
    CHECK_EQ_U64(t, atfx_log_type(0), NOTIFY_DONE);
    CHECK_EQ_U64(t, notify_open_count(atfx_ctx()->alerts), 1);
    CHECK(t, strstr(mark("{\"notification_id\":2}"), "\n0 open notifications left.\n") != NULL);
}

static void t_a_long_note_goes_in_parts_and_is_shown_whole(ctest_t *t) {
    size_t at;
    CHECK(t, open_two());
    strcpy(g_args, "{\"notification_id\":1,\"note\":\"");
    for (at = 0; at < 80; at++) strcat(g_args, "щ");
    strcat(g_args, "\"}");
    CHECK(t, strncmp(mark(g_args), "Done: notification 1.\n", 22) == 0);
    CHECK_EQ_U64(t, atfx_submits(), 5);
    CHECK_EQ_U64(t, atfx_log_type(4), NOTIFY_NOTE_SET);
    CHECK(t, notify_note_complete(atfx_ctx()->notes, 1));
    CHECK_EQ_U64(t, notify_note(atfx_ctx()->notes, 1).len, 160);
    CHECK(t, strstr(atfx_line(mark(g_args), 1), " | note: щщщщ") != NULL);
}

static void t_a_part_refused_mid_note_leaves_the_notification_done(ctest_t *t) {
    CHECK(t, open_two());
    atfx_refuse_part(2);
    strcpy(g_args, "{\"notification_id\":1,\"note\":\"");
    strcat(g_args, "0123456789012345678901234567890123456789012345678901234567890123456789");
    strcat(g_args, "0123456789012345678901234567890123456789\"}");
    CHECK_EQ_STR(t, atfx_line(mark(g_args), 0), "Done: notification 1; the note was not saved completely.");
    CHECK_EQ_U64(t, atfx_submits(), 3);
    CHECK(t, strstr(atfx_line(mark(g_args), 1), " | done by Ana Petrova 2026-12-05 11:02 | note incomplete") != NULL);
    CHECK_EQ_U64(t, atfx_submits(), 3);
}

static void t_a_done_notification_answers_unchanged_and_submits_nothing(ctest_t *t) {
    CHECK(t, open_two());
    CHECK(t, atfx_close(1, ATFX_BORIS, atfx_local("2026-12-04", 18, 30), NULL));
    CHECK_EQ_STR(t, mark(mark_one),
                 "Unchanged: notification 1 was already done by Boris Kolev 2026-12-04 18:30.\n"
                 "1 | done | invoice unpaid | for invoice 31 | night - | amount 9.99 EUR | Invoice not paid | raised "
                 "2026-12-03 09:15 | done by Boris Kolev 2026-12-04 18:30\n"
                 "1 open notification left.\n");
    CHECK_EQ_STR(t, atfx_line(mark(mark_one_noted), 2),
                 "The note was not saved: a done notification keeps what it has.");
    CHECK_EQ_U64(t, atfx_submits(), 0);
}

static void t_a_command_that_produces_no_fact_answers_unchanged(ctest_t *t) {
    CHECK(t, open_two());
    atfx_forge_silence(NOTIFY_MARK_DONE);
    strcpy(expected, "Unchanged: notification 1 was already done by person 0 1970-01-01 02:00.\n");
    strcat(expected, open_line);
    strcat(expected, "The note was not saved: a done notification keeps what it has.\n");
    strcat(expected, "2 open notifications left.\n");
    CHECK_EQ_STR(t, mark(mark_one_noted), expected);
    CHECK_EQ_U64(t, atfx_submits(), 1);
}

static void t_a_full_note_pool_refuses_with_the_room_left(ctest_t *t) {
    CHECK(t, open_two());
    atfx_forge_rejection(NOTIFY_MARK_DONE, NOTIFY_REJECT_NOTES_FULL);
    CHECK_EQ_STR(t, refused(mark_one_noted),
                 "Refused: there is no room left for notes (131072 bytes free); mark it done without a note or with a "
                 "shorter one. Nothing changed.\n");
    CHECK_EQ_U64(t, notify_open_count(atfx_ctx()->alerts), 2);
}

static void t_the_real_reactor_refuses_a_note_larger_than_the_room(ctest_t *t) {
    uint32_t last;
    size_t at;
    CHECK(t, open_two());
    last = atfx_raise_many(820, atfx_local("2026-12-01", 8, 0));
    CHECK_EQ_U64(t, last, 822);
    for (at = 3; at < 822; at++) CHECK(t, atfx_close_reserving((uint32_t)at, 160));
    CHECK(t, atfx_close_reserving(822, 21));
    CHECK_EQ_U64(t, notify_note_room(atfx_ctx()->notes), 11);
    CHECK_EQ_STR(t, refused("{\"notification_id\":1,\"note\":\"0123456789ab\"}"),
                 "Refused: there is no room left for notes (11 bytes free); mark it done without a note or with a "
                 "shorter one. Nothing changed.\n");
    CHECK_EQ_U64(t, atfx_log_type(0), NOTIFY_REJECTED);
    CHECK(t, strncmp(mark("{\"notification_id\":1,\"note\":\"0123456789a\"}"), "Done: notification 1.\n", 22) == 0);
    CHECK(t, strncmp(mark("{\"notification_id\":2}"), "Done: notification 2.\n", 22) == 0);
}

static void t_other_rejections_give_their_code(ctest_t *t) {
    CHECK(t, open_two());
    atfx_forge_rejection(NOTIFY_MARK_DONE, NOTIFY_REJECT_UNKNOWN);
    CHECK_EQ_STR(t, refused(mark_one), "Refused: the change is not valid (reason 2); nothing changed.\n");
    atfx_forge_rejection(0, 0);
    atfx_set_caller(0);
    CHECK_EQ_STR(t, refused(mark_one), "Refused: the change is not valid (reason 1); nothing changed.\n");
    atfx_set_caller(ATFX_ANA);
    atfx_set_now(0);
    CHECK_EQ_STR(t, refused(mark_one), "Refused: the change is not valid (reason 1); nothing changed.\n");
    CHECK_EQ_U64(t, notify_open_count(atfx_ctx()->alerts), 2);
}

static void t_a_failed_submit_is_reported_as_not_marked(ctest_t *t) {
    CHECK(t, open_two());
    atfx_fail_submit(1);
    CHECK_EQ_STR(t, refused(mark_one_noted), "Not marked: the change could not be recorded.\n");
    CHECK_EQ_U64(t, atfx_log_size(), 0);
    CHECK_EQ_U64(t, notify_open_count(atfx_ctx()->alerts), 2);
    CHECK_EQ_STR(t, atfx_line(mark(mark_one_noted), 0), "Done: notification 1.");
}

static void t_a_failed_note_part_submit_leaves_the_note_incomplete(ctest_t *t) {
    CHECK(t, open_two());
    atfx_fail_submit(2);
    CHECK_EQ_STR(t, atfx_line(mark(mark_one_noted), 0), "Done: notification 1; the note was not saved completely.");
    CHECK(t, !notify_note_complete(atfx_ctx()->notes, 1));
}

CTEST_SUITE("alerttool_mark",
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
