#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_requests/tests/view_requests_bench.h"

static const char *one_line(uint32_t request) {
    bank_answered_requests answered = rqb_list("all", request, 0);
    bool is_error = false;
    return rqb_line(rqb_text(&answered, "", &is_error), 1);
}

static void t_stored_days_and_times_are_clamped_when_printed(ctest_t *test) {
    CHECK(test, rqb_story_two());
    CHECK(test, rqb_cancel(1, RQB_BORIS));
    rqb_bank()->request[0].due_day = INT32_MAX;
    rqb_bank()->request[0].requested_utc = INT64_MIN;
    rqb_bank()->request[0].closed_utc = INT64_MAX;
    CHECK(test, strstr(one_line(1), "cancelled (by Boris Kolev 2199-12-31 02:00) | ") != NULL);
    CHECK(test, strstr(one_line(1), "| due 2199-12-31 | ") != NULL);
    CHECK(test, strstr(one_line(1), " | by Ana Petrova 1970-01-01 02:00") != NULL);
    rqb_bank()->request[0].due_day = INT32_MIN;
    CHECK(test, strstr(one_line(1), "| due 1970-01-01 | ") != NULL);
}

static void t_a_stored_amount_of_either_extreme_is_printed(ctest_t *test) {
    CHECK(test, rqb_story_two());
    rqb_bank()->request[0].amount_cents = INT32_MIN;
    rqb_bank()->request[1].amount_cents = INT32_MAX;
    CHECK(test, strstr(one_line(1), " | -21474836.48 EUR | ") != NULL);
    CHECK(test, strstr(one_line(2), " | 21474836.47 EUR | ") != NULL);
}

static void t_a_stored_iban_length_past_its_field_is_cut(ctest_t *test) {
    CHECK(test, rqb_story_two());
    memset(rqb_bank()->request[0].iban, 'A', BANK_IBAN_MAX);
    rqb_bank()->request[0].iban_len = 255;
    CHECK(test, strstr(one_line(1), "| IBAN AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA | due ") != NULL);
}

static void t_a_stored_iban_length_of_one_past_its_field_is_cut(ctest_t *test) {
    CHECK(test, rqb_story_two());
    memset(rqb_bank()->request[0].iban, 'A', BANK_IBAN_MAX);
    rqb_bank()->request[0].iban_len = BANK_IBAN_MAX + 1u;
    rqb_bank()->request[0].reason_len = 'B';
    CHECK(test, strstr(one_line(1), "| IBAN AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA | due ") != NULL);
}

static void t_a_stored_request_count_past_the_table_is_cut(ctest_t *test) {
    bank_answered_requests all = rqb_list("all", 0, 0);
    bool is_error = false;
    CHECK(test, rqb_story_two());
    rqb_bank()->n_requests = UINT32_MAX;
    CHECK_EQ_STR(test, rqb_line(rqb_text(&all, "", &is_error), 0), "2048 payment requests.");
    CHECK(test, !is_error);
}

static void t_a_stored_invoice_count_past_the_table_is_cut(ctest_t *test) {
    CHECK(test, rqb_story_two());
    rqb_invoices()->n_records = UINT32_MAX;
    CHECK(test, strstr(one_line(1), "| by Ana Petrova") != NULL);
}

static void t_a_stored_reason_slot_past_the_pool_is_incomplete(ctest_t *test) {
    CHECK(test, rqb_story_two());
    rqb_reasons()->slot[0].held = PAYREQ_REASON_HELD;
    rqb_reasons()->slot[0].offset = UINT32_MAX;
    rqb_reasons()->slot[0].len = 140;
    CHECK(test, strstr(one_line(1), "| reason:  | by Ana") != NULL || strstr(one_line(1), "(reason incomplete)") != NULL);
}

static void t_stored_invoice_sums_do_not_overflow(ctest_t *test) {
    bank_answered_requests answered = rqb_done(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, 1);
    bool is_error = true;
    const char *text;
    CHECK(test, rqb_open());
    for (uint32_t index = 0; index < 16; index++) CHECK_EQ_U64(test, rqb_invoice(INT32_MAX, INVOICES_KIND_INVOICE), index + 1u);
    answered.amount_cents = 1;
    answered.due_day = rqb_day("2026-12-05");
    answered.iban_len = (uint8_t)strlen(rqb_ice_iban);
    memcpy(answered.iban, rqb_ice_iban, answered.iban_len);
    answered.invoice_count = 16;
    for (uint32_t index = 0; index < 16; index++) answered.invoices[index] = index + 1u;
    text = rqb_text(&answered, "x", &is_error);
    CHECK(test, !is_error);
    CHECK(test, strstr(text, "(together 343597383.52 EUR).") != NULL);
}

CTEST_SUITE("view_requests_stored",
            {"stored_days_and_times_are_clamped_when_printed", t_stored_days_and_times_are_clamped_when_printed},
            {"a_stored_amount_of_either_extreme_is_printed", t_a_stored_amount_of_either_extreme_is_printed},
            {"a_stored_iban_length_past_its_field_is_cut", t_a_stored_iban_length_past_its_field_is_cut},
            {"a_stored_iban_length_of_one_past_its_field_is_cut", t_a_stored_iban_length_of_one_past_its_field_is_cut},
            {"a_stored_request_count_past_the_table_is_cut", t_a_stored_request_count_past_the_table_is_cut},
            {"a_stored_invoice_count_past_the_table_is_cut", t_a_stored_invoice_count_past_the_table_is_cut},
            {"a_stored_reason_slot_past_the_pool_is_incomplete", t_a_stored_reason_slot_past_the_pool_is_incomplete},
            {"stored_invoice_sums_do_not_overflow", t_stored_invoice_sums_do_not_overflow})
