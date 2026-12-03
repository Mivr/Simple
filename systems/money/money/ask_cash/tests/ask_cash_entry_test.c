#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_cash/tests/ask_cash_bench.h"

enum { ADD = MONEY_TOOL_ADD_CASH_ENTRY, ARGS_BYTES = 4096, TEXT_BYTES = 1024 };

static char arguments[ARGS_BYTES];
static char counterparty[TEXT_BYTES];
static char note[TEXT_BYTES];

static cash_bench_added entry_of(const char *date, uint8_t direction, int32_t cents) {
    return cash_bench_entry_of(cash_bench_day(date), direction, cents);
}

static cash_bench_added with_texts(cash_bench_added added, const char *who, const char *why) {
    added.counterparty = who;
    added.note = why;
    return added;
}

static bool open_with_count(void) {
    cash_bench_entry entry = {.date = "2026-12-04", .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                              .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .amount_cents = 10000,
                              .counterparty = "Door till", .note = "door cash"};
    return cash_bench_start() && cash_bench_add(&entry) == 1u && cash_bench_count("2026-12-05", 10000) == 1u;
}

static bool open_voided_bar_cash(void) {
    cash_bench_entry entry = {.date = "2026-12-03", .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                              .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .till = LEDGER_SHARED_TILL_BAR,
                              .amount_cents = 33000, .counterparty = "Bar till", .note = "bar cash of Thursday"};
    return cash_bench_start() && cash_bench_add(&entry) == 1u && cash_bench_void(1, "typo");
}

static void t_the_defaults_are_income_or_expense_of_operations_tonight(ctest_t *test) {
    cash_bench_added first = with_texts(entry_of("2026-12-06", LEDGER_SHARED_IN, 1200), "Coat check", "tips");
    cash_bench_added second = with_texts(entry_of("2026-12-01", LEDGER_SHARED_OUT, 200), "Ice", "ice");
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"in\",\"amount\":12,\"counterparty\":\"Coat check\",\"note\":"
                                     "\"tips\"}",
                                &first));
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"out\",\"amount\":2,\"counterparty\":\"Ice\",\"note\":\"ice\","
                                     "\"date\":\"2026-12-01\"}",
                                &second));
}

static void t_an_opening_balance_is_sent_for_the_ledger_to_judge(ctest_t *test) {
    cash_bench_added added = with_texts(entry_of("2026-12-01", LEDGER_SHARED_IN, 80000), "Owner", "float");
    cash_bench_entry entry = {.date = "2026-12-01", .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_OPENING,
                              .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .amount_cents = 80000};
    added.request.kind = LEDGER_SHARED_KIND_OPENING;
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"in\",\"kind\":\"opening\",\"amount\":800,\"counterparty\":"
                                     "\"Owner\",\"note\":\"float\",\"date\":\"2026-12-01\"}",
                                &added));
    CHECK(test, cash_bench_add(&entry) == 1u);
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"in\",\"kind\":\"opening\",\"amount\":800,\"counterparty\":"
                                     "\"Owner\",\"note\":\"float\",\"date\":\"2026-12-01\"}",
                                &added));
}

static void t_a_till_marks_income_from_the_door_or_the_bar(ctest_t *test) {
    cash_bench_added door = with_texts(entry_of("2026-12-06", LEDGER_SHARED_IN, 5000), "Door", "door cash");
    cash_bench_added bar = with_texts(entry_of("2026-12-06", LEDGER_SHARED_IN, 5000), "Bar", "bar cash");
    door.request.till = LEDGER_SHARED_TILL_DOOR;
    bar.request.till = LEDGER_SHARED_TILL_BAR;
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"in\",\"till\":\"door\",\"amount\":50,\"counterparty\":\"Door\","
                                     "\"note\":\"door cash\"}",
                                &door));
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"in\",\"till\":\"bar\",\"amount\":50,\"counterparty\":\"Bar\","
                                     "\"note\":\"bar cash\"}",
                                &bar));
}

static void t_a_cyrillic_note_of_768_bytes_arrives_whole(ctest_t *test) {
    cash_bench_added added = with_texts(entry_of("2026-12-06", LEDGER_SHARED_OUT, 300), counterparty, note);
    strcpy(counterparty, cash_bench_repeat("Д", 16));
    strcpy(note, cash_bench_repeat("Ж", 384));
    strcpy(arguments, "{\"direction\":\"out\",\"amount\":3,\"counterparty\":\"");
    strcat(arguments, counterparty);
    strcat(arguments, "\",\"note\":\"");
    strcat(arguments, note);
    strcat(arguments, "\"}");
    CHECK(test, cash_bench_start());
    CHECK(test, strlen(note) == 768u && strlen(counterparty) == 32u);
    CHECK(test, cash_bench_adds(ADD, arguments, &added));
}

static void t_an_entry_for_a_counted_night_is_sent_without_the_flag(ctest_t *test) {
    cash_bench_added added = with_texts(entry_of("2026-12-04", LEDGER_SHARED_OUT, 600), "Boris Kolev", "tips");
    CHECK(test, open_with_count());
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"out\",\"amount\":6,\"counterparty\":\"Boris Kolev\",\"note\":"
                                     "\"tips\",\"date\":\"2026-12-04\"}",
                                &added));
}

static void t_with_the_flag_it_asks_to_go_before_the_count(ctest_t *test) {
    cash_bench_added added = with_texts(entry_of("2026-12-04", LEDGER_SHARED_OUT, 600), "Boris Kolev", "tips");
    added.request.flags = LEDGER_SHARED_FLAG_BEFORE_COUNT;
    CHECK(test, open_with_count());
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"out\",\"amount\":6,\"counterparty\":\"Boris Kolev\",\"note\":"
                                     "\"tips\",\"date\":\"2026-12-04\",\"before_count\":true}",
                                &added));
    added = with_texts(entry_of("2026-12-06", LEDGER_SHARED_OUT, 400), "Ice", "ice");
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"out\",\"amount\":4,\"counterparty\":\"Ice\",\"note\":\"ice\","
                                     "\"before_count\":false}",
                                &added));
}

static void t_a_replacement_copies_every_field_of_the_voided_entry(ctest_t *test) {
    cash_bench_added added = with_texts(entry_of("2026-12-03", LEDGER_SHARED_IN, 33000), "Bar till", "bar cash of Thursday");
    added.request.till = LEDGER_SHARED_TILL_BAR;
    added.request.replaces = 1;
    CHECK(test, open_voided_bar_cash());
    CHECK(test, cash_bench_adds(ADD, "{\"replaces_entry_id\":1}", &added));
}

static void t_given_fields_override_the_copied_ones(ctest_t *test) {
    cash_bench_added added = with_texts(entry_of("2026-12-04", LEDGER_SHARED_IN, 31020), "Door till", "door cash");
    added.request.till = LEDGER_SHARED_TILL_DOOR;
    added.request.replaces = 1;
    CHECK(test, open_voided_bar_cash());
    CHECK(test, cash_bench_adds(ADD, "{\"replaces_entry_id\":1,\"amount\":310.2,\"counterparty\":\"Door till\","
                                     "\"note\":\"door cash\",\"till\":\"door\",\"date\":\"2026-12-04\"}",
                                &added));
}

static void t_a_copied_kind_must_still_fit_the_given_direction(ctest_t *test) {
    CHECK(test, open_voided_bar_cash());
    CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":1,\"direction\":\"out\"}",
                                   "direction: an entry of kind income is always in.\n"));
    CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":1,\"direction\":\"out\",\"kind\":\"expense\"}",
                                   "till: only an income entry comes from a till.\n"));
}

static void t_an_entry_not_voided_is_sent_for_the_ledger_to_judge(ctest_t *test) {
    cash_bench_entry entry = {.date = "2026-12-03", .direction = LEDGER_SHARED_OUT, .kind = LEDGER_SHARED_KIND_EXPENSE,
                              .category = LEDGER_SHARED_CATEGORY_SUPPLIES, .amount_cents = 700,
                              .counterparty = "Shop", .note = "cups"};
    cash_bench_added added = with_texts(entry_of("2026-12-03", LEDGER_SHARED_OUT, 700), "Shop", "cups");
    added.request.category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    added.request.replaces = 2;
    CHECK(test, open_voided_bar_cash());
    CHECK(test, cash_bench_add(&entry) == 2u);
    CHECK(test, cash_bench_adds(ADD, "{\"replaces_entry_id\":2}", &added));
}

static void t_an_entry_with_an_incomplete_note_is_copied_without_it(ctest_t *test) {
    cash_bench_entry entry = {.date = "2026-12-03", .direction = LEDGER_SHARED_OUT, .kind = LEDGER_SHARED_KIND_EXPENSE,
                              .category = LEDGER_SHARED_CATEGORY_SUPPLIES, .amount_cents = 700, .text_missing = 1,
                              .counterparty = "Shop", .note = "half a no"};
    cash_bench_added added = with_texts(entry_of("2026-12-03", LEDGER_SHARED_OUT, 700), "Shop", NULL);
    added.request.category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    added.request.replaces = 1;
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_add(&entry) == 1u && cash_bench_void(1, "typo"));
    CHECK(test, !money_ledger_shared_note_complete(cash_bench_ledger(), 1));
    CHECK(test, cash_bench_adds(ADD, "{\"replaces_entry_id\":1}", &added));
}

static void t_a_replacement_without_texts_sends_none(ctest_t *test) {
    cash_bench_entry entry = {.date = "2026-12-05", .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                              .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .amount_cents = 1};
    cash_bench_added added = with_texts(entry_of("2026-12-05", LEDGER_SHARED_IN, 1), NULL, NULL);
    added.request.replaces = 1;
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_add(&entry) == 1u);
    CHECK(test, cash_bench_adds(ADD, "{\"replaces_entry_id\":1}", &added));
}

static void t_a_transfer_and_a_correction_keep_the_given_direction(ctest_t *test) {
    cash_bench_added transfer = with_texts(entry_of("2026-12-06", LEDGER_SHARED_OUT, 500), "Shop", "tape");
    cash_bench_added correction = with_texts(entry_of("2026-12-06", LEDGER_SHARED_OUT, 500), "Shop", "tape");
    transfer.request.kind = LEDGER_SHARED_KIND_TRANSFER;
    transfer.request.category = LEDGER_SHARED_CATEGORY_STAFF_ADVANCE;
    correction.request.kind = LEDGER_SHARED_KIND_CORRECTION;
    correction.request.category = LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION;
    CHECK(test, cash_bench_start());
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"out\",\"amount\":5,\"counterparty\":\"Shop\",\"note\":\"tape\","
                                     "\"kind\":\"transfer\",\"category\":\"staff_advance\"}",
                                &transfer));
    CHECK(test, cash_bench_adds(ADD, "{\"direction\":\"out\",\"amount\":5,\"counterparty\":\"Shop\",\"note\":\"tape\","
                                     "\"kind\":\"correction\"}",
                                &correction));
}

CTEST_SUITE("ask_cash_entry",
            {"the_defaults_are_income_or_expense_of_operations_tonight",
             t_the_defaults_are_income_or_expense_of_operations_tonight},
            {"an_opening_balance_is_sent_for_the_ledger_to_judge", t_an_opening_balance_is_sent_for_the_ledger_to_judge},
            {"a_till_marks_income_from_the_door_or_the_bar", t_a_till_marks_income_from_the_door_or_the_bar},
            {"a_cyrillic_note_of_768_bytes_arrives_whole", t_a_cyrillic_note_of_768_bytes_arrives_whole},
            {"an_entry_for_a_counted_night_is_sent_without_the_flag",
             t_an_entry_for_a_counted_night_is_sent_without_the_flag},
            {"with_the_flag_it_asks_to_go_before_the_count", t_with_the_flag_it_asks_to_go_before_the_count},
            {"a_replacement_copies_every_field_of_the_voided_entry",
             t_a_replacement_copies_every_field_of_the_voided_entry},
            {"given_fields_override_the_copied_ones", t_given_fields_override_the_copied_ones},
            {"a_copied_kind_must_still_fit_the_given_direction", t_a_copied_kind_must_still_fit_the_given_direction},
            {"an_entry_not_voided_is_sent_for_the_ledger_to_judge",
             t_an_entry_not_voided_is_sent_for_the_ledger_to_judge},
            {"an_entry_with_an_incomplete_note_is_copied_without_it",
             t_an_entry_with_an_incomplete_note_is_copied_without_it},
            {"a_replacement_without_texts_sends_none", t_a_replacement_without_texts_sends_none},
            {"a_transfer_and_a_correction_keep_the_given_direction",
             t_a_transfer_and_a_correction_keep_the_given_direction})
