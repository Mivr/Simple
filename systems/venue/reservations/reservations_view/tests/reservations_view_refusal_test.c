#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

typedef struct refusal_line {
    uint8_t reason;
    const char *line;
} refusal_line;

static const refusal_line lines[] = {
    {RESERVATIONS_REJECT_FULL, "Refused: the reservation store is full.\n"},
    {RESERVATIONS_REJECT_CHANGES_FULL, "Refused: too many changes are waiting for the website.\n"},
    {RESERVATIONS_REJECT_TEXTS_FULL, "Refused: no room left for texts.\n"},
    {RESERVATIONS_REJECT_BAD_FIELD, "Refused: the change is not valid (code 4).\n"},
    {RESERVATIONS_REJECT_BAD_PARTY, "Refused: party size must be 2 to 6.\n"},
    {RESERVATIONS_REJECT_BAD_ARRIVAL, "Refused: arrival must be between 00:00 and 23:59.\n"},
    {RESERVATIONS_REJECT_BAD_TABLE, "Refused: the table id is not valid.\n"},
    {RESERVATIONS_REJECT_NO_EVENT, "Refused: the event is not in the calendar.\n"},
    {RESERVATIONS_REJECT_EVENT_ENDED, "Refused: the event has ended.\n"},
    {RESERVATIONS_REJECT_NOT_ACTIVE, "Refused: the reservation is cancelled.\n"},
    {RESERVATIONS_REJECT_NOT_CANCELLED, "Refused: the reservation is not cancelled.\n"},
    {RESERVATIONS_REJECT_BAD_TEXT, "Refused: the change is not valid (code 14).\n"},
    {RESERVATIONS_REJECT_TEXT_ORDER, "Refused: the change is not valid (code 15).\n"},
    {RESERVATIONS_REJECT_NOT_WAITING, "Refused: the change is not valid (code 16).\n"},
    {RESERVATIONS_REJECT_NOT_READY, "Refused: the change is not valid (code 17).\n"},
};

static const char *const words[] = {"guest name", "phone", "email", "notes", "reason"};

static bool shows(uint16_t tool, uint8_t reason, uint8_t field) {
    reservations_answered answered = view_bench_refused(tool, 1, reason);
    bool is_error = false;
    answered.field = field;
    return view_bench_shows(&answered, &is_error) && is_error;
}

static void t_every_refusal_reason_has_its_old_line(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        CHECK(test, shows(RESERVATIONS_TOOL_UPDATE, lines[index].reason, 0));
        CHECK(test, view_bench_starts(lines[index].line));
        CHECK(test, view_bench_has("\nReservation 2b7e1516-28ae-4d2a-9f15-88094f3c4a01: in sync.\n"));
    }
}

static void t_a_refused_booking_shows_the_line_only(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        CHECK(test, shows(RESERVATIONS_TOOL_BOOK, lines[index].reason, 0));
        CHECK_EQ_STR(test, view_bench_text(), lines[index].line);
    }
}

static void t_a_refused_text_part_names_the_field_and_the_code(ctest_t *test) {
    char expected[256];
    CHECK(test, reserve_view_bench_seed_pair());
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        (void)strcpy(expected, "Refused: the ");
        (void)strcat(expected, words[field - 1]);
        (void)strcat(expected, " could not be stored (code 3); the change will not be sent.\n"
                               "Reservation 2b7e1516-28ae-4d2a-9f15-88094f3c4a01: in sync.\n");
        CHECK(test, shows(RESERVATIONS_TOOL_CANCEL, RESERVATIONS_REJECT_TEXTS_FULL, field));
        CHECK(test, view_bench_starts(expected));
    }
    CHECK(test, shows(RESERVATIONS_TOOL_CANCEL, RESERVATIONS_REJECT_BAD_TEXT, RESERVATIONS_FIELD_EMAIL));
    CHECK(test, view_bench_starts("Refused: the email could not be stored (code 14); the change will not be sent.\n"));
}

static void t_a_text_refusal_without_a_field_keeps_the_plain_line(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, shows(RESERVATIONS_TOOL_UPDATE, RESERVATIONS_REJECT_TEXTS_FULL, 0));
    CHECK(test, view_bench_starts("Refused: no room left for texts.\n"));
}

static void t_a_taken_table_without_a_table_names_the_current_one(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, shows(RESERVATIONS_TOOL_UPDATE, RESERVATIONS_REJECT_TABLE_TAKEN, 0));
    CHECK(test, view_bench_starts("Refused: table booth-1 is taken at this event.\n"));
    CHECK(test, shows(RESERVATIONS_TOOL_BOOK, RESERVATIONS_REJECT_TABLE_TAKEN, 0));
    CHECK(test, view_bench_has("Refused: table booth-1 is taken at this event.\n"));
}

static void t_a_refusal_for_a_reservation_not_held_has_no_block(ctest_t *test) {
    reservations_answered answered = view_bench_refused(RESERVATIONS_TOOL_CANCEL, 90, RESERVATIONS_REJECT_NOT_ACTIVE);
    bool is_error = false;
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, view_bench_shows(&answered, &is_error));
    CHECK(test, is_error);
    CHECK_EQ_STR(test, view_bench_text(), "Refused: the reservation is cancelled.\n");
}

static void t_arguments_that_failed_are_written_as_the_tail_and_a_line_end(ctest_t *test) {
    reservations_answered answered = reserve_view_bench_answered(RESERVATIONS_TOOL_UPDATE, RESERVATIONS_OUTCOME_BAD_ARGUMENTS, 0);
    view_bench_reply reply = {.is_error = true, .text = "table: 1 to 16 bytes\n"};
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, reserve_view_bench_reply_is(&answered, "table: 1 to 16 bytes", &reply));
    reply.text = "\n";
    CHECK(test, reserve_view_bench_reply_is(&answered, "", &reply));
}

CTEST_SUITE("reservations_view_refusal",
            {"every_refusal_reason_has_its_old_line", t_every_refusal_reason_has_its_old_line},
            {"a_refused_booking_shows_the_line_only", t_a_refused_booking_shows_the_line_only},
            {"a_refused_text_part_names_the_field_and_the_code", t_a_refused_text_part_names_the_field_and_the_code},
            {"a_text_refusal_without_a_field_keeps_the_plain_line", t_a_text_refusal_without_a_field_keeps_the_plain_line},
            {"a_taken_table_without_a_table_names_the_current_one", t_a_taken_table_without_a_table_names_the_current_one},
            {"a_refusal_for_a_reservation_not_held_has_no_block", t_a_refusal_for_a_reservation_not_held_has_no_block},
            {"arguments_that_failed_are_written_as_the_tail_and_a_line_end",
             t_arguments_that_failed_are_written_as_the_tail_and_a_line_end})
