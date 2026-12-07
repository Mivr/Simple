#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { MANY = 40 };

static const char prefix[] = "b0b0b0b0-0000-4000-8000-00000000";

static fx_row rows[D1_PARSE_MISSING_PAGE + 8];

static fx_row id_row(const char *id_json) {
    fx_row row;
    memset(&row, 0, sizeof row);
    row.value[FX_COL_ID] = id_json;
    return row;
}

typedef struct window {
    size_t after;
    size_t upto;
    bool from_lowest;
} window;

static uint8_t parse_missing(window range, core_str_t body, d1_done_missing *done) {
    uint8_t raw[D1_DONE_BYTES];
    d1_arg_missing arg;
    uint8_t outcome;
    memset(&arg, 0, sizeof arg);
    memset(raw, 0, sizeof raw);
    fx_id(fx_numbered_id(prefix, range.after), arg.after);
    fx_id(fx_numbered_id(prefix, range.upto), arg.upto);
    arg.from_lowest = range.from_lowest;
    outcome = bench_call_done(D1_OP_RESV_MISSING, &arg, body, raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static void t_ids_reported_gone_inside_the_range_are_dropped(ctest_t *test) {
    d1_done_missing done;
    reservations_removal drop;
    CHECK(test, d1_parse_bench_open());
    rows[0] = id_row(fx_quoted(fx_numbered_id(prefix, 1)));
    rows[1] = id_row(fx_quoted(fx_numbered_id(prefix, 3)));
    rows[2] = id_row(fx_quoted(fx_numbered_id(prefix, 3)));
    rows[3] = id_row(fx_quoted(fx_numbered_id(prefix, 5)));
    rows[4] = id_row("\"not-an-id\"");
    rows[5] = id_row("17");
    CHECK_EQ_U64(test, parse_missing((window){1, 4, false}, fx_answer(rows, 6), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_total(), 1 + 1);
    fx_id(fx_numbered_id(prefix, 3), drop.reservation);
    CHECK(test, d1_parse_bench_is(0, &(bench_expect){OUTSIDE_FOREIGN_RESERVATIONS_DROP, sizeof drop, &drop, fx_text("")}));
    CHECK_EQ_U64(test, done.verdict, D1_DONE_ROWS);
    CHECK_EQ_U64(test, done.rows, 6);
    CHECK_EQ_U64(test, done.dropped, 1);
    CHECK_EQ_U64(test, done.refused, 0);
}

static void t_from_lowest_ignores_the_lower_bound(ctest_t *test) {
    d1_done_missing done;
    CHECK(test, d1_parse_bench_open());
    rows[0] = id_row(fx_quoted(fx_numbered_id(prefix, 0)));
    rows[1] = id_row(fx_quoted(fx_numbered_id(prefix, 2)));
    CHECK_EQ_U64(test, parse_missing((window){9, 2, true}, fx_answer(rows, 2), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.dropped, 2);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_DROP), 2);
}

static void t_thirty_two_are_dropped_and_thirty_three_are_refused(ctest_t *test) {
    d1_done_missing done;
    CHECK(test, d1_parse_bench_open());
    for (size_t place = 0; place < D1_PARSE_MISSING_DROP_MAX + 1; place++) {
        rows[place] = id_row(fx_quoted(fx_numbered_id(prefix, place)));
    }
    CHECK_EQ_U64(test, parse_missing((window){0, MANY, true}, fx_answer(rows, D1_PARSE_MISSING_DROP_MAX + 1), &done),
                 OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_total(), 1);
    CHECK_EQ_U64(test, done.refused, 1);
    CHECK_EQ_U64(test, done.dropped, 0);
    CHECK_EQ_U64(test, done.rows, D1_PARSE_MISSING_DROP_MAX + 1);
    CHECK_EQ_U64(test, parse_missing((window){0, MANY, true}, fx_answer(rows, D1_PARSE_MISSING_DROP_MAX), &done),
                 OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.dropped, D1_PARSE_MISSING_DROP_MAX);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_DROP), D1_PARSE_MISSING_DROP_MAX);
}

static void t_more_than_128_ids_are_refused_in_one_slice(ctest_t *test) {
    d1_done_missing done;
    CHECK(test, d1_parse_bench_open());
    for (size_t place = 0; place < D1_PARSE_MISSING_PAGE + 1; place++) {
        rows[place] = id_row(fx_quoted(fx_numbered_id(prefix, place)));
    }
    CHECK_EQ_U64(test, parse_missing((window){0, 999, true}, fx_answer(rows, D1_PARSE_MISSING_PAGE + 1), &done),
                 OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.refused, 1);
    CHECK_EQ_U64(test, bench_total(), 1);
    CHECK_EQ_U64(test, bench_count(D1_PARSE_NEXT), 0);
}

static void t_nothing_is_dropped_on_a_bad_answer(ctest_t *test) {
    d1_done_missing done;
    CHECK(test, d1_parse_bench_open());
    rows[0] = id_row(fx_quoted(fx_numbered_id(prefix, 1)));
    fx_doc_start();
    fx_open_rows();
    fx_put_row(&rows[0]);
    fx_close_rows(NULL, ",\"errors\":[],\"success\":false");
    CHECK_EQ_U64(test, parse_missing((window){0, 2, true}, d1_parse_fx_doc(), &done), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, bench_total(), 1);
    fx_doc_start();
    fx_open_rows();
    fx_put_row(&rows[0]);
    CHECK_EQ_U64(test, parse_missing((window){0, 2, true}, d1_parse_fx_doc(), &done), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, bench_total(), 1);
}

CTEST_SUITE("d1_parse_missing",
            {"ids_reported_gone_inside_the_range_are_dropped", t_ids_reported_gone_inside_the_range_are_dropped},
            {"from_lowest_ignores_the_lower_bound", t_from_lowest_ignores_the_lower_bound},
            {"thirty_two_are_dropped_and_thirty_three_are_refused",
             t_thirty_two_are_dropped_and_thirty_three_are_refused},
            {"more_than_128_ids_are_refused_in_one_slice", t_more_than_128_ids_are_refused_in_one_slice},
            {"nothing_is_dropped_on_a_bad_answer", t_nothing_is_dropped_on_a_bad_answer})
