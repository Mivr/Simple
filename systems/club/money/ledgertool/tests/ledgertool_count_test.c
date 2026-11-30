#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledgertool/tests/ltfx.h"

static char g_args[4096];
static char g_expected[4096];

static bool open_with_hundred(void) {
    ledger_entry_t entry = ltfx_entry("2026-12-04", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 10000);
    if (!ltfx_open(ltfx_local("2026-12-05", 23, 30))) return false;
    return ltfx_add(&entry, "Door till", "door cash") == 1;
}

static const char *count_call(const char *arguments, bool *is_error) {
    return ltfx_call("record_cash_count", arguments, is_error);
}

static void t_a_count_that_matches_books_nothing(ctest_t *t) {
    size_t mark;
    bool is_error = true;
    CHECK(t, open_with_hundred());
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, count_call("{\"total\":100}", &is_error),
                 "Recorded count 1.\n"
                 "2026-12-05 count 1: counted 100.00 | book 100.00 | difference +0.00 (exact) | by Ana Petrova "
                 "2026-12-05 23:30\n"
                 "The count matches the book; nothing to book.\n"
                 "Book balance now: 100.00 EUR.\n");
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "count_recorded");
}

static void t_a_count_above_the_book_books_an_in_correction(ctest_t *t) {
    ledger_count_t counted;
    size_t mark;
    bool is_error = true;
    CHECK(t, open_with_hundred());
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, count_call("{\"pieces\":{\"50\":2,\"5\":1}}", &is_error),
                 "Recorded count 1.\n"
                 "2026-12-05 count 1: counted 105.00 = 2x50 + 1x5 | book 100.00 | difference +5.00 (within 10.00: "
                 "till change) | by Ana Petrova 2026-12-05 23:30 | difference booked as entry 2\n"
                 "Booked the difference as correction entry 2: in 5.00; the book now follows the count.\n"
                 "Book balance now: 105.00 EUR.\n");
    CHECK_EQ_STR(t, ltfx_log_types(mark), "count_recorded entry_added");
    memcpy(&counted, ltfx_log_at(mark)->p.b, sizeof counted);
    CHECK_EQ_U64(t, counted.flags, LEDGER_COUNT_HAS_PIECES | LEDGER_COUNT_SETTLE);
    CHECK_EQ_U64(t, counted.pieces[3], 2);
    CHECK_EQ_U64(t, counted.pieces[6], 1);
    CHECK_EQ_I64(t, counted.book_cents, 10000);
    CHECK_EQ_I64(t, counted.counted_utc, ltfx_local("2026-12-05", 23, 30));
}

static void t_a_count_left_unbooked_keeps_the_book(ctest_t *t) {
    ledger_count_t counted;
    size_t mark;
    bool is_error = true;
    CHECK(t, open_with_hundred());
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, count_call("{\"total\":40,\"book_difference\":false}", &is_error),
                 "Recorded count 1.\n"
                 "2026-12-05 count 1: counted 40.00 | book 100.00 | difference -60.00 (over 50.00: a real gap, walk "
                 "the cash path) | by Ana Petrova 2026-12-05 23:30\n"
                 "The difference was not booked; the book stays at 100.00.\n"
                 "Book balance now: 100.00 EUR.\n");
    CHECK_EQ_STR(t, ltfx_log_types(mark), "count_recorded");
    memcpy(&counted, ltfx_log_at(mark)->p.b, sizeof counted);
    CHECK_EQ_U64(t, counted.flags, 0);
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("get_cash_balance", "{}"), 1),
                 "Last count: count 1 of 2026-12-05, counted 40.00 EUR by Ana Petrova 2026-12-05 23:30; the book said "
                 "100.00 before it; difference -60.00 EUR (over 50.00: a real gap, walk the cash path). Not booked.");
}

static void t_a_count_below_the_book_books_an_out_correction(ctest_t *t) {
    CHECK(t, open_with_hundred());
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("record_cash_count", "{\"total\":80}"), 2),
                 "Booked the difference as correction entry 2: out 20.00; the book now follows the count.");
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("list_cash_ledger", "{}"), 3),
                 "2026-12-05 entry 2: out 20.00 | correction/count_reconciliation | (none) | balance 80.00 | by Ana "
                 "Petrova 2026-12-05 23:30 | correction of count 1");
}

static void t_each_verdict_band_has_its_words(ctest_t *t) {
    const char *const totals[] = {"110", "110.01", "150", "150.01", "90", "49.99"};
    const char *const verdicts[] = {"+10.00 (within 10.00: till change)",
                                    "+10.01 (10.00 to 50.00: recheck the payouts and storno receipts)",
                                    "+50.00 (10.00 to 50.00: recheck the payouts and storno receipts)",
                                    "+50.01 (over 50.00: a real gap, walk the cash path)",
                                    "-10.00 (within 10.00: till change)",
                                    "-50.01 (over 50.00: a real gap, walk the cash path)"};
    size_t at;
    CHECK(t, open_with_hundred());
    for (at = 0; at < sizeof totals / sizeof totals[0]; at++) {
        strcpy(g_args, "{\"book_difference\":false,\"total\":");
        strcat(g_args, totals[at]);
        strcat(g_args, "}");
        strcpy(g_expected, "| difference ");
        strcat(g_expected, verdicts[at]);
        CHECK(t, strstr(ltfx_ok("record_cash_count", g_args), g_expected) != NULL);
    }
}

static void t_a_count_goes_only_at_the_end(ctest_t *t) {
    ledger_entry_t entry = ltfx_entry("2026-12-05", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_OPERATIONS, 500);
    size_t mark;
    bool is_error = false;
    CHECK(t, open_with_hundred());
    CHECK(t, ltfx_add(&entry, "Cleaner", "cleaning") == 2);
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, count_call("{\"date\":\"2026-12-04\",\"total\":100}", &is_error),
                 "Refused: the cash ledger already has lines for a later night (up to 2026-12-05); a count can only "
                 "go at the end. Nothing changed.\n");
    CHECK(t, is_error);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "rejected");
}

static bool void_entry_on(const char *date) {
    ledger_entry_t entry = ltfx_entry(date, LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 1);
    uint32_t id = ltfx_add(&entry, "Check", "check entry, please ignore");
    return id != 0 && ltfx_void(id, "check finished");
}

static void t_a_voided_entry_on_a_later_night_does_not_block_a_count(ctest_t *t) {
    const char *listed, *counted, *voided;
    CHECK(t, open_with_hundred() && void_entry_on("2026-12-05"));
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("record_cash_count", "{\"date\":\"2026-12-04\",\"total\":100}"), 1),
                 "2026-12-04 count 1: counted 100.00 | book 100.00 | difference +0.00 (exact) | by Ana Petrova "
                 "2026-12-05 23:30");
    listed = ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-12-04\"}");
    counted = strstr(listed, "\n2026-12-04 count 1: counted 100.00 | book 100.00 |");
    voided = strstr(listed, "\n2026-12-05 entry 2: VOIDED, was in 0.01 |");
    CHECK(t, counted != NULL && voided != NULL && counted < voided);
}

static void t_the_refusal_names_the_last_night_with_a_line_not_voided(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_with_hundred() && void_entry_on("2026-12-05"));
    CHECK_EQ_STR(t, count_call("{\"date\":\"2026-12-03\",\"total\":100}", &is_error),
                 "Refused: the cash ledger already has lines for a later night (up to 2026-12-04); a count can only "
                 "go at the end. Nothing changed.\n");
    CHECK(t, is_error);
}

static void t_two_counts_on_one_night_are_both_kept(ctest_t *t) {
    CHECK(t, open_with_hundred());
    CHECK(t, strncmp(ltfx_ok("record_cash_count", "{\"total\":99}"), "Recorded count 1.\n", 18) == 0);
    CHECK(t, strncmp(ltfx_ok("record_cash_count", "{\"total\":99}"), "Recorded count 2.\n", 18) == 0);
    CHECK_EQ_STR(t, ltfx_line(ltfx_ok("list_cash_counts", "{}"), 2),
                 "2026-12-05 count 2: counted 99.00 | book 99.00 | difference +0.00 (exact) | by Ana Petrova "
                 "2026-12-05 "
                 "23:30 | since count 1: in 0.00, out 0.00 in 0 entries");
}

static void t_a_difference_larger_than_an_entry_is_not_booked(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_with_hundred());
    CHECK_EQ_STR(t, count_call("{\"total\":20100.01}", &is_error),
                 "Refused: the difference (20000.01) is larger than one entry may be (20000.00); record the count "
                 "with book_difference false. Nothing changed.\n");
    CHECK(t, is_error);
    CHECK(t, strncmp(ltfx_ok("record_cash_count", "{\"total\":20100}"), "Recorded count 1.\n", 18) == 0);
    CHECK(t, strstr(ltfx_ok("record_cash_count", "{\"total\":100000,\"book_difference\":false}"),
                    "The difference was not booked; the book stays at 20100.00.\n") != NULL);
}

static void t_a_count_night_defaults_to_the_night_before_at_five(ctest_t *t) {
    CHECK(t, open_with_hundred());
    ltfx_set_now(ltfx_local("2026-12-06", 5, 0));
    CHECK(t, strstr(ltfx_ok("record_cash_count", "{\"total\":100}"), "\n2026-12-05 count 1: ") != NULL);
    ltfx_set_now(ltfx_local("2026-12-06", 12, 0));
    CHECK(t, strstr(ltfx_ok("record_cash_count", "{\"total\":100}"), "\n2026-12-06 count 2: ") != NULL);
}

static void t_a_long_cyrillic_count_note_is_sent_in_parts(ctest_t *t) {
    const char *text;
    size_t mark;
    CHECK(t, open_with_hundred());
    strcpy(g_args, "{\"total\":100,\"note\":\"");
    strcat(g_args, ltfx_repeat("пет ", 60));
    strcat(g_args, "\"}");
    mark = ltfx_log_size();
    text = ltfx_ok("record_cash_count", g_args);
    CHECK(t, strstr(text, " | note: пет пет ") != NULL);
    CHECK(t, strstr(text, ltfx_repeat("пет ", 60)) != NULL);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "count_recorded text_set text_set text_set text_set text_set text_set "
                                          "text_set text_set text_set");
    CHECK(t, ledger_count_note_complete(ltfx_ctx()->texts, 1));
}

static void t_a_full_counts_list_refuses_the_next_count(ctest_t *t) {
    size_t at;
    bool is_error = false;
    CHECK(t, open_with_hundred());
    for (at = 0; at < LEDGER_COUNTS_CAP; at++) CHECK(t, ltfx_count("2026-12-05", 10000, true, NULL) != 0);
    CHECK_EQ_STR(t, count_call("{\"total\":100}", &is_error),
                 "Refused: the list of cash counts is full (512); nothing changed.\n");
    CHECK(t, is_error);
}

static bool fill_entries(void) {
    size_t at;
    for (at = 1; at < LEDGER_ENTRIES_CAP; at++) {
        ledger_entry_t entry = ltfx_entry("2026-12-05", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 1);
        if (ltfx_add(&entry, NULL, NULL) == 0) return false;
    }
    return true;
}

static void t_a_full_ledger_cannot_book_a_difference(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_with_hundred());
    CHECK(t, fill_entries());
    CHECK_EQ_STR(t, count_call("{\"total\":1}", &is_error),
                 "Refused: the cash ledger is full (6144 entries), so the difference cannot be booked; record the "
                 "count "
                 "with book_difference false. Nothing changed.\n");
    CHECK(t, is_error);
    CHECK_EQ_STR(t, ltfx_line(count_call("{\"total\":1,\"book_difference\":false}", &is_error), 0),
                 "Recorded count 1.");
    CHECK(t, !is_error);
    CHECK(t, strstr(ltfx_ok("record_cash_count", "{\"total\":161.43}"), "nothing to book.\n") != NULL);
}

CTEST_SUITE("ledgertool_count",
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
            {"a_count_night_defaults_to_the_night_before_at_five",
             t_a_count_night_defaults_to_the_night_before_at_five},
            {"a_long_cyrillic_count_note_is_sent_in_parts", t_a_long_cyrillic_count_note_is_sent_in_parts},
            {"a_full_counts_list_refuses_the_next_count", t_a_full_counts_list_refuses_the_next_count},
            {"a_full_ledger_cannot_book_a_difference", t_a_full_ledger_cannot_book_a_difference})
