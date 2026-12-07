#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/tests/monthcheck_fuzz.h"

enum { NOVEMBER_2026 = 20758, DAY_SPAN = 120, MONTH_SPAN = 6, ACCOUNTS_TRIED = 17, LINES_TRIED = 16 };

static const int64_t amounts[] = {0, 1, -1, 300, -300, INT64_MAX, INT64_MIN, INT64_MAX - 1, INT64_MIN + 1,
                                  10000000000, -10000000000, 100000000};
static const int32_t small_amounts[] = {0, 300, -300, INT32_MAX, INT32_MIN, 1, 9000};
static const char *const nights[] = {"2026-10-31", "2026-11-01", "2026-11-14", "2026-11-30", "2026-12-01"};

void monthcheck_fuzz_require(bool holds) {
    if (!holds) abort();
}

uint8_t monthcheck_fuzz_byte(fuzz_cursor *cursor) {
    if (cursor->position >= cursor->size) return 0;
    return cursor->data[cursor->position++];
}

void fuzz_bytes(fuzz_cursor *cursor, void *bytes, size_t length) {
    unsigned char *target = bytes;
    for (size_t index = 0; index < length; index++) target[index] = monthcheck_fuzz_byte(cursor);
}

uint32_t monthcheck_fuzz_word(fuzz_cursor *cursor) {
    uint32_t word = 0;
    fuzz_bytes(cursor, &word, sizeof word);
    return word;
}

int64_t monthcheck_fuzz_amount(fuzz_cursor *cursor) {
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    int64_t raw = 0;
    if (pick < sizeof amounts / sizeof amounts[0]) return amounts[pick];
    if (pick < 128u) return (int64_t)pick * 100 - 5000;
    fuzz_bytes(cursor, &raw, sizeof raw);
    return raw;
}

int32_t fuzz_day(fuzz_cursor *cursor) {
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    if (pick < DAY_SPAN) return NOVEMBER_2026 - 60 + pick;
    if (pick < 250u) return NOVEMBER_2026;
    return (int32_t)monthcheck_fuzz_word(cursor);
}

int32_t monthcheck_fuzz_month(fuzz_cursor *cursor) {
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    int32_t month = eutime_month_first(NOVEMBER_2026 - 62);
    if (pick >= 250u) return (int32_t)monthcheck_fuzz_word(cursor);
    for (uint32_t step = 0; step < pick % MONTH_SPAN; step++) month = eutime_month_next(month);
    return month;
}

static void bank_account(fuzz_cursor *cursor) {
    books_bankbook_account_set fact;
    memset(&fact, 0, sizeof fact);
    fact.account = (uint8_t)(monthcheck_fuzz_byte(cursor) % ACCOUNTS_TRIED);
    fact.kind = BOOKS_ACCOUNT_BANK;
    fact.currency = monthcheck_fuzz_byte(cursor) < 200u ? WORLD_EUR : WORLD_BGN;
    fact.opened_day = fuzz_day(cursor);
    fact.closed_day = monthcheck_fuzz_byte(cursor) < 200u ? 0 : fuzz_day(cursor);
    (void)world_fold(WORLD_TO_BANK, BOOKS_BANKBOOK_ACCOUNT_SET, &fact, sizeof fact);
}

static void bank_statement(fuzz_cursor *cursor) {
    books_bankbook_statement_set fact;
    memset(&fact, 0, sizeof fact);
    fact.statement = (uint16_t)(1u + monthcheck_fuzz_byte(cursor) % 8u);
    fact.account = (uint8_t)(monthcheck_fuzz_byte(cursor) % 4u);
    fact.from_day = fuzz_day(cursor);
    fact.to_day = fuzz_day(cursor);
    fact.file = monthcheck_fuzz_word(cursor);
    fact.opening_cents = monthcheck_fuzz_amount(cursor);
    fact.closing_cents = monthcheck_fuzz_amount(cursor);
    fact.n_lines = monthcheck_fuzz_byte(cursor) % 4u;
    (void)world_fold(WORLD_TO_BANK, BOOKS_BANKBOOK_STATEMENT_SET, &fact, sizeof fact);
}

static void bank_line(fuzz_cursor *cursor) {
    books_bankbook_line_set fact;
    memset(&fact, 0, sizeof fact);
    fact.line = monthcheck_fuzz_byte(cursor) < 200u ? world_now()->bankbook.book.n_lines + 1u : 1u + monthcheck_fuzz_byte(cursor) % LINES_TRIED;
    fact.statement = (uint16_t)(monthcheck_fuzz_byte(cursor) % 9u);
    fact.account = (uint8_t)(monthcheck_fuzz_byte(cursor) % 4u);
    fact.booked_day = fuzz_day(cursor);
    fact.value_day = fact.booked_day;
    fact.amount_cents = monthcheck_fuzz_amount(cursor);
    fact.balance_cents = monthcheck_fuzz_amount(cursor);
    fact.rows = 1;
    (void)world_fold(WORLD_TO_BANK, BOOKS_BANKBOOK_LINE_SET, &fact, sizeof fact);
}

static void bank_lines(fuzz_cursor *cursor) {
    books_bankbook_line_set fact;
    books_bankbook_account_set account = {.account = 1, .kind = BOOKS_ACCOUNT_BANK, .currency = WORLD_EUR,
                                          .opened_day = NOVEMBER_2026 - 400};
    uint8_t count = (uint8_t)(2u + monthcheck_fuzz_byte(cursor) % 3u);
    int32_t day = fuzz_day(cursor);
    if (world_now()->bankbook.book.n_accounts == 0u) {
        (void)world_fold(WORLD_TO_BANK, BOOKS_BANKBOOK_ACCOUNT_SET, &account, sizeof account);
    }
    for (uint8_t index = 0; index < count; index++) {
        memset(&fact, 0, sizeof fact);
        fact.line = world_now()->bankbook.book.n_lines + 1u;
        fact.account = 1;
        fact.booked_day = day;
        fact.value_day = day;
        fact.amount_cents = monthcheck_fuzz_amount(cursor);
        fact.rows = 1;
        (void)world_fold(WORLD_TO_BANK, BOOKS_BANKBOOK_LINE_SET, &fact, sizeof fact);
    }
}

static void stored_report(fuzz_cursor *cursor) {
    books_fiscal_report_set fact;
    while (world_now()->fiscal.book.n_devices < 2u) {
        if (world_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, "2026-01-01") == 0u) break;
    }
    memset(&fact, 0, sizeof fact);
    fact.device = (uint8_t)(monthcheck_fuzz_byte(cursor) % 4u);
    fact.kind = monthcheck_fuzz_byte(cursor) < 128u ? BOOKS_REPORT_PAYMENTS : BOOKS_REPORT_VAT;
    fact.currency = FISCAL_EURO;
    fact.month_day = monthcheck_fuzz_month(cursor);
    fact.file = monthcheck_fuzz_word(cursor);
    fact.source = BOOKS_REPORT_PRINTED;
    for (uint32_t index = 0; index < BOOKS_AMOUNTS; index++) fact.amounts[index] = monthcheck_fuzz_amount(cursor);
    if (fact.kind == BOOKS_REPORT_VAT) fact.rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
    (void)world_fold(WORLD_TO_FISCAL, BOOKS_FISCAL_REPORT_SET, &fact, sizeof fact);
}

static void month_mark(fuzz_cursor *cursor) {
    books_monthend_marked fact;
    memset(&fact, 0, sizeof fact);
    fact.month_day = monthcheck_fuzz_month(cursor);
    fact.item = (uint8_t)(monthcheck_fuzz_byte(cursor) % 10u);
    fact.action = (uint8_t)(monthcheck_fuzz_byte(cursor) % 5u);
    fact.subject = monthcheck_fuzz_byte(cursor);
    fact.report = (uint8_t)(monthcheck_fuzz_byte(cursor) % 4u);
    fact.person = monthcheck_fuzz_byte(cursor) < 240u ? WORLD_PERSON : 0u;
    if (fact.action != BOOKS_MARK_WITHDRAW) memcpy(fact.note, "fuzz", 4);
    (void)world_fold(WORLD_TO_MONTHS, BOOKS_MONTHEND_MARKED, &fact, sizeof fact);
}

static void month_close(fuzz_cursor *cursor) {
    books_monthend_closed closed;
    books_monthend_reopened reopened;
    memset(&closed, 0, sizeof closed);
    memset(&reopened, 0, sizeof reopened);
    closed.month_day = monthcheck_fuzz_month(cursor);
    closed.person = WORLD_PERSON;
    fuzz_bytes(cursor, &closed.figures, sizeof closed.figures);
    if (monthcheck_fuzz_byte(cursor) < 200u) {
        (void)world_fold(WORLD_TO_MONTHS, BOOKS_MONTHEND_CLOSED, &closed, sizeof closed);
        return;
    }
    reopened.month_day = closed.month_day;
    reopened.person = WORLD_PERSON;
    memcpy(reopened.note, "fuzz", 4);
    (void)world_fold(WORLD_TO_MONTHS, BOOKS_MONTHEND_REOPENED, &reopened, sizeof reopened);
}

static void stored_member(fuzz_cursor *cursor) {
    books_recon_member_added fact;
    memset(&fact, 0, sizeof fact);
    fact.match = 1u + monthcheck_fuzz_byte(cursor) % 4u;
    fact.kind = (uint8_t)(monthcheck_fuzz_byte(cursor) % 8u);
    fact.reason = (uint8_t)(monthcheck_fuzz_byte(cursor) % 8u);
    fact.undocumented = (uint8_t)(monthcheck_fuzz_byte(cursor) % 2u);
    fact.ref = 1u + monthcheck_fuzz_byte(cursor) % LINES_TRIED;
    fact.person = WORLD_PERSON;
    fact.night = fuzz_day(cursor);
    fact.amount_cents = monthcheck_fuzz_amount(cursor);
    (void)world_fold(WORLD_TO_RECON, BOOKS_RECON_MEMBER_ADDED, &fact, sizeof fact);
}

static void outside_money(fuzz_cursor *cursor) {
    const char *night = nights[monthcheck_fuzz_byte(cursor) % (sizeof nights / sizeof nights[0])];
    int32_t amount = small_amounts[monthcheck_fuzz_byte(cursor) % (sizeof small_amounts / sizeof small_amounts[0])];
    uint8_t pick = monthcheck_fuzz_byte(cursor) % 4u;
    if (pick == 0u) (void)monthcheck_world_cash(night, LEDGER_SHARED_OUT, amount);
    if (pick == 1u) (void)world_receipt(night, BOOKS_REGISTER_BAR, amount, amount);
    if (pick == 2u) {
        (void)world_shift(&(world_shift_spec){.night = night, .slot = 1, .person = WORLD_PERSON,
                                              .flags = STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED, .pay = amount});
    }
    if (pick == 3u) (void)world_count(night);
}

void monthcheck_stored_fold(fuzz_cursor *cursor, uint8_t choice) {
    static void (*const folds[])(fuzz_cursor *) = {bank_account, bank_statement, bank_line,     bank_lines,
                                                   stored_report, month_mark,   month_close, stored_member,
                                                   outside_money};
    folds[choice % (sizeof folds / sizeof folds[0])](cursor);
}
