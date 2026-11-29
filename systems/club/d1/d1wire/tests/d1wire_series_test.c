#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { HTTP_OK = 200, RULES = 8 };

static const char prefix[] = "33333333-0000-4000-8000-00000000";

static d1fx_row_t g_rows[D1_SERIES_PAGE];

static bool ready(void) {
    d1fx_reset();
    if (!d1fx_prepare()) return false;
    d1fx_forget_commands();
    return true;
}

static club_net_outcome_t parse_series(uint8_t flags, core_str_t body, d1_done_page_t *done) {
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    d1_arg_page_t arg;
    club_net_wanted_t wanted;
    club_net_outcome_t outcome;
    memset(&arg, 0, sizeof arg);
    arg.flags = flags;
    wanted = d1fx_wanted(D1_OP_SERIES, &arg, sizeof arg);
    outcome = d1fx_parse(&wanted, HTTP_OK, body, raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static d1fx_row_t series_row(size_t number, const char *name_json) {
    return d1fx_series_row(d1fx_quoted(d1fx_numbered_id(prefix, number)), name_json);
}

static cal_series_t series_of(size_t number, const char *name) {
    cal_series_t series;
    memset(&series, 0, sizeof series);
    d1fx_id(d1fx_numbered_id(prefix, number), series.id);
    memcpy(series.name, name, strlen(name));
    return series;
}

static cal_gap_t gap_of(const char *after, const char *before, uint8_t bounds) {
    cal_gap_t gap;
    memset(&gap, 0, sizeof gap);
    if (after != NULL) d1fx_id(after, gap.after);
    if (before != NULL) d1fx_id(before, gap.before);
    gap.bounds = bounds;
    return gap;
}

static void t_each_series_row_puts_the_series_and_a_gap_then_a_final_gap(ctest_t *t) {
    d1_done_page_t done;
    static cal_series_t first, second;
    static cal_gap_t below, between, above;
    first = series_of(1, "Петъчни вечери");
    second = series_of(2, "Jazz Sundays");
    below = gap_of(NULL, d1fx_numbered_id(prefix, 1), CAL_GAP_FROM_LOWEST);
    between = gap_of(d1fx_numbered_id(prefix, 1), d1fx_numbered_id(prefix, 2), 0);
    above = gap_of(d1fx_numbered_id(prefix, 2), NULL, CAL_GAP_TO_HIGHEST);
    CHECK(t, ready());
    g_rows[0] = series_row(1, "\"Петъчни вечери\"");
    g_rows[1] = series_row(2, "\" Jazz Sundays\\t\"");
    CHECK_EQ_I64(t, parse_series(D1_PAGE_GAPS_OK, d1fx_answer(g_rows, 2), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), 5);
    CHECK(t, d1fx_command_is(0, CAL_PUT_SERIES, &first, sizeof first));
    CHECK(t, d1fx_command_is(1, CAL_DROP_SERIES_GAP, &below, sizeof below));
    CHECK(t, d1fx_command_is(2, CAL_PUT_SERIES, &second, sizeof second));
    CHECK(t, d1fx_command_is(3, CAL_DROP_SERIES_GAP, &between, sizeof between));
    CHECK(t, d1fx_command_is(4, CAL_DROP_SERIES_GAP, &above, sizeof above));
    CHECK_EQ_U64(t, d1fx_cal()->n_series, 2);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_every_broken_series_rule_skips_the_row(ctest_t *t) {
    const char *ids[RULES] = {"\"00000000-0000-0000-0000-000000000000\"", "\"33333333-0000-4000-8000-00000000000A\"",
                              "7", NULL, "\"33333333-0000-4000-8000-000000000001\"",
                              "\"33333333-0000-4000-8000-000000000001\"", "\"33333333-0000-4000-8000-000000000001\"",
                              "\"33333333-0000-4000-8000-000000000001\""};
    const char *names[RULES] = {"\"A\"", "\"A\"", "\"A\"", "\"A\"", "12", "\"A\\u0000B\"", "{\"bg\":\"A\"}", NULL};
    d1_done_page_t done;
    for (size_t rule = 0; rule < RULES; rule++) {
        CHECK(t, ready());
        g_rows[0] = d1fx_series_row(ids[rule], names[rule]);
        CHECK_EQ_I64(t, parse_series(D1_PAGE_GAPS_OK, d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
        CHECK_EQ_U64(t, d1fx_n_commands(), 0);
        CHECK_EQ_U64(t, done.skipped, 1);
        CHECK_EQ_U64(t, done.verdict, D1_DONE_EMPTY_REFUSED);
    }
    CHECK(t, ready());
    g_rows[0] = series_row(1, "\"A\"");
    g_rows[0].tail = ",\"name\":\"B\"";
    CHECK_EQ_I64(t, parse_series(D1_PAGE_GAPS_OK, d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.skipped, 1);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_page_at_its_row_limit_continues_without_a_final_gap(ctest_t *t) {
    d1_done_page_t done;
    uint8_t last[16];
    CHECK(t, ready());
    for (size_t pos = 0; pos < D1_SERIES_PAGE; pos++) g_rows[pos] = series_row(pos + 1, "\"Серия\"");
    d1fx_id(d1fx_numbered_id(prefix, D1_SERIES_PAGE), last);
    CHECK_EQ_I64(t, parse_series(D1_PAGE_GAPS_OK, d1fx_answer(g_rows, D1_SERIES_PAGE), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.rows, D1_SERIES_PAGE);
    CHECK_EQ_U64(t, d1fx_n_commands(), 2 * D1_SERIES_PAGE);
    CHECK_EQ_MEM(t, done.last_row, 16, last, 16);
    CHECK_EQ_MEM(t, done.last_issued, 16, last, 16);
    CHECK_EQ_U64(t, done.flags, D1_PAGE_GAPS_OK | D1_PAGE_ISSUED_ANY);
    CHECK_EQ_U64(t, d1fx_cal()->n_series, 64);
    CHECK_EQ_U64(t, d1fx_rejections(), D1_SERIES_PAGE - 64);
}

static void t_an_empty_series_listing_sweeps_only_with_empty_ok(ctest_t *t) {
    d1_done_page_t done;
    cal_gap_t all = gap_of(NULL, NULL, CAL_GAP_FROM_LOWEST | CAL_GAP_TO_HIGHEST);
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_series(D1_PAGE_GAPS_OK | D1_PAGE_EMPTY_OK, d1fx_answer(NULL, 0), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), 1);
    CHECK(t, d1fx_command_is(0, CAL_DROP_SERIES_GAP, &all, sizeof all));
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_series(0, d1fx_answer(NULL, 0), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_ROWS);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

CTEST_SUITE("d1wire_series",
            {"each_series_row_puts_the_series_and_a_gap_then_a_final_gap",
             t_each_series_row_puts_the_series_and_a_gap_then_a_final_gap},
            {"every_broken_series_rule_skips_the_row", t_every_broken_series_rule_skips_the_row},
            {"a_page_at_its_row_limit_continues_without_a_final_gap",
             t_a_page_at_its_row_limit_continues_without_a_final_gap},
            {"an_empty_series_listing_sweeps_only_with_empty_ok", t_an_empty_series_listing_sweeps_only_with_empty_ok})
