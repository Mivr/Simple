#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

enum { BLOB_BYTES = 77, HASH_BYTES = 32, BLOB_ASK = 3 };

static evhost_config config;
static unsigned char blob[BLOB_BYTES];
static unsigned char hash[HASH_BYTES];
static uint32_t window_calls;

static const unsigned char *blob_window(void *context, const unsigned char *wanted, uint32_t *bytes) {
    window_calls++;
    if (context != &window_calls || memcmp(wanted, hash, sizeof hash) != 0) return NULL;
    *bytes = sizeof blob;
    return blob;
}

static bool outlet_kind(uint16_t system, uint16_t kind) {
    const evplan_kind *entry = evplan_kind_of(&kit_host.plan, system, kind);
    return entry != NULL && (entry->flags & EVPLAN_OUTLET) != 0;
}

static void open_pair(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
}

static void t_outlet_is_delivered_after_the_second_sync_with_again_false(ctest_t *test) {
    uint64_t fsyncs;
    uint64_t steps;
    open_pair(test);
    CHECK_EQ_I64(test, kit_ask(5, ACT_REPLY), EVHOST_OK);
    fsyncs = simfs_fsyncs(&kit_fs);
    steps = kit_file_size();
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, kit_outlet.count, 1);
    CHECK_EQ_U64(test, kit_outlet.seen[0].fsyncs, fsyncs + 2);
    CHECK_EQ_U64(test, kit_outlet.seen[0].synced_end, kit_file_size());
    CHECK(test, kit_outlet.seen[0].synced_end > steps);
    CHECK(test, !kit_outlet.seen[0].again);
    CHECK(test, kit_outlet.seen[0].open);
    CHECK_EQ_U64(test, kit_outlet.seen[0].kind, DESK_REPLY);
    CHECK_EQ_U64(test, kit_outlet.seen[0].value, 5);
    CHECK(test, kit_in_file(kit_walk(), FRONT, kit_outlet.seen[0].seq));
}

static void t_outlet_order_is_the_file_order_of_the_group(ctest_t *test) {
    uint32_t count;
    uint32_t next = 0;
    uint64_t group;
    open_pair(test);
    CHECK_EQ_I64(test, kit_job(4), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(2, ACT_EFFECT), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(3, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    count = kit_walk();
    group = kit_records[count - 1u].group;
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (record->group != group || record->type == RAWFILE_COMMIT) continue;
        if (!outlet_kind(record->system, record->kind)) continue;
        CHECK(test, next < kit_outlet.count);
        CHECK_EQ_U64(test, kit_outlet.seen[next].system, record->system);
        CHECK_EQ_U64(test, kit_outlet.seen[next].seq, record->seq);
        next++;
    }
    CHECK_EQ_U64(test, next, 4);
    CHECK_EQ_U64(test, kit_outlet.count, 4);
}

static void t_outlet_deliver_false_closes_after_the_commit(ctest_t *test) {
    uint32_t count;
    open_pair(test);
    kit_outlet.refuse_at = 1;
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(2, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OUTLET);
    CHECK_EQ_U64(test, kit_outlet.count, 1);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK(test, !kit_lock_held());
    count = kit_walk();
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, DESK_REPLY), 2);
    kit_outlet.refuse_at = 0;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, kit_outlet.count, 3);
    CHECK(test, kit_outlet.seen[1].again && kit_outlet.seen[2].again);
    CHECK_EQ_U64(test, kit_outlet.seen[1].value, 1);
    CHECK_EQ_U64(test, kit_outlet.seen[2].value, 2);
}

static void t_outlet_run_inside_deliver_is_arg_and_close_does_nothing(ctest_t *test) {
    open_pair(test);
    kit_outlet.run_and_close = true;
    kit_outlet.ran_inside = EVHOST_OK;
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(2, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_outlet.ran_inside, EVHOST_ARG);
    CHECK_EQ_U64(test, kit_outlet.count, 2);
    CHECK(test, evhost_is_open(&kit_host));
    CHECK(test, kit_lock_held());
    kit_outlet.run_and_close = false;
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
}

static void t_outlet_effect_is_counted_once_and_never_again_in_one_process(ctest_t *test) {
    open_pair(test);
    for (uint64_t value = 1; value <= 3; value++) CHECK_EQ_I64(test, kit_ask(value, ACT_EFFECT), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, kit_outlet.effects, 3);
    CHECK_EQ_U64(test, kit_outlet.unknowns, 0);
    for (uint32_t index = 0; index < kit_outlet.count; index++) CHECK(test, !kit_outlet.seen[index].again);
}

static evhost_rc blob_ask(void) {
    memset(hash, 'h', sizeof hash);
    memset(blob, 'b', sizeof blob);
    return kit_ask_tail(BLOB_ASK, ACT_BLOB, hash, HASH_BYTES);
}

static void t_blobs_set_before_open_reach_the_engine(ctest_t *test) {
    kit_reset();
    window_calls = 0;
    evhost_set_blobs(&kit_host, blob_window, &window_calls);
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, blob_ask(), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, window_calls, 1);
    CHECK_EQ_U64(test, kit_outlet.seen[0].value, BLOB_ASK * 1000u + BLOB_BYTES);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, blob_ask(), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, window_calls, 2);
    evhost_set_blobs(NULL, blob_window, NULL);
}

static void t_blobs_set_on_an_open_host_do_nothing(ctest_t *test) {
    open_pair(test);
    window_calls = 0;
    evhost_set_blobs(&kit_host, blob_window, &window_calls);
    CHECK_EQ_I64(test, blob_ask(), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, window_calls, 0);
    CHECK_EQ_U64(test, kit_outlet.count, 1);
    CHECK_EQ_U64(test, kit_outlet.seen[0].value, BLOB_ASK * 1000u);
}

CTEST_SUITE("evhost_outlet",
            {"outlet_is_delivered_after_the_second_sync_with_again_false",
             t_outlet_is_delivered_after_the_second_sync_with_again_false},
            {"outlet_order_is_the_file_order_of_the_group", t_outlet_order_is_the_file_order_of_the_group},
            {"outlet_deliver_false_closes_after_the_commit", t_outlet_deliver_false_closes_after_the_commit},
            {"outlet_run_inside_deliver_is_arg_and_close_does_nothing",
             t_outlet_run_inside_deliver_is_arg_and_close_does_nothing},
            {"outlet_effect_is_counted_once_and_never_again_in_one_process",
             t_outlet_effect_is_counted_once_and_never_again_in_one_process},
            {"blobs_set_before_open_reach_the_engine", t_blobs_set_before_open_reach_the_engine},
            {"blobs_set_on_an_open_host_do_nothing", t_blobs_set_on_an_open_host_do_nothing})
