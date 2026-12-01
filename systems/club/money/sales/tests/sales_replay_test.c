#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/money/sales/sales.h"

rx_wiring_t sfx_module_wiring(void);
ev_t sfx_ev(uint16_t type, const void *payload, size_t bytes);
int64_t sfx_start(int32_t night);

enum {
    NIGHT = 20792,
    EARLIER_NIGHT = 20791,
    DECEMBER_FIRST = 20788,
    SLICES = SALES_SLICE + 1,
    QUEUE = 64,
    LOG = 64,
    INDEX_WORDS = 4096,
    RECEIPT_BYTES = 40,
    TOTALS_BYTES = 24,
    MARK_BYTES = 8,
    REJECTED_BYTES = 16,
    LOGGED_FACTS = 11
};

typedef struct {
    rx_t rx;
    sales_slice_t sales;
    uint64_t unused[SLICES];
    rx_slice_t slices[SLICES];
    ev_t queue[QUEUE];
    ev_t log[LOG];
    uint64_t index[INDEX_WORDS];
} runtime_t;

typedef struct {
    uint32_t receipt;
    int32_t night;
    int64_t after_start_s;
    int32_t cash, card, other, tip;
    uint8_t reg, status, kind;
} logged_receipt_t;

static rx_wiring_t g_wiring;
static runtime_t g_first, g_second;
static rx_effects_t g_fx;
static ev_t g_log[LOGGED_FACTS];

static bool start(runtime_t *run) {
    rx_config_t config;
    uint8_t at;
    g_wiring = sfx_module_wiring();
    memset(&run->sales, 0, sizeof run->sales);
    for (at = 0; at < SLICES; at++) run->slices[at] = (rx_slice_t){&run->unused[at], sizeof run->unused[at]};
    run->slices[SALES_SLICE] = (rx_slice_t){&run->sales, sizeof run->sales};
    if (rxwire_index_bytes(&g_wiring) > sizeof run->index) return false;
    config = (rx_config_t){&g_wiring, run->slices, SLICES, run->queue,   QUEUE, run->log, LOG,
                           run->index, sizeof run->index, NULL, 0, RX_VERSIONS_BY_CALL};
    return rx_init(&run->rx, &config);
}

static void put_le(uint8_t *bytes, size_t at, uint64_t value, size_t width) {
    size_t shift;
    for (shift = 0; shift < width; shift++) bytes[at + shift] = (uint8_t)(value >> (8u * shift));
}

static ev_t receipt_fact(const logged_receipt_t *logged) {
    uint8_t bytes[RECEIPT_BYTES];
    bool complete = logged->status == SALES_STATUS_COMPLETE;
    int64_t complete_utc = complete ? sfx_start(logged->night) + logged->after_start_s : 0;
    memset(bytes, 0, sizeof bytes);
    put_le(bytes, 0, logged->receipt, 4);
    put_le(bytes, 4, (uint32_t)logged->night, 4);
    put_le(bytes, 8, (uint64_t)complete_utc, 8);
    put_le(bytes, 16, (uint32_t)logged->cash, 4);
    put_le(bytes, 20, (uint32_t)logged->card, 4);
    put_le(bytes, 24, (uint32_t)logged->other, 4);
    put_le(bytes, 28, (uint32_t)logged->tip, 4);
    bytes[32] = logged->reg;
    bytes[33] = logged->status;
    bytes[34] = logged->kind;
    return sfx_ev(SALES_RECEIPT_SET, bytes, sizeof bytes);
}

static ev_t totals_fact(uint16_t type, int32_t night, int64_t bar, int64_t door) {
    uint8_t bytes[TOTALS_BYTES];
    memset(bytes, 0, sizeof bytes);
    put_le(bytes, 0, (uint32_t)night, 4);
    put_le(bytes, 8, (uint64_t)bar, 8);
    put_le(bytes, 16, (uint64_t)door, 8);
    return sfx_ev(type, bytes, sizeof bytes);
}

static ev_t mark_fact(int64_t up_to_utc) {
    uint8_t bytes[MARK_BYTES];
    put_le(bytes, 0, (uint64_t)up_to_utc, 8);
    return sfx_ev(SALES_TAKEN_UP_TO, bytes, sizeof bytes);
}

static ev_t rejected_fact(uint32_t receipt, int32_t night, uint8_t reason) {
    uint8_t bytes[REJECTED_BYTES];
    memset(bytes, 0, sizeof bytes);
    put_le(bytes, 0, receipt, 4);
    put_le(bytes, 4, (uint32_t)night, 4);
    put_le(bytes, 8, SALES_PUT_RECEIPT, 2);
    bytes[10] = reason;
    return sfx_ev(SALES_REJECTED, bytes, sizeof bytes);
}

static const logged_receipt_t g_receipts[] = {
    {301, NIGHT, 3600, 2000, 0, 0, 0, SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE},
    {302, NIGHT, 43199, 1200, 3400, 0, 150, SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE},
    {303, NIGHT, 43200, 0, 3400, 0, 150, SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE},
    {304, NIGHT, 50000, 800, 0, 0, 0, SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_REFUND},
    {305, NIGHT, 0, 1200, 3400, 0, 150, SALES_REG_BAR, SALES_STATUS_OPEN, SALES_KIND_SALE},
    {302, NIGHT, 43199, 1000, 0, 0, 0, SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE},
    {306, EARLIER_NIGHT, 7200, 1500, 0, 0, 0, SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE},
};

static void write_the_old_log(void) {
    g_log[0] = totals_fact(SALES_NIGHT_TOTALS_SET, EARLIER_NIGHT, 50000, 20000);
    g_log[1] = receipt_fact(&g_receipts[0]);
    g_log[2] = receipt_fact(&g_receipts[1]);
    g_log[3] = receipt_fact(&g_receipts[2]);
    g_log[4] = receipt_fact(&g_receipts[3]);
    g_log[5] = receipt_fact(&g_receipts[4]);
    g_log[6] = receipt_fact(&g_receipts[5]);
    g_log[7] = totals_fact(SALES_NIGHT_TOTALS_DROPPED, EARLIER_NIGHT, 50000, 20000);
    g_log[8] = receipt_fact(&g_receipts[6]);
    g_log[9] = rejected_fact(9, EARLIER_NIGHT, SALES_REJECT_TOO_OLD);
    g_log[10] = mark_fact(sfx_start(NIGHT + 1));
}

static unsigned replay_the_old_log(runtime_t *run) {
    unsigned replayed = 0, at;
    if (!start(run)) return 0;
    write_the_old_log();
    for (at = 0; at < LOGGED_FACTS; at++) {
        if (!rx_push(&run->rx, &g_log[at]) || !rx_step(&run->rx, &g_fx) || g_fx.n != 0) return replayed;
        replayed++;
    }
    return replayed;
}

static void t_an_old_log_replays_without_new_effects(ctest_t *t) {
    CHECK_EQ_U64(t, replay_the_old_log(&g_first), LOGGED_FACTS);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_first.rx)), LOGGED_FACTS);
    CHECK_EQ_U64(t, g_first.sales.n_rejected, 1);
    CHECK_EQ_U64(t, g_first.sales.n_kept, 6);
    CHECK_EQ_I64(t, sales_taken_up_to(&g_first.sales), sfx_start(NIGHT + 1));
}

static void t_an_old_log_gives_the_old_night_totals(ctest_t *t) {
    const sales_night_t *night;
    CHECK_EQ_U64(t, replay_the_old_log(&g_first), LOGGED_FACTS);
    night = sales_night(&g_first.sales, NIGHT);
    CHECK(t, night != NULL);
    CHECK_EQ_U64(t, night->source, SALES_SOURCE_RECEIPTS);
    CHECK_EQ_U64(t, night->receipts, 3);
    CHECK_EQ_U64(t, night->refunds, 1);
    CHECK_EQ_U64(t, night->open, 1);
    CHECK_EQ_U64(t, night->voided, 0);
    CHECK_EQ_I64(t, night->door_cents, 2000);
    CHECK_EQ_I64(t, night->bar_cents, 3450);
    CHECK_EQ_I64(t, night->other_reg_cents, 0);
    CHECK_EQ_I64(t, night->cash_cents, 2200);
    CHECK_EQ_I64(t, night->card_cents, 3400);
    CHECK_EQ_I64(t, night->tip_cents, 150);
    CHECK_EQ_I64(t, night->open_cents, 4600);
    CHECK(t, sales_night_final(&g_first.sales, NIGHT));
}

static void t_an_old_log_keeps_the_dropped_totals_night(ctest_t *t) {
    const sales_night_t *night;
    CHECK_EQ_U64(t, replay_the_old_log(&g_first), LOGGED_FACTS);
    night = sales_night(&g_first.sales, EARLIER_NIGHT);
    CHECK(t, night != NULL);
    CHECK_EQ_U64(t, night->source, SALES_SOURCE_RECEIPTS);
    CHECK_EQ_U64(t, night->totals_dropped, 1);
    CHECK_EQ_U64(t, night->refused, 1);
    CHECK_EQ_U64(t, night->receipts, 1);
    CHECK_EQ_I64(t, night->bar_cents, 1500);
    CHECK_EQ_I64(t, night->door_cents, 0);
}

static void t_an_old_log_replays_to_the_same_bytes_twice(ctest_t *t) {
    CHECK_EQ_U64(t, replay_the_old_log(&g_first), LOGGED_FACTS);
    CHECK_EQ_U64(t, replay_the_old_log(&g_second), LOGGED_FACTS);
    CHECK_EQ_MEM(t, &g_first.sales, sizeof g_first.sales, &g_second.sales, sizeof g_second.sales);
}

static void t_an_old_log_fills_the_split_by_midnight(ctest_t *t) {
    const sales_night_t *night;
    CHECK_EQ_U64(t, replay_the_old_log(&g_first), LOGGED_FACTS);
    night = sales_night(&g_first.sales, NIGHT);
    CHECK_EQ_I64(t, night->split[SALES_SPLIT_DOOR][SALES_PART_START_DAY].cash_cents, 2000);
    CHECK_EQ_I64(t, night->split[SALES_SPLIT_DOOR][SALES_PART_AFTER_MIDNIGHT].cash_cents, 0);
    CHECK_EQ_I64(t, night->split[SALES_SPLIT_BAR][SALES_PART_START_DAY].cash_cents, 1000);
    CHECK_EQ_I64(t, night->split[SALES_SPLIT_BAR][SALES_PART_START_DAY].card_cents, 0);
    CHECK_EQ_I64(t, night->split[SALES_SPLIT_BAR][SALES_PART_AFTER_MIDNIGHT].cash_cents, -800);
    CHECK_EQ_I64(t, night->split[SALES_SPLIT_BAR][SALES_PART_AFTER_MIDNIGHT].card_cents, 3400);
    CHECK_EQ_I64(t, night->split[SALES_SPLIT_BAR][SALES_PART_AFTER_MIDNIGHT].tip_cents, 150);
    CHECK_EQ_I64(t, night->split[SALES_SPLIT_BAR][SALES_PART_AFTER_MIDNIGHT].refund_cents, 800);
}

static void t_an_old_log_fills_the_hours(ctest_t *t) {
    sales_hour_t hours[SALES_NIGHT_HOURS];
    CHECK_EQ_U64(t, replay_the_old_log(&g_first), LOGGED_FACTS);
    CHECK(t, sales_night_hours(&g_first.sales, NIGHT, SALES_REG_DOOR, hours));
    CHECK_EQ_U64(t, hours[1].receipts, 1);
    CHECK_EQ_I64(t, hours[1].cents, 2000);
    CHECK(t, sales_night_hours(&g_first.sales, NIGHT, SALES_REG_BAR, hours));
    CHECK_EQ_U64(t, hours[11].receipts, 1);
    CHECK_EQ_I64(t, hours[11].cents, 1000);
    CHECK_EQ_U64(t, hours[12].receipts, 1);
    CHECK_EQ_I64(t, hours[12].cents, 3250);
    CHECK_EQ_U64(t, hours[13].receipts, 0);
    CHECK_EQ_I64(t, hours[13].cents, -800);
    CHECK_EQ_U64(t, hours[0].receipts, 0);
}

static void t_an_old_log_gives_the_month_of_each_register(ctest_t *t) {
    sales_month_t month;
    CHECK_EQ_U64(t, replay_the_old_log(&g_first), LOGGED_FACTS);
    CHECK(t, sales_month_register(&g_first.sales, SALES_REG_BAR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(t, month.cash_cents, 1500 + 1000 - 800);
    CHECK_EQ_I64(t, month.card_cents, 3400);
    CHECK_EQ_I64(t, month.tip_cents, 150);
    CHECK_EQ_I64(t, month.refund_cents, 800);
    CHECK_EQ_U64(t, month.nights, 2);
    CHECK(t, sales_month_register(&g_first.sales, SALES_REG_DOOR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(t, month.cash_cents, 2000);
}

CTEST_SUITE("sales_replay",
    {"an_old_log_fills_the_split_by_midnight", t_an_old_log_fills_the_split_by_midnight},
    {"an_old_log_fills_the_hours", t_an_old_log_fills_the_hours},
    {"an_old_log_gives_the_month_of_each_register", t_an_old_log_gives_the_month_of_each_register},
    {"an_old_log_replays_without_new_effects", t_an_old_log_replays_without_new_effects},
    {"an_old_log_gives_the_old_night_totals", t_an_old_log_gives_the_old_night_totals},
    {"an_old_log_keeps_the_dropped_totals_night", t_an_old_log_keeps_the_dropped_totals_night},
    {"an_old_log_replays_to_the_same_bytes_twice", t_an_old_log_replays_to_the_same_bytes_twice})
