#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

enum { WINDOW = 32, WINDOWS = 8, NOTE_BYTES = 256, REASON_WINDOW = 52 };

static unsigned char bytes_of[256];

static bool contains(core_str_t text, const unsigned char *needle, size_t length) {
    for (size_t start = 0; start + length <= text.len; start++) {
        if (memcmp(text.ptr + start, needle, length) == 0) return true;
    }
    return false;
}

static void fill_bytes(void) {
    for (uint32_t value = 0; value < 256u; value++) bytes_of[value] = (unsigned char)value;
}

static void t_user_texts_are_written_as_ledgertool_wrote_them(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-04", "2026-12-04");
    books_entry note = books_entry_of("2026-12-04", LEDGER_SHARED_IN, 100);
    core_str_t text;
    bool is_error = true;
    fill_bytes();
    CHECK(test, books_open());
    for (uint32_t window = 0; window < WINDOWS; window++) {
        books_entry entry = books_entry_of("2026-12-04", LEDGER_SHARED_IN, 100);
        entry.counterparty = (const char *)bytes_of + window * WINDOW;
        entry.counterparty_bytes = WINDOW;
        CHECK_EQ_U64(test, books_add(&entry), window + 1u);
    }
    note.note = (const char *)bytes_of;
    note.note_bytes = NOTE_BYTES;
    CHECK_EQ_U64(test, books_add(&note), WINDOWS + 1u);
    CHECK_EQ_I64(test, books_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, books_rendered(&text, &is_error) && !is_error);
    for (uint32_t window = 0; window < WINDOWS; window++) {
        unsigned char needle[WINDOW + 4];
        memcpy(needle, "| ", 2);
        memcpy(needle + 2, bytes_of + window * WINDOW, WINDOW);
        memcpy(needle + 2 + WINDOW, " |", 2);
        CHECK(test, contains(text, needle, WINDOW + 4u));
    }
    CHECK(test, contains(text, bytes_of, NOTE_BYTES));
}

static void t_a_void_reason_with_every_byte_is_written_as_given(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-04", "2026-12-04");
    books_entry entry = books_entry_of("2026-12-04", LEDGER_SHARED_OUT, 100);
    char reason[REASON_WINDOW + 1];
    core_str_t text;
    bool is_error = true;
    fill_bytes();
    CHECK(test, books_open());
    CHECK_EQ_U64(test, books_add(&entry), 1u);
    memcpy(reason, bytes_of + 200, REASON_WINDOW);
    reason[REASON_WINDOW] = 0;
    CHECK(test, books_void(1, reason, BOOKS_ANA, books_local("2026-12-05", 9, 0)));
    CHECK_EQ_I64(test, books_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, books_rendered(&text, &is_error) && !is_error);
    CHECK(test, contains(text, bytes_of + 200, REASON_WINDOW));
}

static void t_a_person_name_with_every_byte_is_written_as_given(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-04", "2026-12-04");
    books_entry entry = books_entry_of("2026-12-04", LEDGER_SHARED_IN, 100);
    core_str_t text;
    bool is_error = true;
    fill_bytes();
    CHECK(test, books_open());
    bytes_of[255] = 0;
    books_person(BOOKS_ANA, (const char *)bytes_of + 1, true);
    CHECK_EQ_U64(test, books_add(&entry), 1u);
    CHECK_EQ_I64(test, books_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, books_rendered(&text, &is_error) && !is_error);
    CHECK(test, contains(text, bytes_of + 1, 63));
}

static void t_a_caller_unknown_to_people_is_shown_by_number(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-06", "2026-12-06");
    books_entry entry = books_entry_of("2026-12-06", LEDGER_SHARED_IN, 100);
    entry.person = BOOKS_UNKNOWN;
    entry.at_utc = books_local("2026-12-06", 18, 0);
    entry.counterparty = "Door";
    entry.note = "x";
    CHECK(test, books_open());
    CHECK_EQ_U64(test, books_add(&entry), 1u);
    CHECK(test, books_says(&answered,
        "1 line in the cash ledger from 2026-12-06 to 2026-12-06. Amounts in EUR. Book balance before 2026-12-06: 0.00.\n"
        "2026-12-06 entry 1: in 1.00 | income/operations | Door | balance 1.00 | by person 9 2026-12-06 18:00 | note: x\n"
        "Book balance after 2026-12-06: 1.00.\n"));
}

static void t_a_person_without_a_name_is_shown_by_number(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-06", "2026-12-06");
    books_entry entry = books_entry_of("2026-12-06", LEDGER_SHARED_IN, 100);
    entry.person = BOOKS_NAMELESS;
    entry.at_utc = books_local("2026-12-06", 18, 0);
    CHECK(test, books_open());
    CHECK_EQ_U64(test, books_add(&entry), 1u);
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "(none) | balance 1.00 | by person 4 2026-12-06 18:00\n") != NULL);
}

static void t_an_incomplete_note_says_so(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-06", "2026-12-06");
    books_entry entry = books_entry_of("2026-12-06", LEDGER_SHARED_IN, 100);
    entry.at_utc = books_local("2026-12-06", 18, 0);
    entry.counterparty = "Door";
    entry.note = "half";
    entry.text_missing = 1;
    CHECK(test, books_open());
    CHECK_EQ_U64(test, books_add(&entry), 1u);
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "| by Ana Petrova 2026-12-06 18:00 | note incomplete\n") != NULL);
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "half") == NULL);
}

static void t_an_entry_without_a_note_shows_none(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-06", "2026-12-06");
    books_entry entry = books_entry_of("2026-12-06", LEDGER_SHARED_IN, 100);
    entry.at_utc = books_local("2026-12-06", 18, 0);
    CHECK(test, books_open());
    CHECK_EQ_U64(test, books_add(&entry), 1u);
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "(none) | balance 1.00 | by Ana Petrova 2026-12-06 18:00\n") != NULL);
}

static void t_an_incomplete_count_note_says_so(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-12-06", "2026-12-06");
    books_count count = books_count_of("2026-12-06", 0);
    count.at_utc = books_local("2026-12-06", 18, 0);
    count.person = BOOKS_ANA;
    count.note = "half";
    count.text_missing = 1;
    CHECK(test, books_open());
    CHECK_EQ_U64(test, books_record(&count), 1u);
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "by Ana Petrova 2026-12-06 18:00 | note incomplete | since") != NULL);
}

CTEST_SUITE("view_cash_books_text",
            {"user_texts_are_written_as_ledgertool_wrote_them", t_user_texts_are_written_as_ledgertool_wrote_them},
            {"a_void_reason_with_every_byte_is_written_as_given", t_a_void_reason_with_every_byte_is_written_as_given},
            {"a_person_name_with_every_byte_is_written_as_given", t_a_person_name_with_every_byte_is_written_as_given},
            {"a_caller_unknown_to_people_is_shown_by_number", t_a_caller_unknown_to_people_is_shown_by_number},
            {"a_person_without_a_name_is_shown_by_number", t_a_person_without_a_name_is_shown_by_number},
            {"an_incomplete_note_says_so", t_an_incomplete_note_says_so},
            {"an_entry_without_a_note_shows_none", t_an_entry_without_a_note_shows_none},
            {"an_incomplete_count_note_says_so", t_an_incomplete_count_note_says_so})
