#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/pos/catalog/tests/catfx.h"

enum { SLICES = CLUB_SLICE_POS + 1, QUEUE = 64, LOG = 1024, INDEX_WORDS = 4096, TYPES_CAP = 16 };

typedef struct {
    rx_t rx;
    pos_slice_t catalog;
    uint64_t unused[SLICES - 1][1];
    rx_slice_t slices[SLICES];
    ev_t queue[QUEUE];
    ev_t log[LOG];
    uint64_t index[INDEX_WORDS];
} runtime_t;

static rx_wiring_t g_wiring;
static runtime_t g_live, g_replay;
static rx_effects_t g_effects;
static uint16_t g_types[TYPES_CAP];

static bool start(runtime_t *runtime) {
    rx_config_t config;
    size_t slice;
    g_wiring = posfx_wiring();
    memset(&runtime->catalog, 0, sizeof runtime->catalog);
    for (slice = 0; slice + 1u < SLICES; slice++) {
        runtime->slices[slice] = (rx_slice_t){runtime->unused[slice], sizeof runtime->unused[slice]};
    }
    runtime->slices[CLUB_SLICE_POS] = (rx_slice_t){&runtime->catalog, sizeof runtime->catalog};
    if (rxwire_index_bytes(&g_wiring) > sizeof runtime->index) return false;
    config = (rx_config_t){&g_wiring, runtime->slices, SLICES, runtime->queue, QUEUE, runtime->log, LOG,
                           runtime->index, sizeof runtime->index, NULL, 0, RX_VERSIONS_BY_CALL};
    return rx_init(&runtime->rx, &config);
}

static bool push(uint16_t type, const void *payload, size_t bytes) {
    ev_t command = posfx_ev(type, payload, bytes);
    return rx_push(&g_live.rx, &command);
}

static unsigned step_all(void) {
    unsigned count = 0, index;
    memset(g_types, 0, sizeof g_types);
    while (rx_step(&g_live.rx, &g_effects)) {
        if (g_effects.flags != 0) return 1000;
        for (index = 0; index < g_effects.n; index++) {
            if (count < TYPES_CAP) g_types[count] = g_effects.ev[index].h.type;
            count++;
        }
    }
    return count;
}

static unsigned push_item_pull(void) {
    pos_group_t group = {POSFX_SOFT, 0, {0}, "Безалкохолни"};
    pos_put_item_t first = posfx_item(POSFX_GIN, 0, 650, POSFX_SOFT);
    pos_pull_complete_t done = {POSFX_GIN, 1};
    unsigned pushed = push(POS_PUT_GROUP, &group, sizeof group);
    pushed += push(POS_PUT_ITEM, &first, sizeof first);
    return pushed + push(POS_PULL_COMPLETE, &done, sizeof done);
}

static unsigned push_group_list(void) {
    pos_group_t name = {POSFX_SOFT, 0, {0}, "Безалкохолни"};
    pos_put_category_t put = catfx_listing(POSFX_SOFT, 0, CATFX_ORDER_SOFT);
    pos_categories_complete_t done = {POSFX_SOFT, 1};
    unsigned pushed = push(POS_PUT_CATEGORY_NAME, &name, sizeof name);
    pushed += push(POS_PUT_CATEGORY, &put, sizeof put);
    return pushed + push(POS_CATEGORIES_COMPLETE, &done, sizeof done);
}

static unsigned push_add_and_product(void) {
    pos_request_category_add_t add = catfx_add_request("Ядки", POS_CATEGORY_FIELD_NAME, 0);
    pos_request_add_t product = posfx_add("Бадеми", 450, CATFX_FIRST_LOCAL);
    product.tax_group = POSFX_TAX;
    product.unit = POSFX_UNIT;
    return push(POS_REQUEST_CATEGORY_ADD, &add, sizeof add) + push(POS_REQUEST_ADD, &product, sizeof product);
}

static void t_a_group_list_through_rx_logs_one_listing_per_category(ctest_t *t) {
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, push_item_pull(), 3);
    CHECK_EQ_U64(t, step_all(), 2);
    CHECK_EQ_U64(t, push_group_list(), 3);
    CHECK_EQ_U64(t, step_all(), 1);
    CHECK_EQ_U64(t, g_types[0], POS_CATEGORY_SET);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 3);
    CHECK_EQ_U64(t, catfx_sync(&g_live.catalog, POSFX_SOFT), POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, push_group_list(), 3);
    CHECK_EQ_U64(t, step_all(), 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 3);
}

static void t_a_category_add_and_its_product_through_rx_go_out_in_order(ctest_t *t) {
    pos_category_done_t done = {1, 1, CATFX_NEW_ID, 0};
    CHECK(t, start(&g_live));
    (void)push_item_pull();
    (void)push_group_list();
    (void)step_all();
    CHECK_EQ_U64(t, push_add_and_product(), 2);
    CHECK_EQ_U64(t, step_all(), 3);
    CHECK_EQ_U64(t, g_types[0], POS_CATEGORY_CHANGE_SET);
    CHECK_EQ_U64(t, g_types[1], POS_CHANGE_SET);
    CHECK_EQ_U64(t, pos_next_waiting(&g_live.catalog, 0), 0);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_live.catalog, 0), 1);
    CHECK(t, push(POS_CATEGORY_DONE, &done, sizeof done));
    CHECK_EQ_U64(t, step_all(), 1);
    CHECK_EQ_U64(t, g_types[0], POS_CATEGORY_APPLIED);
    CHECK_EQ_U64(t, pos_next_waiting(&g_live.catalog, 0), 1);
    CHECK_EQ_U64(t, posfx_change(&g_live.catalog, 2).group, CATFX_NEW_ID);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 7);
}

static unsigned replay_log(void) {
    elog_it_t iterator;
    const ev_t *event;
    unsigned count = 0;
    if (!start(&g_replay)) return 0;
    if (!elog_since(rx_log(&g_live.rx), elog_oldest(rx_log(&g_live.rx)), &iterator)) return 0;
    while ((event = elog_next(&iterator)) != NULL) {
        if (!rx_push(&g_replay.rx, event) || !rx_step(&g_replay.rx, &g_effects) || g_effects.n != 0) return 0;
        count++;
    }
    return count;
}

static void t_replaying_a_category_log_through_rx_rebuilds_the_same_slice(ctest_t *t) {
    pos_category_done_t done = {1, 1, CATFX_NEW_ID, 0};
    pos_request_category_change_t rename = catfx_rename(POSFX_SOFT, "Сокове");
    CHECK(t, start(&g_live));
    (void)push_item_pull();
    (void)push_group_list();
    (void)push_add_and_product();
    (void)push(POS_CATEGORY_DONE, &done, sizeof done);
    (void)push(POS_REQUEST_CATEGORY_CHANGE, &rename, sizeof rename);
    CHECK_EQ_U64(t, step_all(), 8);
    CHECK_EQ_U64(t, replay_log(), elog_len(rx_log(&g_live.rx)));
    CHECK_EQ_MEM(t, &g_replay.catalog, sizeof g_replay.catalog, &g_live.catalog, sizeof g_live.catalog);
}

CTEST_SUITE("catalog_category_rx",
    {"a_group_list_through_rx_logs_one_listing_per_category", t_a_group_list_through_rx_logs_one_listing_per_category},
    {"a_category_add_and_its_product_through_rx_go_out_in_order",
     t_a_category_add_and_its_product_through_rx_go_out_in_order},
    {"replaying_a_category_log_through_rx_rebuilds_the_same_slice",
     t_replaying_a_category_log_through_rx_rebuilds_the_same_slice})
