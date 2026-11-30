#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/money/sales/sales.h"

rx_wiring_t sfx_module_wiring(void);
ev_t sfx_ev(uint16_t type, const void *payload, size_t bytes);
int64_t sfx_start(int32_t night);
sales_receipt_t sfx_sale(uint32_t id, int32_t night);
sales_receipt_t sfx_receipt(uint32_t id, int32_t night, uint8_t status, uint8_t kind, uint8_t reg);
void sfx_amounts(sales_receipt_t *receipt, int32_t cash, int32_t card, int32_t other, int32_t tip);
sales_night_totals_t sfx_totals(int32_t night, int64_t bar, int64_t door);
sales_rejected_t sfx_rejected(const ev_t *event);

enum { NIGHT = 20792, SLICES = SALES_SLICE + 1, QUEUE = 64, LOG = 1024, INDEX_WORDS = 4096, EFFECTS_KEPT = 16 };

typedef struct {
    rx_t rx;
    sales_slice_t sales;
    uint64_t unused[SLICES];
    rx_slice_t slices[SLICES];
    ev_t queue[QUEUE];
    ev_t log[LOG];
    uint64_t index[INDEX_WORDS];
} runtime_t;

static rx_wiring_t g_wiring;
static runtime_t g_live, g_replay;
static rx_effects_t g_fx;
static ev_t g_effects[EFFECTS_KEPT];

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

static bool push(uint16_t type, const void *payload, size_t bytes) {
    ev_t event = sfx_ev(type, payload, bytes);
    return rx_push(&g_live.rx, &event);
}

static unsigned step_all(uint16_t *types, unsigned cap) {
    unsigned seen = 0, at;
    while (rx_step(&g_live.rx, &g_fx)) {
        if (g_fx.flags != 0) return 1000;
        for (at = 0; at < g_fx.n; at++, seen++) {
            if (seen < cap) types[seen] = g_fx.ev[at].h.type;
            if (seen < EFFECTS_KEPT) g_effects[seen] = g_fx.ev[at];
        }
    }
    return seen;
}

static void push_a_night_of_receipts(void) {
    sales_receipt_t sale = sfx_sale(101, NIGHT), door = sfx_sale(102, NIGHT);
    sales_receipt_t open = sfx_receipt(103, NIGHT, SALES_STATUS_OPEN, SALES_KIND_SALE, SALES_REG_BAR);
    sales_taken_up_to_t mark = {sfx_start(NIGHT + 1)};
    door.reg = SALES_REG_DOOR;
    sfx_amounts(&door, 2000, 0, 0, 0);
    (void)push(SALES_PUT_RECEIPT, &sale, sizeof sale);
    (void)push(SALES_PUT_RECEIPT, &door, sizeof door);
    (void)push(SALES_PUT_RECEIPT, &open, sizeof open);
    sale.status = SALES_STATUS_VOID;
    (void)push(SALES_PUT_RECEIPT, &sale, sizeof sale);
    (void)push(SALES_PUT_TAKEN_UP_TO, &mark, sizeof mark);
}

static void t_a_receipt_sequence_through_rx_gives_the_expected_night(ctest_t *t) {
    uint16_t types[8] = {0};
    const sales_night_t *night;
    CHECK(t, start(&g_live));
    push_a_night_of_receipts();
    CHECK_EQ_U64(t, step_all(types, 8), 5);
    CHECK_EQ_U64(t, types[0], SALES_RECEIPT_SET);
    CHECK_EQ_U64(t, types[4], SALES_TAKEN_UP_TO);
    night = sales_night(&g_live.sales, NIGHT);
    CHECK(t, night != NULL);
    CHECK_EQ_U64(t, night->receipts, 1);
    CHECK_EQ_U64(t, night->voided, 1);
    CHECK_EQ_U64(t, night->open, 1);
    CHECK_EQ_I64(t, night->door_cents, 2000);
    CHECK_EQ_I64(t, night->bar_cents, 0);
    CHECK(t, sales_night_final(&g_live.sales, NIGHT));
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 5);
}

static void t_totals_then_receipt_are_two_logged_effects_in_order(ctest_t *t) {
    sales_night_totals_t totals = sfx_totals(NIGHT, 50000, 20000);
    sales_receipt_t sale = sfx_sale(101, NIGHT);
    uint16_t types[8] = {0};
    CHECK(t, start(&g_live));
    CHECK(t, push(SALES_PUT_NIGHT_TOTALS, &totals, sizeof totals));
    CHECK(t, push(SALES_PUT_RECEIPT, &sale, sizeof sale));
    CHECK_EQ_U64(t, step_all(types, 8), 3);
    CHECK_EQ_U64(t, types[0], SALES_NIGHT_TOTALS_SET);
    CHECK_EQ_U64(t, types[1], SALES_NIGHT_TOTALS_DROPPED);
    CHECK_EQ_U64(t, types[2], SALES_RECEIPT_SET);
    CHECK_EQ_U64(t, g_effects[1].h.seq, 2);
    CHECK_EQ_U64(t, g_effects[2].h.seq, 3);
    CHECK_EQ_U64(t, sales_night(&g_live.sales, NIGHT)->totals_dropped, 1);
}

static void t_an_identical_delivery_appends_nothing(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(101, NIGHT);
    uint16_t types[4];
    CHECK(t, start(&g_live));
    CHECK(t, push(SALES_PUT_RECEIPT, &sale, sizeof sale));
    CHECK_EQ_U64(t, step_all(types, 4), 1);
    CHECK(t, push(SALES_PUT_RECEIPT, &sale, sizeof sale));
    CHECK_EQ_U64(t, step_all(types, 4), 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 1);
}

static void t_a_refusal_is_a_logged_effect(ctest_t *t) {
    sales_receipt_t sale = sfx_sale(0, NIGHT);
    uint16_t types[4] = {0};
    CHECK(t, start(&g_live));
    CHECK(t, push(SALES_PUT_RECEIPT, &sale, sizeof sale));
    CHECK_EQ_U64(t, step_all(types, 4), 1);
    CHECK_EQ_U64(t, types[0], SALES_REJECTED);
    CHECK_EQ_U64(t, sfx_rejected(&g_effects[0]).reason, SALES_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, g_live.sales.n_rejected, 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 1);
}

static unsigned replay_into_a_fresh_runtime(void) {
    elog_it_t it;
    const ev_t *event;
    unsigned replayed = 0;
    if (!start(&g_replay)) return 0;
    if (!elog_since(rx_log(&g_live.rx), elog_oldest(rx_log(&g_live.rx)), &it)) return 0;
    while ((event = elog_next(&it)) != NULL) {
        if (!rx_push(&g_replay.rx, event) || !rx_step(&g_replay.rx, &g_fx) || g_fx.n != 0) return 0;
        replayed++;
    }
    return replayed;
}

static void t_replaying_the_log_rebuilds_the_same_slice(ctest_t *t) {
    sales_night_totals_t totals = sfx_totals(NIGHT + 1, 50000, 20000);
    sales_receipt_t bad = sfx_sale(0, NIGHT), moved = sfx_sale(101, NIGHT + 1);
    uint16_t types[16];
    CHECK(t, start(&g_live));
    CHECK(t, push(SALES_PUT_NIGHT_TOTALS, &totals, sizeof totals));
    push_a_night_of_receipts();
    CHECK(t, push(SALES_PUT_RECEIPT, &bad, sizeof bad));
    CHECK(t, push(SALES_PUT_RECEIPT, &moved, sizeof moved));
    CHECK_EQ_U64(t, step_all(types, 16), 9);
    CHECK_EQ_U64(t, replay_into_a_fresh_runtime(), elog_len(rx_log(&g_live.rx)));
    CHECK_EQ_MEM(t, &g_replay.sales, sizeof g_replay.sales, &g_live.sales, sizeof g_live.sales);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_replay.rx)), 9);
}

static void push_sales_at(const int64_t *after_start_s, unsigned count) {
    unsigned at;
    for (at = 0; at < count; at++) {
        sales_receipt_t sale = sfx_sale(201u + at, NIGHT);
        sale.complete_utc = sfx_start(NIGHT) + after_start_s[at];
        (void)push(SALES_PUT_RECEIPT, &sale, sizeof sale);
    }
}

static bool same_listing(const sales_kept_t *const *live, const sales_kept_t *const *replayed, size_t count) {
    size_t at;
    for (at = 0; at < count; at++) {
        if (memcmp(live[at], replayed[at], sizeof *live[at]) != 0) return false;
    }
    return true;
}

static void t_replay_rebuilds_receipt_times_and_the_night_listing(ctest_t *t) {
    static const int64_t after_start_s[] = {20000, 5000, 20000, 9000};
    const sales_kept_t *live[8] = {0}, *replayed[8] = {0};
    uint16_t types[8];
    CHECK(t, start(&g_live));
    push_sales_at(after_start_s, 4);
    CHECK_EQ_U64(t, step_all(types, 8), 4);
    CHECK_EQ_U64(t, replay_into_a_fresh_runtime(), 4);
    CHECK_EQ_MEM(t, &g_replay.sales, sizeof g_replay.sales, &g_live.sales, sizeof g_live.sales);
    CHECK_EQ_U64(t, sales_night_receipts(&g_live.sales, NIGHT, live, 8), 4);
    CHECK_EQ_U64(t, sales_night_receipts(&g_replay.sales, NIGHT, replayed, 8), 4);
    CHECK(t, same_listing(live, replayed, 4));
    CHECK_EQ_U64(t, replayed[0]->receipt, 202);
    CHECK_EQ_U64(t, replayed[1]->receipt, 204);
    CHECK_EQ_U64(t, replayed[2]->receipt, 201);
    CHECK_EQ_U64(t, replayed[3]->receipt, 203);
    CHECK_EQ_I64(t, replayed[3]->complete_utc, sfx_start(NIGHT) + 20000);
}

CTEST_SUITE("sales_rx",
    {"a_receipt_sequence_through_rx_gives_the_expected_night",
     t_a_receipt_sequence_through_rx_gives_the_expected_night},
    {"totals_then_receipt_are_two_logged_effects_in_order", t_totals_then_receipt_are_two_logged_effects_in_order},
    {"an_identical_delivery_appends_nothing", t_an_identical_delivery_appends_nothing},
    {"a_refusal_is_a_logged_effect", t_a_refusal_is_a_logged_effect},
    {"replaying_the_log_rebuilds_the_same_slice", t_replaying_the_log_rebuilds_the_same_slice},
    {"replay_rebuilds_receipt_times_and_the_night_listing", t_replay_rebuilds_receipt_times_and_the_night_listing})
