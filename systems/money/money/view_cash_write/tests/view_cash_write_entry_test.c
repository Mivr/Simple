#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_write/tests/view_cash_write_bench.h"

enum { ADD = MONEY_TOOL_ADD_CASH_ENTRY, INCOME_IN = LEDGER_SHARED_IN, OUTGOING = LEDGER_SHARED_OUT };

static bool open_with_door(void) {
    cwb_entry door = cwb_plain("2026-12-04", INCOME_IN, 10000);
    door.counterparty = "Door till";
    door.note = "door cash";
    return cwb_open() && cwb_stage_entry(&door) == 1u;
}

static bool open_with_count(int32_t counted_cents) {
    return open_with_door() && cwb_stage_count("2026-12-05", counted_cents, true) == 1u && cwb_publish();
}

static bool open_voided_bar_cash(void) {
    cwb_entry bar = cwb_plain("2026-12-03", INCOME_IN, 33000);
    bar.till = LEDGER_SHARED_TILL_BAR;
    bar.counterparty = "Bar till";
    bar.note = "bar cash of Thursday";
    return cwb_open() && cwb_stage_entry(&bar) == 1u &&
           cwb_stage_void(1, CWB_ANA, cwb_local("2026-12-05", 9, 0), "typo") && cwb_publish();
}

static void t_the_defaults_are_income_or_expense_of_operations_tonight(ctest_t *test) {
    CHECK(test, cwb_open());
    CHECK_EQ_STR(test, cwb_line(cwb_ok(ADD, "{\"direction\":\"in\",\"amount\":12,\"counterparty\":\"Coat check\","
                                            "\"note\":\"tips\"}"), 1),
                 "2026-12-06 entry 1: in 12.00 | income/operations | Coat check | balance 12.00 | by Ana Petrova "
                 "2026-12-06 18:00 | note: tips");
    CHECK_EQ_STR(test, cwb_line(cwb_ok(ADD, "{\"direction\":\"out\",\"amount\":2,\"counterparty\":\"Ice\","
                                            "\"note\":\"ice\",\"date\":\"2026-12-01\"}"), 1),
                 "2026-12-01 entry 2: out 2.00 | expense/operations | Ice | balance -2.00 | by Ana Petrova "
                 "2026-12-06 18:00 | note: ice");
}

static void t_an_opening_balance_is_only_the_first_line(ctest_t *test) {
    static const char opening[] = "{\"direction\":\"in\",\"kind\":\"opening\",\"amount\":800,\"counterparty\":"
                                  "\"Owner\",\"note\":\"float\",\"date\":\"2026-12-01\"}";
    bool is_error = false;
    CHECK(test, cwb_open());
    CHECK_EQ_STR(test, cwb_line(cwb_call(ADD, opening, &is_error), 0), "Added entry 1.");
    CHECK(test, !is_error);
    CHECK_EQ_STR(test, cwb_call(ADD, opening, &is_error),
                 "Refused: an opening balance can only be the first line of an empty cash ledger. Nothing changed.\n");
    CHECK(test, is_error);
}

static void t_a_till_marks_income_from_the_door_or_the_bar(ctest_t *test) {
    CHECK(test, cwb_open());
    CHECK(test, strstr(cwb_ok(ADD, "{\"direction\":\"in\",\"till\":\"door\",\"amount\":50,\"counterparty\":\"Door\","
                                   "\"note\":\"door cash\"}"),
                       "| income/operations | till door | Door |") != NULL);
    CHECK(test, strstr(cwb_ok(ADD, "{\"direction\":\"in\",\"till\":\"bar\",\"amount\":50,\"counterparty\":\"Bar\","
                                   "\"note\":\"bar cash\"}"),
                       "| income/operations | till bar | Bar |") != NULL);
}

static void t_a_cyrillic_note_of_768_bytes_arrives_whole(ctest_t *test) {
    static char arguments[2048];
    const char *text = NULL;
    CHECK(test, cwb_open());
    strcpy(arguments, "{\"direction\":\"in\",\"amount\":5,\"counterparty\":\"Door\",\"note\":\"");
    strcat(arguments, cwb_repeat("Ш", 384));
    strcat(arguments, "\"}");
    text = cwb_ok(ADD, arguments);
    CHECK(test, text != NULL && strstr(text, cwb_repeat("Ш", 384)) != NULL);
    CHECK(test, strstr(text, "\nWarning: the note was not recorded") == NULL);
}

static void t_an_entry_for_a_counted_night_is_refused_without_the_flag(ctest_t *test) {
    bool is_error = false;
    CHECK(test, open_with_count(10500));
    CHECK_EQ_STR(test, cwb_call(ADD, "{\"direction\":\"out\",\"amount\":6,\"counterparty\":\"Boris Kolev\",\"note\":"
                                     "\"tips\",\"date\":\"2026-12-04\"}", &is_error),
                 "Refused: an entry for night 2026-12-04 would come before count 1 of 2026-12-05 and change its "
                 "difference; give before_count true if that is intended. Nothing changed.\n");
    CHECK(test, is_error);
    CHECK_EQ_U64(test, cwb_ledger()->n_entries, 2);
}

static void t_with_the_flag_it_goes_before_the_count_and_shows_the_change(ctest_t *test) {
    CHECK(test, open_with_count(10500));
    CHECK_EQ_STR(test, cwb_ok(ADD, "{\"direction\":\"out\",\"amount\":6,\"counterparty\":\"Boris Kolev\",\"note\":"
                                   "\"tips\",\"date\":\"2026-12-04\",\"before_count\":true}"),
                 "Added entry 3.\n"
                 "2026-12-04 entry 3: out 6.00 | expense/operations | Boris Kolev | balance 94.00 | by Ana Petrova "
                 "2026-12-06 18:00 | note: tips\n"
                 "Count 1 of 2026-12-05: difference now +11.00 (10.00 to 50.00: recheck the payouts and storno "
                 "receipts); it was +5.00. Its correction entry 2 (in 5.00) still stands; void it if the difference "
                 "is now explained.\n"
                 "Book balance now: 99.00 EUR.\n");
}

static void t_the_flag_on_a_counted_night_goes_before_its_first_count(ctest_t *test) {
    const char *text = NULL;
    CHECK(test, open_with_count(10000));
    CHECK(test, cwb_stage_count("2026-12-05", 10000, true) == 2u && cwb_publish());
    text = cwb_ok(ADD, "{\"direction\":\"out\",\"amount\":4,\"counterparty\":\"Ice\",\"note\":\"ice\","
                       "\"date\":\"2026-12-05\",\"before_count\":true}");
    CHECK(test, text != NULL && strstr(text, "2026-12-05 entry 2: out 4.00 | expense/operations | Ice | balance 96.00 |") != NULL);
    CHECK(test, strstr(text, "\nCount 1 of 2026-12-05: difference now +4.00 (within 10.00: till change); it was +0.00.\n"
                             "Count 2 of 2026-12-05: difference now +4.00 (within 10.00: till change); it was "
                             "+0.00.\nBook balance now: 96.00 EUR.\n") != NULL);
}

static void t_the_flag_without_a_later_count_changes_nothing(ctest_t *test) {
    CHECK(test, open_with_count(10000));
    CHECK_EQ_STR(test, cwb_ok(ADD, "{\"direction\":\"out\",\"amount\":4,\"counterparty\":\"Ice\",\"note\":\"ice\","
                                   "\"before_count\":true}"),
                 "Added entry 2.\n"
                 "2026-12-06 entry 2: out 4.00 | expense/operations | Ice | balance 96.00 | by Ana Petrova "
                 "2026-12-06 18:00 | note: ice\n"
                 "Book balance now: 96.00 EUR.\n");
}

static void t_more_than_sixteen_later_counts_are_mentioned_once(ctest_t *test) {
    const char *text = NULL;
    size_t lines = 0;
    CHECK(test, open_with_count(10000));
    for (size_t index = 0; index < 17; index++) CHECK(test, cwb_stage_count("2026-12-06", 10000, true) != 0u);
    CHECK(test, cwb_publish());
    text = cwb_ok(ADD, "{\"direction\":\"in\",\"amount\":1,\"counterparty\":\"Door\",\"note\":\"late\","
                       "\"date\":\"2026-12-05\",\"before_count\":true}");
    CHECK(test, text != NULL);
    for (size_t index = 2; index < 20; index++) lines += strncmp(cwb_line(text, index), "Count ", 6) == 0;
    CHECK_EQ_U64(test, lines, 16);
    CHECK(test, strstr(text, "\nOther counts after it may have changed too; see list_cash_counts.\nBook balance now: "
                             "101.00 EUR.\n") != NULL);
}

static void t_a_replacement_copies_every_field_of_the_voided_entry(ctest_t *test) {
    CHECK(test, open_voided_bar_cash());
    CHECK_EQ_STR(test, cwb_ok(ADD, "{\"replaces_entry_id\":1}"),
                 "Added entry 2; it replaces voided entry 1.\n"
                 "2026-12-03 entry 2: in 330.00 | income/operations | till bar | Bar till | balance 330.00 | by Ana "
                 "Petrova 2026-12-06 18:00 | replaces entry 1 | note: bar cash of Thursday\n"
                 "Book balance now: 330.00 EUR.\n");
}

static void t_given_fields_override_the_copied_ones(ctest_t *test) {
    CHECK(test, open_voided_bar_cash());
    CHECK_EQ_STR(test, cwb_line(cwb_ok(ADD, "{\"replaces_entry_id\":1,\"amount\":310.2,\"counterparty\":\"Door till\","
                                            "\"note\":\"door cash\",\"till\":\"door\",\"date\":\"2026-12-04\"}"), 1),
                 "2026-12-04 entry 2: in 310.20 | income/operations | till door | Door till | balance 310.20 | by Ana "
                 "Petrova 2026-12-06 18:00 | replaces entry 1 | note: door cash");
}

static void t_only_a_voided_entry_can_be_replaced_and_only_once(ctest_t *test) {
    cwb_entry shop = cwb_plain("2026-12-03", OUTGOING, 700);
    bool is_error = false;
    shop.category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    shop.counterparty = "Shop";
    shop.note = "cups";
    CHECK(test, open_voided_bar_cash() && cwb_stage_entry(&shop) == 2u && cwb_publish());
    CHECK_EQ_STR(test, cwb_call(ADD, "{\"replaces_entry_id\":2}", &is_error),
                 "Refused: entry 2 is not voided; void it first with void_cash_entry. Nothing changed.\n");
    CHECK(test, is_error);
    CHECK(test, strncmp(cwb_ok(ADD, "{\"replaces_entry_id\":1}"), "Added entry 3;", 14) == 0);
    CHECK_EQ_STR(test, cwb_call(ADD, "{\"replaces_entry_id\":1,\"amount\":1}", &is_error),
                 "Refused: entry 1 was already replaced by entry 3. Nothing changed.\n");
    CHECK(test, is_error);
}

static void t_an_entry_with_an_incomplete_note_is_copied_without_it(ctest_t *test) {
    cwb_entry shop = cwb_plain("2026-12-03", OUTGOING, 700);
    shop.category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    shop.counterparty = "Shop";
    shop.text_missing = 1;
    CHECK(test, cwb_open() && cwb_stage_entry(&shop) == 1u);
    CHECK(test, cwb_stage_void(1, CWB_ANA, cwb_local("2026-12-05", 9, 0), "typo") && cwb_publish());
    CHECK_EQ_STR(test, cwb_line(cwb_ok(ADD, "{\"replaces_entry_id\":1}"), 1),
                 "2026-12-03 entry 2: out 7.00 | expense/supplies | Shop | balance -7.00 | by Ana Petrova 2026-12-06 "
                 "18:00 | replaces entry 1");
}

static void t_an_entry_stored_with_a_missing_note_shows_note_incomplete(ctest_t *test) {
    cwb_entry shop = cwb_plain("2026-12-03", OUTGOING, 700);
    money_answered_cash_write answered = cwb_answered(ADD, MONEY_WRITE_CHANGED);
    shop.counterparty = "Shop";
    shop.text_missing = 1;
    CHECK(test, cwb_open() && cwb_stage_entry(&shop) == 1u && cwb_publish());
    answered.subject = 1;
    CHECK(test, cwb_says(&answered, "",
                         "Added entry 1.\n"
                         "2026-12-03 entry 1: out 7.00 | expense/operations | Shop | balance -7.00 | by Ana Petrova "
                         "2026-12-03 20:00 | note incomplete\n"
                         "Warning: the note was not recorded completely; the entry stands and shows \"note "
                         "incomplete\".\n"
                         "Book balance now: -7.00 EUR.\n",
                         false));
}

static void t_a_full_ledger_refuses_the_next_entry(ctest_t *test) {
    bool is_error = false;
    CHECK(test, cwb_open());
    for (size_t index = 0; index < LEDGER_SHARED_ENTRIES_CAP; index++) {
        cwb_entry entry = cwb_plain("2026-12-05", INCOME_IN, 1);
        CHECK(test, cwb_stage_entry(&entry) == index + 1u);
    }
    CHECK(test, cwb_publish());
    CHECK_EQ_STR(test, cwb_call(ADD, "{\"direction\":\"in\",\"amount\":1,\"counterparty\":\"Door\",\"note\":\"x\"}",
                                &is_error),
                 "Refused: the cash ledger is full (6144 entries); nothing changed.\n");
    CHECK(test, is_error);
}

CTEST_SUITE("view_cash_write_entry",
            {"the_defaults_are_income_or_expense_of_operations_tonight",
             t_the_defaults_are_income_or_expense_of_operations_tonight},
            {"an_opening_balance_is_only_the_first_line", t_an_opening_balance_is_only_the_first_line},
            {"a_till_marks_income_from_the_door_or_the_bar", t_a_till_marks_income_from_the_door_or_the_bar},
            {"a_cyrillic_note_of_768_bytes_arrives_whole", t_a_cyrillic_note_of_768_bytes_arrives_whole},
            {"an_entry_for_a_counted_night_is_refused_without_the_flag",
             t_an_entry_for_a_counted_night_is_refused_without_the_flag},
            {"with_the_flag_it_goes_before_the_count_and_shows_the_change",
             t_with_the_flag_it_goes_before_the_count_and_shows_the_change},
            {"the_flag_on_a_counted_night_goes_before_its_first_count",
             t_the_flag_on_a_counted_night_goes_before_its_first_count},
            {"the_flag_without_a_later_count_changes_nothing", t_the_flag_without_a_later_count_changes_nothing},
            {"more_than_sixteen_later_counts_are_mentioned_once", t_more_than_sixteen_later_counts_are_mentioned_once},
            {"a_replacement_copies_every_field_of_the_voided_entry",
             t_a_replacement_copies_every_field_of_the_voided_entry},
            {"given_fields_override_the_copied_ones", t_given_fields_override_the_copied_ones},
            {"only_a_voided_entry_can_be_replaced_and_only_once", t_only_a_voided_entry_can_be_replaced_and_only_once},
            {"an_entry_with_an_incomplete_note_is_copied_without_it",
             t_an_entry_with_an_incomplete_note_is_copied_without_it},
            {"an_entry_stored_with_a_missing_note_shows_note_incomplete",
             t_an_entry_stored_with_a_missing_note_shows_note_incomplete},
            {"a_full_ledger_refuses_the_next_entry", t_a_full_ledger_refuses_the_next_entry})
