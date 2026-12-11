#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/viva/vvcase_new.h"

enum { FIRST = -15, POINTS = 6 };

typedef struct crash_row {
    const char *operation;
    uint32_t most;
} crash_row;

static const crash_row sales_row = {"api.transactions", 2};
static const crash_row token_row = {"connect.token", 2};
static const crash_row account_row = {"dataservices.v2.accounttransactions.search", 3};

static const char *const kept[] = {
    "viva: last successful pull 2026-01-01",
    "Wallet 4410021 (primary, EUR): balance 1250.40 EUR",
    "1 saved beneficiary",
    "Wallet transactions 2025-12-31 to 2026-01-01: 1.",
};

static vvcase_new_work work;

static bool has(const char *part) {
    return core_str_find(core_buf_str(&work.transcript), core_str_from_cstr(part)) != CORE_NPOS;
}

static bool all_kept(void) {
    for (size_t index = 0; index < sizeof kept / sizeof kept[0]; index++) {
        if (!has(kept[index])) return false;
    }
    return true;
}

static uint64_t served_at(const char *name, const crash_row *row) {
    vvcase_crash_at crash_at = {row->operation, 0};
    if (vvcase_new_crash(&work, vvcase_crash_named(name), &crash_at) != VVCASE_NEW_OK) return 0;
    return work.runner.crash.served >= 1 && all_kept() ? work.runner.crash.served_at : 0;
}

static void check_point(ctest_t *test, const crash_row *row, uint64_t point) {
    vvcase_crash_at crash_at = {row->operation, point};
    const parity_new_crash *crash = &work.runner.crash;
    CHECK_EQ_I64(test, vvcase_new_crash(&work, vvcase_crash_named("crash_read"), &crash_at), VVCASE_NEW_OK);
    CHECK_EQ_U64(test, crash->crashes, 1);
    CHECK_EQ_U64(test, crash->open_calls, 0);
    CHECK(test, crash->served >= 1 && crash->served <= row->most);
    CHECK(test, has("waiting changes 0; failed changes 0; idle.\\n\n"));
    CHECK(test, all_kept());
}

static void sweep(ctest_t *test, const crash_row *row, int64_t first) {
    uint64_t served = served_at("crash_read", row);
    CHECK(test, served > (uint64_t)-FIRST);
    if (served <= (uint64_t)-FIRST) return;
    for (int64_t offset = first; offset < first + POINTS; offset++) {
        check_point(test, row, (uint64_t)((int64_t)served + offset));
    }
}

static uint32_t token_rounds(void) {
    core_str_t rest = core_buf_str(&work.exchanges);
    core_str_t line = core_str_from_cstr("exchange viva connect.token 200 ");
    uint32_t count = 0;
    while (core_str_split_once(rest, line, NULL, &rest)) count++;
    return count;
}

static void check_round(ctest_t *test, uint64_t point) {
    vvcase_crash_at crash_at = {account_row.operation, point};
    CHECK_EQ_I64(test, vvcase_new_crash(&work, vvcase_crash_named("crash_search"), &crash_at), VVCASE_NEW_OK);
    CHECK_EQ_U64(test, work.runner.crash.crashes, 1);
    CHECK_EQ_U64(test, work.runner.crash.open_calls, 0);
    CHECK(test, token_rounds() <= 2);
    CHECK(test, has("waiting changes 0; failed changes 0; idle.\\n\n"));
    CHECK(test, all_kept());
}

static void search_round(ctest_t *test, int64_t first) {
    uint64_t served = served_at("crash_search", &account_row);
    CHECK(test, served > (uint64_t)-FIRST);
    if (served <= (uint64_t)-FIRST) return;
    for (int64_t offset = first; offset < first + POINTS; offset++) {
        check_round(test, (uint64_t)((int64_t)served + offset));
    }
}

static void t_sales_first(ctest_t *test) { sweep(test, &sales_row, FIRST); }
static void t_sales_second(ctest_t *test) { sweep(test, &sales_row, FIRST + POINTS); }
static void t_sales_third(ctest_t *test) { sweep(test, &sales_row, FIRST + 2 * POINTS); }
static void t_sales_last(ctest_t *test) { sweep(test, &sales_row, FIRST + 3 * POINTS); }
static void t_token_first(ctest_t *test) { sweep(test, &token_row, FIRST); }
static void t_token_second(ctest_t *test) { sweep(test, &token_row, FIRST + POINTS); }
static void t_token_third(ctest_t *test) { sweep(test, &token_row, FIRST + 2 * POINTS); }
static void t_token_last(ctest_t *test) { sweep(test, &token_row, FIRST + 3 * POINTS); }
static void t_account_first(ctest_t *test) { sweep(test, &account_row, FIRST); }
static void t_account_second(ctest_t *test) { sweep(test, &account_row, FIRST + POINTS); }
static void t_account_third(ctest_t *test) { sweep(test, &account_row, FIRST + 2 * POINTS); }
static void t_account_last(ctest_t *test) { sweep(test, &account_row, FIRST + 3 * POINTS); }
static void t_search_first(ctest_t *test) { search_round(test, FIRST); }
static void t_search_second(ctest_t *test) { search_round(test, FIRST + POINTS); }
static void t_search_third(ctest_t *test) { search_round(test, FIRST + 2 * POINTS); }
static void t_search_last(ctest_t *test) { search_round(test, FIRST + 3 * POINTS); }

CTEST_SUITE("viva_crash", {"sales_first", t_sales_first}, {"sales_second", t_sales_second},
            {"sales_third", t_sales_third}, {"sales_last", t_sales_last}, {"token_first", t_token_first},
            {"token_second", t_token_second}, {"token_third", t_token_third}, {"token_last", t_token_last},
            {"account_first", t_account_first}, {"account_second", t_account_second},
            {"account_third", t_account_third}, {"account_last", t_account_last},
            {"search_first", t_search_first}, {"search_second", t_search_second},
            {"search_third", t_search_third}, {"search_last", t_search_last})
