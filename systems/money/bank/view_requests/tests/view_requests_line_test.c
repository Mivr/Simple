#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_requests/tests/view_requests_bench.h"

static const char *one_line(uint32_t request) {
    bank_answered_requests answered = rqb_list("all", request, 0);
    bool is_error = false;
    return rqb_line(rqb_text(&answered, "", &is_error), 1);
}

static void t_a_person_without_a_name_is_printed_as_a_number(ctest_t *test) {
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_request(77, rqb_ice_iban, 4000, "2026-12-03"));
    CHECK(test, strstr(one_line(3), " | by person 77 2026-11-30 15:00") != NULL);
    CHECK(test, rqb_person(RQB_NOT_NAMED, ""));
    CHECK(test, rqb_request(RQB_NOT_NAMED, rqb_ice_iban, 4000, "2026-12-03"));
    CHECK(test, strstr(one_line(4), " | by person 3 2026-11-30 15:00") != NULL);
}

static void t_nobody_is_printed_for_a_missing_person(ctest_t *test) {
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_request(RQB_ANA, rqb_ice_iban, 4000, "2026-12-03"));
    rqb_bank()->request[2].requested_by = 0;
    CHECK(test, strstr(one_line(3), " | by nobody 2026-11-30 15:00") != NULL);
    CHECK(test, rqb_cancel(3, RQB_BORIS));
    rqb_bank()->request[2].closed_by = 0;
    CHECK(test, strstr(one_line(3), "cancelled (by nobody 2026-11-30 15:00) | ") != NULL);
}

static void t_linked_invoices_are_listed_in_ascending_order(ctest_t *test) {
    CHECK(test, rqb_story_two());
    for (uint32_t index = 0; index < 12; index++) CHECK_EQ_U64(test, rqb_invoice(100, INVOICES_KIND_INVOICE), index + 1u);
    CHECK(test, rqb_link(12, 2) && rqb_link(9, 2) && rqb_link(3, 1));
    CHECK(test, strstr(one_line(2), "| reason: Ice for Friday | invoices 9, 12 | by Ana Petrova") != NULL);
    CHECK(test, strstr(one_line(1), "| reason: Ice for Friday | invoices 3 | by Ana Petrova") != NULL);
}

static void t_at_most_sixteen_linked_invoices_are_listed(ctest_t *test) {
    CHECK(test, rqb_story_two());
    for (uint32_t index = 0; index < 20; index++) {
        CHECK_EQ_U64(test, rqb_invoice(100, INVOICES_KIND_INVOICE), index + 1u);
        CHECK(test, rqb_link(index + 1u, 1));
    }
    CHECK(test, strstr(one_line(1), "| invoices 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 | by ") != NULL);
}

static void t_a_reason_changed_alone_is_listed(ctest_t *test) {
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_reason_set(1, "Changed reason"));
    CHECK(test, strstr(one_line(1), "| reason: Changed reason | by Ana Petrova") != NULL);
    CHECK(test, strstr(one_line(2), "| reason: Ice for Friday | by Ana Petrova") != NULL);
}

static void t_a_reason_that_is_missing_says_incomplete(ctest_t *test) {
    bank_answered_requests one = rqb_list("all", 1, 0);
    bool is_error = false;
    CHECK(test, rqb_story_two());
    rqb_reasons()->slot[0].held = PAYREQ_REASON_MISSING;
    CHECK(test, strstr(one_line(1), "| reason: (reason incomplete) | by Ana Petrova") != NULL);
    CHECK(test, strstr(rqb_text(&one, "", &is_error), "  Reason: (reason incomplete)\n") != NULL);
}

static void t_user_texts_are_written_as_they_were_stored(ctest_t *test) {
    static const char reason[] = "tab\there \x01\x7f\xc3\xa9\xff|x";
    rqb_new made = {.person = RQB_ANA, .iban = rqb_other_iban, .due = "2026-12-03", .reason = reason, .cents = 100};
    char expected[96];
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_add(&made));
    (void)snprintf(expected, sizeof expected, "| reason: %s | by Ana", reason);
    CHECK(test, strstr(one_line(3), expected) != NULL);
}

static void t_an_unknown_status_reads_as_cancelled(ctest_t *test) {
    CHECK(test, rqb_story_two());
    rqb_bank()->request[1].status = 9;
    CHECK(test, strstr(one_line(2), "Request 2 | cancelled (by person 0") == NULL);
    CHECK(test, strstr(one_line(2), "Request 2 | cancelled (by nobody 1970-01-01 02:00) | ") != NULL);
}

static void t_the_list_names_each_status_noun(ctest_t *test) {
    bank_answered_requests none = rqb_list("paid", 0, 0);
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_says(&none, "", "No paid payment requests.\n"));
    none.status = BANK_LIST_ALL;
    CHECK(test, rqb_open());
    CHECK(test, rqb_says(&none, "", "No payment requests.\n"));
    none.status = BANK_LIST_OPEN;
    CHECK(test, rqb_says(&none, "", "No open payment requests.\n"));
}

CTEST_SUITE("view_requests_line",
            {"a_person_without_a_name_is_printed_as_a_number", t_a_person_without_a_name_is_printed_as_a_number},
            {"nobody_is_printed_for_a_missing_person", t_nobody_is_printed_for_a_missing_person},
            {"linked_invoices_are_listed_in_ascending_order", t_linked_invoices_are_listed_in_ascending_order},
            {"at_most_sixteen_linked_invoices_are_listed", t_at_most_sixteen_linked_invoices_are_listed},
            {"a_reason_changed_alone_is_listed", t_a_reason_changed_alone_is_listed},
            {"a_reason_that_is_missing_says_incomplete", t_a_reason_that_is_missing_says_incomplete},
            {"user_texts_are_written_as_they_were_stored", t_user_texts_are_written_as_they_were_stored},
            {"an_unknown_status_reads_as_cancelled", t_an_unknown_status_reads_as_cancelled},
            {"the_list_names_each_status_noun", t_the_list_names_each_status_noun})
