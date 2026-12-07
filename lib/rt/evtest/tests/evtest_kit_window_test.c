#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"

typedef struct turn_store {
    unsigned char buffers[CHAIN_LOOK_HASHES][CHAIN_BLOB_BYTES];
    uint32_t slots;
    uint32_t next;
    uint32_t calls;
} turn_store;

typedef struct scan_payload {
    chain_look look;
    unsigned char tail[CHAIN_LOOK_TAIL_MAX];
} scan_payload;

static evtest_kit kit;
static chain_window window;
static turn_store turns;
static scan_payload scan;
static unsigned char follow[sizeof(scan_payload)];
static const unsigned char blob[CHAIN_BLOB_BYTES] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

static bool open_eye(chain_window *context) {
    evtest_config config = chain_config("chain.eye", CHAIN_ALL);
    evtest_kit_config extra = chain_extra();
    extra.blobs = context == NULL ? NULL : chain_blob;
    extra.blob_context = context;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static evtest_event look_at(chain_look *look, const unsigned char *hash) {
    memset(look, 0, sizeof *look);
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

static void fill_content(unsigned char *into, const unsigned char *hash) {
    for (uint32_t index = 0; index < CHAIN_BLOB_BYTES; index++) into[index] = (unsigned char)(hash[0] * 3u + index);
}

static const unsigned char *turn_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    turn_store *store = context;
    unsigned char *buffer = store->buffers[store->next % store->slots];
    store->calls++;
    store->next++;
    fill_content(buffer, hash);
    *bytes = CHAIN_BLOB_BYTES;
    return buffer;
}

static unsigned char *hash_at(uint32_t index) {
    return index == 0 ? scan.look.hash : scan.tail + (index - 1u) * EV_BLOB_HASH_BYTES;
}

static evtest_event scan_event(uint32_t tail_hashes, uint32_t chain) {
    memset(&scan, 0, sizeof scan);
    for (uint32_t index = 0; index <= tail_hashes; index++) {
        for (uint32_t offset = 0; offset < EV_BLOB_HASH_BYTES; offset++) {
            hash_at(index)[offset] = (unsigned char)(10u * (index + 1u) + offset);
        }
    }
    scan.look.tail_bytes = tail_hashes * EV_BLOB_HASH_BYTES;
    scan.look.chain = chain;
    return chain_event(CHAIN_LOOK, &scan, (uint32_t)sizeof scan.look + scan.look.tail_bytes);
}

static bool open_turns(uint32_t slots) {
    evtest_config config = chain_config("chain.eye", CHAIN_ALL);
    evtest_kit_config extra = chain_extra();
    memset(&turns, 0, sizeof turns);
    memset(&chain_read, 0, sizeof chain_read);
    turns.slots = slots;
    extra.blobs = turn_blob;
    extra.blob_context = &turns;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static evtest_rc send(const evtest_event *event, bool stepped) {
    return stepped ? evtest_kit_step(&kit, event) : evtest_kit_deliver(&kit, event);
}

static chain_seen sums_of(uint32_t first_hash, uint32_t second_hash) {
    unsigned char content[CHAIN_BLOB_BYTES];
    chain_seen seen = {.found = 2};
    fill_content(content, hash_at(first_hash));
    seen.named_bytes = chain_sum(content, CHAIN_BLOB_BYTES);
    seen.last = content[CHAIN_BLOB_BYTES - 1u];
    fill_content(content, hash_at(second_hash));
    seen.other_bytes = chain_sum(content, CHAIN_BLOB_BYTES);
    return seen;
}

static void refused_third(ctest_t *test, bool stepped) {
    evtest_event event = scan_event(2, 0);
    evtest_refusal_info refusal;
    unsigned char content[CHAIN_BLOB_BYTES];
    CHECK(test, open_turns(3));
    CHECK_EQ_I64(test, send(&event, stepped), EVTEST_REFUSED);
    refusal = evtest_kit_refusal(&kit);
    CHECK_EQ_I64(test, refusal.reason, EV_REFUSED_BLOB_WINDOWS);
    CHECK_EQ_U64(test, refusal.instance, CHAIN_INSTANCE_EYE);
    CHECK_EQ_U64(test, refusal.kind, CHAIN_LOOK);
    CHECK_EQ_U64(test, refusal.emit_kind, EV_NO_KIND);
    CHECK_EQ_U64(test, refusal.at_seq, 1);
    CHECK(test, refusal.module != NULL && strcmp(refusal.module, "chain.eye") == 0);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), stepped ? 1u : 0u);
    CHECK_EQ_U64(test, turns.calls, 2);
    CHECK(test, chain_read.window[2] == NULL && chain_read.bytes[2] == 0);
    fill_content(content, hash_at(1));
    CHECK_EQ_MEM(test, chain_read.window[1], CHAIN_BLOB_BYTES, content, CHAIN_BLOB_BYTES);
}

static void t_a_third_window_in_one_call_is_refused(ctest_t *test) {
    refused_third(test, false);
    refused_third(test, true);
}

static void two_windows(ctest_t *test, bool stepped) {
    evtest_event event = scan_event(1, 0);
    chain_seen expected;
    CHECK(test, open_turns(2));
    CHECK_EQ_I64(test, send(&event, stepped), EVTEST_OK);
    expected = sums_of(0, 1);
    check_seen(test, &expected);
    CHECK_EQ_U64(test, turns.calls, 2);
}

static void t_two_windows_in_one_call_hold_their_own_bytes(ctest_t *test) {
    two_windows(test, false);
    two_windows(test, true);
}

static void kept_view_is_dead(ctest_t *test) {
    uint32_t bytes = 7;
    uint32_t calls = turns.calls;
    CHECK(test, chain_read.view != NULL);
    CHECK(test, ev_view_blob(chain_read.view, scan.look.hash, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, turns.calls, calls);
}

static void t_a_window_does_not_outlive_its_call(ctest_t *test) {
    evtest_event event = scan_event(3, 1);
    evtest_event second = {.kind = CHAIN_MORE, .time_us = CHAIN_TIME, .payload = follow};
    ev_head head;
    const unsigned char *payload;
    chain_seen expected;
    CHECK(test, open_turns(2));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, turns.calls, 2);
    kept_view_is_dead(test);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 2);
    CHECK(test, evtest_output(&kit.bench, 1, &head, &payload) && head.kind == CHAIN_MORE);
    memcpy(follow, payload, head.len);
    second.len = head.len;
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &second), EVTEST_OK);
    expected = sums_of(2, 3);
    check_seen(test, &expected);
    CHECK_EQ_U64(test, turns.calls, 4);
}

static void t_a_window_does_not_outlive_its_step_handler(ctest_t *test) {
    evtest_event event = scan_event(3, 1);
    chain_seen expected = sums_of(2, 3);
    evtest_expect want = {.kind = CHAIN_SEEN, .len = sizeof expected, .payload = &expected};
    CHECK(test, open_turns(2));
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, turns.calls, 4);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 3);
    CHECK(test, evtest_output_is(&kit.bench, 2, &want));
    kept_view_is_dead(test);
}

CTEST_SUITE("kit_window",
            {"a_handler_reads_a_named_blob_through_the_window", t_a_handler_reads_a_named_blob_through_the_window},
            {"a_window_one_byte_short_is_not_the_blob", t_a_window_one_byte_short_is_not_the_blob},
            {"a_hash_the_event_does_not_name_reads_nothing", t_a_hash_the_event_does_not_name_reads_nothing},
            {"without_a_window_every_blob_is_absent", t_without_a_window_every_blob_is_absent},
            {"a_window_without_the_blob_is_absent", t_a_window_without_the_blob_is_absent},
            {"a_step_hands_the_handler_the_same_window", t_a_step_hands_the_handler_the_same_window},
            {"the_bench_delivery_has_no_window", t_the_bench_delivery_has_no_window},
            {"a_third_window_in_one_call_is_refused", t_a_third_window_in_one_call_is_refused},
            {"two_windows_in_one_call_hold_their_own_bytes", t_two_windows_in_one_call_hold_their_own_bytes},
            {"a_window_does_not_outlive_its_call", t_a_window_does_not_outlive_its_call},
            {"a_window_does_not_outlive_its_step_handler", t_a_window_does_not_outlive_its_step_handler})
