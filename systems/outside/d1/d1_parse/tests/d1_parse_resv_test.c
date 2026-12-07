#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { ARRIVAL_DEFAULT = 1335, CREATED_UTC = 1799917200, UPDATED_UTC = 1799917620, LANGS = 4 };

static const char prefix[] = "c0c1c2c3-d0d1-4e0e-9f0f-00000000";
static const char default_texts[] = "Тодор Измислен+000 111 222 333todor@guest.exampleМаса до прозореца";

static fx_row rows[D1_PARSE_RESV_PAGE];

static uint8_t parse_all(core_str_t body, d1_done_page *done) {
    uint8_t raw[D1_DONE_BYTES];
    d1_arg_page arg;
    uint8_t outcome;
    memset(&arg, 0, sizeof arg);
    memset(raw, 0, sizeof raw);
    arg.flags = D1_PAGE_GAPS_OK;
    outcome = bench_call_done(D1_OP_RESV_ALL, &arg, body, raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static reservations_core default_core(void) {
    reservations_core core;
    memset(&core, 0, sizeof core);
    fx_id(fx_resv_one, core.reservation);
    fx_id(fx_event_one, core.event);
    memcpy(core.table, "K7", 2);
    core.created_utc = CREATED_UTC;
    core.updated_utc = UPDATED_UTC;
    core.arrival_min = ARRIVAL_DEFAULT;
    core.party = 3;
    core.status = RESERVATIONS_STATUS_ACTIVE;
    memcpy(core.lang, "en", 2);
    core.texts = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_PHONE | RESERVATIONS_TEXT_BIT_EMAIL |
                 RESERVATIONS_TEXT_BIT_NOTES;
    core.name_bytes = (uint16_t)strlen("Тодор Измислен");
    core.phone_bytes = (uint16_t)strlen("+000 111 222 333");
    core.email_bytes = (uint16_t)strlen("todor@guest.example");
    core.notes_bytes = (uint16_t)strlen("Маса до прозореца");
    return core;
}

static reservations_core first_put(void) {
    reservations_core core;
    const unsigned char *record = d1_parse_bench_record(OUTSIDE_FOREIGN_RESERVATIONS_PUT, 0, NULL, NULL);
    memset(&core, 0xEE, sizeof core);
    if (record != NULL) memcpy(&core, record, sizeof core);
    return core;
}

static void t_a_row_puts_the_record_with_its_texts_in_field_order(ctest_t *test) {
    d1_done_page done;
    reservations_core core = default_core();
    CHECK(test, d1_parse_bench_open());
    rows[0] = fx_resv_row(fx_quoted(fx_resv_one));
    CHECK_EQ_U64(test, parse_all(fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_total(), 1 + 1);
    CHECK(test, d1_parse_bench_is(0, &(bench_expect){OUTSIDE_FOREIGN_RESERVATIONS_PUT, sizeof core, &core, fx_text(default_texts)}));
    CHECK_EQ_U64(test, done.rows, 1);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_ROWS);
    CHECK_EQ_U64(test, done.flags, D1_PAGE_GAPS_OK | D1_PAGE_ISSUED_ANY);
}

static void t_the_same_row_twice_puts_the_same_bytes(ctest_t *test) {
    d1_done_page done;
    reservations_core core = default_core();
    CHECK(test, d1_parse_bench_open());
    rows[0] = fx_resv_row(fx_quoted(fx_resv_one));
    CHECK_EQ_U64(test, parse_all(fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parse_all(fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK(test, d1_parse_bench_is(0, &(bench_expect){OUTSIDE_FOREIGN_RESERVATIONS_PUT, sizeof core, &core, fx_text(default_texts)}));
}

static void t_an_update_before_the_creation_is_clamped_to_it(ctest_t *test) {
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    rows[0] = fx_resv_row(fx_quoted(fx_resv_one));
    rows[0].value[FX_COL_UPDATED] = "\"2027-01-14T08:59:59.999+00:00\"";
    CHECK_EQ_U64(test, parse_all(fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_I64(test, first_put().created_utc, CREATED_UTC);
    CHECK_EQ_I64(test, first_put().updated_utc, CREATED_UTC);
}

static void t_a_cancel_time_is_put_only_for_a_cancelled_row(ctest_t *test) {
    d1_done_page done;
    reservations_cancelled cancelled;
    CHECK(test, d1_parse_bench_open());
    memset(&cancelled, 0, sizeof cancelled);
    fx_id(fx_resv_one, cancelled.reservation);
    cancelled.cancelled_utc = UPDATED_UTC;
    rows[0] = fx_resv_row(fx_quoted(fx_resv_one));
    rows[0].value[FX_COL_CANCELLED] = "\"2027-01-14T09:07:00.9Z\"";
    CHECK_EQ_U64(test, parse_all(fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED), 0);
    rows[0].value[FX_COL_CANCELLED] = "\"not a time\"";
    CHECK_EQ_U64(test, parse_all(fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.skipped, 0);
    rows[0].value[FX_COL_STATUS] = "\"cancelled\"";
    CHECK_EQ_U64(test, parse_all(fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.skipped, 1);
    rows[0].value[FX_COL_CANCELLED] = "\"2027-01-14T09:07:00.9Z\"";
    CHECK_EQ_U64(test, parse_all(fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK(test, d1_parse_bench_is(1, &(bench_expect){OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED, sizeof cancelled, &cancelled, fx_text("")}));
    rows[0].value[FX_COL_CANCELLED] = "null";
    CHECK_EQ_U64(test, parse_all(fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED), 0);
    CHECK_EQ_U64(test, done.skipped, 0);
}

static void t_a_language_that_is_not_two_letters_reads_as_none(ctest_t *test) {
    const char *langs[LANGS] = {"\"EN\"", "\"bul\"", "null", "7"};
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    for (size_t place = 0; place < LANGS; place++) {
        rows[0] = fx_resv_row(fx_quoted(fx_resv_one));
        rows[0].value[FX_COL_LANG] = langs[place];
        CHECK_EQ_U64(test, parse_all(fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
        CHECK_EQ_MEM(test, first_put().lang, 2, "\0\0", 2);
    }
}

static void t_long_texts_are_cut_on_a_character_boundary_at_their_limits(ctest_t *test) {
    d1_done_page done;
    uint32_t length = 0;
    CHECK(test, d1_parse_bench_open());
    rows[0] = fx_resv_row(fx_quoted(fx_resv_one));
    rows[0].value[FX_COL_NAME] = fx_quoted(fx_repeat("€", 43));
    rows[0].value[FX_COL_PHONE] = fx_quoted(fx_repeat("+000 000 ", 4));
    rows[0].value[FX_COL_NOTES] = fx_quoted(fx_repeat("€", 342));
    CHECK_EQ_U64(test, parse_all(fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, first_put().name_bytes, 126);
    CHECK_EQ_U64(test, first_put().phone_bytes, 32);
    CHECK_EQ_U64(test, first_put().notes_bytes, 1023);
    CHECK(test, d1_parse_bench_record(OUTSIDE_FOREIGN_RESERVATIONS_PUT, 0, &length, NULL) != NULL);
    CHECK_EQ_U64(test, length, sizeof(reservations_core) + 126 + 32 + strlen("todor@guest.example") + 1023);
}

static void t_a_page_at_its_row_limit_with_the_longest_values_continues(ctest_t *test) {
    d1_done_page done;
    uint8_t last[D1_ID_BYTES];
    CHECK(test, d1_parse_bench_open());
    for (size_t place = 0; place < D1_PARSE_RESV_PAGE; place++) {
        rows[place] = fx_resv_row(fx_quoted(fx_numbered_id(prefix, place + 1)));
        rows[place].value[FX_COL_NAME] = fx_quoted(fx_repeat("Ж", 128));
        rows[place].value[FX_COL_EMAIL] = fx_quoted(fx_repeat("e", 128));
        rows[place].value[FX_COL_NOTES] = fx_quoted(fx_repeat("\\u00e9", 1024));
        rows[place].value[FX_COL_REASON] = fx_quoted(fx_repeat("Я", 128));
        rows[place].value[FX_COL_TBL] = "\"Тераса-12\"";
    }
    fx_id(fx_numbered_id(prefix, D1_PARSE_RESV_PAGE), last);
    CHECK_EQ_U64(test, parse_all(fx_answer(rows, D1_PARSE_RESV_PAGE), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.rows, D1_PARSE_RESV_PAGE);
    CHECK_EQ_U64(test, done.skipped, 0);
    CHECK_EQ_MEM(test, done.last_row, D1_ID_BYTES, last, D1_ID_BYTES);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT), D1_PARSE_RESV_PAGE);
}

CTEST_SUITE("d1_parse_resv",
            {"a_row_puts_the_record_with_its_texts_in_field_order",
             t_a_row_puts_the_record_with_its_texts_in_field_order},
            {"the_same_row_twice_puts_the_same_bytes", t_the_same_row_twice_puts_the_same_bytes},
            {"an_update_before_the_creation_is_clamped_to_it", t_an_update_before_the_creation_is_clamped_to_it},
            {"a_cancel_time_is_put_only_for_a_cancelled_row", t_a_cancel_time_is_put_only_for_a_cancelled_row},
            {"a_language_that_is_not_two_letters_reads_as_none", t_a_language_that_is_not_two_letters_reads_as_none},
            {"long_texts_are_cut_on_a_character_boundary_at_their_limits",
             t_long_texts_are_cut_on_a_character_boundary_at_their_limits},
            {"a_page_at_its_row_limit_with_the_longest_values_continues",
             t_a_page_at_its_row_limit_with_the_longest_values_continues})
