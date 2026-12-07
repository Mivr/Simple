#include <string.h>

#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

typedef struct month_entry {
    const char *date;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    int32_t cents;
    const char *counterparty;
    const char *note;
} month_entry;

static const month_entry month[] = {
    {"2026-11-01", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_OPENING, 1, LEDGER_SHARED_TILL_NONE, 50000, "Owner", "opening float"},
    {"2026-11-02", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, 1, LEDGER_SHARED_TILL_DOOR, 12000, "Door till", "door cash"},
    {"2026-11-02", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, 1, LEDGER_SHARED_TILL_BAR, 34050, "Bar till", "bar cash"},
    {"2026-11-03", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, 1, LEDGER_SHARED_TILL_NONE, 6000, "Cleaner", "weekly cleaning"},
    {"2026-11-04", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, 2, LEDGER_SHARED_TILL_NONE, 1840, "Lemon Stall", "lemons"},
    {"2026-11-05", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, 3, LEDGER_SHARED_TILL_NONE, 3210, "Hardware Shop", "tape and cable ties"},
    {"2026-11-06", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, 4, LEDGER_SHARED_TILL_NONE, 1200, "Courier", "boxes"},
    {"2026-11-07", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, 5, LEDGER_SHARED_TILL_NONE, 21000, "Drinks Wholesale", "crates of soda"},
    {"2026-11-08", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, 6, LEDGER_SHARED_TILL_NONE, 2500, "Waste Van", "bottles"},
    {"2026-11-09", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_REFUND, 1, LEDGER_SHARED_TILL_NONE, 1500, "Guest", "ticket refunded at the door"},
    {"2026-11-10", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_TRANSFER, 8, LEDGER_SHARED_TILL_NONE, 30000, "Owner", "float top-up"},
    {"2026-11-11", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_TRANSFER, 8, LEDGER_SHARED_TILL_NONE, 40000, "Owner", "cash to the owner"},
    {"2026-11-12", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_TRANSFER, 7, LEDGER_SHARED_TILL_NONE, 5000, "Вера Иванова", "аванс"},
    {"2026-11-13", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_TRANSFER, 7, LEDGER_SHARED_TILL_NONE, 5000, "Вера Иванова", "върнат аванс"},
    {"2026-11-14", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_TRANSFER, 9, LEDGER_SHARED_TILL_NONE, 8000, "Bank", "change from the bank"},
    {"2026-11-15", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_TRANSFER, 9, LEDGER_SHARED_TILL_NONE, 8000, "Bank", "deposit"},
    {"2026-11-16", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_CORRECTION, 10, LEDGER_SHARED_TILL_NONE, 250, "Till", "coins found behind the till"},
    {"2026-11-17", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_CORRECTION, 10, LEDGER_SHARED_TILL_NONE, 120, "Till", "short"},
    {"2026-11-18", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, 1, LEDGER_SHARED_TILL_NONE, 4500, "Coat check", "coat check"},
};

static const month_entry month_late[] = {
    {"2026-11-22", LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, 1, LEDGER_SHARED_TILL_BAR, 20000, "Bar till", "bar cash"},
    {"2026-11-26", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, 1, LEDGER_SHARED_TILL_NONE, 9900, "Wrong Shop", "booked by mistake"},
    {"2026-11-29", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, 1, LEDGER_SHARED_TILL_NONE, 1000, "Ice Works", "ice"},
};

static const books_receipt fifteen_cash = {MONEY_REG_DOOR, MONEY_RECEIPT_SALE, 1500, 0};

static bool month_add(const month_entry *row) {
    books_entry entry = books_entry_typed(row->date, row->direction, row->kind, row->category);
    entry.till = row->till;
    entry.amount_cents = row->cents;
    entry.counterparty = row->counterparty;
    entry.note = row->note;
    entry.at_utc = books_local("2026-11-30", 23, 0);
    return books_add(&entry) != 0;
}

static bool month_count(const char *date, int32_t counted_cents, bool settle) {
    books_count count = books_count_of(date, counted_cents);
    count.person = BOOKS_ANA;
    count.at_utc = books_local("2026-11-30", 23, 0);
    count.flags = settle ? LEDGER_SHARED_COUNT_SETTLE : 0;
    return books_record(&count) != 0;
}

static bool month_till(void) {
    books_entry till = books_entry_of("2026-11-25", LEDGER_SHARED_IN, 15000);
    till.till = LEDGER_SHARED_TILL_BOTH;
    till.counterparty = "POS cash";
    till.note = "Cash of 10 POS receipts of night 2026-11-25, refunds subtracted, tips recorded at the POS included.";
    till.at_utc = books_local("2026-11-30", 23, 0);
    return books_receipts(500, 10, "2026-11-25", &fifteen_cash) && books_taken(books_local("2026-11-26", 12, 0)) &&
           books_add(&till) == 22u;
}

static bool month_first_half(void) {
    for (size_t slot = 0; slot < sizeof month / sizeof month[0]; slot++) {
        if (!month_add(&month[slot])) return false;
    }
    return month_count("2026-11-20", 53430, true) && month_add(&month_late[0]);
}

static bool month_second_half(void) {
    if (!month_count("2026-11-22", 73000, true) || !month_till() || !month_add(&month_late[1])) return false;
    if (!books_void(23, "wrong shop", BOOKS_ANA, books_local("2026-11-30", 23, 0))) return false;
    return month_count("2026-11-28", 87000, false) && month_add(&month_late[2]);
}

bool books_story_month(void) {
    return books_open() && month_first_half() && month_second_half();
}

static bool imported_entry(const char *date, uint8_t kind, int32_t cents, uint32_t key) {
    books_entry entry = books_entry_typed(date, LEDGER_SHARED_IN, kind, 1);
    entry.amount_cents = cents;
    entry.flags = LEDGER_SHARED_FLAG_IMPORTED;
    entry.import_key = key;
    entry.counterparty = kind == LEDGER_SHARED_KIND_OPENING ? "Owner" : "Door";
    entry.person = BOOKS_UNKNOWN;
    return books_add(&entry) != 0;
}

static bool imported_materials(void) {
    books_entry entry = books_entry_typed("2026-09-02", LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE,
                                          LEDGER_SHARED_CATEGORY_MATERIALS);
    entry.amount_cents = 1200;
    entry.flags = LEDGER_SHARED_FLAG_IMPORTED | LEDGER_SHARED_FLAG_PROVISIONAL;
    entry.import_key = 2;
    entry.counterparty = "Hardware Shop";
    entry.note = "tape and cable ties";
    return books_add(&entry) != 0;
}

bool books_story_imported(void) {
    books_count count = books_count_of("2026-09-03", 80700);
    if (!books_open()) return false;
    if (!imported_entry("2026-09-01", LEDGER_SHARED_KIND_OPENING, 80000, 0)) return false;
    if (!imported_entry("2026-09-02", LEDGER_SHARED_KIND_INCOME, 2000, 1) || !imported_materials()) return false;
    count.flags = LEDGER_SHARED_COUNT_SETTLE | LEDGER_SHARED_COUNT_IMPORTED;
    count.import_key = 1;
    count.note = "counted twice";
    return books_record(&count) == 1u;
}
