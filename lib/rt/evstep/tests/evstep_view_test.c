#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/kit.h"

static kit_walk walk;

typedef struct blob_store {
    uint32_t calls;
    unsigned char asked[EV_BLOB_HASH_BYTES];
    unsigned char window[16];
} blob_store;

static blob_store store;

static const unsigned char *store_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    blob_store *blobs = context;
    blobs->calls++;
    memcpy(blobs->asked, hash, sizeof blobs->asked);
    *bytes = sizeof blobs->window;
    return blobs->window;
}

static bool view_is_clear(const lab_kit *kit, uint16_t number) {
    const evplan_instance *instance = evplan_instance_at(&kit->plan, LAB_SYSTEM, number);
    if (instance == NULL) return false;
    if (instance->view.tail != NULL || instance->view.tail_bytes != 0) return false;
    return instance->view.blob == NULL && instance->view.host == NULL;
}

static void t_scratch_is_zeroed_and_sized_for_every_call(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_second second;
    const unsigned char *scratch = kit->scratch + KIT_GUARD_BYTES;
    CHECK_EQ_I64(test, kit_act(kit, GO_SCRATCH, 0), EVSTEP_DONE);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK_EQ_U64(test, walk.count, 4);
    CHECK(test, kit_second_at(&walk, 1, &second));
    CHECK_EQ_U64(test, second.index, ACT_SCRATCH_BYTES);
    CHECK_EQ_U64(test, second.seen, 1);
    CHECK(test, kit_second_at(&walk, 3, &second));
    CHECK_EQ_U64(test, second.index, ACT_SCRATCH_BYTES);
    CHECK_EQ_U64(test, second.seen, 1);
    for (uint32_t index = 0; index < ACT_SCRATCH_BYTES; index++) CHECK_EQ_U64(test, scratch[index], 0);
    for (uint32_t index = ACT_SCRATCH_BYTES; index < KIT_SCRATCH_BYTES; index++) CHECK_EQ_U64(test, scratch[index], 0);
    CHECK(test, kit_guards_hold(kit));
}

static void t_scratch_past_the_module_size_is_untouched_without_the_flag(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    const unsigned char *scratch = kit->scratch + KIT_GUARD_BYTES;
    kit->engine.check_states = false;
    CHECK_EQ_I64(test, kit_act(kit, GO_SCRATCH, 0), EVSTEP_DONE);
    for (uint32_t index = 0; index < ACT_SCRATCH_BYTES; index++) CHECK_EQ_U64(test, scratch[index], 0);
    for (uint32_t index = ACT_SCRATCH_BYTES; index < KIT_SCRATCH_BYTES; index++) {
        CHECK_EQ_U64(test, scratch[index], KIT_SCRATCH_FILL);
    }
    CHECK(test, kit_guards_hold(kit));
}

static void t_scratch_is_null_for_a_module_that_declares_none(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_second second;
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 1), EVSTEP_DONE);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK_EQ_U64(test, walk.count, 5);
    CHECK(test, kit_second_at(&walk, 4, &second));
    CHECK_EQ_U64(test, walk.records[4].head.cause, KIT_SEQ + 1u);
    CHECK_EQ_U64(test, second.index, 0);
}

static void t_tail_is_the_record_tail_during_the_call(ctest_t *test) {
    static const unsigned char script[5] = {'t', 'a', 'i', 'l', 's'};
    probe_go order = {.act = GO_TAIL, .arg = 0, .script_bytes = sizeof script, .reserved = 0};
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_second second;
    kit_go(kit, &order, script);
    CHECK(test, view_is_clear(kit, ACT_INSTANCE));
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK(test, kit_second_at(&walk, 1, &second));
    CHECK_EQ_U64(test, second.index, sizeof script);
    CHECK_EQ_U64(test, second.seen, 1);
    CHECK(test, view_is_clear(kit, ACT_INSTANCE));
}

static void t_tail_is_null_without_one(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_second second;
    kit->engine.blobs = store_blob;
    kit->engine.blob_context = &store;
    CHECK_EQ_I64(test, kit_act(kit, GO_TAIL, 0), EVSTEP_DONE);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK(test, kit_second_at(&walk, 1, &second));
    CHECK_EQ_U64(test, second.index, 0);
    CHECK_EQ_U64(test, second.seen, 2);
    CHECK(test, view_is_clear(kit, ACT_INSTANCE) && view_is_clear(kit, WATCH_INSTANCE));
}

static probe_second blob_answer(lab_kit *kit, uint16_t arg) {
    probe_go order = {.act = GO_BLOB, .arg = arg, .script_bytes = EV_BLOB_HASH_BYTES, .reserved = 0};
    probe_second second = {.index = UINT32_MAX, .seen = UINT16_MAX, .reserved = 0};
    memset(&store, 0, sizeof store);
    kit_go(kit, &order, lab_blob_hash);
    if (kit_run(kit) != EVSTEP_DONE || !kit_walk_area(kit, &walk)) return second;
    if (!kit_second_at(&walk, 1, &second)) second.index = UINT32_MAX;
    return second;
}

static void t_blob_named_in_the_payload_reaches_the_window(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_second second;
    kit->engine.blobs = store_blob;
    kit->engine.blob_context = &store;
    second = blob_answer(kit, 0);
    CHECK_EQ_U64(test, second.index, sizeof store.window);
    CHECK_EQ_U64(test, second.seen, 1);
    CHECK_EQ_U64(test, store.calls, 1);
    CHECK_EQ_MEM(test, store.asked, sizeof store.asked, lab_blob_hash, sizeof lab_blob_hash);
    CHECK(test, view_is_clear(kit, ACT_INSTANCE));
}

static void t_blob_not_named_in_the_payload_is_null(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_second second;
    kit->engine.blobs = store_blob;
    kit->engine.blob_context = &store;
    second = blob_answer(kit, 1);
    CHECK_EQ_U64(test, second.index, 0);
    CHECK_EQ_U64(test, second.seen, 0);
    CHECK_EQ_U64(test, store.calls, 0);
}

static void t_blob_without_a_window_is_null(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_second second = blob_answer(kit, 0);
    CHECK_EQ_U64(test, second.index, 0);
    CHECK_EQ_U64(test, second.seen, 0);
    CHECK_EQ_U64(test, store.calls, 0);
}

CTEST_SUITE("evstep_view",
            {"scratch_is_zeroed_and_sized_for_every_call", t_scratch_is_zeroed_and_sized_for_every_call},
            {"scratch_past_the_module_size_is_untouched_without_the_flag",
             t_scratch_past_the_module_size_is_untouched_without_the_flag},
            {"scratch_is_null_for_a_module_that_declares_none", t_scratch_is_null_for_a_module_that_declares_none},
            {"tail_is_the_record_tail_during_the_call", t_tail_is_the_record_tail_during_the_call},
            {"tail_is_null_without_one", t_tail_is_null_without_one},
            {"blob_named_in_the_payload_reaches_the_window", t_blob_named_in_the_payload_reaches_the_window},
            {"blob_not_named_in_the_payload_is_null", t_blob_not_named_in_the_payload_is_null},
            {"blob_without_a_window_is_null", t_blob_without_a_window_is_null})
