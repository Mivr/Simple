#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum { DAY = 86400, DEFAULT_START = 1795428000, OCTOBER_DAY = 20727, OCTOBER_NOON = 1790845200 };

static bench_parsed sales_in(int64_t from_utc, int64_t to_utc) {
    viva_arg arg = viva_parse_bench_arg();
    arg.from_utc = from_utc;
    arg.to_utc = to_utc;
    return bench_parse(VIVA_OP_SALES, &arg, 200, fx_sales_page(0));
}

static bool refused_window(const bench_parsed *parsed) {
    return parsed->outcome == OUTCALL_OUTCOME_BAD_ANSWER && parsed->done.answer == VIVA_ANSWER_MALFORMED &&
           parsed->commands == 0 && parsed->done.from_utc == 0 && parsed->done.to_utc == 0 && viva_parse_bench_total() == 1;
}

static void t_sales_windows_must_be_forward_and_at_most_72_hours(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = sales_in(BENCH_WINTER_FROM, BENCH_WINTER_FROM + 3 * DAY);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_I64(test, parsed.done.to_utc, BENCH_WINTER_FROM + 3 * DAY);
    parsed = sales_in(BENCH_WINTER_FROM, BENCH_WINTER_FROM + 3 * DAY + 1);
    CHECK(test, refused_window(&parsed));
    parsed = sales_in(BENCH_WINTER_FROM, BENCH_WINTER_FROM);
    CHECK(test, refused_window(&parsed));
    parsed = sales_in(BENCH_WINTER_TO, BENCH_WINTER_FROM);
    CHECK(test, refused_window(&parsed));
    parsed = sales_in(-5, BENCH_WINTER_FROM);
    CHECK(test, refused_window(&parsed));
}

static void t_a_search_page_zero_is_refused(ctest_t *test) {
    viva_arg arg = bench_window_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = bench_parse(VIVA_OP_ACCOUNT_TXNS, &arg, 200, fx_json("[]"));
    CHECK(test, refused_window(&parsed));
    arg.page = 1;
    parsed = bench_parse(VIVA_OP_ACCOUNT_TXNS, &arg, 200, fx_json("[]"));
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_I64(test, parsed.done.from_utc, BENCH_WINTER_FROM);
    CHECK_EQ_I64(test, parsed.done.to_utc, BENCH_WINTER_TO);
}

static void t_a_search_from_zero_starts_at_the_start_and_ends_now(ctest_t *test) {
    viva_parse_config config;
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    arg.page = 1;
    parsed = bench_parse(VIVA_OP_ACCOUNT_TXNS, &arg, 200, fx_json("[]"));
    CHECK_EQ_I64(test, parsed.done.from_utc, DEFAULT_START);
    CHECK_EQ_I64(test, parsed.done.to_utc, BENCH_NOW);
    bench_start_config(&config);
    viva_parse_bench_set_config(&config);
    parsed = bench_parse(VIVA_OP_ACCOUNT_TXNS, &arg, 200, fx_json("[]"));
    CHECK_EQ_I64(test, parsed.done.from_utc, BENCH_WINTER_FROM);
}

static void t_without_a_start_the_first_window_is_seven_days_back(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = bench_parse(VIVA_OP_SALES, &arg, 200, fx_sales_page(0));
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_I64(test, parsed.done.from_utc, DEFAULT_START);
    CHECK_EQ_I64(test, parsed.done.to_utc, DEFAULT_START + VIVA_PARSE_START_WINDOW_S);
    CHECK_EQ_U64(test, parsed.done.flags, VIVA_DONE_STARTED_FROM_CONFIG);
    CHECK_EQ_U64(test, parsed.commands, 1);
}

static void t_a_call_without_a_clock_is_refused(ctest_t *test) {
    static const uint16_t operations[] = {VIVA_OP_SALES, VIVA_OP_WALLETS, VIVA_OP_BENEFICIARIES,
                                          VIVA_OP_ACCOUNT_TXNS};
    viva_arg arg = bench_window_arg();
    CHECK(test, viva_parse_bench_open());
    arg.page = 1;
    for (size_t index = 0; index < sizeof operations / sizeof operations[0]; index++) {
        bench_parsed parsed;
        arg.now_utc = index % 2 == 0 ? 0 : -60;
        parsed = bench_parse(operations[index], &arg, 200, fx_json("[]"));
        CHECK(test, refused_window(&parsed));
    }
}

static void t_wallets_and_beneficiaries_carry_no_window(ctest_t *test) {
    viva_arg arg = bench_window_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = bench_parse(VIVA_OP_WALLETS, &arg, 200, fx_json("[]"));
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_I64(test, parsed.done.from_utc, 0);
    CHECK_EQ_I64(test, parsed.done.to_utc, 0);
    parsed = bench_parse(VIVA_OP_BENEFICIARIES, &arg, 200, fx_json("[]"));
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_I64(test, parsed.done.from_utc, 0);
}

static void t_the_configured_start_is_the_noon_of_its_day(ctest_t *test) {
    viva_parse_config config;
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    bench_start_config(&config);
    config.start_day = OCTOBER_DAY;
    viva_parse_bench_set_config(&config);
    parsed = bench_parse(VIVA_OP_SALES, &arg, 200, fx_sales_page(0));
    CHECK_EQ_I64(test, parsed.done.from_utc, OCTOBER_NOON);
    CHECK_EQ_I64(test, parsed.done.to_utc, OCTOBER_NOON + VIVA_PARSE_START_WINDOW_S);
}

CTEST_SUITE("viva_parse_window",
            {"sales_windows_must_be_forward_and_at_most_72_hours", t_sales_windows_must_be_forward_and_at_most_72_hours},
            {"a_search_page_zero_is_refused", t_a_search_page_zero_is_refused},
            {"a_search_from_zero_starts_at_the_start_and_ends_now", t_a_search_from_zero_starts_at_the_start_and_ends_now},
            {"without_a_start_the_first_window_is_seven_days_back",
             t_without_a_start_the_first_window_is_seven_days_back},
            {"a_call_without_a_clock_is_refused", t_a_call_without_a_clock_is_refused},
            {"wallets_and_beneficiaries_carry_no_window", t_wallets_and_beneficiaries_carry_no_window},
            {"the_configured_start_is_the_noon_of_its_day", t_the_configured_start_is_the_noon_of_its_day})
