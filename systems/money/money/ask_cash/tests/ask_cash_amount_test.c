#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_cash/tests/ask_cash_bench.h"

enum { ADD = MONEY_TOOL_ADD_CASH_ENTRY, COUNT = MONEY_TOOL_RECORD_CASH_COUNT, ARGS_BYTES = 512 };

static const char amount_rule[] = "amount: give euro as a number from 0.01 to 20000 with at most two decimals, for "
                                  "example 45.50.\n";
static const char total_rule[] = "total: give euro as a number from 0 to 100000 with at most two decimals.\n";
static char arguments[ARGS_BYTES];

typedef struct accepted_amount {
    const char *given;
    int32_t cents;
} accepted_amount;

static const accepted_amount accepted[] = {
    {"45", 4500},         {"45.5", 4550},       {"45.50", 4550},      {"0.01", 1},          {"0.1", 10},
    {"20000", 2000000},   {"20000.0", 2000000}, {"20000.00", 2000000}, {"1849.3", 184930}, {"9.99", 999},
};

static const char *const refused[] = {
    "45.505", "0.001", "\"45,50\"", "\"€45\"", "\"45.50\"", "\"45\"", "-5",   "-0",   "0",    "0.0",  "0.00", "20000.01",
    "20001",  "100000", "1e2",      "1E2",     "4.5e1",     "45.5e0", "true", "null", "[45]", "{}",   "12345678",
};

static const char *entry_args(const char *amount) {
    strcpy(arguments, "{\"direction\":\"out\",\"counterparty\":\"Shop\",\"note\":\"tape\",\"amount\":");
    strcat(arguments, amount);
    strcat(arguments, "}");
    return arguments;
}

static const char *total_args(const char *total) {
    strcpy(arguments, "{\"total\":");
    strcat(arguments, total);
    strcat(arguments, "}");
    return arguments;
}

static void t_an_amount_in_euro_with_up_to_two_decimals_is_taken_exactly(ctest_t *test) {
    for (size_t index = 0; index < sizeof accepted / sizeof accepted[0]; index++) {
        cash_bench_added added = cash_bench_entry_of(CASH_BENCH_NIGHT, LEDGER_SHARED_OUT, accepted[index].cents);
        added.counterparty = "Shop";
        added.note = "tape";
        CHECK(test, cash_bench_start());
        CHECK(test, cash_bench_adds(ADD, entry_args(accepted[index].given), &added));
    }
}

static void t_every_other_amount_form_is_refused_naming_the_argument(ctest_t *test) {
    CHECK(test, cash_bench_start());
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, cash_bench_refused(ADD, entry_args(refused[index]), amount_rule));
    }
    CHECK(test, cash_bench_broken(ADD, "{\"direction\":\"out\",\"amount\":1.}"));
}

static void t_the_one_amount_text_names_the_argument_the_range_and_an_example(ctest_t *test) {
    const char *const forms[] = {"0.001", "\"1,50\"", "-5"};
    CHECK(test, cash_bench_start());
    for (size_t index = 0; index < sizeof forms / sizeof forms[0]; index++) {
        CHECK(test, cash_bench_refused(ADD, entry_args(forms[index]), amount_rule));
    }
    CHECK(test, strncmp(amount_rule, "amount: ", 8) == 0 && strstr(amount_rule, " from 0.01 to 20000 ") != NULL);
    CHECK(test, strstr(amount_rule, " with at most two decimals, for example 45.50.\n") != NULL);
}

static void t_the_largest_amount_books_exactly_twenty_thousand(ctest_t *test) {
    cash_bench_added added = cash_bench_entry_of(CASH_BENCH_NIGHT, LEDGER_SHARED_IN, 2000000);
    added.request.kind = LEDGER_SHARED_KIND_TRANSFER;
    added.request.category = LEDGER_SHARED_CATEGORY_OWNER_TRANSFER;
    added.counterparty = "Owner";
    added.note = "float";
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"in\",\"amount\":20000,\"counterparty\":\"Owner\",\"note\":"
                                     "\"float\",\"kind\":\"transfer\",\"category\":\"owner_transfer\"}",
                                &added));
}

static void t_a_comma_or_a_currency_sign_is_refused_as_text(ctest_t *test) {
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_refused(ADD, entry_args("\"12,50\""), amount_rule));
    CHECK(test, cash_bench_refused(ADD, entry_args("\"EUR 12.50\""), amount_rule));
    CHECK(test, cash_bench_refused(ADD, entry_args("\"12.50 €\""), amount_rule));
}

static void t_a_replacement_amount_follows_the_same_rule(ctest_t *test) {
    cash_bench_entry entry = {.date = "2026-12-05", .direction = LEDGER_SHARED_OUT, .kind = LEDGER_SHARED_KIND_EXPENSE,
                              .category = LEDGER_SHARED_CATEGORY_SUPPLIES, .amount_cents = 1234,
                              .counterparty = "Shop", .note = "tape"};
    cash_bench_added added = cash_bench_entry_of(cash_bench_day("2026-12-05"), LEDGER_SHARED_OUT, 1230);
    added.request.category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    added.request.replaces = 1;
    added.counterparty = "Shop";
    added.note = "tape";
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_add(&entry) == 1u && cash_bench_void(1, "typo"));
    CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":1,\"amount\":12.345}", amount_rule));
    CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":1,\"amount\":0}", amount_rule));
    CHECK(test, cash_bench_adds(ADD, "{\"replaces_entry_id\":1,\"amount\":12.3}", &added));
}

static money_ledger_count count_of(int32_t counted_cents, uint8_t flags) {
    money_ledger_count request = {.night = CASH_BENCH_NIGHT, .counted_cents = counted_cents, .flags = flags};
    return request;
}

static void t_a_count_takes_zero_to_one_hundred_thousand_euro(ctest_t *test) {
    money_ledger_count zero = count_of(0, LEDGER_SHARED_COUNT_SETTLE);
    money_ledger_count most = count_of(10000000, 0);
    money_ledger_count coins = count_of(50, LEDGER_SHARED_COUNT_HAS_PIECES);
    coins.coins_cents = 50;
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_counts("{\"total\":0}", &zero, NULL));
    CHECK(test, cash_bench_counts("{\"total\":100000,\"book_difference\":false}", &most, NULL));
    CHECK(test, cash_bench_counts("{\"coins\":0.5,\"book_difference\":false}", &coins, NULL));
}

static void t_a_count_amount_in_any_other_form_is_refused(ctest_t *test) {
    const char *const bad[] = {"100000.01", "1.234", "\"5\"", "-1", "1e3", "true", "\"5,00\""};
    CHECK(test, cash_bench_start());
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, cash_bench_refused(COUNT, total_args(bad[index]), total_rule));
    }
}

static void t_amounts_reach_the_count_request_in_cents(ctest_t *test) {
    money_ledger_count low = count_of(100, 0);
    money_ledger_count high = count_of(106, 0);
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_counts("{\"total\":1,\"book_difference\":false}", &low, NULL));
    CHECK(test, cash_bench_counts("{\"total\":1.06,\"book_difference\":false}", &high, NULL));
}

CTEST_SUITE("ask_cash_amount",
            {"an_amount_in_euro_with_up_to_two_decimals_is_taken_exactly",
             t_an_amount_in_euro_with_up_to_two_decimals_is_taken_exactly},
            {"every_other_amount_form_is_refused_naming_the_argument",
             t_every_other_amount_form_is_refused_naming_the_argument},
            {"the_one_amount_text_names_the_argument_the_range_and_an_example",
             t_the_one_amount_text_names_the_argument_the_range_and_an_example},
            {"the_largest_amount_books_exactly_twenty_thousand", t_the_largest_amount_books_exactly_twenty_thousand},
            {"a_comma_or_a_currency_sign_is_refused_as_text", t_a_comma_or_a_currency_sign_is_refused_as_text},
            {"a_replacement_amount_follows_the_same_rule", t_a_replacement_amount_follows_the_same_rule},
            {"a_count_takes_zero_to_one_hundred_thousand_euro", t_a_count_takes_zero_to_one_hundred_thousand_euro},
            {"a_count_amount_in_any_other_form_is_refused", t_a_count_amount_in_any_other_form_is_refused},
            {"amounts_reach_the_count_request_in_cents", t_amounts_reach_the_count_request_in_cents})
