#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledgertool/tests/ltfx.h"

static char g_args[4096];

static bool open_ledger(void) {
    return ltfx_open(ltfx_local("2026-12-06", 18, 0));
}

static const char *add(const char *arguments, bool *is_error) {
    return ltfx_call("add_cash_entry", arguments, is_error);
}

static bool open_with_count(int32_t counted_cents) {
    ledger_entry_t entry = ltfx_entry("2026-12-04", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 10000);
    return open_ledger() && ltfx_add(&entry, "Door till", "door cash") == 1 &&
           ltfx_count("2026-12-05", counted_cents, true, NULL) == 1;
}

static void t_the_defaults_are_income_or_expense_of_operations_tonight(ctest_t *t) {
    CHECK(t, open_ledger());
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("add_cash_entry", "{\"direction\":\"in\",\"amount\":12,\"counterparty\":\"Coat "
                                                        "check\",\"note\":\"tips\"}"),
                              1),
                 "2026-12-06 entry 1: in 12.00 | income/operations | Coat check | balance 12.00 | by Ana Petrova "
                 "2026-12-06 18:00 | note: tips");
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("add_cash_entry", "{\"direction\":\"out\",\"amount\":2,\"counterparty\":\"Ice\","
                                                        "\"note\":\"ice\",\"date\":\"2026-12-01\"}"),
                              1),
                 "2026-12-01 entry 2: out 2.00 | expense/operations | Ice | balance -2.00 | by Ana Petrova 2026-12-06 "
                 "18:00 | note: ice");
}

static void t_an_opening_balance_is_only_the_first_line(ctest_t *t) {
    static const char opening[] = "{\"direction\":\"in\",\"kind\":\"opening\",\"amount\":800,\"counterparty\":"
                                  "\"Owner\","
                                  "\"note\":\"float\",\"date\":\"2026-12-01\"}";
    bool is_error = false;
    CHECK(t, open_ledger());
    CHECK_EQ_STR(t, ltfx_line(add(opening, &is_error), 0), "Added entry 1.");
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, add(opening, &is_error), "Refused: an opening balance can only be the first line of an empty cash "
                                             "ledger. Nothing changed.\n");
    CHECK(t, is_error);
}

static void t_a_till_marks_income_from_the_door_or_the_bar(ctest_t *t) {
    CHECK(t, open_ledger());
    CHECK(t, strstr(ltfx_ok("add_cash_entry", "{\"direction\":\"in\",\"till\":\"door\",\"amount\":50,\"counterparty\":"
                                              "\"Door\",\"note\":\"door cash\"}"),
                    "| income/operations | till door | Door |") != NULL);
    CHECK(t, strstr(ltfx_ok("add_cash_entry", "{\"direction\":\"in\",\"till\":\"bar\",\"amount\":50,\"counterparty\":"
                                              "\"Bar\",\"note\":\"bar cash\"}"),
                    "| income/operations | till bar | Bar |") != NULL);
    CHECK(t, strstr(ltfx_ok("get_cash_summary", "{\"from_date\":\"2026-12-06\",\"to_date\":\"2026-12-06\"}"),
                    "\nTill cash booked: 100.00 in 2 entries.\n") != NULL);
}

static void t_a_cyrillic_note_of_768_bytes_arrives_whole(ctest_t *t) {
    const char *text;
    size_t mark;
    CHECK(t, open_ledger());
    strcpy(g_args, "{\"direction\":\"out\",\"amount\":3,\"counterparty\":\"");
    strcat(g_args, ltfx_repeat("Д", 16));
    strcat(g_args, "\",\"note\":\"");
    strcat(g_args, ltfx_repeat("Ж", 384));
    strcat(g_args, "\"}");
    mark = ltfx_log_size();
    text = ltfx_ok("add_cash_entry", g_args);
    CHECK(t, strstr(text, ltfx_repeat("Д", 16)) != NULL);
    CHECK(t, strstr(text, ltfx_repeat("Ж", 384)) != NULL);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "entry_added text_set text_set text_set text_set text_set text_set text_set "
                                          "text_set text_set text_set text_set text_set text_set text_set text_set");
    CHECK_EQ_U64(t, ledger_note(ltfx_ctx()->texts, 1).len, 768);
}

static void t_an_entry_for_a_counted_night_is_refused_without_the_flag(ctest_t *t) {
    size_t mark;
    bool is_error = false;
    CHECK(t, open_with_count(10000));
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, add("{\"direction\":\"out\",\"amount\":6,\"counterparty\":\"Boris Kolev\",\"note\":\"tips\","
                        "\"date\":\"2026-12-04\"}",
                        &is_error),
                 "Refused: an entry for night 2026-12-04 would come before count 1 of 2026-12-05 and change its "
                 "difference; give before_count true if that is intended. Nothing changed.\n");
    CHECK(t, is_error);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "rejected");
    CHECK_EQ_U64(t, ltfx_ctx()->ledger->n_entries, 1);
}

static void t_with_the_flag_it_goes_before_the_count_and_shows_the_change(ctest_t *t) {
    CHECK(t, open_with_count(10500));
    CHECK_EQ_STR(t, ltfx_ok("add_cash_entry", "{\"direction\":\"out\",\"amount\":6,\"counterparty\":\"Boris Kolev\","
                                              "\"note\":\"tips\",\"date\":\"2026-12-04\",\"before_count\":true}"),
                 "Added entry 3.\n"
                 "2026-12-04 entry 3: out 6.00 | expense/operations | Boris Kolev | balance 94.00 | by Ana Petrova "
                 "2026-12-06 18:00 | note: tips\n"
                 "Count 1 of 2026-12-05: difference now +11.00 (10.00 to 50.00: recheck the payouts and storno "
                 "receipts); it was +5.00. Its correction entry 2 (in 5.00) still stands; void it if the difference "
                 "is now explained.\n"
                 "Book balance now: 99.00 EUR.\n");
}

static void t_the_flag_on_a_counted_night_goes_before_its_first_count(ctest_t *t) {
    const char *text;
    CHECK(t, open_with_count(10000));
    CHECK(t, ltfx_count("2026-12-05", 10000, true, NULL) == 2);
    text = ltfx_ok("add_cash_entry", "{\"direction\":\"out\",\"amount\":4,\"counterparty\":\"Ice\",\"note\":\"ice\","
                                     "\"date\":\"2026-12-05\",\"before_count\":true}");
    CHECK(t, strstr(text, "2026-12-05 entry 2: out 4.00 | expense/operations | Ice | balance 96.00 |") != NULL);
    CHECK(t, strstr(text, "\nCount 1 of 2026-12-05: difference now +4.00 (within 10.00: till change); it was +0.00.\n"
                          "Count 2 of 2026-12-05: difference now +4.00 (within 10.00: till change); it was "
                          "+0.00.\nBook balance now: 96.00 EUR.\n") != NULL);
}

static void t_the_flag_without_a_later_count_changes_nothing(ctest_t *t) {
    CHECK(t, open_with_count(10000));
    CHECK_EQ_STR(t, ltfx_ok("add_cash_entry", "{\"direction\":\"out\",\"amount\":4,\"counterparty\":\"Ice\","
                                              "\"note\":\"ice\",\"before_count\":true}"),
                 "Added entry 2.\n"
                 "2026-12-06 entry 2: out 4.00 | expense/operations | Ice | balance 96.00 | by Ana Petrova "
                 "2026-12-06 18:00 | note: ice\n"
                 "Book balance now: 96.00 EUR.\n");
}

static void t_more_than_sixteen_later_counts_are_mentioned_once(ctest_t *t) {
    const char *text;
    size_t at, lines = 0;
    CHECK(t, open_with_count(10000));
    for (at = 0; at < 17; at++) CHECK(t, ltfx_count("2026-12-06", 10000, true, NULL) != 0);
    text = ltfx_ok("add_cash_entry", "{\"direction\":\"in\",\"amount\":1,\"counterparty\":\"Door\",\"note\":\"late\","
                                     "\"date\":\"2026-12-05\",\"before_count\":true}");
    for (at = 2; at < 20; at++) lines += strncmp(ltfx_line(text, at), "Count ", 6) == 0;
    CHECK_EQ_U64(t, lines, 16);
    CHECK(t, strstr(text, "\nOther counts after it may have changed too; see list_cash_counts.\nBook balance now: "
                          "101.00 EUR.\n") != NULL);
}

static bool open_voided_bar_cash(void) {
    ledger_entry_t entry = ltfx_entry("2026-12-03", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 33000);
    entry.till = LEDGER_TILL_BAR;
    return open_ledger() && ltfx_add(&entry, "Bar till", "bar cash of Thursday") == 1 && ltfx_void(1, "typo");
}

static void t_a_replacement_copies_every_field_of_the_voided_entry(ctest_t *t) {
    ledger_entry_t added;
    size_t mark;
    CHECK(t, open_voided_bar_cash());
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, ltfx_ok("add_cash_entry", "{\"replaces_entry_id\":1}"),
                 "Added entry 2; it replaces voided entry 1.\n"
                 "2026-12-03 entry 2: in 330.00 | income/operations | till bar | Bar till | balance 330.00 | by Ana "
                 "Petrova 2026-12-06 18:00 | replaces entry 1 | note: bar cash of Thursday\n"
                 "Book balance now: 330.00 EUR.\n");
    memcpy(&added, ltfx_log_at(mark)->p.b, sizeof added);
    CHECK_EQ_U64(t, added.replaces, 1);
    CHECK_EQ_U64(t, added.till, LEDGER_TILL_BAR);
    CHECK_EQ_I64(t, added.night, ltfx_night("2026-12-03"));
}

static void t_given_fields_override_the_copied_ones(ctest_t *t) {
    CHECK(t, open_voided_bar_cash());
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("add_cash_entry", "{\"replaces_entry_id\":1,\"amount\":310.2,\"counterparty\":"
                                                        "\"Door till\",\"note\":\"door cash\",\"till\":\"door\","
                                                        "\"date\":\"2026-12-04\"}"),
                              1),
                 "2026-12-04 entry 2: in 310.20 | income/operations | till door | Door till | balance 310.20 | by Ana "
                 "Petrova 2026-12-06 18:00 | replaces entry 1 | note: door cash");
}

static void t_a_copied_kind_must_still_fit_the_given_direction(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_voided_bar_cash());
    CHECK_EQ_STR(t, add("{\"replaces_entry_id\":1,\"direction\":\"out\"}", &is_error),
                 "direction: an entry of kind income is always in.\n");
    CHECK_EQ_STR(t, add("{\"replaces_entry_id\":1,\"direction\":\"out\",\"kind\":\"expense\"}", &is_error),
                 "till: only an income entry comes from a till.\n");
}

static void t_only_a_voided_entry_can_be_replaced_and_only_once(ctest_t *t) {
    ledger_entry_t entry = ltfx_entry("2026-12-03", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, 700);
    bool is_error = false;
    CHECK(t, open_voided_bar_cash());
    CHECK(t, ltfx_add(&entry, "Shop", "cups") == 2);
    CHECK_EQ_STR(t, add("{\"replaces_entry_id\":2}", &is_error),
                 "Refused: entry 2 is not voided; void it first with void_cash_entry. Nothing changed.\n");
    CHECK(t, is_error);
    CHECK(t, strncmp(ltfx_ok("add_cash_entry", "{\"replaces_entry_id\":1}"), "Added entry 3;", 14) == 0);
    CHECK_EQ_STR(t, add("{\"replaces_entry_id\":1,\"amount\":1}", &is_error),
                 "Refused: entry 1 was already replaced by entry 3. Nothing changed.\n");
    CHECK(t, is_error);
}

static void t_an_entry_with_an_incomplete_note_is_copied_without_it(ctest_t *t) {
    ledger_entry_t entry = ltfx_entry("2026-12-03", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, 700);
    CHECK(t, open_ledger());
    entry.note_len = 40;
    memcpy(entry.counterparty, "Shop", 4);
    CHECK(t, ltfx_raw(LEDGER_ADD_ENTRY, &entry, sizeof entry) && ltfx_void(1, "typo"));
    CHECK(t, strstr(ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-12-03\"}"), "typo | note incomplete\n") != NULL);
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("add_cash_entry", "{\"replaces_entry_id\":1}"), 1),
                 "2026-12-03 entry 2: out 7.00 | expense/supplies | Shop | balance -7.00 | by Ana Petrova 2026-12-06 "
                 "18:00 | replaces entry 1");
}

static void t_a_full_ledger_refuses_the_next_entry(ctest_t *t) {
    size_t at;
    bool is_error = false;
    CHECK(t, open_ledger());
    for (at = 0; at < LEDGER_ENTRIES_CAP; at++) {
        ledger_entry_t entry = ltfx_entry("2026-12-05", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 1);
        CHECK(t, ltfx_add(&entry, NULL, NULL) == at + 1u);
    }
    CHECK_EQ_STR(t, add("{\"direction\":\"in\",\"amount\":1,\"counterparty\":\"Door\",\"note\":\"x\"}", &is_error),
                 "Refused: the cash ledger is full (6144 entries); nothing changed.\n");
    CHECK(t, is_error);
    CHECK(t, strstr(ltfx_ok("get_cash_balance", "{}"), "\nWarning: the cash ledger is nearly full: room for 0 more "
                                                       "entries, 512 counts, 512 voids and 1048576 bytes of text.\n") !=
                 NULL);
}

CTEST_SUITE("ledgertool_entry",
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
            {"a_copied_kind_must_still_fit_the_given_direction", t_a_copied_kind_must_still_fit_the_given_direction},
            {"only_a_voided_entry_can_be_replaced_and_only_once", t_only_a_voided_entry_can_be_replaced_and_only_once},
            {"an_entry_with_an_incomplete_note_is_copied_without_it",
             t_an_entry_with_an_incomplete_note_is_copied_without_it},
            {"a_full_ledger_refuses_the_next_entry", t_a_full_ledger_refuses_the_next_entry})
