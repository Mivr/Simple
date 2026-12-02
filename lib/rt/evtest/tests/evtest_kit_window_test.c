#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"

static evtest_kit kit;
static chain_window window;
static const unsigned char blob[CHAIN_BLOB_BYTES] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

static bool open_eye(chain_window *context) {
    evtest_config config = chain_config("chain.eye", CHAIN_ALL);
    evtest_kit_config extra = chain_extra();
    extra.blobs = context == NULL ? NULL : chain_blob;
    extra.blob_context = context;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static evtest_event look_at(chain_look *look, const unsigned char *hash) {
    memcpy(look->hash, hash, EV_BLOB_HASH_BYTES);
    return chain_event(CHAIN_LOOK, look, sizeof *look);
}

static void check_seen(ctest_t *test, const chain_seen *expected) {
    evtest_expect expect = {.kind = CHAIN_SEEN, .len = sizeof *expected, .payload = expected};
    CHECK(test, evtest_only_output(&kit.bench, &expect));
}

static void t_a_handler_reads_a_named_blob_through_the_window(ctest_t *test) {
    chain_look look;
    evtest_event event = look_at(&look, chain_named_hash);
    chain_seen expected = {.named_bytes = CHAIN_BLOB_BYTES, .other_bytes = 0, .found = 1, .last = 16};
    window = (chain_window){.blob = blob, .blob_bytes = CHAIN_BLOB_BYTES};
    CHECK(test, open_eye(&window));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    check_seen(test, &expected);
}

static void t_a_window_one_byte_short_is_not_the_blob(ctest_t *test) {
    chain_look look;
    evtest_event event = look_at(&look, chain_named_hash);
    chain_seen expected = {.named_bytes = CHAIN_BLOB_BYTES - 1, .other_bytes = 0, .found = 0, .last = 15};
    window = (chain_window){.blob = blob, .blob_bytes = CHAIN_BLOB_BYTES - 1};
    CHECK(test, open_eye(&window));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    check_seen(test, &expected);
}

static void t_a_hash_the_event_does_not_name_reads_nothing(ctest_t *test) {
    chain_look look;
    evtest_event event = look_at(&look, chain_named_hash);
    chain_seen expected = {.named_bytes = CHAIN_BLOB_BYTES, .other_bytes = 0, .found = 1, .last = 16};
    uint32_t bytes = 0;
    window = (chain_window){.blob = blob, .blob_bytes = CHAIN_BLOB_BYTES};
    CHECK(test, chain_blob(&window, chain_other_hash, &bytes) == blob);
    CHECK_EQ_U64(test, bytes, CHAIN_BLOB_BYTES);
    CHECK(test, open_eye(&window));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    check_seen(test, &expected);
    event = look_at(&look, chain_other_hash);
    expected.other_bytes = CHAIN_BLOB_BYTES + 1u;
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    check_seen(test, &expected);
}

static void t_without_a_window_every_blob_is_absent(ctest_t *test) {
    chain_look look;
    evtest_event event = look_at(&look, chain_named_hash);
    chain_seen expected = {.named_bytes = 0, .other_bytes = 0, .found = 0, .last = 0};
    CHECK(test, open_eye(NULL));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    check_seen(test, &expected);
}

static void t_a_window_without_the_blob_is_absent(ctest_t *test) {
    chain_look look;
    evtest_event event = look_at(&look, chain_named_hash);
    chain_seen expected = {.named_bytes = 0, .other_bytes = 0, .found = 0, .last = 0};
    window = (chain_window){.blob = NULL, .blob_bytes = CHAIN_BLOB_BYTES};
    CHECK(test, open_eye(&window));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    check_seen(test, &expected);
}

static void t_a_step_hands_the_handler_the_same_window(ctest_t *test) {
    chain_look look;
    evtest_event event = look_at(&look, chain_named_hash);
    chain_seen expected = {.named_bytes = CHAIN_BLOB_BYTES, .other_bytes = 0, .found = 1, .last = 16};
    window = (chain_window){.blob = blob, .blob_bytes = CHAIN_BLOB_BYTES};
    CHECK(test, open_eye(&window));
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_OK);
    check_seen(test, &expected);
    CHECK(test, open_eye(NULL));
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_OK);
    expected = (chain_seen){0};
    check_seen(test, &expected);
}

static void t_the_bench_delivery_has_no_window(ctest_t *test) {
    chain_look look;
    evtest_event event = look_at(&look, chain_named_hash);
    chain_seen expected = {0};
    window = (chain_window){.blob = blob, .blob_bytes = CHAIN_BLOB_BYTES};
    CHECK(test, open_eye(&window));
    CHECK_EQ_I64(test, evtest_deliver(&kit.bench, &event), EVTEST_OK);
    check_seen(test, &expected);
}

CTEST_SUITE("kit_window",
            {"a_handler_reads_a_named_blob_through_the_window", t_a_handler_reads_a_named_blob_through_the_window},
            {"a_window_one_byte_short_is_not_the_blob", t_a_window_one_byte_short_is_not_the_blob},
            {"a_hash_the_event_does_not_name_reads_nothing", t_a_hash_the_event_does_not_name_reads_nothing},
            {"without_a_window_every_blob_is_absent", t_without_a_window_every_blob_is_absent},
            {"a_window_without_the_blob_is_absent", t_a_window_without_the_blob_is_absent},
            {"a_step_hands_the_handler_the_same_window", t_a_step_hands_the_handler_the_same_window},
            {"the_bench_delivery_has_no_window", t_the_bench_delivery_has_no_window})
