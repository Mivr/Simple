#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_lines/tests/view_lines_bench.h"

enum { BYTE_VALUES = 256, LABEL_BYTES = 20, TEXT_BYTES = 140, SECOND_BYTES = 115, WHO_BYTES = 32, SMALL_LABELS = 13 };

static unsigned char everything[BYTE_VALUES];

static void fill_everything(void) {
    for (size_t value = 0; value < BYTE_VALUES; value++) everything[value] = (unsigned char)value;
}

static bool refusal_tail_holds_every_byte(void) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_LINES, BOOKS_OUTCOME_BAD_ARGUMENTS);
    core_str_t text;
    bool is_error = false;
    if (lines_deliver(&answered, everything, BYTE_VALUES, false) != EVTEST_OK || !lines_rendered(&text, &is_error)) return false;
    return is_error && text.len == BYTE_VALUES + 1u && memcmp(text.ptr, everything, BYTE_VALUES) == 0 && text.ptr[BYTE_VALUES] == '\n';
}

static bool labels_hold_every_byte(void) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_ACCOUNTS, BOOKS_OUTCOME_READ);
    lines_account_seed seed = {.label = "x", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_EUR, .opened = "2026-01-01"};
    answered.month_day = lines_day("2026-11-01");
    answered.month_given = 1;
    if (!lines_open()) return false;
    for (size_t account = 0; account < SMALL_LABELS; account++) {
        if (lines_account(&seed) != account + 1u) return false;
        memcpy(lines_book()->accounts[account].label, everything + account * LABEL_BYTES,
               account == SMALL_LABELS - 1u ? BYTE_VALUES - account * LABEL_BYTES : LABEL_BYTES);
        lines_book()->accounts[account].label_len = (uint8_t)(account == SMALL_LABELS - 1u ? BYTE_VALUES - account * LABEL_BYTES : LABEL_BYTES);
    }
    (void)lines_says(&answered);
    for (size_t account = 0; account < SMALL_LABELS; account++) {
        size_t length = lines_book()->accounts[account].label_len;
        if (!lines_has_bytes(everything + account * LABEL_BYTES, length)) return false;
    }
    return true;
}

static bool line_texts_hold_every_byte(void) {
    books_answered answered = lines_listing(BOOKS_FROM_BANK, BOOKS_STATUS_ALL, "2026-11-01", "2026-11-30");
    lines_account_seed account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_EUR, .opened = "2026-01-01"};
    lines_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30"};
    static char first[TEXT_BYTES + 1];
    static char second[SECOND_BYTES + 1];
    lines_line_seed line = {.statement = 1, .booked = "2026-11-03", .amount_cents = 100, .seq = 1, .name = first,
                            .reference = second, .party_account = "AB"};
    memcpy(first, everything + 1, TEXT_BYTES);
    memcpy(second, everything + 1 + TEXT_BYTES, SECOND_BYTES);
    first[TEXT_BYTES] = 0;
    second[SECOND_BYTES] = 0;
    if (!lines_open() || lines_account(&account) != 1 || lines_statement(&statement) != 1) return false;
    if (lines_line(&line) != 1) return false;
    (void)lines_says(&answered);
    return lines_has_bytes(everything + 1, TEXT_BYTES) && lines_has_bytes(everything + 1 + TEXT_BYTES, SECOND_BYTES);
}

static bool counterparty_holds_every_byte(void) {
    books_answered answered = lines_listing(BOOKS_FROM_CASH, BOOKS_STATUS_ALL, "2026-11-01", "2026-11-30");
    static char who[WHO_BYTES + 1];
    lines_entry_seed entry = {.night = "2026-11-05", .direction = LEDGER_SHARED_OUT, .amount_cents = 100,
                              .category = LEDGER_SHARED_CATEGORY_SUPPLIES, .counterparty = who};
    memcpy(who, everything + 200, WHO_BYTES);
    who[WHO_BYTES] = 0;
    if (!lines_open() || lines_entry(&entry) != 1) return false;
    (void)lines_says(&answered);
    return lines_has_bytes(everything + 200, WHO_BYTES);
}

static void t_user_texts_are_written_as_booktool_wrote_them(ctest_t *test) {
    fill_everything();
    CHECK(test, lines_open());
    CHECK(test, refusal_tail_holds_every_byte());
    CHECK(test, labels_hold_every_byte());
    CHECK(test, line_texts_hold_every_byte());
    CHECK(test, counterparty_holds_every_byte());
}

static void t_an_argument_error_text_gets_a_line_feed(ctest_t *test) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_LINES, BOOKS_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, lines_open());
    CHECK(test, lines_error_is(&answered, "month: give a month as YYYY-MM.", "month: give a month as YYYY-MM.\n"));
}

static void t_the_internal_failure_text_is_the_old_one(ctest_t *test) {
    books_answered answered = lines_answered(BOOKS_TOOLS, BOOKS_OUTCOME_BROKEN);
    CHECK(test, lines_open());
    CHECK(test, lines_error_is(&answered, "the bank books are not available.", lines_not_available));
    answered = lines_answered(VIEW_LINES_TOOL_ACCOUNTS, BOOKS_OUTCOME_BROKEN);
    CHECK(test, lines_error_is(&answered, "something else", "something else\n"));
}

CTEST_SUITE("view_lines_text",
            {"user_texts_are_written_as_booktool_wrote_them", t_user_texts_are_written_as_booktool_wrote_them},
            {"an_argument_error_text_gets_a_line_feed", t_an_argument_error_text_gets_a_line_feed},
            {"the_internal_failure_text_is_the_old_one", t_the_internal_failure_text_is_the_old_one})
