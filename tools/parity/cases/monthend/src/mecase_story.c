#include "tools/parity/cases/monthend/mecase_story.h"

#include "systems/club/money/ledger/ledger.h"
#include "systems/club/money/sales/sales.h"

const mecase_story_entry mecase_story_entries[] = {
    {{"2026-11-20", 3600}, 1, 50000, LEDGER_IN, LEDGER_KIND_OPENING, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_NONE, 0, 0,
     "Opening", "opening balance from the old book"},
    {{"2026-11-21", 7200}, 2, 4500, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, LEDGER_TILL_NONE, 0, 0,
     "Ice Works", "ice for the weekend"},
    {{"2026-11-22", 7300}, 0, 800, LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_NONE, LEDGER_FLAG_IMPORTED, 7,
     "Old book", "from the paper book"},
    {{"2026-11-23", 80000}, 1, 50, LEDGER_OUT, LEDGER_KIND_CORRECTION, LEDGER_CATEGORY_COUNT_RECONCILIATION, LEDGER_TILL_NONE,
     LEDGER_FLAG_FROM_COUNT, 0, "Count 1", "count difference"},
    {{"2026-11-27", 70000}, 2, 12000, LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_DOOR, 0, 0,
     "Door till", "door cash Friday"},
    {{"2026-11-27", 71000}, 3, 2500, LEDGER_OUT, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_STAFF_ADVANCE, LEDGER_TILL_NONE, 0, 0,
     "Mila", "advance for the week"},
    {{"2026-11-28", 70000}, 3, 1500, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, LEDGER_TILL_NONE, 0, 0,
     "Taxi Ltd", "taxi"},
    {{"2026-11-28", 71000}, 2, 8000, LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, LEDGER_TILL_BAR, 0, 0,
     "Bar till", "bar cash Saturday"},
};

const size_t mecase_story_entry_count = sizeof mecase_story_entries / sizeof mecase_story_entries[0];

const mecase_story_count mecase_story_counts[] = {
    {{"2026-11-20", 3700}, 0, 50000, 50000, 0, 0, {0}, LEDGER_COUNT_IMPORTED, 3, "counted in the paper book"},
    {{"2026-11-23", 79000}, 1, 46250, 46300, 1250, 4, {4, 0, 2, 0, 0, 1, 0, 0, 3}, LEDGER_COUNT_HAS_PIECES, 0, "evening count"},
};

const size_t mecase_story_count_count = sizeof mecase_story_counts / sizeof mecase_story_counts[0];

const mecase_story_void mecase_story_voids[] = {
    {7, 2, {"2026-11-29", 36000}, 1, "wrong night"},
};

const size_t mecase_story_void_count = sizeof mecase_story_voids / sizeof mecase_story_voids[0];

const mecase_story_receipt mecase_story_receipts[] = {
    {1, {"2026-11-27", 72000}, 12000, 0, 0, 0, SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE},
    {2, {"2026-11-27", 73000}, 8000, 20000, 0, 1000, SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE},
    {3, {"2026-11-27", 74000}, 0, 0, 1500, 0, SALES_REG_OTHER, SALES_STATUS_COMPLETE, SALES_KIND_SALE},
    {4, {"2026-11-27", 75000}, 500, 0, 0, 0, SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_REFUND},
    {21, {"2026-11-28", 72000}, 6000, 9000, 0, 0, SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE},
    {22, {"2026-11-28", 0}, 0, 0, 0, 0, SALES_REG_BAR, SALES_STATUS_OPEN, SALES_KIND_SALE},
};

const size_t mecase_story_receipt_count = sizeof mecase_story_receipts / sizeof mecase_story_receipts[0];

const mecase_story_totals mecase_story_night_totals[] = {
    {"2026-11-19", 150000, 40000},
};

const size_t mecase_story_night_totals_count = sizeof mecase_story_night_totals / sizeof mecase_story_night_totals[0];

const char *const mecase_story_taken_night = "2026-11-28";
const int32_t mecase_story_taken_seconds = 20000;
