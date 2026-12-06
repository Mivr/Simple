#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

enum {
    SPREAD_NIGHTS = 112,
    EARLY_LAST = 385,
    COUNT_EVERY = 10,
    COUNT_39_CENTS = 133800,
    COUNT_40_CENTS = 123500,
    EXACT_COUNT_AFTER_S = 40000
};

typedef struct story_entry {
    const char *date;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    int32_t cents;
    const char *counterparty;
    const char *note;
} story_entry;

static const story_entry late_november[] = {
    {"2026-11-23", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, 30000, "Door till", "door cash"},
    {"2026-11-23", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIER_DELIVERY, 25000, "Crate Depot", "crates"},
    {"2026-11-24", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_OPERATIONS, 20000, "Sound Crew", "sound check"},
    {"2026-11-25", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, 33000, "Bar till", "bar cash"},
    {"2026-11-26", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_MATERIALS, 30000, "Paint Corner", "paint"},
    {"2026-11-27", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_REFUND, LEDGER_SHARED_CATEGORY_OPERATIONS, 15200, "Guest", "ticket refund"},
    {"2026-11-28", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_OWNER_TRANSFER, 35000, "Owner", "float top-up"},
    {"2026-11-28", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_TRANSPORT_WASTE, 10000, "Waste Van", "bottles"},
    {"2026-11-29", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_DELIVERY_HANDLING, 10000, "Courier", "boxes"},
};

static const story_entry early_december[] = {
    {"2026-11-30", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, 20000, "Bar till", "bar cash"},
    {"2026-12-01", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIES, 8500, "Ice Works", "ice"},
    {"2026-12-02", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_STAFF_ADVANCE, 9000, "Boris Kolev", "advance"},
    {"2026-12-03", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_OPERATIONS, 6000, "Cleaner", "cleaning"},
};

static const books_receipt five_cash = {MONEY_REG_BAR, MONEY_RECEIPT_SALE, 500, 0};
static const books_receipt card_twelve = {MONEY_REG_DOOR, MONEY_RECEIPT_SALE, 0, 1200};
static const books_receipt cash_four_ninety = {MONEY_REG_BAR, MONEY_RECEIPT_SALE, 490, 0};
static const books_receipt refund = {MONEY_REG_BAR, MONEY_RECEIPT_REFUND, 1370, 0};
static const books_receipt card_fifteen = {MONEY_REG_DOOR, MONEY_RECEIPT_SALE, 0, 1500};
static const books_receipt late_cash = {MONEY_REG_BAR, MONEY_RECEIPT_SALE, 240, 0};

static bool add_all(const story_entry *rows, size_t count) {
    for (size_t slot = 0; slot < count; slot++) {
        books_entry entry = books_entry_typed(rows[slot].date, rows[slot].direction, rows[slot].kind, rows[slot].category);
        entry.amount_cents = rows[slot].cents;
        entry.counterparty = rows[slot].counterparty;
        entry.note = rows[slot].note;
        if (books_add(&entry) == 0) return false;
    }
    return true;
}

static books_entry early_entry(uint32_t index) {
    books_entry entry = books_entry_typed("2026-08-01", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, 0);
    entry.night = books_day("2026-08-01") + (int32_t)((index - 2u) * SPREAD_NIGHTS / EARLY_LAST);
    entry.counterparty = "Supplier";
    entry.category = (uint8_t)(index % 6u + 1u);
    entry.amount_cents = (int32_t)(4000u + (index % 5u) * 715u);
    if (index % 3u == 0) {
        entry.direction = LEDGER_SHARED_IN;
        entry.kind = LEDGER_SHARED_KIND_INCOME;
        entry.category = LEDGER_SHARED_CATEGORY_OPERATIONS;
        entry.till = (uint8_t)(index % 2u == 0 ? LEDGER_SHARED_TILL_DOOR : LEDGER_SHARED_TILL_BAR);
        entry.amount_cents = (int32_t)(15000u + (index % 7u) * 1030u);
        entry.counterparty = "Till";
    }
    return entry;
}

static bool count_exact(int32_t night) {
    books_count count = books_count_of(NULL, (int32_t)money_ledger_shared_balance(books_ledger()));
    count.night = night;
    count.person = BOOKS_BORIS;
    count.at_utc = eutime_night_start_utc(night, BOOKS_UTC_OFFSET) + EXACT_COUNT_AFTER_S;
    return books_record(&count) != 0;
}

static bool early_history(void) {
    books_entry opening = books_entry_typed("2026-08-01", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_OPENING,
                                            LEDGER_SHARED_CATEGORY_OPERATIONS);
    opening.amount_cents = 100000;
    opening.counterparty = "Owner";
    opening.note = "float to start the book";
    if (books_add(&opening) != 1) return false;
    for (uint32_t index = 2; index <= EARLY_LAST; index++) {
        books_entry entry = early_entry(index);
        if (books_add(&entry) != index) return false;
        if (index % COUNT_EVERY == 0 && !count_exact(entry.night)) return false;
    }
    return true;
}

static bool settle_to_count_39(void) {
    int64_t surplus = money_ledger_shared_balance(books_ledger()) - COUNT_39_CENTS;
    books_entry entry = books_entry_typed("2026-11-21", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_TRANSFER,
                                          LEDGER_SHARED_CATEGORY_OWNER_TRANSFER);
    entry.amount_cents = (int32_t)surplus;
    entry.counterparty = "Owner";
    entry.note = "cash to the owner";
    return books_add(&entry) == 386u && count_exact(books_day("2026-11-22"));
}

static bool count_40(void) {
    static const uint16_t pieces[MONEY_DENOMINATIONS] = {0, 0, 1, 15, 16, 6, 1, 0, 0};
    books_count count = books_count_of("2026-11-29", COUNT_40_CENTS);
    count.person = BOOKS_BORIS;
    count.at_utc = books_local("2026-11-30", 4, 20);
    count.flags = LEDGER_SHARED_COUNT_SETTLE | LEDGER_SHARED_COUNT_HAS_PIECES;
    memcpy(count.pieces, pieces, sizeof count.pieces);
    return books_record(&count) != 0;
}

static bool history(void) {
    if (!early_history() || !settle_to_count_39()) return false;
    if (!add_all(late_november, sizeof late_november / sizeof late_november[0]) || !count_40()) return false;
    return add_all(early_december, sizeof early_december / sizeof early_december[0]);
}

static bool entry_at(const books_entry *given, int64_t at_utc, uint32_t person, uint32_t expected) {
    books_entry entry = *given;
    entry.at_utc = at_utc;
    entry.person = person;
    return books_add(&entry) == expected;
}

static bool friday(void) {
    books_entry till = books_entry_of("2026-12-04", LEDGER_SHARED_IN, 39500);
    till.till = LEDGER_SHARED_TILL_BOTH;
    till.counterparty = "POS cash";
    till.note = "Cash of 88 POS receipts of night 2026-12-04, refunds subtracted, tips recorded at the POS included.";
    return books_receipts(1000, 79, "2026-12-04", &five_cash) && books_receipts(1100, 9, "2026-12-04", &card_twelve) &&
           books_taken(books_local("2026-12-05", 12, 0)) && entry_at(&till, books_local("2026-12-05", 12, 30), BOOKS_ANA, 402);
}

static bool morning_of_the_fee(void) {
    books_entry fee = books_entry_of("2026-12-05", LEDGER_SHARED_OUT, 6000);
    books_entry replacement = books_entry_of("2026-12-05", LEDGER_SHARED_OUT, 7000);
    fee.counterparty = "DJ Example";
    fee.note = "set fee";
    replacement = fee;
    replacement.amount_cents = 7000;
    replacement.replaces = 404;
    return entry_at(&fee, books_local("2026-12-06", 3, 10), BOOKS_BORIS, 404) &&
           books_void(404, "wrong amount", BOOKS_ANA, books_local("2026-12-06", 3, 40)) &&
           entry_at(&replacement, books_local("2026-12-06", 3, 41), BOOKS_ANA, 405);
}

static bool saturday(void) {
    books_entry till = books_entry_of("2026-12-05", LEDGER_SHARED_IN, 42730);
    till.till = LEDGER_SHARED_TILL_BOTH;
    till.counterparty = "POS cash";
    till.note = "Cash of 97 POS receipts of night 2026-12-05, refunds subtracted, tips recorded at the POS included. "
                "Night not final: receipts taken in up to 2026-12-06 03:41.";
    return books_receipts(2000, 90, "2026-12-05", &cash_four_ninety) && books_receipts(2100, 1, "2026-12-05", &refund) &&
           books_receipts(2200, 6, "2026-12-05", &card_fifteen) && books_taken(books_local("2026-12-06", 3, 41)) &&
           entry_at(&till, books_local("2026-12-06", 3, 50), BOOKS_ANA, 406);
}

static bool count_41(void) {
    static const uint16_t pieces[MONEY_DENOMINATIONS] = {0, 0, 4, 20, 21, 2, 1, 0, 0};
    books_count count = books_count_of("2026-12-05", 184930);
    count.person = BOOKS_ANA;
    count.at_utc = books_local("2026-12-06", 3, 55);
    count.coins_cents = 430;
    count.flags = LEDGER_SHARED_COUNT_SETTLE | LEDGER_SHARED_COUNT_HAS_PIECES;
    count.note = "coins in the bar drawer not counted";
    memcpy(count.pieces, pieces, sizeof count.pieces);
    return books_record(&count) == 41u;
}

static bool december(void) {
    books_entry lemons = books_entry_of("2026-12-04", LEDGER_SHARED_OUT, 1850);
    books_entry shift = books_entry_of("2026-12-04", LEDGER_SHARED_OUT, 8000);
    lemons.category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    lemons.counterparty = "Lemon Stall";
    lemons.note = "lemons and limes for the bar";
    shift.counterparty = "Boris Kolev";
    shift.note = "bar shift, paid in cash";
    return entry_at(&lemons, books_local("2026-12-04", 19, 5), BOOKS_ANA, 401) && friday() &&
           entry_at(&shift, books_local("2026-12-05", 12, 34), BOOKS_ANA, 403) && morning_of_the_fee() && saturday() && count_41();
}

bool books_story(int last_step) {
    if (!books_open() || !history()) return false;
    if (last_step == 0) return true;
    return december() && books_receipts(2300, 1, "2026-12-05", &late_cash) && books_taken(books_local("2026-12-06", 12, 0));
}
