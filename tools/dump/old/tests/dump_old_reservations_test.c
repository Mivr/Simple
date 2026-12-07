#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resv/resv.h"
#include "tools/dump/old/tests/dumpfx.h"

static const char first_record[] = "reservations.record id=a5000000000000000000000000000001 event=a5000000000000000000000000000001 ";

static dump_old_rc print_reservations(void) {
    dump_old_writer *writer = fx_writer();
    dump_old_reservations(writer);
    return dump_old_status(writer);
}

static void fill_notes(char *notes, size_t length) {
    memset(notes, 'n', length);
    notes[length] = '\0';
}

static void t_an_empty_reservation_state_dumps_its_counts_only(ctest_t *test) {
    dump_old_fx_reset();
    CHECK_EQ_I64(test, print_reservations(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line(0),
                 "reservations.counts records=0 last_change=0 dropped=0 rejected=0 waiting=0 failed=0 bookings_waiting=0 "
                 "texts_refused=0");
}

static void t_one_line_per_record_in_the_order_of_the_id(ctest_t *test) {
    dump_old_fx_reset();
    fx_reservation(3, 1, "t-3", 4);
    fx_reservation(1, 1, "t-1", 2);
    fx_reservation(2, 1, "t-2", 6);
    CHECK_EQ_I64(test, print_reservations(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("reservations.record "), 3);
    CHECK_EQ_U64(test, strncmp(fx_line(0), first_record, strlen(first_record)), 0);
    CHECK(test, strstr(fx_line(1), "id=a5000000000000000000000000000002") != NULL);
    CHECK(test, strstr(fx_line(2), "id=a5000000000000000000000000000003") != NULL);
}

static void t_a_record_line_holds_every_stored_field_and_its_texts(ctest_t *test) {
    dump_old_fx_reset();
    fx_texts_mask(RESV_T_NAME | RESV_T_PHONE);
    fx_reservation(1, 1, "t-1", 4);
    fx_reservation_text(1, RESV_TEXT_NAME, "Mira Example");
    fx_reservation_text(1, RESV_TEXT_PHONE, "+000 000 0101");
    print_reservations();
    CHECK_EQ_STR(test, fx_line(0),
                 "reservations.record id=a5000000000000000000000000000001 event=a5000000000000000000000000000001 "
                 "table=\"t-1\" created=1796000001 updated=1796000061 arrival=1290 party=4 status=1 lang=\"bg\" texts=3 "
                 "cancelled=0 outside=0 outside_fields=0 flags=7 name=\"Mira Example\" phone=\"+000 000 0101\" email=\"\" "
                 "notes=\"\" cancel_reason=\"\"");
}

static void t_a_text_of_several_parts_is_printed_whole(ctest_t *test) {
    char notes[131];
    char expected[200];
    fill_notes(notes, 130);
    dump_old_fx_reset();
    fx_texts_mask(RESV_T_NOTES);
    fx_reservation(1, 1, "t-1", 4);
    fx_reservation_text(1, RESV_TEXT_NOTES, notes);
    print_reservations();
    memcpy(expected, "notes=\"", 7);
    memcpy(expected + 7, notes, 130);
    memcpy(expected + 137, "\" cancel_reason", 16);
    CHECK(test, strstr(fx_line(0), expected) != NULL);
}

static void t_a_cancelled_record_shows_when_it_was_cancelled(ctest_t *test) {
    dump_old_fx_reset();
    fx_reservation(1, 1, "t-1", 4);
    fx_cancel_reservation(1, 1796000300);
    print_reservations();
    CHECK(test, strstr(fx_line(0), "cancelled=1796000300") != NULL);
}

static void t_a_waiting_change_prints_its_request_and_its_state(ctest_t *test) {
    dump_old_fx_reset();
    fx_reservation(2, 1, "t-2", 4);
    dump_old_fx_request(5, 2, RESV_UPDATE, RESV_F_TABLE);
    CHECK_EQ_I64(test, print_reservations(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("reservations.change "), 1);
    CHECK_EQ_STR(test, fx_line(1),
                 "reservations.change change=5 state=1 resv=a5000000000000000000000000000002 "
                 "event=a5000000000000000000000000000001 table=\"t-9\" at=1796000500 person=3 arrival=1200 kind=1 fields=1 "
                 "party=4 texts=0 lang=\"en\" outcome=\"\" ready=1 name=\"\" phone=\"\" email=\"\" notes=\"\" cancel_reason=\"\"");
}

static void t_changes_print_in_the_order_of_their_numbers(ctest_t *test) {
    dump_old_fx_reset();
    fx_reservation(2, 1, "t-2", 4);
    dump_old_fx_request(9, 2, RESV_UPDATE, RESV_F_PARTY);
    dump_old_fx_request(4, 2, RESV_UPDATE, RESV_F_TABLE);
    dump_old_fx_request(6, 2, RESV_UPDATE, RESV_F_NOTES);
    print_reservations();
    CHECK(test, fx_ordered("reservations.change change=4 ", "reservations.change change=6 "));
    CHECK(test, fx_ordered("reservations.change change=6 ", "reservations.change change=9 "));
    CHECK(test, strstr(fx_line(dump_old_fx_line_count() - 1u), "last_change=9 ") != NULL);
}

static void t_a_failed_change_keeps_its_reason_and_an_applied_one_its_state(ctest_t *test) {
    dump_old_fx_reset();
    fx_reservation(2, 1, "t-2", 4);
    dump_old_fx_request(1, 2, RESV_UPDATE, RESV_F_TABLE);
    dump_old_fx_request(2, 2, RESV_UPDATE, RESV_F_PARTY);
    fx_fail_change(1, "website: no such row");
    fx_apply_change(2);
    print_reservations();
    CHECK(test, strstr(fx_line(1), "change=1 state=3 ") != NULL);
    CHECK(test, strstr(fx_line(1), "outcome=\"website: no such row\"") != NULL);
    CHECK(test, strstr(fx_line(2), "change=2 state=2 ") != NULL);
}

static void t_a_change_with_missing_texts_is_not_ready(ctest_t *test) {
    dump_old_fx_reset();
    fx_reservation(2, 1, "t-2", 4);
    fx_request_texts(RESV_T_NOTES);
    dump_old_fx_request(1, 2, RESV_UPDATE, RESV_F_NOTES);
    print_reservations();
    CHECK(test, strstr(fx_line(1), " ready=0") != NULL);
    CHECK(test, strstr(fx_line(1), " name=") == NULL);
}

static void t_a_rejected_fact_is_counted_in_the_last_line(ctest_t *test) {
    dump_old_fx_reset();
    fx_reservations_rejected(1);
    fx_reservations_rejected(2);
    print_reservations();
    CHECK(test, strstr(fx_line(0), " rejected=2 ") != NULL);
}

static void t_a_missing_texts_slice_fails_the_dump(ctest_t *test) {
    dump_old_fx_reset();
    fx_forget_slice(RESV_SLICE_TEXTS);
    CHECK_EQ_I64(test, print_reservations(), DUMP_OLD_SLICE);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 0);
}

CTEST_SUITE("dump_old_reservations",
            {"an_empty_reservation_state_dumps_its_counts_only", t_an_empty_reservation_state_dumps_its_counts_only},
            {"one_line_per_record_in_the_order_of_the_id", t_one_line_per_record_in_the_order_of_the_id},
            {"a_record_line_holds_every_stored_field_and_its_texts", t_a_record_line_holds_every_stored_field_and_its_texts},
            {"a_text_of_several_parts_is_printed_whole", t_a_text_of_several_parts_is_printed_whole},
            {"a_cancelled_record_shows_when_it_was_cancelled", t_a_cancelled_record_shows_when_it_was_cancelled},
            {"a_waiting_change_prints_its_request_and_its_state", t_a_waiting_change_prints_its_request_and_its_state},
            {"changes_print_in_the_order_of_their_numbers", t_changes_print_in_the_order_of_their_numbers},
            {"a_failed_change_keeps_its_reason_and_an_applied_one_its_state",
             t_a_failed_change_keeps_its_reason_and_an_applied_one_its_state},
            {"a_change_with_missing_texts_is_not_ready", t_a_change_with_missing_texts_is_not_ready},
            {"a_rejected_fact_is_counted_in_the_last_line", t_a_rejected_fact_is_counted_in_the_last_line},
            {"a_missing_texts_slice_fails_the_dump", t_a_missing_texts_slice_fails_the_dump})
