#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_write/tests/view_cash_write_bench.h"

enum { COUNT = MONEY_TOOL_RECORD_CASH_COUNT, INCOME_IN = LEDGER_SHARED_IN, OUTGOING = LEDGER_SHARED_OUT };

static bool open_with_hundred(void) {
    cwb_entry door = cwb_plain("2026-12-04", INCOME_IN, 10000);
    door.counterparty = "Door till";
    door.note = "door cash";
    return cwb_open() && (cwb_now(cwb_local("2026-12-05", 23, 30)), cwb_stage_entry(&door) == 1u) && cwb_publish();
}

static void t_a_count_that_matches_books_nothing(ctest_t *test) {
    bool is_error = true;
    CHECK(test, open_with_hundred());
    CHECK_EQ_STR(test, cwb_call(COUNT, "{\"total\":100}", &is_error),
                 "Recorded count 1.\n"
                 "2026-12-05 count 1: counted 100.00 | book 100.00 | difference +0.00 (exact) | by Ana Petrova "
                 "2026-12-05 23:30\n"
                 "The count matches the book; nothing to book.\n"
                 "Book balance now: 100.00 EUR.\n");
    CHECK(test, !is_error);
    CHECK_EQ_U64(test, cwb_ledger()->n_entries, 1);
}

static void t_a_count_above_the_book_books_an_in_correction(ctest_t *test) {
    bool is_error = true;
    CHECK(test, open_with_hundred());
    CHECK_EQ_STR(test, cwb_call(COUNT, "{\"pieces\":{\"50\":2,\"5\":1}}", &is_error),
                 "Recorded count 1.\n"
                 "2026-12-05 count 1: counted 105.00 = 2x50 + 1x5 | book 100.00 | difference +5.00 (within 10.00: "
                 "till change) | by Ana Petrova 2026-12-05 23:30 | difference booked as entry 2\n"
                 "Booked the difference as correction entry 2: in 5.00; the book now follows the count.\n"
                 "Book balance now: 105.00 EUR.\n");
    CHECK(test, !is_error);
    CHECK_EQ_U64(test, cwb_ledger()->counts[0].flags, LEDGER_SHARED_COUNT_HAS_PIECES | LEDGER_SHARED_COUNT_SETTLE);
}

static void t_a_count_left_unbooked_keeps_the_book(ctest_t *test) {
    CHECK(test, open_with_hundred());
    CHECK_EQ_STR(test, cwb_ok(COUNT, "{\"total\":40,\"book_difference\":false}"),
                 "Recorded count 1.\n"
                 "2026-12-05 count 1: counted 40.00 | book 100.00 | difference -60.00 (over 50.00: a real gap, walk "
                 "the cash path) | by Ana Petrova 2026-12-05 23:30\n"
                 "The difference was not booked; the book stays at 100.00.\n"
                 "Book balance now: 100.00 EUR.\n");
    CHECK_EQ_U64(test, cwb_ledger()->counts[0].flags, 0);
}

static void t_a_count_below_the_book_books_an_out_correction(ctest_t *test) {
    CHECK(test, open_with_hundred());
    CHECK_EQ_STR(test, cwb_line(cwb_ok(COUNT, "{\"total\":80}"), 2),
                 "Booked the difference as correction entry 2: out 20.00; the book now follows the count.");
}

static void t_each_verdict_band_has_its_words(ctest_t *test) {
    static const char *const totals[] = {"110", "110.01", "150", "150.01", "90", "49.99"};
    static const char *const verdicts[] = {"+10.00 (within 10.00: till change)",
                                           "+10.01 (10.00 to 50.00: recheck the payouts and storno receipts)",
                                           "+50.00 (10.00 to 50.00: recheck the payouts and storno receipts)",
                                           "+50.01 (over 50.00: a real gap, walk the cash path)",
                                           "-10.00 (within 10.00: till change)",
                                           "-50.01 (over 50.00: a real gap, walk the cash path)"};
    static char arguments[128];
    static char expected[128];
    CHECK(test, open_with_hundred());
    for (size_t index = 0; index < sizeof totals / sizeof totals[0]; index++) {
        strcpy(arguments, "{\"book_difference\":false,\"total\":");
        strcat(arguments, totals[index]);
        strcat(arguments, "}");
        strcpy(expected, "| difference ");
        strcat(expected, verdicts[index]);
        CHECK(test, strstr(cwb_ok(COUNT, arguments), expected) != NULL);
    }
}

static void t_a_count_goes_only_at_the_end(ctest_t *test) {
    cwb_entry cleaner = cwb_plain("2026-12-05", OUTGOING, 500);
    bool is_error = false;
    cleaner.counterparty = "Cleaner";
    cleaner.note = "cleaning";
    CHECK(test, open_with_hundred() && cwb_stage_entry(&cleaner) == 2u && cwb_publish());
    CHECK_EQ_STR(test, cwb_call(COUNT, "{\"date\":\"2026-12-04\",\"total\":100}", &is_error),
                 "Refused: the cash ledger already has lines for a later night (up to 2026-12-05); a count can only "
                 "go at the end. Nothing changed.\n");
    CHECK(test, is_error);
}

static bool void_entry_on(const char *date) {
    cwb_entry entry = cwb_plain(date, INCOME_IN, 1);
    uint32_t number = 0;
    entry.counterparty = "Check";
    entry.note = "check entry, please ignore";
    number = cwb_stage_entry(&entry);
    return number != 0u && cwb_stage_void(number, CWB_ANA, cwb_local(date, 22, 0), "check finished") && cwb_publish();
}

static void t_a_voided_entry_on_a_later_night_does_not_block_a_count(ctest_t *test) {
    CHECK(test, open_with_hundred() && void_entry_on("2026-12-05"));
    CHECK_EQ_STR(test, cwb_line(cwb_ok(COUNT, "{\"date\":\"2026-12-04\",\"total\":100}"), 1),
                 "2026-12-04 count 1: counted 100.00 | book 100.00 | difference +0.00 (exact) | by Ana Petrova "
                 "2026-12-05 23:30");
}

static void t_the_refusal_names_the_last_night_with_a_line_not_voided(ctest_t *test) {
    bool is_error = false;
    CHECK(test, open_with_hundred() && void_entry_on("2026-12-05"));
    CHECK_EQ_STR(test, cwb_call(COUNT, "{\"date\":\"2026-12-03\",\"total\":100}", &is_error),
                 "Refused: the cash ledger already has lines for a later night (up to 2026-12-04); a count can only "
                 "go at the end. Nothing changed.\n");
    CHECK(test, is_error);
}

static void t_two_counts_on_one_night_are_both_kept(ctest_t *test) {
    CHECK(test, open_with_hundred());
    CHECK(test, strncmp(cwb_ok(COUNT, "{\"total\":99}"), "Recorded count 1.\n", 18) == 0);
    CHECK_EQ_STR(test, cwb_line(cwb_ok(COUNT, "{\"total\":99}"), 0), "Recorded count 2.");
    CHECK_EQ_U64(test, cwb_ledger()->n_counts, 2);
}

static void t_a_difference_larger_than_an_entry_is_not_booked(ctest_t *test) {
    bool is_error = false;
    CHECK(test, open_with_hundred());
    CHECK_EQ_STR(test, cwb_call(COUNT, "{\"total\":20100.01}", &is_error),
                 "Refused: the difference (20000.01) is larger than one entry may be (20000.00); record the count "
                 "with book_difference false. Nothing changed.\n");
    CHECK(test, is_error);
    CHECK(test, strncmp(cwb_ok(COUNT, "{\"total\":20100}"), "Recorded count 1.\n", 18) == 0);
    CHECK(test, strstr(cwb_ok(COUNT, "{\"total\":100000,\"book_difference\":false}"),
                       "The difference was not booked; the book stays at 20100.00.\n") != NULL);
}

static void t_a_count_night_defaults_to_the_night_before_at_five(ctest_t *test) {
    CHECK(test, open_with_hundred());
    cwb_now(cwb_local("2026-12-06", 5, 0));
    CHECK(test, strstr(cwb_ok(COUNT, "{\"total\":100}"), "\n2026-12-05 count 1: ") != NULL);
    cwb_now(cwb_local("2026-12-06", 12, 0));
    CHECK(test, strstr(cwb_ok(COUNT, "{\"total\":100}"), "\n2026-12-06 count 2: ") != NULL);
}

static void t_a_long_cyrillic_count_note_arrives_whole(ctest_t *test) {
    static char arguments[1024];
    const char *text = NULL;
    CHECK(test, open_with_hundred());
    strcpy(arguments, "{\"total\":100,\"note\":\"");
    strcat(arguments, cwb_repeat("пет ", 60));
    strcat(arguments, "\"}");
    text = cwb_ok(COUNT, arguments);
    CHECK(test, text != NULL && strstr(text, " | note: пет пет ") != NULL);
    CHECK(test, strstr(text, cwb_repeat("пет ", 60)) != NULL);
    CHECK(test, strstr(text, "\nWarning: the note") == NULL);
    CHECK(test, money_ledger_shared_count_note_complete(cwb_ledger(), 1));
}

static void t_a_count_note_that_is_missing_is_warned_about(ctest_t *test) {
    money_answered_cash_write answered = cwb_answered(COUNT, MONEY_WRITE_CHANGED);
    CHECK(test, open_with_hundred());
    CHECK(test, cwb_stage_count("2026-12-05", 10000, true) == 1u);
    cwb_staged()->count_text[0].state = LEDGER_SHARED_TEXT_PARTIAL;
    CHECK(test, cwb_publish());
    answered.subject = 1;
    CHECK(test, cwb_says(&answered, "",
                         "Recorded count 1.\n"
                         "2026-12-05 count 1: counted 100.00 | book 100.00 | difference +0.00 (exact) | by Ana Petrova "
                         "2026-12-05 20:00 | note incomplete\n"
                         "The count matches the book; nothing to book.\n"
                         "Warning: the note was not recorded completely; the entry stands and shows \"note "
                         "incomplete\".\n"
                         "Book balance now: 100.00 EUR.\n",
                         false));
}

static void t_a_full_counts_list_refuses_the_next_count(ctest_t *test) {
    bool is_error = false;
    CHECK(test, open_with_hundred());
    for (size_t index = 0; index < LEDGER_SHARED_COUNTS_CAP; index++) CHECK(test, cwb_stage_count("2026-12-05", 10000, true) != 0u);
    CHECK(test, cwb_publish());
    CHECK_EQ_STR(test, cwb_call(COUNT, "{\"total\":100}", &is_error),
                 "Refused: the list of cash counts is full (512); nothing changed.\n");
    CHECK(test, is_error);
}

static void t_a_full_ledger_cannot_book_a_difference(ctest_t *test) {
    bool is_error = false;
    CHECK(test, open_with_hundred());
    for (size_t index = 1; index < LEDGER_SHARED_ENTRIES_CAP; index++) {
        cwb_entry entry = cwb_plain("2026-12-05", INCOME_IN, 1);
        CHECK(test, cwb_stage_entry(&entry) != 0u);
    }
    CHECK(test, cwb_publish());
    CHECK_EQ_STR(test, cwb_call(COUNT, "{\"total\":1}", &is_error),
                 "Refused: the cash ledger is full (6144 entries), so the difference cannot be booked; record the "
                 "count with book_difference false. Nothing changed.\n");
    CHECK(test, is_error);
    CHECK_EQ_STR(test, cwb_line(cwb_call(COUNT, "{\"total\":1,\"book_difference\":false}", &is_error), 0),
                 "Recorded count 1.");
    CHECK(test, !is_error);
    CHECK(test, strstr(cwb_ok(COUNT, "{\"total\":161.43}"), "nothing to book.\n") != NULL);
}

static void t_amounts_are_shown_with_two_decimals_and_signed_differences(ctest_t *test) {
    cwb_entry door = cwb_plain("2026-12-05", INCOME_IN, 105);
    door.counterparty = "Door";
    door.note = "door";
    CHECK(test, cwb_open() && cwb_stage_entry(&door) == 1u && cwb_publish());
    CHECK(test, strstr(cwb_ok(COUNT, "{\"total\":1,\"book_difference\":false}"),
                       "counted 1.00 | book 1.05 | difference -0.05 (within 10.00: till change)") != NULL);
    CHECK(test, strstr(cwb_ok(COUNT, "{\"total\":1.06,\"book_difference\":false}"),
                       "difference +0.01 (within 10.00: till change)") != NULL);
}

static void t_the_warning_starts_below_ten_percent_free(ctest_t *test) {
    static const char warning[] = "Warning: the cash ledger is nearly full: room for 6143 more entries, 51 counts, 512 "
                                  "voids and 1048558 bytes of text.\n";
    static const char arguments[] = "{\"total\":100,\"book_difference\":false}";
    CHECK(test, open_with_hundred());
    for (size_t index = 0; index < 459; index++) CHECK(test, cwb_stage_count("2026-12-06", 10000, false) != 0u);
    CHECK(test, cwb_publish());
    cwb_now(cwb_local("2026-12-06", 18, 0));
    CHECK(test, strstr(cwb_ok(COUNT, arguments), "Warning:") == NULL);
    CHECK(test, strstr(cwb_ok(COUNT, arguments), warning) != NULL);
}

CTEST_SUITE("view_cash_write_count",
            {"a_count_that_matches_books_nothing", t_a_count_that_matches_books_nothing},
            {"a_count_above_the_book_books_an_in_correction", t_a_count_above_the_book_books_an_in_correction},
            {"a_count_left_unbooked_keeps_the_book", t_a_count_left_unbooked_keeps_the_book},
            {"a_count_below_the_book_books_an_out_correction", t_a_count_below_the_book_books_an_out_correction},
            {"each_verdict_band_has_its_words", t_each_verdict_band_has_its_words},
            {"a_count_goes_only_at_the_end", t_a_count_goes_only_at_the_end},
            {"a_voided_entry_on_a_later_night_does_not_block_a_count",
             t_a_voided_entry_on_a_later_night_does_not_block_a_count},
            {"the_refusal_names_the_last_night_with_a_line_not_voided",
             t_the_refusal_names_the_last_night_with_a_line_not_voided},
            {"two_counts_on_one_night_are_both_kept", t_two_counts_on_one_night_are_both_kept},
            {"a_difference_larger_than_an_entry_is_not_booked", t_a_difference_larger_than_an_entry_is_not_booked},
            {"a_count_night_defaults_to_the_night_before_at_five", t_a_count_night_defaults_to_the_night_before_at_five},
            {"a_long_cyrillic_count_note_arrives_whole", t_a_long_cyrillic_count_note_arrives_whole},
            {"a_count_note_that_is_missing_is_warned_about", t_a_count_note_that_is_missing_is_warned_about},
            {"a_full_counts_list_refuses_the_next_count", t_a_full_counts_list_refuses_the_next_count},
            {"a_full_ledger_cannot_book_a_difference", t_a_full_ledger_cannot_book_a_difference},
            {"amounts_are_shown_with_two_decimals_and_signed_differences",
             t_amounts_are_shown_with_two_decimals_and_signed_differences},
            {"the_warning_starts_below_ten_percent_free", t_the_warning_starts_below_ten_percent_free})
