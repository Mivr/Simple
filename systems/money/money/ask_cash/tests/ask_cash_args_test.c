#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_cash/tests/ask_cash_bench.h"

enum {
    LIST = MONEY_TOOL_LIST_CASH_LEDGER,
    BALANCE = MONEY_TOOL_GET_CASH_BALANCE,
    SUMMARY = MONEY_TOOL_GET_CASH_SUMMARY,
    COUNTS = MONEY_TOOL_LIST_CASH_COUNTS,
    ADD = MONEY_TOOL_ADD_CASH_ENTRY,
    VOID = MONEY_TOOL_VOID_CASH_ENTRY,
    COUNT = MONEY_TOOL_RECORD_CASH_COUNT,
    TILL = MONEY_TOOL_BOOK_TILL_CASH,
    ARGS_BYTES = 16384,
    EXPECTED_BYTES = 1024
};

static const char listing_night[] = ": give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n";
static const char write_night[] = "date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, "
                                  "2026-12-06.\n";
static const char good_entry[] = "\"direction\":\"out\",\"amount\":5,\"counterparty\":\"Shop\",\"note\":\"tape\"";
static char arguments[ARGS_BYTES];
static char wanted[EXPECTED_BYTES];

static bool open_with_one_entry(void) {
    cash_bench_entry entry = {.date = "2026-12-01", .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                              .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .amount_cents = 5000,
                              .counterparty = "Door", .note = "door cash"};
    return cash_bench_start() && cash_bench_add(&entry) == 1u;
}

static const char *entry_with(const char *extra) {
    strcpy(arguments, "{");
    strcat(arguments, good_entry);
    strcat(arguments, extra);
    strcat(arguments, "}");
    return arguments;
}

static const char *named(const char *name, const char *rest) {
    strcpy(wanted, name);
    strcat(wanted, rest);
    return wanted;
}

static const char *wrapped(const char *before, const char *middle, const char *after) {
    strcpy(arguments, before);
    strcat(arguments, middle);
    strcat(arguments, after);
    return arguments;
}

static void t_every_tool_refuses_arguments_that_are_not_an_object(ctest_t *test) {
    CHECK(test, open_with_one_entry());
    for (uint16_t tool = LIST; tool <= TILL; tool++) {
        CHECK(test, cash_bench_broken(tool, "[1]"));
        CHECK(test, cash_bench_broken(tool, "\"x\""));
    }
}

static void t_every_tool_names_an_unknown_argument_first(ctest_t *test) {
    CHECK(test, open_with_one_entry());
    for (uint16_t tool = LIST; tool <= TILL; tool++) {
        CHECK(test, cash_bench_refused(tool, "{\"colour\":1,\"date\":\"bad\"}", "unknown argument: colour.\n"));
    }
}

static void t_an_unknown_name_is_cut_to_64_bytes_on_a_character(ctest_t *test) {
    static char name[256];
    CHECK(test, open_with_one_entry());
    strcpy(name, "a");
    strcat(name, cash_bench_repeat("Ж", 40));
    strcpy(wanted, "unknown argument: a");
    strcat(wanted, cash_bench_repeat("Ж", 31));
    strcat(wanted, ".\n");
    CHECK(test, cash_bench_refused(BALANCE, wrapped("{\"", name, "\":1}"), wanted));
    strcpy(name, cash_bench_repeat("b", 70));
    strcpy(wanted, "unknown argument: ");
    strcat(wanted, cash_bench_repeat("b", 64));
    strcat(wanted, ".\n");
    CHECK(test, cash_bench_refused(COUNTS, wrapped("{\"", name, "\":1}"), wanted));
}

static void t_a_listing_date_must_be_a_night_of_this_century(ctest_t *test) {
    const char *const bad[] = {"{\"from_date\":\"2026-13-01\"}", "{\"from_date\":\"2026-12-1\"}",
                               "{\"from_date\":\"1999-12-31\"}", "{\"from_date\":\"2100-01-01\"}",
                               "{\"from_date\":20261204}",       "{\"from_date\":\"04.12.2026\"}"};
    CHECK(test, open_with_one_entry());
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, cash_bench_refused(LIST, bad[index], named("from_date", listing_night)));
    }
    CHECK(test, cash_bench_refused(COUNTS, "{\"to_date\":\"2026-02-30\"}", named("to_date", listing_night)));
    CHECK(test, cash_bench_refused(BALANCE, "{\"date\":\"\"}", named("date", listing_night)));
    CHECK(test, cash_bench_refused(SUMMARY, "{\"from_date\":\"x\",\"to_date\":\"2026-12-01\"}",
                                   named("from_date", listing_night)));
}

static void t_a_range_is_ordered_and_at_most_366_nights(ctest_t *test) {
    money_answered_cash_books answered = {.first_night = cash_bench_day("2025-12-01"),
                                          .last_night = cash_bench_day("2026-12-01")};
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(LIST, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-04\"}",
                                   "to_date: must not be before from_date.\n"));
    CHECK(test, cash_bench_refused(COUNTS, "{\"from_date\":\"2026-12-07\"}", "to_date: must not be before from_date.\n"));
    CHECK(test, cash_bench_refused(SUMMARY, "{\"from_date\":\"2025-12-01\",\"to_date\":\"2026-12-02\"}",
                                   "from_date, to_date: the range holds 367 nights; at most 366.\n"));
    CHECK(test, cash_bench_read_is(SUMMARY, "{\"from_date\":\"2025-12-01\",\"to_date\":\"2026-12-01\"}", &answered));
}

static void t_the_summary_needs_both_dates(ctest_t *test) {
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(SUMMARY, "{}", "from_date: required.\n"));
    CHECK(test, cash_bench_refused(SUMMARY, "{\"to_date\":\"2026-12-01\"}", "from_date: required.\n"));
    CHECK(test, cash_bench_refused(SUMMARY, "{\"from_date\":\"2026-12-01\"}", "to_date: required.\n"));
}

static void t_an_offset_is_a_whole_number_within_its_tool_limit(ctest_t *test) {
    const char *const bad[] = {"-1", "1.5", "\"3\"", "6657", "1e2", "true"};
    money_answered_cash_books answered = {.first_night = CASH_BENCH_NIGHT - 6, .last_night = CASH_BENCH_NIGHT,
                                          .offset = 6656};
    CHECK(test, open_with_one_entry());
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, cash_bench_refused(LIST, wrapped("{\"offset\":", bad[index], "}"),
                                       "offset: give a whole number from 0 to 6656.\n"));
    }
    CHECK(test, cash_bench_refused(COUNTS, "{\"offset\":513}", "offset: give a whole number from 0 to 512.\n"));
    CHECK(test, cash_bench_refused(SUMMARY, "{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-01\",\"offset\":367}",
                                   "offset: give a whole number from 0 to 366.\n"));
    CHECK(test, cash_bench_read_is(LIST, "{\"offset\":6656}", &answered));
}

static void t_a_filter_value_must_be_one_of_its_names(ctest_t *test) {
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(LIST, "{\"kind\":\"salary\"}",
                                   "kind: give one of income, expense, refund, transfer, correction, opening.\n"));
    CHECK(test, cash_bench_refused(LIST, "{\"category\":\"Supplies\"}",
                                   "category: give one of operations, supplies, materials, delivery_handling, "
                                   "supplier_delivery, transport_waste, staff_advance, owner_transfer, pass_through, "
                                   "count_reconciliation.\n"));
    CHECK(test, cash_bench_refused(LIST, "{\"direction\":\"sideways\"}", "direction: give in or out.\n"));
    CHECK(test, cash_bench_refused(LIST, "{\"direction\":1}", "direction: give in or out.\n"));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"till\":\"kitchen\""), "till: give door or bar.\n"));
}

static void t_a_write_date_is_not_after_the_current_night(ctest_t *test) {
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"date\":\"2026-12-07\""), write_night));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"date\":\"7 Dec\""), write_night));
    CHECK(test, cash_bench_refused(COUNT, "{\"date\":\"2026-12-07\",\"total\":1}", write_night));
    CHECK(test, cash_bench_refused(TILL, "{\"date\":\"2026-12-07\"}", write_night));
    CHECK(test, cash_bench_refused(TILL, "{\"date\":\"1999-12-31\"}", write_night));
    CHECK(test, cash_bench_refused(TILL, "{}", "date: required.\n"));
}

static void t_an_entry_id_is_a_whole_number_of_an_existing_entry(ctest_t *test) {
    const char *const bad[] = {"0", "6145", "\"1\"", "1.0", "-1"};
    CHECK(test, open_with_one_entry());
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, cash_bench_refused(VOID, wrapped("{\"reason\":\"x\",\"entry_id\":", bad[index], "}"),
                                       "entry_id: give a whole number from 1 to 6144.\n"));
    }
    CHECK(test, cash_bench_refused(VOID, "{\"entry_id\":99,\"reason\":\"x\"}", "entry_id: no entry 99 in the cash ledger.\n"));
    CHECK(test, cash_bench_refused(VOID, "{\"reason\":\"x\"}", "entry_id: required.\n"));
    CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":2}", "replaces_entry_id: no entry 2 in the cash ledger.\n"));
    CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":0}",
                                   "replaces_entry_id: give a whole number from 1 to 6144.\n"));
}

static void t_an_entry_needs_direction_amount_counterparty_and_note(ctest_t *test) {
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(ADD, "{}", "direction: required.\n"));
    CHECK(test, cash_bench_refused(ADD, "{\"direction\":\"out\"}", "amount: required.\n"));
    CHECK(test, cash_bench_refused(ADD, "{\"direction\":\"out\",\"amount\":5}", "counterparty: required.\n"));
    CHECK(test, cash_bench_refused(ADD, "{\"direction\":\"out\",\"amount\":5,\"counterparty\":\"Shop\"}",
                                   "note: required.\n"));
    CHECK(test, cash_bench_refused(VOID, "{\"entry_id\":1}", "reason: required.\n"));
}

static void t_texts_have_byte_limits_and_no_line_breaks(ctest_t *test) {
    static const char counterparty_rule[] = "counterparty: give 1 to 32 bytes of text without line breaks (about 16 "
                                            "Cyrillic or 32 Latin letters).\n";
    static const char note_rule[] = "note: give 1 to 768 bytes of text without line breaks.\n";
    static const char given[] = "{\"direction\":\"out\",\"amount\":5,";
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(ADD, wrapped(given, "\"counterparty\":\"\"}", ""), counterparty_rule));
    CHECK(test, cash_bench_refused(ADD, wrapped(given, "\"counterparty\":\"a\\nb\"}", ""), counterparty_rule));
    CHECK(test, cash_bench_refused(ADD, wrapped("{\"direction\":\"out\",\"amount\":5,\"counterparty\":\"",
                                                cash_bench_repeat("Ж", 17), "\"}"),
                                   counterparty_rule));
    CHECK(test, cash_bench_refused(ADD, wrapped(given, "\"counterparty\":7}", ""), counterparty_rule));
    CHECK(test, cash_bench_refused(ADD, wrapped(given, "\"counterparty\":\"S\",\"note\":\"\"}", ""), note_rule));
    CHECK(test, cash_bench_refused(ADD, wrapped(given, "\"counterparty\":\"S\",\"note\":\"a\\tb\"}", ""), note_rule));
    CHECK(test, cash_bench_refused(ADD, wrapped("{\"direction\":\"out\",\"amount\":5,\"counterparty\":\"S\",\"note\":\"",
                                                cash_bench_repeat("n", 769), "\"}"),
                                   note_rule));
}

static void t_a_reason_and_a_count_note_have_their_own_limits(ctest_t *test) {
    static const char reason_rule[] = "reason: give 1 to 52 bytes of text without line breaks (about 26 Cyrillic or "
                                      "52 Latin letters).\n";
    static const char note_rule[] = "note: give at most 768 bytes of text without line breaks.\n";
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(VOID, "{\"entry_id\":1,\"reason\":\"\"}", reason_rule));
    CHECK(test, cash_bench_refused(VOID, "{\"entry_id\":1,\"reason\":\"\\u0007\"}", reason_rule));
    CHECK(test, cash_bench_refused(VOID, wrapped("{\"entry_id\":1,\"reason\":\"", cash_bench_repeat("Ж", 27), "\"}"),
                                   reason_rule));
    CHECK(test, cash_bench_refused(COUNT, wrapped("{\"total\":50,\"note\":\"", cash_bench_repeat("n", 769), "\"}"),
                                   note_rule));
    CHECK(test, cash_bench_refused(COUNT, "{\"total\":50,\"note\":\"\\u007f\"}", note_rule));
}

static void t_a_flag_is_true_or_false(ctest_t *test) {
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"before_count\":\"yes\""), "before_count: give true or false.\n"));
    CHECK(test, cash_bench_refused(VOID, "{\"entry_id\":1,\"reason\":\"x\",\"before_count\":1}",
                                   "before_count: give true or false.\n"));
    CHECK(test, cash_bench_refused(TILL, "{\"date\":\"2026-12-01\",\"before_count\":null}",
                                   "before_count: give true or false.\n"));
    CHECK(test, cash_bench_refused(COUNT, "{\"total\":1,\"book_difference\":\"no\"}",
                                   "book_difference: give true or false.\n"));
}

static void t_the_kind_fixes_the_direction(ctest_t *test) {
    static const char inward[] = "{\"direction\":\"in\",\"amount\":5,\"counterparty\":\"G\",\"note\":\"n\",\"kind\":";
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"kind\":\"income\""),
                                   "direction: an entry of kind income is always in.\n"));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"kind\":\"opening\""),
                                   "direction: an entry of kind opening is always in.\n"));
    CHECK(test, cash_bench_refused(ADD, wrapped(inward, "\"refund\"}", ""),
                                   "direction: an entry of kind refund is always out.\n"));
    CHECK(test, cash_bench_refused(ADD, wrapped(inward, "\"expense\"}", ""),
                                   "direction: an entry of kind expense is always out.\n"));
}

static void t_the_kind_limits_the_categories(ctest_t *test) {
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"category\":\"staff_advance\""),
                                   "category: an entry of kind expense takes operations, supplies, materials, "
                                   "delivery_handling, supplier_delivery or transport_waste.\n"));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"kind\":\"refund\",\"category\":\"supplies\""),
                                   "category: an entry of kind refund takes operations.\n"));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"kind\":\"correction\",\"category\":\"operations\""),
                                   "category: an entry of kind correction takes count_reconciliation.\n"));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"kind\":\"transfer\",\"category\":\"operations\""),
                                   "category: an entry of kind transfer takes owner_transfer, staff_advance or "
                                   "pass_through.\n"));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"kind\":\"transfer\""),
                                   "category: required for kind transfer: owner_transfer, staff_advance or "
                                   "pass_through.\n"));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"till\":\"bar\""), "till: only an income entry comes from a till.\n"));
}

static void t_add_checks_replaces_first_then_schema_order(ctest_t *test) {
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(ADD, "{\"direction\":\"up\",\"replaces_entry_id\":7}",
                                   "replaces_entry_id: no entry 7 in the cash ledger.\n"));
    CHECK(test, cash_bench_refused(ADD, "{\"direction\":\"up\",\"amount\":-1}", "direction: give in or out.\n"));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"date\":\"x\",\"kind\":\"x\""), write_night));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"kind\":\"x\",\"category\":\"x\""),
                                   "kind: give one of income, expense, refund, transfer, correction, opening.\n"));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"kind\":\"income\",\"date\":\"2026-12-09\""),
                                   "direction: an entry of kind income is always in.\n"));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"kind\":\"expense\",\"date\":\"2026-12-09\""), write_night));
    CHECK(test, cash_bench_refused(ADD, entry_with(",\"till\":\"bar\",\"before_count\":3"),
                                   "before_count: give true or false.\n"));
}

static void t_pieces_map_denominations_to_whole_numbers(ctest_t *test) {
    static const char rule[] = "pieces: give an object from denomination (500, 200, 100, 50, 20, 10, 5, 2, 1) to a "
                               "whole number of pieces from 0 to 9999.\n";
    const char *const bad[] = {"[1]",          "{\"3\":1}",     "{\"100\":10000}", "{\"100\":-1}", "{\"100\":1.5}",
                               "{\"0100\":1}", "{\"100\":\"2\"}", "{\"1000\":1}",    "{\"\":1}",     "7"};
    CHECK(test, open_with_one_entry());
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, cash_bench_refused(COUNT, wrapped("{\"pieces\":", bad[index], "}"), rule));
    }
}

static void t_a_count_needs_something_counted_that_adds_up(ctest_t *test) {
    CHECK(test, open_with_one_entry());
    CHECK(test, cash_bench_refused(COUNT, "{}", "give pieces, coins or total.\n"));
    CHECK(test, cash_bench_refused(COUNT, "{\"note\":\"n\",\"book_difference\":false}", "give pieces, coins or total.\n"));
    CHECK(test, cash_bench_refused(COUNT, "{\"pieces\":{\"100\":2},\"total\":150}",
                                   "total: 150.00 does not match the pieces and coins, which make 200.00.\n"));
    CHECK(test, cash_bench_refused(COUNT, "{\"coins\":0.5,\"total\":0.05}",
                                   "total: 0.05 does not match the pieces and coins, which make 0.50.\n"));
    CHECK(test, cash_bench_refused(COUNT, "{\"pieces\":{\"500\":201}}", "pieces, coins: together above 100000.00.\n"));
    CHECK(test, cash_bench_refused(COUNT, "{\"pieces\":{\"500\":199,\"200\":2,\"100\":1},\"coins\":0.01}",
                                   "pieces, coins: together above 100000.00.\n"));
    CHECK(test, cash_bench_refused(COUNT, "{\"coins\":100000.01}",
                                   "coins: give euro as a number from 0 to 100000 with at most two decimals.\n"));
    CHECK(test, cash_bench_refused(COUNT, "{\"total\":\"12\"}",
                                   "total: give euro as a number from 0 to 100000 with at most two decimals.\n"));
}

static bool broken_without_state(uint16_t tool, const char *given) {
    static const char failure[] = "the cash ledger is not available.\n";
    static cash_bench_book book;
    uint32_t length = (uint32_t)strlen(given);
    call_request call = cash_bench_call(tool, length);
    cash_bench_scene scene = {.tail = (const unsigned char *)given, .tail_bytes = length,
                              .scratch_bytes = sizeof(ask_cash_scratch), .reads = 0,
                              .time_us = cash_bench_now_us()};
    uint32_t text_bytes = (uint32_t)strlen(failure) - 1u;
    cash_bench_direct(&scene, &call, &book);
    if (book.commits != 1u || book.reserved_bytes != MONEY_ANSWERED_BOOKS_BYTES + text_bytes) return false;
    return memcmp(book.bytes, &call, sizeof call) == 0 &&
           memcmp(book.bytes + MONEY_ANSWERED_BOOKS_BYTES, failure, text_bytes) == 0;
}

static void t_without_the_ledger_every_tool_says_so(ctest_t *test) {
    CHECK(test, open_with_one_entry());
    for (uint16_t tool = LIST; tool <= TILL; tool++) {
        CHECK(test, broken_without_state(tool, "{}"));
        CHECK(test, broken_without_state(tool, "[]"));
    }
}

CTEST_SUITE("ask_cash_args",
            {"every_tool_refuses_arguments_that_are_not_an_object",
             t_every_tool_refuses_arguments_that_are_not_an_object},
            {"every_tool_names_an_unknown_argument_first", t_every_tool_names_an_unknown_argument_first},
            {"an_unknown_name_is_cut_to_64_bytes_on_a_character", t_an_unknown_name_is_cut_to_64_bytes_on_a_character},
            {"a_listing_date_must_be_a_night_of_this_century", t_a_listing_date_must_be_a_night_of_this_century},
            {"a_range_is_ordered_and_at_most_366_nights", t_a_range_is_ordered_and_at_most_366_nights},
            {"the_summary_needs_both_dates", t_the_summary_needs_both_dates},
            {"an_offset_is_a_whole_number_within_its_tool_limit", t_an_offset_is_a_whole_number_within_its_tool_limit},
            {"a_filter_value_must_be_one_of_its_names", t_a_filter_value_must_be_one_of_its_names},
            {"a_write_date_is_not_after_the_current_night", t_a_write_date_is_not_after_the_current_night},
            {"an_entry_id_is_a_whole_number_of_an_existing_entry",
             t_an_entry_id_is_a_whole_number_of_an_existing_entry},
            {"an_entry_needs_direction_amount_counterparty_and_note",
             t_an_entry_needs_direction_amount_counterparty_and_note},
            {"texts_have_byte_limits_and_no_line_breaks", t_texts_have_byte_limits_and_no_line_breaks},
            {"a_reason_and_a_count_note_have_their_own_limits", t_a_reason_and_a_count_note_have_their_own_limits},
            {"a_flag_is_true_or_false", t_a_flag_is_true_or_false},
            {"the_kind_fixes_the_direction", t_the_kind_fixes_the_direction},
            {"the_kind_limits_the_categories", t_the_kind_limits_the_categories},
            {"add_checks_replaces_first_then_schema_order", t_add_checks_replaces_first_then_schema_order},
            {"pieces_map_denominations_to_whole_numbers", t_pieces_map_denominations_to_whole_numbers},
            {"a_count_needs_something_counted_that_adds_up", t_a_count_needs_something_counted_that_adds_up},
            {"without_the_ledger_every_tool_says_so", t_without_the_ledger_every_tool_says_so})
