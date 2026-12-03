#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

enum { ENTRIES = 60, COUNTS = 40, NIGHTS = 366, NOTE_BYTES = 700, BUDGET = 24000, IDS_CAP = 512 };

static uint32_t ids[IDS_CAP];
static size_t id_count;
static char page_text[ROWS_TEXT_MAX + 1];

static bool open_entries(size_t count) {
    if (!books_open()) return false;
    for (size_t slot = 0; slot < count; slot++) {
        books_entry entry = books_entry_of("2026-12-01", slot % 2 ? LEDGER_SHARED_OUT : LEDGER_SHARED_IN, (int32_t)(1000 + slot * 7));
        entry.counterparty = "Shop";
        entry.note = books_repeat("n", NOTE_BYTES);
        if (books_add(&entry) != slot + 1u) return false;
    }
    return true;
}

static long next_offset(const char *text) {
    const char *found = strstr(text, "; call again with offset ");
    return found == NULL ? -1 : strtol(found + 25, NULL, 10);
}

static void collect(const char *text, const char *marker) {
    const char *cursor = text;
    size_t length = strlen(marker);
    while ((cursor = strstr(cursor, marker)) != NULL && id_count < IDS_CAP) {
        ids[id_count++] = (uint32_t)strtoul(cursor + length, NULL, 10);
        cursor += length;
    }
}

static bool in_order(size_t count) {
    if (id_count != count) return false;
    for (size_t slot = 0; slot < count; slot++) {
        if (ids[slot] != slot + 1u) return false;
    }
    return true;
}

static bool page_fits(const char *text) {
    size_t length = strlen(text);
    return length > 0 && length <= BUDGET && text[length - 1u] == '\n';
}

static const char *ledger_page(uint32_t offset) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-01", "2026-12-01");
    answered.offset = offset;
    strcpy(page_text, books_text(&answered, &(bool){false}));
    return page_text;
}

static long ledger_pass(ctest_t *test, long offset) {
    const char *text = ledger_page((uint32_t)offset);
    long next;
    CHECK(test, page_fits(text));
    CHECK(test, strncmp(text, "60 lines in the cash ledger from 2026-12-01 to 2026-12-01.", 58) == 0);
    CHECK(test, strstr(text, "\nBook balance after 2026-12-01: ") != NULL);
    collect(text, "2026-12-01 entry ");
    next = next_offset(text);
    CHECK(test, next < 0 || strlen(text) > BUDGET - 2000);
    return next;
}

static void t_a_long_ledger_is_cut_at_the_budget_and_continued_exactly(ctest_t *test) {
    long offset = 0;
    size_t pages = 0;
    CHECK(test, open_entries(ENTRIES));
    id_count = 0;
    while (offset >= 0 && pages < 10) {
        offset = ledger_pass(test, offset);
        pages++;
    }
    CHECK(test, pages >= 2);
    CHECK(test, in_order(ENTRIES));
}

static const char *numbered(long number, const char *before, const char *after) {
    static char text[256];
    size_t length = strlen(before);
    memcpy(text, before, length);
    length += (size_t)snprintf(text + length, sizeof text - length, "%ld%s", number, after);
    return text;
}

static void t_the_cut_line_says_how_many_lines_remain(ctest_t *test) {
    long shown;
    CHECK(test, open_entries(ENTRIES));
    shown = next_offset(ledger_page(0));
    CHECK(test, shown > 0);
    CHECK(test, strstr(page_text, numbered(ENTRIES - shown, "", " more lines not shown; call again with offset ")) != NULL);
    CHECK(test, strstr(page_text, " to see them.\nBook balance after 2026-12-01: ") != NULL);
    CHECK(test, open_entries((size_t)shown + 1u));
    CHECK(test, strstr(ledger_page(0), numbered(shown, "\n1 more line not shown; call again with offset ", " to see them.\n")) != NULL);
}

static void t_an_offset_past_the_end_shows_no_lines_and_no_cut_line(ctest_t *test) {
    static const char whole[] = "3 lines in the cash ledger from 2026-12-01 to 2026-12-01. Amounts in EUR. Book balance before "
                                "2026-12-01: 0.00.\nBook balance after 2026-12-01: 10.07.\n";
    CHECK(test, open_entries(3));
    CHECK_EQ_STR(test, ledger_page(3), whole);
    CHECK_EQ_STR(test, ledger_page(6656), whole);
    CHECK(test, strstr(ledger_page(2), "2026-12-01 entry 3: in 10.14 |") != NULL);
}

static int64_t moves_on(const char *text, int64_t *last_balance) {
    int64_t moved = 0;
    const char *cursor = text;
    while ((cursor = strstr(cursor, "2026-12-01 entry ")) != NULL) {
        const char *head = strstr(cursor, ": ");
        moved += strncmp(head, ": in ", 5) == 0 ? books_cents_after(head, ": in ") : -books_cents_after(head, ": out ");
        *last_balance = books_cents_after(cursor, "| balance ");
        cursor = head;
    }
    return moved;
}

static void t_the_pages_add_up_to_the_closing_balance(ctest_t *test) {
    int64_t moved = 0;
    int64_t last_balance = 0;
    long offset = 0;
    CHECK(test, open_entries(ENTRIES));
    while (offset >= 0) {
        const char *text = ledger_page((uint32_t)offset);
        moved += moves_on(text, &last_balance);
        CHECK_EQ_I64(test, last_balance, moved);
        offset = next_offset(text);
    }
    CHECK_EQ_I64(test, books_cents_after(page_text, "Book balance after 2026-12-01: "), moved);
    CHECK_EQ_I64(test, moved, money_ledger_shared_balance(books_ledger()));
}

static long counts_pass(ctest_t *test, long offset) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-12-01", "2026-12-06");
    const char *text;
    long next;
    answered.offset = (uint32_t)offset;
    text = books_text(&answered, &(bool){false});
    CHECK(test, page_fits(text));
    CHECK(test, strncmp(text, "40 counts from 2026-12-01 to 2026-12-06. Amounts in EUR.\n", 57) == 0);
    collect(text, "2026-12-02 count ");
    next = next_offset(text);
    CHECK(test, next < 0 || strstr(text, " more counts not shown; call again with offset ") != NULL);
    return next;
}

static void t_a_long_counts_list_is_cut_and_continued(ctest_t *test) {
    long offset = 0;
    size_t pages = 0;
    CHECK(test, books_open());
    for (size_t slot = 0; slot < COUNTS; slot++) {
        books_count count = books_count_of("2026-12-02", 0);
        count.note = books_repeat("c", NOTE_BYTES);
        CHECK_EQ_U64(test, books_record(&count), slot + 1u);
    }
    id_count = 0;
    while (offset >= 0 && pages < 10) {
        offset = counts_pass(test, offset);
        pages++;
    }
    CHECK(test, pages >= 2);
    CHECK(test, in_order(COUNTS));
}

static void t_a_count_offset_past_the_end_lists_only_the_head(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-12-01", "2026-12-06");
    books_count count = books_count_of("2026-12-02", 0);
    CHECK(test, books_open());
    CHECK_EQ_U64(test, books_record(&count), 1u);
    answered.offset = 512;
    CHECK(test, books_says(&answered, "1 count from 2026-12-01 to 2026-12-06. Amounts in EUR.\n"));
}

static size_t night_lines(const char *text) {
    size_t lines = 0;
    const char *cursor = text;
    while ((cursor = strstr(cursor, " | POS cash 0.00 | booked 10.00 | difference +10.00\n")) != NULL) {
        lines++;
        cursor++;
    }
    return lines;
}

static void t_a_long_till_list_is_cut_after_a_whole_night(ctest_t *test) {
    static const char closing[] = "POS cash 0.00 on 366 nights; till cash booked on those nights 3660.00; difference +3660.00; "
                                  "0 nights not booked.\n";
    size_t total = 0;
    long offset = 0;
    CHECK(test, books_open());
    for (int32_t night = books_day("2025-12-01"); night < books_day("2025-12-01") + NIGHTS; night++) {
        books_entry entry = books_entry_of("2025-12-01", LEDGER_SHARED_IN, 1000);
        entry.night = night;
        entry.till = LEDGER_SHARED_TILL_DOOR;
        entry.counterparty = "Door till";
        CHECK(test, books_add(&entry) != 0);
    }
    while (offset >= 0) {
        money_answered_cash_books answered = books_range(MONEY_TOOL_GET_CASH_SUMMARY, "2025-12-01", "2026-12-01");
        const char *text;
        answered.offset = (uint32_t)offset;
        text = books_text(&answered, &(bool){false});
        CHECK(test, page_fits(text));
        CHECK(test, strcmp(text + strlen(text) - strlen(closing), closing) == 0);
        total += night_lines(text);
        offset = next_offset(text);
        if (offset >= 0) CHECK(test, strstr(text, " more nights not shown; call again with offset ") != NULL);
        if (offset >= 0) CHECK_EQ_U64(test, (uint64_t)offset, total);
    }
    CHECK_EQ_U64(test, total, NIGHTS);
}

CTEST_SUITE("view_cash_books_paging",
            {"a_long_ledger_is_cut_at_the_budget_and_continued_exactly",
             t_a_long_ledger_is_cut_at_the_budget_and_continued_exactly},
            {"the_cut_line_says_how_many_lines_remain", t_the_cut_line_says_how_many_lines_remain},
            {"an_offset_past_the_end_shows_no_lines_and_no_cut_line", t_an_offset_past_the_end_shows_no_lines_and_no_cut_line},
            {"the_pages_add_up_to_the_closing_balance", t_the_pages_add_up_to_the_closing_balance},
            {"a_long_counts_list_is_cut_and_continued", t_a_long_counts_list_is_cut_and_continued},
            {"a_count_offset_past_the_end_lists_only_the_head", t_a_count_offset_past_the_end_lists_only_the_head},
            {"a_long_till_list_is_cut_after_a_whole_night", t_a_long_till_list_is_cut_after_a_whole_night})
