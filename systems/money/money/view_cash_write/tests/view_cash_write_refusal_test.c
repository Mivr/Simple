#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/ledger.h"
#include "systems/money/money/view_cash_write/tests/view_cash_write_bench.h"

enum {
    ADD = MONEY_TOOL_ADD_CASH_ENTRY,
    VOID = MONEY_TOOL_VOID_CASH_ENTRY,
    COUNT = MONEY_TOOL_RECORD_CASH_COUNT,
    TILL = MONEY_TOOL_BOOK_TILL_CASH
};

static money_answered_cash_write refused(uint16_t tool, uint8_t reason) {
    money_answered_cash_write answered = cwb_answered(tool, MONEY_WRITE_REFUSED);
    answered.reason = reason;
    return answered;
}

static bool open_counted(void) {
    cwb_entry door = cwb_plain("2026-12-04", LEDGER_SHARED_IN, 10000);
    door.counterparty = "Door till";
    return cwb_open() && cwb_stage_entry(&door) == 1u && cwb_stage_count("2026-12-05", 9000, true) == 1u && cwb_publish();
}

static void t_the_reasons_of_the_view_are_the_ledgers(ctest_t *test) {
    CHECK_EQ_U64(test, VIEW_CASH_WRITE_REASON_BAD_AMOUNT, LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, VIEW_CASH_WRITE_REASON_ALREADY_VOIDED, LEDGER_REASON_ALREADY_VOIDED);
    CHECK_EQ_U64(test, VIEW_CASH_WRITE_REASON_NOT_VOIDED, LEDGER_REASON_NOT_VOIDED);
    CHECK_EQ_U64(test, VIEW_CASH_WRITE_REASON_ALREADY_REPLACED, LEDGER_REASON_ALREADY_REPLACED);
    CHECK_EQ_U64(test, VIEW_CASH_WRITE_REASON_BEFORE_COUNT, LEDGER_REASON_BEFORE_COUNT);
    CHECK_EQ_U64(test, VIEW_CASH_WRITE_REASON_COUNT_NOT_LAST, LEDGER_REASON_COUNT_NOT_LAST);
    CHECK_EQ_U64(test, VIEW_CASH_WRITE_REASON_NOT_EMPTY, LEDGER_REASON_NOT_EMPTY);
    CHECK_EQ_U64(test, VIEW_CASH_WRITE_REASON_FULL, LEDGER_REASON_FULL);
    CHECK_EQ_U64(test, VIEW_CASH_WRITE_REASON_TEXTS_FULL, LEDGER_REASON_TEXTS_FULL);
}

static void t_an_entry_before_a_count_names_the_count_or_none(ctest_t *test) {
    money_answered_cash_write answered = refused(ADD, LEDGER_REASON_BEFORE_COUNT);
    answered.night = cwb_day("2026-12-04");
    CHECK(test, open_counted());
    CHECK(test, cwb_says(&answered, "",
                         "Refused: an entry for night 2026-12-04 would come before count 1 of 2026-12-05 and change its "
                         "difference; give before_count true if that is intended. Nothing changed.\n",
                         true));
    answered.night = cwb_day("2026-12-05");
    CHECK(test, cwb_says(&answered, "",
                         "Refused: an entry for night 2026-12-05 would come before count 0 of 2026-12-05 and change its "
                         "difference; give before_count true if that is intended. Nothing changed.\n",
                         true));
}

static void t_a_replacement_refusal_names_the_entry_and_its_replacement(ctest_t *test) {
    money_answered_cash_write answered = refused(ADD, LEDGER_REASON_ALREADY_REPLACED);
    answered.replaces = 7;
    CHECK(test, open_counted());
    CHECK(test, cwb_says(&answered, "", "Refused: entry 7 was already replaced by entry 0. Nothing changed.\n", true));
    answered.reason = LEDGER_REASON_NOT_VOIDED;
    CHECK(test, cwb_says(&answered, "",
                         "Refused: entry 7 is not voided; void it first with void_cash_entry. Nothing changed.\n", true));
}

static void t_the_other_entry_refusals_have_their_words(ctest_t *test) {
    money_answered_cash_write answered = refused(ADD, LEDGER_REASON_NOT_EMPTY);
    CHECK(test, cwb_open());
    CHECK(test, cwb_says(&answered, "",
                         "Refused: an opening balance can only be the first line of an empty cash ledger. Nothing "
                         "changed.\n", true));
    answered.reason = LEDGER_REASON_FULL;
    CHECK(test, cwb_says(&answered, "", "Refused: the cash ledger is full (6144 entries); nothing changed.\n", true));
    answered.reason = LEDGER_REASON_TEXTS_FULL;
    CHECK(test, cwb_says(&answered, "",
                         "Refused: the cash ledger's text space is full; give a shorter note or counterparty. Nothing "
                         "changed.\n", true));
    answered.reason = LEDGER_REASON_BAD_FIELD;
    CHECK(test, cwb_says(&answered, "", "Refused: the entry is not valid (reason 1); nothing changed.\n", true));
    answered.reason = LEDGER_REASON_BAD_NIGHT;
    CHECK(test, cwb_says(&answered, "", "Refused: the entry is not valid (reason 2); nothing changed.\n", true));
}

static void t_a_till_booking_refused_by_the_ledger_has_the_entry_words(ctest_t *test) {
    money_answered_cash_write answered = refused(TILL, LEDGER_REASON_TEXTS_FULL);
    CHECK(test, cwb_open());
    CHECK(test, cwb_says(&answered, "",
                         "Refused: the cash ledger's text space is full; give a shorter note or counterparty. Nothing "
                         "changed.\n", true));
    answered.reason = LEDGER_REASON_FULL;
    CHECK(test, cwb_says(&answered, "", "Refused: the cash ledger is full (6144 entries); nothing changed.\n", true));
}

static void t_a_void_refusal_names_who_voided_and_when(ctest_t *test) {
    money_answered_cash_write answered = refused(VOID, LEDGER_REASON_ALREADY_VOIDED);
    cwb_entry shop = cwb_plain("2026-12-04", LEDGER_SHARED_OUT, 500);
    answered.subject = 1;
    CHECK(test, cwb_open() && cwb_stage_entry(&shop) == 1u);
    CHECK(test, cwb_stage_void(1, 9, cwb_local("2026-12-05", 9, 5), "duplicate") && cwb_publish());
    CHECK(test, cwb_says(&answered, "",
                         "Refused: entry 1 is already voided (by person 9 2026-12-05 09:05: duplicate); nothing "
                         "changed.\n", true));
    answered.subject = 2;
    CHECK(test, cwb_says(&answered, "", "Refused: entry 2 is already voided (by : ); nothing changed.\n", true));
}

static void t_a_void_before_a_count_names_the_count_after_it(ctest_t *test) {
    money_answered_cash_write answered = refused(VOID, LEDGER_REASON_BEFORE_COUNT);
    answered.subject = 1;
    CHECK(test, open_counted());
    CHECK(test, cwb_says(&answered, "",
                         "Refused: entry 1 lies before count 1 of 2026-12-05; voiding it changes that count's "
                         "difference. Give before_count true if that is intended. Nothing changed.\n", true));
    answered.subject = 2;
    CHECK(test, cwb_says(&answered, "",
                         "Refused: entry 2 lies before count 0 of ; voiding it changes that count's difference. Give "
                         "before_count true if that is intended. Nothing changed.\n", true));
}

static void t_a_void_refusal_skips_counts_of_nights_before_the_entry(ctest_t *test) {
    money_answered_cash_write answered = refused(VOID, LEDGER_REASON_BEFORE_COUNT);
    cwb_entry shop = cwb_plain("2026-12-03", LEDGER_SHARED_OUT, 500);
    answered.subject = 1;
    CHECK(test, cwb_open() && cwb_stage_entry(&shop) == 1u);
    CHECK(test, cwb_stage_count("2026-12-04", 0, false) == 1u && cwb_stage_count("2026-12-06", 0, false) == 2u);
    cwb_staged()->entries[0].night = cwb_day("2026-12-05");
    CHECK(test, cwb_publish());
    CHECK(test, cwb_says(&answered, "",
                         "Refused: entry 1 lies before count 2 of 2026-12-06; voiding it changes that count's "
                         "difference. Give before_count true if that is intended. Nothing changed.\n", true));
}

static void t_a_line_past_night_47481_never_enters_the_book(ctest_t *test) {
    money_answered_cash_write answered = refused(VOID, LEDGER_REASON_BEFORE_COUNT);
    cwb_entry shop = cwb_plain("2099-12-30", LEDGER_SHARED_OUT, 500);
    cwb_entry late = cwb_plain("2100-01-01", LEDGER_SHARED_OUT, 500);
    answered.subject = 1;
    CHECK_EQ_I64(test, cwb_day("2099-12-31"), 47481);
    CHECK_EQ_I64(test, cwb_day("2100-01-01"), 47482);
    CHECK(test, cwb_open() && cwb_stage_entry(&shop) == 1u);
    CHECK_EQ_U64(test, cwb_stage_count("2100-01-01", 0, false), 0);
    CHECK_EQ_U64(test, cwb_stage_entry(&late), 0);
    CHECK_EQ_U64(test, cwb_stage_count("2099-12-31", 0, false), 1);
    CHECK_EQ_U64(test, cwb_staged()->n_entries, 1);
    CHECK_EQ_U64(test, cwb_staged()->n_counts, 1);
    CHECK(test, cwb_publish());
    CHECK(test, cwb_says(&answered, "",
                         "Refused: entry 1 lies before count 1 of 2099-12-31; voiding it changes that count's "
                         "difference. Give before_count true if that is intended. Nothing changed.\n", true));
}

static void t_the_other_void_refusals_have_their_words(ctest_t *test) {
    money_answered_cash_write answered = refused(VOID, LEDGER_REASON_FULL);
    CHECK(test, cwb_open());
    CHECK(test, cwb_says(&answered, "", "Refused: the list of voided entries is full (512); nothing changed.\n", true));
    answered.reason = LEDGER_REASON_TEXTS_FULL;
    CHECK(test, cwb_says(&answered, "",
                         "Refused: the cash ledger's text space is full; give a shorter reason. Nothing changed.\n",
                         true));
    answered.reason = LEDGER_REASON_BAD_FIELD;
    CHECK(test, cwb_says(&answered, "", "Refused: the void is not valid (reason 1); nothing changed.\n", true));
}

static void t_a_count_refusal_names_the_last_night_with_a_line(ctest_t *test) {
    money_answered_cash_write answered = refused(COUNT, LEDGER_REASON_COUNT_NOT_LAST);
    CHECK(test, open_counted());
    CHECK(test, cwb_says(&answered, "",
                         "Refused: the cash ledger already has lines for a later night (up to 2026-12-05); a count can "
                         "only go at the end. Nothing changed.\n", true));
}

static void t_a_count_refused_for_room_says_which_table_is_full(ctest_t *test) {
    money_answered_cash_write answered = refused(COUNT, LEDGER_REASON_FULL);
    CHECK(test, open_counted());
    CHECK(test, cwb_says(&answered, "",
                         "Refused: the cash ledger is full (6144 entries), so the difference cannot be booked; record "
                         "the count with book_difference false. Nothing changed.\n", true));
    for (size_t index = 1; index < LEDGER_SHARED_COUNTS_CAP; index++) CHECK(test, cwb_stage_count("2026-12-05", 9000, false) != 0u);
    CHECK(test, cwb_publish());
    CHECK(test, cwb_says(&answered, "", "Refused: the list of cash counts is full (512); nothing changed.\n", true));
}

static void t_a_difference_above_an_entry_is_named_only_when_it_settles(ctest_t *test) {
    money_answered_cash_write answered = refused(COUNT, LEDGER_REASON_BAD_AMOUNT);
    answered.counted_cents = 2010001;
    answered.flags = LEDGER_SHARED_COUNT_SETTLE;
    CHECK(test, open_counted());
    CHECK(test, cwb_says(&answered, "",
                         "Refused: the difference (20010.01) is larger than one entry may be (20000.00); record the "
                         "count with book_difference false. Nothing changed.\n", true));
    answered.flags = 0;
    CHECK(test, cwb_says(&answered, "", "Refused: the count is not valid (reason 3); nothing changed.\n", true));
    answered.flags = LEDGER_SHARED_COUNT_SETTLE;
    answered.counted_cents = 9000;
    CHECK(test, cwb_says(&answered, "", "Refused: the count is not valid (reason 3); nothing changed.\n", true));
}

static void t_the_other_count_refusals_have_their_words(ctest_t *test) {
    money_answered_cash_write answered = refused(COUNT, LEDGER_REASON_TEXTS_FULL);
    CHECK(test, cwb_open());
    CHECK(test, cwb_says(&answered, "",
                         "Refused: the cash ledger's text space is full; record the count without a note. Nothing "
                         "changed.\n", true));
    answered.reason = LEDGER_REASON_BAD_FIELD;
    CHECK(test, cwb_says(&answered, "", "Refused: the count is not valid (reason 1); nothing changed.\n", true));
}

CTEST_SUITE("view_cash_write_refusal",
            {"the_reasons_of_the_view_are_the_ledgers", t_the_reasons_of_the_view_are_the_ledgers},
            {"an_entry_before_a_count_names_the_count_or_none", t_an_entry_before_a_count_names_the_count_or_none},
            {"a_replacement_refusal_names_the_entry_and_its_replacement",
             t_a_replacement_refusal_names_the_entry_and_its_replacement},
            {"the_other_entry_refusals_have_their_words", t_the_other_entry_refusals_have_their_words},
            {"a_till_booking_refused_by_the_ledger_has_the_entry_words",
             t_a_till_booking_refused_by_the_ledger_has_the_entry_words},
            {"a_void_refusal_names_who_voided_and_when", t_a_void_refusal_names_who_voided_and_when},
            {"a_void_before_a_count_names_the_count_after_it", t_a_void_before_a_count_names_the_count_after_it},
            {"a_void_refusal_skips_counts_of_nights_before_the_entry", t_a_void_refusal_skips_counts_of_nights_before_the_entry},
            {"a_line_past_night_47481_never_enters_the_book", t_a_line_past_night_47481_never_enters_the_book},
            {"the_other_void_refusals_have_their_words", t_the_other_void_refusals_have_their_words},
            {"a_count_refusal_names_the_last_night_with_a_line", t_a_count_refusal_names_the_last_night_with_a_line},
            {"a_count_refused_for_room_says_which_table_is_full", t_a_count_refused_for_room_says_which_table_is_full},
            {"a_difference_above_an_entry_is_named_only_when_it_settles",
             t_a_difference_above_an_entry_is_named_only_when_it_settles},
            {"the_other_count_refusals_have_their_words", t_the_other_count_refusals_have_their_words})
