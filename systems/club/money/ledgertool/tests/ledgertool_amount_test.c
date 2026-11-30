#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledgertool/tests/ltfx.h"

static const char amount_rule[] = "amount: give euro as a number from 0.01 to 20000 with at most two decimals, for "
                                  "example 45.50.\n";
static char g_args[512];

typedef struct {
    const char *given;
    const char *shown;
} accepted_t;

static const accepted_t accepted[] = {
    {"45", "45.00"},         {"45.5", "45.50"},       {"45.50", "45.50"},   {"0.01", "0.01"},
    {"0.1", "0.10"},         {"20000", "20000.00"},   {"20000.0", "20000.00"}, {"20000.00", "20000.00"},
    {"1849.3", "1849.30"},   {"9.99", "9.99"},
};

static const char *const refused[] = {
    "45.505", "0.001", "\"45,50\"", "\"€45\"", "\"45.50\"", "\"45\"", "-5", "-0", "0", "0.0", "0.00",
    "20000.01", "20001", "100000", "1e2", "1E2", "4.5e1", "45.5e0", "true", "null", "[45]", "{}",
    "12345678", "1.",
};

static const char *entry_args(const char *amount) {
    if (strcmp(amount, "1.") == 0) return "{\"direction\":\"out\",\"amount\":1.}";
    strcpy(g_args, "{\"direction\":\"out\",\"counterparty\":\"Shop\",\"note\":\"tape\",\"amount\":");
    strcat(g_args, amount);
    strcat(g_args, "}");
    return g_args;
}

static bool open_ledger(void) {
    return ltfx_open(ltfx_local("2026-12-06", 18, 0));
}

static void t_an_amount_in_euro_with_up_to_two_decimals_is_taken_exactly(ctest_t *t) {
    static char expected[256];
    size_t at;
    for (at = 0; at < sizeof accepted / sizeof accepted[0]; at++) {
        bool is_error = true;
        const char *text;
        CHECK(t, open_ledger());
        text = ltfx_call("add_cash_entry", entry_args(accepted[at].given), &is_error);
        CHECK(t, !is_error);
        strcpy(expected, "2026-12-06 entry 1: out ");
        strcat(expected, accepted[at].shown);
        strcat(expected, " | expense/operations | Shop | balance -");
        strcat(expected, accepted[at].shown);
        strcat(expected, " | by Ana Petrova 2026-12-06 18:00 | note: tape");
        CHECK_EQ_STR(t, ltfx_line(text, 1), expected);
    }
}

static void t_every_other_amount_form_is_refused_naming_the_argument(ctest_t *t) {
    size_t at;
    CHECK(t, open_ledger());
    for (at = 0; at < sizeof refused / sizeof refused[0]; at++) {
        bool is_error = false;
        const char *arguments = entry_args(refused[at]);
        const char *text = ltfx_call("add_cash_entry", arguments, &is_error);
        if (strcmp(text, "(arguments are not JSON)") == 0) continue;
        CHECK_EQ_STR(t, text, amount_rule);
        CHECK(t, is_error);
    }
    CHECK_EQ_U64(t, ltfx_ctx()->ledger->n_entries, 0);
}

static void t_the_one_amount_text_names_the_argument_the_range_and_an_example(ctest_t *t) {
    const char *const forms[] = {"0.001", "\"1,50\"", "-5"};
    size_t at;
    CHECK(t, open_ledger());
    for (at = 0; at < sizeof forms / sizeof forms[0]; at++) {
        bool is_error = false;
        const char *text = ltfx_call("add_cash_entry", entry_args(forms[at]), &is_error);
        CHECK(t, is_error);
        CHECK(t, strncmp(text, "amount: ", 8) == 0);
        CHECK(t, strstr(text, " from 0.01 to 20000 ") != NULL);
        CHECK(t, strstr(text, " with at most two decimals, ") != NULL);
        CHECK(t, strstr(text, "for example 45.50.\n") != NULL);
        CHECK_EQ_STR(t, text, amount_rule);
    }
    CHECK_EQ_U64(t, ltfx_ctx()->ledger->n_entries, 0);
}

static void t_the_largest_amount_books_exactly_twenty_thousand(ctest_t *t) {
    CHECK(t, open_ledger());
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("add_cash_entry", "{\"direction\":\"in\",\"amount\":20000,\"counterparty\":"
                                                        "\"Owner\",\"note\":\"float\",\"kind\":\"transfer\","
                                                        "\"category\":\"owner_transfer\"}"),
                              2),
                 "Book balance now: 20000.00 EUR.");
    CHECK_EQ_I64(t, ledger_balance(ltfx_ctx()->ledger), 2000000);
}

static void t_a_comma_or_a_currency_sign_is_refused_as_text(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_ledger());
    CHECK_EQ_STR(t, ltfx_call("add_cash_entry", entry_args("\"12,50\""), &is_error), amount_rule);
    CHECK_EQ_STR(t, ltfx_call("add_cash_entry", entry_args("\"EUR 12.50\""), &is_error), amount_rule);
    CHECK_EQ_STR(t, ltfx_call("add_cash_entry", entry_args("\"12.50 €\""), &is_error), amount_rule);
    CHECK(t, is_error);
}

static void t_a_replacement_amount_follows_the_same_rule(ctest_t *t) {
    ledger_entry_t entry = ltfx_entry("2026-12-05", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, 1234);
    bool is_error = false;
    CHECK(t, open_ledger());
    CHECK(t, ltfx_add(&entry, "Shop", "tape") == 1 && ltfx_void(1, "typo"));
    CHECK_EQ_STR(t, ltfx_call("add_cash_entry", "{\"replaces_entry_id\":1,\"amount\":12.345}", &is_error),
                 amount_rule);
    CHECK_EQ_STR(t, ltfx_call("add_cash_entry", "{\"replaces_entry_id\":1,\"amount\":0}", &is_error), amount_rule);
    CHECK(t, strstr(ltfx_ok("add_cash_entry", "{\"replaces_entry_id\":1,\"amount\":12.3}"), "out 12.30 |") != NULL);
}

static void t_a_count_takes_zero_to_one_hundred_thousand_euro(ctest_t *t) {
    CHECK(t, open_ledger());
    CHECK(t, strstr(ltfx_ok("record_cash_count", "{\"total\":0}"), "counted 0.00 | book 0.00 | difference +0.00 "
                                                                   "(exact)") != NULL);
    CHECK(t, strstr(ltfx_ok("record_cash_count", "{\"total\":100000,\"book_difference\":false}"),
                    "counted 100000.00 | book 0.00 | difference +100000.00 (over 50.00: a real gap, walk the cash "
                    "path)") != NULL);
    CHECK(t, strstr(ltfx_ok("record_cash_count", "{\"coins\":0.5,\"book_difference\":false}"),
                    "counted 0.50 = coins 0.50 |") != NULL);
}

static void t_a_count_amount_in_any_other_form_is_refused(ctest_t *t) {
    static const char total_rule[] = "total: give euro as a number from 0 to 100000 with at most two decimals.\n";
    const char *const bad[] = {"100000.01", "1.234", "\"5\"", "-1", "1e3", "true", "\"5,00\""};
    size_t at;
    CHECK(t, open_ledger());
    for (at = 0; at < sizeof bad / sizeof bad[0]; at++) {
        bool is_error = false;
        strcpy(g_args, "{\"total\":");
        strcat(g_args, bad[at]);
        strcat(g_args, "}");
        CHECK_EQ_STR(t, ltfx_call("record_cash_count", g_args, &is_error), total_rule);
        CHECK(t, is_error);
    }
    CHECK_EQ_U64(t, ltfx_ctx()->ledger->n_counts, 0);
}

static void t_amounts_are_shown_with_two_decimals_and_signed_differences(ctest_t *t) {
    ledger_entry_t entry = ltfx_entry("2026-12-05", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 105);
    CHECK(t, open_ledger());
    CHECK(t, ltfx_add(&entry, "Door", "door") == 1);
    CHECK(t, strstr(ltfx_ok("record_cash_count", "{\"total\":1,\"book_difference\":false}"),
                    "counted 1.00 | book 1.05 | difference -0.05 (within 10.00: till change)") != NULL);
    CHECK(t, strstr(ltfx_ok("record_cash_count", "{\"total\":1.06,\"book_difference\":false}"),
                    "difference +0.01 (within 10.00: till change)") != NULL);
}

CTEST_SUITE("ledgertool_amount",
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
            {"amounts_are_shown_with_two_decimals_and_signed_differences",
             t_amounts_are_shown_with_two_decimals_and_signed_differences})
