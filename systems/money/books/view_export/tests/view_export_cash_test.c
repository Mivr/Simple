#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_export/tests/view_export_world.h"

static uint32_t entry_of(const char *night, uint8_t direction, int32_t cents, const char *category) {
    export_entry_seed seed = {.night = night, .direction = direction, .amount_cents = cents,
                              .kind = world_ledger_kind(direction == LEDGER_SHARED_IN ? "income" : "expense"),
                              .category = world_category(category)};
    return export_entry(&seed);
}

static void settle_cash(uint32_t entry, const char *night, uint8_t reason, int64_t cents) {
    uint32_t match = export_match("2026-11-01", RECON_MATCH_BALANCED);
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_CASH, .ref = entry, .night = export_day(night)});
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_REASON, .reason = reason, .amount_cents = cents});
}

static bool cash_month(void) {
    if (!export_open()) return false;
    export_closed("2026-11-01", export_utc("2026-12-09", 64800), NULL);
    (void)entry_of("2026-11-01", LEDGER_SHARED_IN, 10000, "operations");
    settle_cash(entry_of("2026-11-06", LEDGER_SHARED_OUT, 7800, "supplies"), "2026-11-06", BOOKS_REASON_SALARY, 7800);
    settle_cash(entry_of("2026-11-07", LEDGER_SHARED_OUT, 234450, "supplies"), "2026-11-07", BOOKS_REASON_UNDOCUMENTED,
                234450);
    (void)entry_of("2026-11-08", LEDGER_SHARED_OUT, 500, "supplies");
    export_ledger()->entries[entry_of("2026-11-09", LEDGER_SHARED_IN, 900, "operations") - 1u].flags = LEDGER_SHARED_FLAG_VOIDED;
    (void)entry_of("2026-10-31", LEDGER_SHARED_IN, 900, "operations");
    settle_cash(entry_of("2026-10-31", LEDGER_SHARED_OUT, 100, "supplies"), "2026-10-31", BOOKS_REASON_UNDOCUMENTED, 100);
    settle_cash(entry_of("2026-11-12", LEDGER_SHARED_OUT, 300, "supplies"), "2026-11-12", BOOKS_REASON_UNDOCUMENTED, 300);
    export_matches()->matches[export_matches()->n_matches - 1u].flags = 0;
    (void)export_count("2026-11-30", 50000, 50000);
    (void)export_count("2026-11-29", 49000, 50000);
    (void)export_count("2026-12-01", 100, 0);
    return true;
}

static void t_the_cash_part_keeps_documented_entries(ctest_t *test) {
    const char *text;
    CHECK(test, cash_month());
    text = world_part(BOOKS_PART_CASH, 0);
    CHECK_EQ_U64(test, export_rows(text), 7);
    CHECK_EQ_STR(test, export_row(text, 0), "night;direction;amount;kind;category;counterparty;document");
    CHECK_EQ_STR(test, export_row(text, 1), "2026-11-01;in;100.00;income;operations;;");
    CHECK_EQ_STR(test, export_row(text, 2), "2026-11-06;out;78.00;expense;supplies;;salary");
    CHECK_EQ_STR(test, export_row(text, 3), "night;count;counted;book;difference");
    CHECK_EQ_STR(test, export_row(text, 4), "2026-11-30;1;500.00;500.00;0.00");
    CHECK_EQ_STR(test, export_row(text, 5), "2026-11-29;2;490.00;500.00;-10.00");
    CHECK_EQ_STR(test, export_row(text, 6), ";;-2344.50;;;cash without documents;");
    CHECK(test, strstr(text, "undocumented") == NULL && strstr(text, "no document") == NULL);
}

static void t_the_manifest_counts_the_cash(ctest_t *test) {
    CHECK(test, cash_month());
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 7),
                 "Part cash: 2 entries, 2 counts, cash without documents -2344.50 EUR.");
    export_matches()->matches[1].flags |= RECON_MATCH_DISSOLVED;
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 7),
                 "Part cash: 2 entries, 2 counts, cash without documents 0.00 EUR.");
    export_matches()->matches[0].flags |= RECON_MATCH_DISSOLVED;
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 7),
                 "Part cash: 1 entry, 2 counts, cash without documents 0.00 EUR.");
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_CASH, 0), 2), "night;count;counted;book;difference");
}

static void t_an_offset_past_the_end_shows_the_header_only(ctest_t *test) {
    CHECK(test, cash_month());
    CHECK_EQ_STR(test, world_part(BOOKS_PART_CASH, 50), "night;direction;amount;kind;category;counterparty;document\n");
    CHECK_EQ_STR(test, world_part(BOOKS_PART_CASH, 5),
                 "night;direction;amount;kind;category;counterparty;document\n;;-2344.50;;;cash without documents;\n");
    CHECK_EQ_STR(test, world_part(BOOKS_PART_MANIFEST, 50), world_part(BOOKS_PART_MANIFEST, 0));
}

CTEST_SUITE("view_export_cash", {"the_cash_part_keeps_documented_entries", t_the_cash_part_keeps_documented_entries},
            {"the_manifest_counts_the_cash", t_the_manifest_counts_the_cash},
            {"an_offset_past_the_end_shows_the_header_only", t_an_offset_past_the_end_shows_the_header_only})
