#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resvtool/tests/rvtfx.h"

enum { LEFT_OVER = 40, FILLER_FIRST = 10 };

static bool seeded(void) {
    rvtfx_row_t ana = rvtfx_ana();
    return rvtfx_standard() && rvtfx_put(&ana);
}

static bool has(const char *part) {
    return strstr(rvtfx_text(), part) != NULL;
}

static bool starts(const char *part) {
    return strncmp(rvtfx_text(), part, strlen(part)) == 0;
}

static void cancel_ana(void) {
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(1));
    rvtfx_args_str("reason", "Guest called to cancel");
    rvtfx_call("cancel_reservation", rvtfx_args_end());
}

static void get_ana(void) {
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(1));
    rvtfx_call("get_reservation", rvtfx_args_end());
}

static void t_a_request_that_cannot_be_submitted_is_not_recorded(ctest_t *test) {
    CHECK(test, seeded());
    rvtfx_fail_submit(1);
    cancel_ana();
    CHECK_EQ_STR(test, rvtfx_text(), "the change could not be recorded\n");
    CHECK(test, rvtfx_is_error());
    CHECK_EQ_U64(test, rvtfx_new_facts(), 0);
    CHECK_EQ_U64(test, rvtfx_last_change(), 0);
}

static void t_a_lost_text_part_stops_the_change_and_the_tick_fails_it(ctest_t *test) {
    CHECK(test, seeded());
    rvtfx_fail_submit(2);
    cancel_ana();
    CHECK(test, rvtfx_is_error());
    CHECK(test, starts("the reason could not be stored; the change will not be sent.\nReservation "
                       "2b7e1516-28ae-4d2a-9f15-88094f3c4a01: change waiting.\n"));
    CHECK(test, has("cancelled: 2026-11-29 12:00 (-)\n"));
    CHECK_EQ_U64(test, rvtfx_new_facts(), 1);
    rvtfx_fail_submit(0);
    rvtfx_mark();
    CHECK(test, rvtfx_tick(RVTFX_NOW + 1));
    CHECK_EQ_U64(test, rvtfx_new_fact_type(0), RESV_FAILED);
    get_ana();
    CHECK(test, has(": last change failed.\n") && has("status: active\n"));
    CHECK(test, has("change 1 | 2026-11-29 12:00 | Mira Dobreva | cancel | failed: texts incomplete\n"));
}

static bool fill_text_pool(void) {
    static char tables[RESV_CAP][8];
    unsigned n = FILLER_FIRST;
    while (RESV_TEXT_POOL - rvtfx_texts()->used > RESV_BLOB_HEADER + LEFT_OVER + RESV_NOTES_MAX) {
        rvtfx_row_t row;
        memcpy(tables[n], "f-", 2);
        tables[n][2] = (char)('0' + n / 100 % 10);
        tables[n][3] = (char)('0' + n / 10 % 10);
        tables[n][4] = (char)('0' + n % 10);
        tables[n][5] = '\0';
        row = rvtfx_row(n, RVTFX_WINTER, tables[n], 2, 1200);
        row.text[RESV_TEXT_NOTES - 1] = rvtfx_repeat("n", RESV_NOTES_MAX);
        if (!rvtfx_put(&row)) return false;
        n++;
    }
    return true;
}

static bool leave_bytes(size_t left) {
    size_t free_bytes = RESV_TEXT_POOL - rvtfx_texts()->used;
    rvtfx_row_t row = rvtfx_row(9, RVTFX_WINTER, "f-last", 2, 1200);
    if (free_bytes < RESV_BLOB_HEADER + left + 1) return false;
    row.text[RESV_TEXT_NOTES - 1] = rvtfx_repeat("n", free_bytes - RESV_BLOB_HEADER - left);
    return rvtfx_put(&row) && RESV_TEXT_POOL - rvtfx_texts()->used == left;
}

static void t_a_refused_text_part_names_the_field_and_the_code(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, fill_text_pool() && leave_bytes(LEFT_OVER));
    cancel_ana();
    CHECK(test, rvtfx_is_error());
    CHECK(test, starts("Refused: the reason could not be stored (code 3); the change will not be sent.\nReservation "
                       "2b7e1516-28ae-4d2a-9f15-88094f3c4a01: change waiting.\n"));
    CHECK_EQ_U64(test, rvtfx_new_facts(), 2);
    CHECK_EQ_U64(test, rvtfx_new_fact_type(0), RESV_REQUESTED);
    CHECK_EQ_U64(test, rvtfx_new_fact_type(1), RESV_REJECTED);
    CHECK(test, !rvtfx_new_facts_carry("Guest called") && !rvtfx_new_facts_carry("Ana"));
    rvtfx_mark();
    CHECK(test, rvtfx_tick(RVTFX_NOW + 1));
    CHECK(test, !rvtfx_new_facts_carry("Guest called") && !rvtfx_new_facts_carry("Ana"));
}

static void t_a_full_answer_never_passes_the_budget(ctest_t *test) {
    rvtfx_row_t big = rvtfx_ana();
    size_t at;
    CHECK(test, rvtfx_standard());
    big.text[RESV_TEXT_NAME - 1] = rvtfx_repeat("Я", RESV_NAME_MAX / 2);
    big.text[RESV_TEXT_EMAIL - 1] = rvtfx_repeat("e", RESV_EMAIL_MAX);
    big.text[RESV_TEXT_NOTES - 1] = rvtfx_repeat("Ж", RESV_NOTES_MAX / 2);
    CHECK(test, rvtfx_put(&big));
    for (at = 0; at < RESVTOOL_HISTORY_CAP + 4; at++) {
        rvtfx_args_begin();
        rvtfx_args_str("reservation_id", rvtfx_resv_text(1));
        rvtfx_args_raw("party_size", at % 2 ? "2" : "3");
        rvtfx_call("update_reservation", rvtfx_args_end());
        CHECK(test, rvtfx_fail((uint32_t)at + 1, rvtfx_repeat("r", RESV_REASON_BYTES)));
    }
    get_ana();
    CHECK(test, !rvtfx_is_error() && rvtfx_text_len() <= RVTFX_TEXT_BUDGET);
    CHECK(test, has("4 older not shown.\n"));
}

CTEST_SUITE("resvtool_submit",
            {"a_request_that_cannot_be_submitted_is_not_recorded",
             t_a_request_that_cannot_be_submitted_is_not_recorded},
            {"a_lost_text_part_stops_the_change_and_the_tick_fails_it",
             t_a_lost_text_part_stops_the_change_and_the_tick_fails_it},
            {"a_refused_text_part_names_the_field_and_the_code", t_a_refused_text_part_names_the_field_and_the_code},
            {"a_full_answer_never_passes_the_budget", t_a_full_answer_never_passes_the_budget})
