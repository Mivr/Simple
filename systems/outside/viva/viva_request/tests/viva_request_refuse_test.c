#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/catalog/bank_limits.h"
#include "systems/outside/viva/viva_request/tests/viva_request_direct.h"

static viva_arg sales_arg(int64_t from_utc, int64_t to_utc) {
    return bench_window(BENCH_WINTER_NOW, from_utc, to_utc);
}

static bool refused_service(uint16_t service) {
    viva_arg arg = sales_arg(BENCH_WINTER_FROM, BENCH_WINTER_TO);
    outcall_go outgoing = viva_request_bench_go_of(VIVA_OP_SALES, &arg);
    outgoing.service = service;
    return bench_step_go(&outgoing) == EVTEST_OK && viva_request_bench_refused();
}

static void t_another_adapter_an_unknown_op_or_no_clock_is_refused(ctest_t *test) {
    viva_arg arg = sales_arg(BENCH_WINTER_FROM, BENCH_WINTER_TO);
    CHECK(test, viva_request_bench_open());
    CHECK(test, refused_service(0));
    CHECK(test, refused_service(2));
    CHECK(test, !refused_service(VIVA_REQUEST_SERVICE));
    CHECK(test, bench_refused_go(VIVA_OP_NONE, &arg));
    CHECK(test, bench_refused_go(VIVA_OP_TOKEN + 1, &arg));
    CHECK(test, bench_refused_go(UINT16_MAX, &arg));
    arg.now_utc = 0;
    CHECK(test, bench_refused_go(VIVA_OP_WALLETS, &arg));
}

static void t_a_clock_outside_the_years_is_refused(ctest_t *test) {
    viva_arg arg = sales_arg(BENCH_WINTER_FROM, BENCH_WINTER_TO);
    CHECK(test, viva_request_bench_open());
    arg.now_utc = -60;
    CHECK(test, bench_refused_go(VIVA_OP_WALLETS, &arg));
    arg.now_utc = VIVA_REQUEST_UTC_MAX;
    CHECK(test, bench_refused_go(VIVA_OP_WALLETS, &arg));
    arg.now_utc = VIVA_REQUEST_UTC_MAX - 1;
    CHECK(test, !bench_refused_go(VIVA_OP_WALLETS, &arg));
}

static void t_sales_windows_must_be_forward_and_at_most_seventy_two_hours(ctest_t *test) {
    viva_arg arg;
    CHECK(test, viva_request_bench_open());
    arg = sales_arg(BENCH_WINTER_FROM, BENCH_WINTER_FROM);
    CHECK(test, bench_refused_go(VIVA_OP_SALES, &arg));
    arg = sales_arg(BENCH_WINTER_FROM, BENCH_WINTER_FROM - 1);
    CHECK(test, bench_refused_go(VIVA_OP_SALES, &arg));
    arg = sales_arg(BENCH_WINTER_FROM, BENCH_WINTER_FROM + VIVA_REQUEST_WINDOW_LIMIT_S + 1);
    CHECK(test, bench_refused_go(VIVA_OP_SALES, &arg));
    arg = sales_arg(-1, BENCH_WINTER_FROM);
    CHECK(test, bench_refused_go(VIVA_OP_SALES, &arg));
    arg = sales_arg(BENCH_WINTER_FROM, BENCH_WINTER_FROM + VIVA_REQUEST_WINDOW_LIMIT_S);
    CHECK(test, !bench_refused_go(VIVA_OP_SALES, &arg));
}

static void t_a_search_page_zero_is_refused(ctest_t *test) {
    viva_arg arg = sales_arg(BENCH_WINTER_FROM, 0);
    CHECK(test, viva_request_bench_open());
    CHECK(test, bench_refused_go(VIVA_OP_ACCOUNT_TXNS, &arg));
    CHECK(test, bench_refused_go(VIVA_OP_TOKEN, &arg));
    CHECK(test, !bench_refused_go(VIVA_OP_WALLETS, &arg));
    arg.page = 1;
    CHECK(test, !bench_refused_go(VIVA_OP_ACCOUNT_TXNS, &arg));
    CHECK(test, !bench_refused_go(VIVA_OP_TOKEN, &arg));
}

static void t_a_search_window_outside_the_years_is_refused(ctest_t *test) {
    viva_arg arg = sales_arg(-1, 0);
    CHECK(test, viva_request_bench_open());
    arg.page = 1;
    CHECK(test, bench_refused_go(VIVA_OP_ACCOUNT_TXNS, &arg));
    CHECK(test, bench_refused_go(VIVA_OP_TOKEN, &arg));
    arg = sales_arg(BENCH_WINTER_FROM, VIVA_REQUEST_UTC_MAX);
    arg.page = 1;
    CHECK(test, bench_refused_go(VIVA_OP_ACCOUNT_TXNS, &arg));
    arg.to_utc = VIVA_REQUEST_UTC_MAX - 1;
    CHECK(test, !bench_refused_go(VIVA_OP_ACCOUNT_TXNS, &arg));
    arg.to_utc = BENCH_WINTER_FROM - 1;
    CHECK(test, !bench_refused_go(VIVA_OP_ACCOUNT_TXNS, &arg));
}

static void t_an_invalid_start_day_is_refused_for_every_operation(ctest_t *test) {
    viva_parse_config config;
    viva_arg arg = sales_arg(BENCH_WINTER_FROM, BENCH_WINTER_TO);
    CHECK(test, viva_request_bench_open());
    memset(&config, 0, sizeof config);
    config.start_set = 1;
    config.start_day = BANK_DAY_MIN - 1;
    bench_set_config(&config);
    arg.page = 1;
    for (uint16_t operation = VIVA_OP_SALES; operation <= VIVA_OP_TOKEN; operation++) {
        CHECK(test, bench_refused_go(operation, &arg));
    }
    config.start_day = BANK_DAY_MAX + 1;
    bench_set_config(&config);
    CHECK(test, bench_refused_go(VIVA_OP_WALLETS, &arg));
    config.start_day = BANK_DAY_MAX;
    bench_set_config(&config);
    CHECK(test, !bench_refused_go(VIVA_OP_WALLETS, &arg));
}

static void t_without_a_start_a_clock_inside_the_first_week_is_refused(ctest_t *test) {
    viva_arg arg = viva_request_bench_arg(VIVA_REQUEST_DEFAULT_HISTORY_S);
    CHECK(test, viva_request_bench_open());
    bench_no_start();
    CHECK(test, bench_refused_go(VIVA_OP_WALLETS, &arg));
    arg.now_utc = BENCH_WINTER_NOW;
    CHECK(test, !bench_refused_go(VIVA_OP_WALLETS, &arg));
}

static void t_a_missing_read_or_a_short_scratch_is_refused(ctest_t *test) {
    viva_arg arg = sales_arg(BENCH_WINTER_FROM, BENCH_WINTER_TO);
    outcall_go outgoing = viva_request_bench_go_of(VIVA_OP_SALES, &arg);
    direct_setup setup = direct_default();
    bench_sent sent;
    CHECK(test, direct_go(&outgoing, &setup) && direct_sent(&sent));
    setup.no_config = true;
    CHECK(test, direct_go(&outgoing, &setup) && viva_request_direct_refused());
    setup = direct_default();
    setup.scratch_bytes = viva_request_module.scratch_bytes - 1;
    CHECK(test, direct_go(&outgoing, &setup) && viva_request_direct_refused());
    setup.scratch_bytes = viva_request_module.scratch_bytes;
    CHECK(test, direct_go(&outgoing, &setup) && direct_sent(&sent));
}

static void t_a_refused_reservation_ends_the_go_with_nothing(ctest_t *test) {
    viva_arg arg = sales_arg(BENCH_WINTER_FROM, BENCH_WINTER_TO);
    outcall_go outgoing = viva_request_bench_go_of(VIVA_OP_SALES, &arg);
    direct_setup setup = direct_default();
    setup.no_room = true;
    CHECK(test, direct_go(&outgoing, &setup));
    CHECK_EQ_U64(test, viva_request_direct_outputs(), 0);
    outgoing.operation = VIVA_OP_NONE;
    CHECK(test, direct_go(&outgoing, &setup));
    CHECK_EQ_U64(test, viva_request_direct_outputs(), 0);
}

CTEST_SUITE("viva_request_refuse",
            {"another_adapter_an_unknown_op_or_no_clock_is_refused",
             t_another_adapter_an_unknown_op_or_no_clock_is_refused},
            {"a_clock_outside_the_years_is_refused", t_a_clock_outside_the_years_is_refused},
            {"sales_windows_must_be_forward_and_at_most_seventy_two_hours",
             t_sales_windows_must_be_forward_and_at_most_seventy_two_hours},
            {"a_search_page_zero_is_refused", t_a_search_page_zero_is_refused},
            {"a_search_window_outside_the_years_is_refused", t_a_search_window_outside_the_years_is_refused},
            {"an_invalid_start_day_is_refused_for_every_operation",
             t_an_invalid_start_day_is_refused_for_every_operation},
            {"without_a_start_a_clock_inside_the_first_week_is_refused",
             t_without_a_start_a_clock_inside_the_first_week_is_refused},
            {"a_missing_read_or_a_short_scratch_is_refused", t_a_missing_read_or_a_short_scratch_is_refused},
            {"a_refused_reservation_ends_the_go_with_nothing", t_a_refused_reservation_ends_the_go_with_nothing})
