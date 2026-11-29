#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/pos/catalog/tests/posfx.h"

enum { SLICES = CLUB_SLICE_POS + 1, QUEUE = 64, LOG = 1024, INDEX_WORDS = 4096 };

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

static unsigned push_pull_of_three(void) {
    pos_group_t group = {POSFX_SOFT, 0, {0}, "Безалкохолни"};
    pos_put_item_t first = posfx_item(POSFX_GIN, 0, 650, POSFX_SOFT);
    pos_put_item_t second = posfx_item(POSFX_ESPRESSO, POSFX_GIN, 200, POSFX_SOFT);
    pos_put_item_t third = posfx_item(POSFX_LEMONADE, POSFX_ESPRESSO, 400, POSFX_SOFT);
    pos_pull_complete_t done = {POSFX_LEMONADE, 3};
    unsigned pushed = push(POS_PUT_GROUP, &group, sizeof group);
    pushed += push(POS_PUT_ITEM, &first, sizeof first);
    pushed += push(POS_PUT_ITEM, &second, sizeof second);
    pushed += push(POS_PUT_ITEM, &third, sizeof third);
    pushed += push(POS_PULL_COMPLETE, &done, sizeof done);
    return pushed;
}

static unsigned step_all(uint16_t *types, unsigned cap) {
    unsigned count = 0, index;
    while (rx_step(&g_live.rx, &g_effects)) {
        if (g_effects.flags != 0) return 1000;
        for (index = 0; index < g_effects.n; index++) {
            if (count < cap) types[count] = g_effects.ev[index].h.type;
            count++;
        }
    }
    return count;
}

static void t_a_pull_through_rx_logs_one_fact_per_new_record(ctest_t *t) {
    uint16_t types[8] = {0};
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, push_pull_of_three(), 5);
    CHECK_EQ_U64(t, step_all(types, 8), 4);
    CHECK_EQ_U64(t, types[0], POS_GROUP_SET);
    CHECK_EQ_U64(t, types[3], POS_ITEM_SET);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 4);
    CHECK_EQ_U64(t, g_live.catalog.n_items, 3);
    CHECK_EQ_U64(t, rx_version(&g_live.rx, CLUB_SLICE_POS), 4);
    CHECK_EQ_U64(t, push_pull_of_three(), 5);
    CHECK_EQ_U64(t, step_all(types, 8), 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 4);
}

static void t_an_add_and_its_done_through_rx_end_on_the_pos(ctest_t *t) {
    pos_request_add_t add = posfx_add("Айрян", 300, POSFX_SOFT);
    pos_change_done_t done = {1, 1, 240, 0};
    uint16_t types[8] = {0};
    CHECK(t, start(&g_live));
    (void)push_pull_of_three();
    (void)step_all(types, 8);
    CHECK(t, push(POS_REQUEST_ADD, &add, sizeof add));
    CHECK_EQ_U64(t, step_all(types, 8), 2);
    CHECK_EQ_U64(t, types[0], POS_CHANGE_SET);
    CHECK_EQ_U64(t, types[1], POS_CHANGE_NAMED);
    CHECK_EQ_U64(t, pos_next_waiting(&g_live.catalog, 0), 1);
    CHECK(t, push(POS_CHANGE_DONE, &done, sizeof done));
    CHECK_EQ_U64(t, step_all(types, 8), 1);
    CHECK_EQ_U64(t, types[0], POS_CHANGE_APPLIED);
    CHECK_EQ_U64(t, pos_key_of_pos_id(&g_live.catalog, 240), 4);
    CHECK_EQ_U64(t, posfx_sync(&g_live.catalog, 4), POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 7);
}

static void t_a_rejection_through_rx_is_logged_and_counted(ctest_t *t) {
    pos_request_change_t bad = posfx_reprice(99, 100);
    uint16_t types[8] = {0};
    CHECK(t, start(&g_live));
    CHECK(t, push(POS_REQUEST_CHANGE, &bad, sizeof bad));
    CHECK_EQ_U64(t, step_all(types, 8), 1);
    CHECK_EQ_U64(t, types[0], POS_REJECTED);
    CHECK_EQ_U64(t, g_live.catalog.n_rejected, 1);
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

static void t_replaying_the_log_through_rx_rebuilds_the_same_slice(ctest_t *t) {
    pos_request_add_t add = posfx_add("Айрян", 300, POSFX_SOFT);
    pos_request_change_t reprice = posfx_reprice(2, 220);
    pos_failure_t refused = {2, 1, "Item is locked"};
    uint16_t types[16];
    CHECK(t, start(&g_live));
    (void)push_pull_of_three();
    (void)push(POS_REQUEST_ADD, &add, sizeof add);
    (void)push(POS_REQUEST_CHANGE, &reprice, sizeof reprice);
    (void)push(POS_CHANGE_REFUSED, &refused, sizeof refused);
    CHECK_EQ_U64(t, step_all(types, 16), 8);
    CHECK_EQ_U64(t, replay_log(), elog_len(rx_log(&g_live.rx)));
    CHECK_EQ_MEM(t, &g_replay.catalog, sizeof g_replay.catalog, &g_live.catalog, sizeof g_live.catalog);
}

CTEST_SUITE("catalog_rx",
    {"a_pull_through_rx_logs_one_fact_per_new_record", t_a_pull_through_rx_logs_one_fact_per_new_record},
    {"an_add_and_its_done_through_rx_end_on_the_pos", t_an_add_and_its_done_through_rx_end_on_the_pos},
    {"a_rejection_through_rx_is_logged_and_counted", t_a_rejection_through_rx_is_logged_and_counted},
    {"replaying_the_log_through_rx_rebuilds_the_same_slice", t_replaying_the_log_through_rx_rebuilds_the_same_slice})
