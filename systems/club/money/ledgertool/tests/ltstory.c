#include "systems/club/money/ledgertool/tests/ltstory.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum {
    HISTORY_SPREAD_NIGHTS = 112,
    HISTORY_EARLY_LAST = 385,
    HISTORY_COUNT_EVERY = 10,
    COUNT_39_CENTS = 133800,
    COUNT_40_CENTS = 123500
};

typedef struct {
    const char *date;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    int32_t cents;
    const char *counterparty;
    const char *note;
} story_entry_t;

static const story_entry_t late_november[] = {
    {"2026-11-23", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 30000, "Door till", "door cash"},
    {"2026-11-23", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIER_DELIVERY, 25000, "Crate Depot", "crates"},
    {"2026-11-24", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_OPERATIONS, 20000, "Sound Crew", "sound check"},
    {"2026-11-25", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 33000, "Bar till", "bar cash"},
    {"2026-11-26", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_MATERIALS, 30000, "Paint Corner", "paint"},
    {"2026-11-27", LEDGER_OUT, LEDGER_KIND_REFUND, LEDGER_CATEGORY_OPERATIONS, 15200, "Guest", "ticket refund"},
    {"2026-11-28", LEDGER_IN, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_OWNER_TRANSFER, 35000, "Owner", "float top-up"},
    {"2026-11-28", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_TRANSPORT_WASTE, 10000, "Waste Van", "bottles"},
    {"2026-11-29", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_DELIVERY_HANDLING, 10000, "Courier", "boxes"},
};

static const story_entry_t early_december[] = {
    {"2026-11-30", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 20000, "Bar till", "bar cash"},
    {"2026-12-01", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, 8500, "Ice Works", "ice"},
    {"2026-12-02", LEDGER_OUT, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_STAFF_ADVANCE, 9000, "Boris Kolev", "advance"},
    {"2026-12-03", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_OPERATIONS, 6000, "Cleaner", "cleaning"},
};

static const uint16_t count_40_pieces[LEDGER_DENOMINATIONS] = {0, 0, 1, 15, 16, 6, 1, 0, 0};
static const ltfx_receipt_t five_cash = {SALES_REG_BAR, SALES_KIND_SALE, 500, 0};
static const ltfx_receipt_t card_twelve = {SALES_REG_DOOR, SALES_KIND_SALE, 0, 1200};
static const ltfx_receipt_t cash_four_ninety = {SALES_REG_BAR, SALES_KIND_SALE, 490, 0};
static const ltfx_receipt_t refund = {SALES_REG_BAR, SALES_KIND_REFUND, 1370, 0};
static const ltfx_receipt_t card_fifteen = {SALES_REG_DOOR, SALES_KIND_SALE, 0, 1500};
static const ltfx_receipt_t late_cash = {SALES_REG_BAR, SALES_KIND_SALE, 240, 0};

static bool add_story(const story_entry_t *entries, size_t n) {
    size_t at;
    for (at = 0; at < n; at++) {
        const story_entry_t *row = &entries[at];
        ledger_entry_t entry = ltfx_entry(row->date, row->direction, row->kind, row->category, row->cents);
        if (ltfx_add(&entry, row->counterparty, row->note) == 0) return false;
    }
    return true;
}

static ledger_entry_t early_entry(uint32_t index) {
    ledger_entry_t entry = ltfx_entry("2026-08-01", LEDGER_OUT, LEDGER_KIND_EXPENSE, 0, 0);
    int32_t night = entry.night + (int32_t)((index - 2u) * HISTORY_SPREAD_NIGHTS / HISTORY_EARLY_LAST);
    entry.recorded_utc += (int64_t)(night - entry.night) * 86400;
    entry.night = night;
    if (index % 3u == 0) {
        entry.direction = LEDGER_IN;
        entry.kind = LEDGER_KIND_INCOME;
        entry.category = LEDGER_CATEGORY_OPERATIONS;
        entry.till = (uint8_t)(index % 2u == 0 ? LEDGER_TILL_DOOR : LEDGER_TILL_BAR);
        entry.amount_cents = (int32_t)(15000u + (index % 7u) * 1030u);
    } else {
        entry.category = (uint8_t)(index % 6u + 1u);
        entry.amount_cents = (int32_t)(4000u + (index % 5u) * 715u);
    }
    return entry;
}

static bool count_exact(int32_t night) {
    ledger_count_t count;
    memset(&count, 0, sizeof count);
    count.night = night;
    count.counted_cents = (int32_t)ledger_balance(ltfx_ctx()->ledger);
    count.recorded_by = LTFX_BORIS;
    count.counted_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S) + 40000;
    count.flags = LEDGER_COUNT_SETTLE;
    return ltfx_raw(LEDGER_RECORD_COUNT, &count, sizeof count);
}

static bool early_history(void) {
    ledger_entry_t opening = ltfx_entry("2026-08-01", LEDGER_IN, LEDGER_KIND_OPENING, LEDGER_CATEGORY_OPERATIONS,
                                        100000);
    uint32_t index;
    if (ltfx_add(&opening, "Owner", "float to start the book") != 1) return false;
    for (index = 2; index <= HISTORY_EARLY_LAST; index++) {
        ledger_entry_t entry = early_entry(index);
        if (ltfx_add(&entry, index % 3u == 0 ? "Till" : "Supplier", NULL) != index) return false;
        if (index % HISTORY_COUNT_EVERY == 0 && !count_exact(entry.night)) return false;
    }
    return true;
}

static bool settle_to_count_39(void) {
    int64_t surplus = ledger_balance(ltfx_ctx()->ledger) - COUNT_39_CENTS;
    ledger_entry_t entry = ltfx_entry("2026-11-21", LEDGER_OUT, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_OWNER_TRANSFER,
                                      (int32_t)surplus);
    return ltfx_add(&entry, "Owner", "cash to the owner") == 386 && count_exact(ltfx_night("2026-11-22"));
}

static bool count_40(void) {
    ledger_count_t count;
    memset(&count, 0, sizeof count);
    count.night = ltfx_night("2026-11-29");
    count.counted_cents = COUNT_40_CENTS;
    count.recorded_by = LTFX_BORIS;
    count.counted_utc = ltfx_local("2026-11-30", 4, 20);
    count.flags = LEDGER_COUNT_SETTLE | LEDGER_COUNT_HAS_PIECES;
    memcpy(count.pieces, count_40_pieces, sizeof count.pieces);
    return ltfx_raw(LEDGER_RECORD_COUNT, &count, sizeof count);
}

bool ltstory_history(void) {
    if (!early_history() || !settle_to_count_39()) return false;
    if (!add_story(late_november, sizeof late_november / sizeof late_november[0]) || !count_40()) return false;
    return add_story(early_december, sizeof early_december / sizeof early_december[0]);
}

static bool friday_receipts(void) {
    return ltfx_receipts(1000, 79, "2026-12-04", &five_cash) && ltfx_receipts(1100, 9, "2026-12-04", &card_twelve) &&
           ltfx_taken(ltfx_local("2026-12-05", 12, 0));
}

static bool saturday_receipts(void) {
    return ltfx_receipts(2000, 90, "2026-12-05", &cash_four_ninety) && ltfx_receipts(2100, 1, "2026-12-05", &refund) &&
           ltfx_receipts(2200, 6, "2026-12-05", &card_fifteen) && ltfx_taken(ltfx_local("2026-12-06", 3, 41));
}

static bool at(const char *date, int32_t hour, int32_t minute, uint32_t caller) {
    ltfx_set_now(ltfx_local(date, hour, minute));
    ltfx_set_caller(caller);
    return true;
}

bool ltstory_prepare(ltstory_step_t step) {
    switch (step) {
    case LTSTORY_HISTORY: return ltstory_history();
    case LTSTORY_LEMONS: return at("2026-12-04", 19, 5, LTFX_ANA);
    case LTSTORY_TILL_FRIDAY: return friday_receipts() && at("2026-12-05", 12, 30, LTFX_ANA);
    case LTSTORY_BAR_SHIFT: return at("2026-12-05", 12, 34, LTFX_ANA);
    case LTSTORY_SET_FEE: return at("2026-12-06", 3, 10, LTFX_BORIS);
    case LTSTORY_VOID_FEE: return at("2026-12-06", 3, 40, LTFX_ANA);
    case LTSTORY_REPLACE_FEE: return at("2026-12-06", 3, 41, LTFX_ANA);
    case LTSTORY_TILL_SATURDAY: return saturday_receipts() && at("2026-12-06", 3, 50, LTFX_ANA);
    case LTSTORY_COUNT: return at("2026-12-06", 3, 55, LTFX_ANA);
    case LTSTORY_MORNING:
        return ltfx_receipts(2300, 1, "2026-12-05", &late_cash) && ltfx_taken(ltfx_local("2026-12-06", 12, 0)) &&
               at("2026-12-06", 12, 0, LTFX_ANA);
    }
    return false;
}

static const char *const step_tools[] = {
    NULL,
    "add_cash_entry",
    "book_till_cash",
    "add_cash_entry",
    "add_cash_entry",
    "void_cash_entry",
    "add_cash_entry",
    "book_till_cash",
    "record_cash_count",
    NULL,
};

static const char *const step_args[] = {
    NULL,
    "{\"direction\":\"out\",\"amount\":18.5,\"counterparty\":\"Lemon Stall\",\"note\":\"lemons and limes for the "
    "bar\",\"category\":\"supplies\",\"date\":\"2026-12-04\"}",
    "{\"date\":\"2026-12-04\"}",
    "{\"direction\":\"out\",\"amount\":80,\"counterparty\":\"Boris Kolev\",\"note\":\"bar shift, paid in cash\","
    "\"date\":\"2026-12-04\"}",
    "{\"direction\":\"out\",\"amount\":60,\"counterparty\":\"DJ Example\",\"note\":\"set fee\",\"date\":"
    "\"2026-12-05\"}",
    "{\"entry_id\":404,\"reason\":\"wrong amount\"}",
    "{\"replaces_entry_id\":404,\"amount\":70}",
    "{\"date\":\"2026-12-05\"}",
    "{\"date\":\"2026-12-05\",\"pieces\":{\"100\":4,\"50\":20,\"20\":21,\"10\":2,\"5\":1},\"coins\":4.3,\"note\":"
    "\"coins in the bar drawer not counted\"}",
    NULL,
};

const char *ltstory_run(ltstory_step_t step, bool *is_error) {
    *is_error = true;
    if (!ltstory_prepare(step)) return "(the step could not be prepared)";
    *is_error = false;
    if (step_tools[step] == NULL) return "";
    return ltfx_call(step_tools[step], step_args[step], is_error);
}

bool ltstory_through(ltstory_step_t last) {
    int step;
    bool is_error = false;
    if (!ltfx_open(ltfx_local("2026-08-01", 20, 0))) return false;
    for (step = LTSTORY_HISTORY; step <= (int)last; step++) {
        ltstory_run((ltstory_step_t)step, &is_error);
        if (is_error) return false;
    }
    return true;
}
