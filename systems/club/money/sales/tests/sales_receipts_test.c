#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/sales/sales.h"

int64_t sfx_start(int32_t night);
sales_receipt_t sfx_receipt(uint32_t id, int32_t night, uint8_t status, uint8_t kind, uint8_t reg);
sales_receipt_t sfx_sale(uint32_t id, int32_t night);
unsigned sfx_put_receipt(sales_slice_t *slice, const sales_receipt_t *receipt, ev_t *out);
void sfx_fold(sales_slice_t *slice, uint16_t type, const void *payload, size_t bytes);

enum { NIGHT = 20792, LISTED = 8, FACT_BYTES = 40 };

static sales_slice_t g_s;
static ev_t g_out[4];
static const sales_kept_t *g_list[LISTED];

static void reset(void) {
    memset(&g_s, 0, sizeof g_s);
    memset(g_list, 0, sizeof g_list);
}

static unsigned put_at(uint32_t id, int32_t night, uint8_t status, uint8_t kind, int64_t after_start_s) {
    sales_receipt_t receipt = sfx_receipt(id, night, status, kind, SALES_REG_BAR);
    if (status == SALES_STATUS_COMPLETE) receipt.complete_utc = sfx_start(night) + after_start_s;
    if (status != SALES_STATUS_COMPLETE) receipt.complete_utc = after_start_s;
    return sfx_put_receipt(&g_s, &receipt, g_out);
}

static void put_a_mixed_night(void) {
    (void)put_at(40, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 30000);
    (void)put_at(12, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 7200);
    (void)put_at(77, NIGHT, SALES_STATUS_OPEN, SALES_KIND_SALE, 0);
    (void)put_at(25, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_REFUND, 30000);
    (void)put_at(31, NIGHT + 1, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 3600);
    (void)put_at(9, NIGHT, SALES_STATUS_VOID, SALES_KIND_SALE, 0);
    (void)put_at(18, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 18000);
}

static void t_a_night_lists_its_complete_receipts_by_time_then_id(ctest_t *t) {
    reset();
    put_a_mixed_night();
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT, g_list, LISTED), 4);
    CHECK_EQ_U64(t, g_list[0]->receipt, 12);
    CHECK_EQ_U64(t, g_list[1]->receipt, 18);
    CHECK_EQ_U64(t, g_list[2]->receipt, 25);
    CHECK_EQ_U64(t, g_list[3]->receipt, 40);
    CHECK_EQ_I64(t, g_list[0]->complete_utc, sfx_start(NIGHT) + 7200);
    CHECK_EQ_I64(t, g_list[3]->complete_utc, sfx_start(NIGHT) + 30000);
    CHECK_EQ_U64(t, g_list[2]->kind, SALES_KIND_REFUND);
    CHECK_EQ_I64(t, g_list[1]->card_cents, 3400);
    CHECK_EQ_I64(t, g_list[1]->tip_cents, 150);
    CHECK(t, g_list[1] == sales_receipt(&g_s, 18));
}

static void t_the_list_keeps_the_earliest_receipts_up_to_cap(ctest_t *t) {
    reset();
    put_a_mixed_night();
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT, g_list, 2), 2);
    CHECK_EQ_U64(t, g_list[0]->receipt, 12);
    CHECK_EQ_U64(t, g_list[1]->receipt, 18);
    CHECK(t, g_list[2] == NULL);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT, g_list, 3), 3);
    CHECK_EQ_U64(t, g_list[2]->receipt, 25);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT, g_list, 1), 1);
    CHECK_EQ_U64(t, g_list[0]->receipt, 12);
}

static void t_a_night_without_complete_receipts_lists_nothing(ctest_t *t) {
    reset();
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT, g_list, LISTED), 0);
    put_a_mixed_night();
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT + 2, g_list, LISTED), 0);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT - 1, g_list, LISTED), 0);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT + 1, g_list, LISTED), 1);
    CHECK_EQ_U64(t, g_list[0]->receipt, 31);
    (void)put_at(31, NIGHT + 1, SALES_STATUS_VOID, SALES_KIND_SALE, 0);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT + 1, g_list, LISTED), 0);
}

static void t_bad_input_lists_nothing(ctest_t *t) {
    reset();
    put_a_mixed_night();
    CHECK_EQ_U64(t, sales_night_receipts(NULL, NIGHT, g_list, LISTED), 0);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT, NULL, LISTED), 0);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT, g_list, 0), 0);
    CHECK(t, g_list[0] == NULL);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, SALES_NIGHT_MIN - 1, g_list, LISTED), 0);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, SALES_NIGHT_MAX + 1, g_list, LISTED), 0);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, INT32_MIN, g_list, LISTED), 0);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, INT32_MAX, g_list, LISTED), 0);
}

static void t_only_a_complete_receipt_keeps_its_time(ctest_t *t) {
    reset();
    (void)put_at(5, NIGHT, SALES_STATUS_OPEN, SALES_KIND_SALE, sfx_start(NIGHT) + 600);
    CHECK_EQ_I64(t, sales_receipt(&g_s, 5)->complete_utc, 0);
    (void)put_at(5, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 4000);
    CHECK_EQ_I64(t, sales_receipt(&g_s, 5)->complete_utc, sfx_start(NIGHT) + 4000);
    (void)put_at(5, NIGHT, SALES_STATUS_VOID, SALES_KIND_SALE, sfx_start(NIGHT) + 600);
    CHECK_EQ_I64(t, sales_receipt(&g_s, 5)->complete_utc, 0);
}

static void t_a_change_of_time_alone_is_nothing(ctest_t *t) {
    reset();
    CHECK_EQ_U64(t, put_at(6, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 4000), 1);
    CHECK_EQ_U64(t, put_at(6, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 9000), 0);
    CHECK_EQ_I64(t, sales_receipt(&g_s, 6)->complete_utc, sfx_start(NIGHT) + 4000);
    CHECK_EQ_U64(t, put_at(7, NIGHT, SALES_STATUS_OPEN, SALES_KIND_SALE, 0), 1);
    CHECK_EQ_U64(t, put_at(7, NIGHT, SALES_STATUS_OPEN, SALES_KIND_SALE, sfx_start(NIGHT) + 60), 0);
}

static void put_le(uint8_t *bytes, size_t at, uint64_t value, size_t width) {
    size_t shift;
    for (shift = 0; shift < width; shift++) bytes[at + shift] = (uint8_t)(value >> (8u * shift));
}

static void encode_logged_receipt(uint8_t *fact, int64_t complete_utc) {
    memset(fact, 0, FACT_BYTES);
    put_le(fact, 0, 4242, 4);
    put_le(fact, 4, NIGHT, 4);
    put_le(fact, 8, (uint64_t)complete_utc, 8);
    put_le(fact, 16, 500, 4);
    put_le(fact, 20, 2600, 4);
    put_le(fact, 24, 100, 4);
    put_le(fact, 28, 300, 4);
    fact[32] = SALES_REG_DOOR;
    fact[33] = SALES_STATUS_COMPLETE;
    fact[34] = SALES_KIND_SALE;
}

static void t_a_logged_receipt_fact_replays_into_the_kept_record(ctest_t *t) {
    uint8_t fact[FACT_BYTES];
    const sales_kept_t *kept;
    reset();
    encode_logged_receipt(fact, sfx_start(NIGHT) + 12345);
    sfx_fold(&g_s, SALES_RECEIPT_SET, fact, sizeof fact);
    kept = sales_receipt(&g_s, 4242);
    CHECK(t, kept != NULL);
    CHECK_EQ_I64(t, kept->night, NIGHT);
    CHECK_EQ_I64(t, kept->complete_utc, sfx_start(NIGHT) + 12345);
    CHECK_EQ_I64(t, kept->cash_cents, 500);
    CHECK_EQ_I64(t, kept->card_cents, 2600);
    CHECK_EQ_I64(t, kept->other_cents, 100);
    CHECK_EQ_I64(t, kept->tip_cents, 300);
    CHECK_EQ_U64(t, kept->reg, SALES_REG_DOOR);
    CHECK_EQ_I64(t, sales_night(&g_s, NIGHT)->door_cents, 2900);
    CHECK_EQ_U64(t, sales_night_receipts(&g_s, NIGHT, g_list, LISTED), 1);
    CHECK(t, g_list[0] == kept);
}

CTEST_SUITE("sales_receipts",
    {"a_night_lists_its_complete_receipts_by_time_then_id", t_a_night_lists_its_complete_receipts_by_time_then_id},
    {"the_list_keeps_the_earliest_receipts_up_to_cap", t_the_list_keeps_the_earliest_receipts_up_to_cap},
    {"a_night_without_complete_receipts_lists_nothing", t_a_night_without_complete_receipts_lists_nothing},
    {"bad_input_lists_nothing", t_bad_input_lists_nothing},
    {"only_a_complete_receipt_keeps_its_time", t_only_a_complete_receipt_keeps_its_time},
    {"a_change_of_time_alone_is_nothing", t_a_change_of_time_alone_is_nothing},
    {"a_logged_receipt_fact_replays_into_the_kept_record", t_a_logged_receipt_fact_replays_into_the_kept_record})
