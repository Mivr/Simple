#include <string.h>

#include "ctest/ctest.h"
#include "tools/loggen/tests/fillkit.h"

enum { EXCLUDED = 24 };

typedef struct {
    const char *name;
    uint32_t value;
    const char *source;
    const char *reason;
} excluded_cap;

static const char events_reason[] = "no write tool makes events, brands or series: they come from the d1 sync (CD3, calendar)";
static const char sales_reason[] = "receipts come from the icash sync, which the old runner never runs (CD3)";
static const char card_reason[] = "card sales, wallets and payees come from the viva sync, which the old runner never runs (CD3)";
static const char icash_reason[] = "the icash sync queue is filled by the icash sync only (CD3)";
static const char menu_reason[] = "a product needs an existing POS item for its tax group and unit, and the menu comes from the icash sync: add_product is always refused";
static const char changes_reason[] = "a waiting change is one per category (at most 64, repeated updates join) or one per product (always refused)";
static const char position_reason[] = "positions come from the POS (icash sync): set_position and every shift tool are refused";
static const char approval_reason[] = "an approval needs planned shifts of a declared person, and no shift can be made without a position";
static const char keys_reason[] = "the key store is filled by the key fetch, not by a write tool";

static const excluded_cap excluded[EXCLUDED] = {
    {"CAL_EVENTS_CAP", 512, "systems/club/calendar/cal/cal.h:13", events_reason},
    {"CAL_BRANDS_CAP", 8, "systems/club/calendar/cal/cal.h:13", events_reason},
    {"CAL_SERIES_CAP", 64, "systems/club/calendar/cal/cal.h:29", events_reason},
    {"SALES_NIGHTS_CAP", 1024, "systems/club/money/sales/sales.h:13", sales_reason},
    {"SALES_KEPT_CAP", 4096, "systems/club/money/sales/sales.h:14", sales_reason},
    {"CARDPAY_NIGHTS_CAP", 2048, "systems/club/bank/cardpay/cardpay.h:15", card_reason},
    {"CARDPAY_KEPT_CAP", 8192, "systems/club/bank/cardpay/cardpay.h:16", card_reason},
    {"WALLET_WALLETS_CAP", 8, "systems/club/bank/wallet/wallet.h:14", card_reason},
    {"WALLET_BENEFICIARIES_CAP", 128, "systems/club/bank/wallet/wallet.h:15", card_reason},
    {"WALLET_TXNS_CAP", 4096, "systems/club/bank/wallet/wallet.h:16", card_reason},
    {"ICASH_QUEUE_CAP", 512, "systems/club/icash/icashsync/icashsync.h:17", icash_reason},
    {"ICASH_FETCHED_CAP", 256, "systems/club/icash/icashsync/icashsync.h:18", icash_reason},
    {"POS_ITEMS_CAP", 512, "systems/club/pos/catalog/catalog.h:14", menu_reason},
    {"POS_CHANGES_CAP", 256, "systems/club/pos/catalog/catalog.h:16", changes_reason},
    {"SHIFTS_POSITIONS_CAP", 32, "systems/club/staff/shifts/shifts.h:15", position_reason},
    {"SHIFTS_SERIES_CAP", 64, "systems/club/staff/shifts/shifts.h:16", position_reason},
    {"SHIFTS_LINES_CAP", 12, "systems/club/staff/shifts/shifts.h:17", position_reason},
    {"SHIFTS_DEFAULT_SHIFTS_CAP", 12, "systems/club/staff/shifts/shifts.h:18", position_reason},
    {"SHIFTS_EVENTS_CAP", 704, "systems/club/staff/shifts/shifts.h:20", position_reason},
    {"SHIFTS_NOTES_CAP", 512, "systems/club/staff/shifts/shifts.h:21", position_reason},
    {"CONTRACTS_APPROVALS_CAP", 240, "systems/club/staff/contracts/contracts.h:20", approval_reason},
    {"CONTRACTS_ROWS_CAP", 8192, "systems/club/staff/contracts/contracts.h:21", approval_reason},
    {"CONTRACTS_STAGING_CAP", 256, "systems/club/staff/contracts/contracts.h:22", approval_reason},
    {"KEYWIRE_KEYS_CAP", 4, "systems/club/access/keywire/keywire.h:15", keys_reason},
};

static uint32_t reason_count(const char *reason) {
    uint32_t total = 0;
    for (size_t index = 0; index < EXCLUDED; index++) {
        total += excluded[index].reason == reason ? 1u : 0u;
    }
    return total;
}

static void t_unreachable_caps_are_listed(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof excluded / sizeof excluded[0], 24);
    CHECK_EQ_U64(test, reason_count(events_reason), 3);
    CHECK_EQ_U64(test, reason_count(sales_reason), 2);
    CHECK_EQ_U64(test, reason_count(card_reason), 5);
    CHECK_EQ_U64(test, reason_count(icash_reason), 2);
    CHECK_EQ_U64(test, reason_count(menu_reason), 1);
    CHECK_EQ_U64(test, reason_count(changes_reason), 1);
    CHECK_EQ_U64(test, reason_count(position_reason), 6);
    CHECK_EQ_U64(test, reason_count(approval_reason), 3);
    CHECK_EQ_U64(test, reason_count(keys_reason), 1);
}

static void t_the_reached_caps_are_pinned_by_value(ctest_t *test) {
    uint32_t sum = 0;
    CHECK_EQ_U64(test, fillkit_cap_count, 27);
    for (size_t index = 0; index < fillkit_cap_count; index++) {
        sum += fillkit_caps[index].value;
        CHECK(test, fillkit_caps[index].shard < FILLKIT_SHARDS);
    }
    CHECK_EQ_U64(test, sum, 128 + 2048 + 256 + 1024 + 4096 + 4096 + 6144 + 512 + 512 + 1024 + 2048 + 2048 + 8192 + 1024 + 16 + 1024 + 16384 + 8 +
                                1024 + 512 + 240 + 2048 + 64 + 64 + 16384 + 40960 + 240);
}

static void t_every_excluded_cap_names_a_source_and_a_value(ctest_t *test) {
    for (size_t index = 0; index < EXCLUDED; index++) {
        CHECK(test, strstr(excluded[index].name, "_") != NULL);
        CHECK(test, strlen(excluded[index].reason) > 30u);
        CHECK(test, strncmp(excluded[index].source, "systems/club/", 13) == 0);
    }
}

CTEST_SUITE("loggen_caps",
            {"unreachable_caps_are_listed", t_unreachable_caps_are_listed},
            {"the_reached_caps_are_pinned_by_value", t_the_reached_caps_are_pinned_by_value},
            {"every_excluded_cap_names_a_source_and_a_value", t_every_excluded_cap_names_a_source_and_a_value})
