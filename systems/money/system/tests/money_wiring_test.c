#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/system/money_system.h"
#include "systems/money/system/tests/money_bench.h"

static money_bench bench;

static ev_route kept[MONEY_BENCH_ROUTES];

static void t_the_system_builds_strict(ctest_t *test) {
    money_bench_describe(&bench);
    CHECK_EQ_U64(test, money_bench_build(&bench, EVWIRE_STRICT), EVPLAN_OK);
    CHECK(test, bench.plan.built);
    CHECK_EQ_U64(test, bench.report.finding, EVWIRE_OK);
    CHECK_EQ_U64(test, evplan_system_count(&bench.plan), MONEY_BENCH_SYSTEMS);
    CHECK_EQ_U64(test, evplan_instance_count(&bench.plan, MONEY_BENCH_MONEY), 55);
}

static void t_the_system_builds_in_bench_mode(ctest_t *test) {
    money_bench_describe(&bench);
    CHECK_EQ_U64(test, money_bench_build(&bench, EVWIRE_BENCH), EVPLAN_OK);
    CHECK_EQ_U64(test, bench.report.finding, EVWIRE_OK);
}

static void t_money_alone_builds_in_bench_mode_only(ctest_t *test) {
    money_bench_describe(&bench);
    bench.application.system_count = 1;
    bench.application.systems = &bench.systems[MONEY_BENCH_MONEY];
    bench.application.route_count = 0;
    CHECK_EQ_U64(test, money_bench_build(&bench, EVWIRE_BENCH), EVPLAN_OK);
    CHECK(test, money_bench_build(&bench, EVWIRE_STRICT) != EVPLAN_OK);
}

static bool strict_without(uint16_t removed) {
    uint16_t count = 0;
    money_bench_describe(&bench);
    for (uint16_t index = 0; index < MONEY_BENCH_ROUTES; index++) {
        if (index != removed) kept[count++] = money_bench_routes[index];
    }
    bench.application.routes = kept;
    bench.application.route_count = count;
    return money_bench_build(&bench, EVWIRE_STRICT) == EVPLAN_OK;
}

static bool is_declare_row_route(uint16_t index) {
    const uint16_t kind = money_bench_routes[index].from_kind;
    return kind == MONEY_DECLARE_ROW || kind == POS_DECLARE_ROW || kind == BANK_DECLARE_ROW ||
           kind == INVOICES_DECLARE_ROW || kind == BOOKS_DECLARE_ROW;
}

static void check_removed_range(ctest_t *test, uint16_t first, uint16_t last) {
    for (uint16_t index = first; index < last && index < MONEY_BENCH_ROUTES; index++) {
        if (!is_declare_row_route(index)) CHECK(test, !strict_without(index));
    }
}

static void t_a_route_removed_fails_the_strict_build_first_part(ctest_t *test) {
    check_removed_range(test, 0, 24);
}

static void t_a_route_removed_fails_the_strict_build_second_part(ctest_t *test) {
    check_removed_range(test, 24, 48);
}

static void t_a_route_removed_fails_the_strict_build_third_part(ctest_t *test) {
    check_removed_range(test, 48, MONEY_BENCH_ROUTES);
}

static void t_a_missing_declare_row_route_is_not_reported_by_strict_wiring(ctest_t *test) {
    for (uint16_t index = 0; index < MONEY_BENCH_ROUTES; index++) {
        if (is_declare_row_route(index)) CHECK(test, strict_without(index));
    }
}

static bool has_route_of(uint16_t kind) {
    for (uint16_t index = 0; index < MONEY_BENCH_ROUTES; index++) {
        const ev_route *route = &money_bench_routes[index];
        if ((route->from == MONEY_BENCH_MONEY && route->from_kind == kind) ||
            (route->into == MONEY_BENCH_MONEY && route->into_kind == kind)) {
            return true;
        }
    }
    return false;
}

static void t_every_foreign_kind_has_a_route(ctest_t *test) {
    for (uint16_t index = 0; index < money_foreign.entry_count; index++) {
        CHECK(test, has_route_of((uint16_t)(MONEY_FOREIGN_SCOPE * EV_SCOPE_KINDS + index)));
    }
}

static void t_every_route_is_between_money_and_another_system(ctest_t *test) {
    for (uint16_t index = 0; index < MONEY_BENCH_ROUTES; index++) {
        const ev_route *route = &money_bench_routes[index];
        CHECK(test, (route->from == MONEY_BENCH_MONEY) != (route->into == MONEY_BENCH_MONEY));
    }
}

static uint16_t count_routes(uint16_t from, uint16_t into) {
    uint16_t count = 0;
    for (uint16_t index = 0; index < MONEY_BENCH_ROUTES; index++) {
        const ev_route *route = &money_bench_routes[index];
        if (route->from == from && route->into == into) count++;
    }
    return count;
}

static void t_the_routes_of_4_8_are_counted_by_pair(ctest_t *test) {
    CHECK_EQ_U64(test, count_routes(MONEY_BENCH_FRONT, MONEY_BENCH_MONEY), 4);
    CHECK_EQ_U64(test, count_routes(MONEY_BENCH_VENUE, MONEY_BENCH_MONEY), 14);
    CHECK_EQ_U64(test, count_routes(MONEY_BENCH_OUTSIDE, MONEY_BENCH_MONEY), 19);
    CHECK_EQ_U64(test, count_routes(MONEY_BENCH_MONEY, MONEY_BENCH_VENUE), 2);
    CHECK_EQ_U64(test, count_routes(MONEY_BENCH_MONEY, MONEY_BENCH_OUTSIDE), 21);
    CHECK_EQ_U64(test, count_routes(MONEY_BENCH_MONEY, MONEY_BENCH_FRONT), 11);
    CHECK_EQ_U64(test, MONEY_BENCH_ROUTES, 71);
}

CTEST_SUITE("money_wiring",
            {"the_system_builds_strict", t_the_system_builds_strict},
            {"the_system_builds_in_bench_mode", t_the_system_builds_in_bench_mode},
            {"money_alone_builds_in_bench_mode_only", t_money_alone_builds_in_bench_mode_only},
            {"a_route_removed_fails_the_strict_build_first_part", t_a_route_removed_fails_the_strict_build_first_part},
            {"a_route_removed_fails_the_strict_build_second_part", t_a_route_removed_fails_the_strict_build_second_part},
            {"a_route_removed_fails_the_strict_build_third_part", t_a_route_removed_fails_the_strict_build_third_part},
            {"a_missing_declare_row_route_is_not_reported_by_strict_wiring",
             t_a_missing_declare_row_route_is_not_reported_by_strict_wiring},
            {"every_foreign_kind_has_a_route", t_every_foreign_kind_has_a_route},
            {"every_route_is_between_money_and_another_system", t_every_route_is_between_money_and_another_system},
            {"the_routes_of_4_8_are_counted_by_pair", t_the_routes_of_4_8_are_counted_by_pair})
