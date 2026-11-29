#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { HTTP_OK = 200, MANY = 40 };

static const char prefix[] = "a0000000-0000-4000-8000-00000000";

static d1fx_row_t g_rows[D1_MISSING_PAGE + 8];

static bool ready(size_t mirrored) {
    d1fx_reset();
    if (!d1fx_prepare()) return false;
    for (size_t pos = 0; pos < mirrored; pos++) {
        if (!d1fx_put_resv(d1fx_numbered_id(prefix, pos), d1fx_event_a, RESV_ACTIVE)) return false;
    }
    d1fx_forget_commands();
    return true;
}

static d1fx_row_t id_row(const char *id_json) {
    d1fx_row_t row;
    memset(&row, 0, sizeof row);
    row.value[D1FX_COL_ID] = id_json;
    return row;
}

static club_net_outcome_t parse_missing(size_t after, size_t upto, bool from_lowest, core_str_t body,
                                        d1_done_missing_t *done) {
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    d1_arg_missing_t arg;
    club_net_wanted_t wanted;
    club_net_outcome_t outcome;
    memset(&arg, 0, sizeof arg);
    d1fx_id(d1fx_numbered_id(prefix, after), arg.after);
    d1fx_id(d1fx_numbered_id(prefix, upto), arg.upto);
    arg.from_lowest = from_lowest;
    wanted = d1fx_wanted(D1_OP_RESV_MISSING, &arg, sizeof arg);
    outcome = d1fx_parse(&wanted, HTTP_OK, body, raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static void t_ids_reported_gone_inside_the_range_are_dropped(ctest_t *t) {
    d1_done_missing_t done;
    resv_id_t drop;
    CHECK(t, ready(6));
    g_rows[0] = id_row(d1fx_quoted(d1fx_numbered_id(prefix, 1)));
    g_rows[1] = id_row(d1fx_quoted(d1fx_numbered_id(prefix, 3)));
    g_rows[2] = id_row(d1fx_quoted(d1fx_numbered_id(prefix, 3)));
    g_rows[3] = id_row(d1fx_quoted(d1fx_numbered_id(prefix, 5)));
    g_rows[4] = id_row("\"not-an-id\"");
    g_rows[5] = id_row("17");
    CHECK_EQ_I64(t, parse_missing(1, 4, false, d1fx_answer(g_rows, 6), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), 1);
    d1fx_id(d1fx_numbered_id(prefix, 3), drop.id);
    CHECK(t, d1fx_command_is(0, RESV_DROP, &drop, sizeof drop));
    CHECK_EQ_U64(t, done.verdict, D1_DONE_ROWS);
    CHECK_EQ_U64(t, done.rows, 6);
    CHECK_EQ_U64(t, done.dropped, 1);
    CHECK_EQ_U64(t, done.refused, 0);
    CHECK_EQ_U64(t, d1fx_resv()->n_records, 5);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_from_lowest_ignores_the_lower_bound(ctest_t *t) {
    d1_done_missing_t done;
    CHECK(t, ready(3));
    g_rows[0] = id_row(d1fx_quoted(d1fx_numbered_id(prefix, 0)));
    g_rows[1] = id_row(d1fx_quoted(d1fx_numbered_id(prefix, 2)));
    CHECK_EQ_I64(t, parse_missing(9, 2, true, d1fx_answer(g_rows, 2), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.dropped, 2);
    CHECK_EQ_U64(t, d1fx_resv()->n_records, 1);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_thirty_two_are_dropped_and_thirty_three_are_refused(ctest_t *t) {
    d1_done_missing_t done;
    CHECK(t, ready(MANY));
    for (size_t pos = 0; pos < D1_MISSING_DROP_MAX + 1; pos++) g_rows[pos] = id_row(d1fx_quoted(d1fx_numbered_id(prefix, pos)));
    CHECK_EQ_I64(t, parse_missing(0, MANY, true, d1fx_answer(g_rows, D1_MISSING_DROP_MAX + 1), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
    CHECK_EQ_U64(t, done.refused, 1);
    CHECK_EQ_U64(t, done.dropped, 0);
    CHECK_EQ_U64(t, done.rows, D1_MISSING_DROP_MAX + 1);
    CHECK_EQ_U64(t, d1fx_resv()->n_records, MANY);
    CHECK_EQ_I64(t, parse_missing(0, MANY, true, d1fx_answer(g_rows, D1_MISSING_DROP_MAX), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.dropped, D1_MISSING_DROP_MAX);
    CHECK_EQ_U64(t, d1fx_resv()->n_records, MANY - D1_MISSING_DROP_MAX);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_more_than_128_ids_are_refused(ctest_t *t) {
    d1_done_missing_t done;
    CHECK(t, ready(0));
    for (size_t pos = 0; pos < D1_MISSING_PAGE + 1; pos++) g_rows[pos] = id_row(d1fx_quoted(d1fx_numbered_id(prefix, pos)));
    CHECK_EQ_I64(t, parse_missing(0, 999, true, d1fx_answer(g_rows, D1_MISSING_PAGE + 1), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.refused, 1);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
}

static void t_nothing_is_dropped_on_a_bad_answer(ctest_t *t) {
    d1_done_missing_t done;
    CHECK(t, ready(3));
    g_rows[0] = id_row(d1fx_quoted(d1fx_numbered_id(prefix, 1)));
    d1fx_doc_start();
    d1fx_open_rows();
    d1fx_put_row(&g_rows[0]);
    d1fx_close_rows(NULL, ",\"errors\":[],\"success\":false");
    CHECK_EQ_I64(t, parse_missing(0, 2, true, d1fx_doc(), &done), CLUB_NET_BAD_ANSWER);
    d1fx_doc_start();
    d1fx_open_rows();
    d1fx_put_row(&g_rows[0]);
    CHECK_EQ_I64(t, parse_missing(0, 2, true, d1fx_doc(), &done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
    CHECK_EQ_U64(t, d1fx_resv()->n_records, 3);
}

CTEST_SUITE("d1wire_missing",
            {"ids_reported_gone_inside_the_range_are_dropped", t_ids_reported_gone_inside_the_range_are_dropped},
            {"from_lowest_ignores_the_lower_bound", t_from_lowest_ignores_the_lower_bound},
            {"thirty_two_are_dropped_and_thirty_three_are_refused",
             t_thirty_two_are_dropped_and_thirty_three_are_refused},
            {"more_than_128_ids_are_refused", t_more_than_128_ids_are_refused},
            {"nothing_is_dropped_on_a_bad_answer", t_nothing_is_dropped_on_a_bad_answer})
