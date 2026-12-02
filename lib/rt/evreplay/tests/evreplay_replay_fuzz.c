#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evreplay/tests/replay_kit.h"

enum { MAX_ASKS = 8, MAX_CHANGES = 4, RAW_FILE = 0x80 };

typedef struct {
    const uint8_t *bytes;
    size_t size;
    size_t next;
} fuzz_input;

static unsigned char before[KIT_FILE_MAX];
static unsigned char after[KIT_FILE_MAX];
static kit_model model;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take(fuzz_input *input) {
    if (input->next >= input->size) return 0;
    return input->bytes[input->next++];
}

static bool push_asks(fuzz_input *input, uint32_t count) {
    uint32_t index;
    for (index = 0; index < count; index++) {
        uint8_t mode = take(input);
        int8_t amount = (int8_t)take(input);
        kit_ask ask = kit_ask_of(take(input), amount, (uint16_t)(mode % 4u));
        if (mode >= 0xC0) ask = kit_blob_ask(index);
        if (!host_push(&ask)) return false;
    }
    return true;
}

static bool generate(fuzz_input *input) {
    host_setup setup = kit_setup(&replay_app);
    uint32_t asks = take(input) % MAX_ASKS;
    uint32_t first;
    setup.clock_step = (int8_t)take(input) * 1000;
    setup.group_steps = 1u + take(input) % 4u;
    setup.blobs = kit_blob_window;
    setup.blob_context = kit_blob_bytes();
    first = (take(input) & 1u) != 0 ? asks / 2u : asks;
    if (!host_open(&setup) || !push_asks(input, first) || !host_run_idle()) return false;
    host_close();
    if (first == asks) return true;
    if (!host_open(&setup) || !push_asks(input, asks - first) || !host_run_idle()) return false;
    host_close();
    return true;
}

static uint32_t mutate(fuzz_input *input) {
    uint32_t changes = take(input) % (MAX_CHANGES + 1u);
    uint32_t applied = 0;
    uint64_t size = kit_file_size();
    uint32_t index;
    for (index = 0; index < changes && size > 0; index++) {
        uint64_t offset = ((uint64_t)take(input) | ((uint64_t)take(input) << 8)) % size;
        uint8_t mask = take(input);
        bool reseal = (take(input) & 1u) != 0;
        if (mask == 0) continue;
        require(reseal ? kit_seal_change(offset, mask) : kit_raw_change(offset, mask));
        applied++;
    }
    return applied;
}

static evreplay_rc replay_checked(bool fold_only) {
    evreplay_config config = kit_config(&replay_app);
    evreplay_report report;
    uint64_t steps = simfs_steps(kit_fs());
    uint64_t size_before = 0;
    uint64_t size_after = 0;
    evreplay_rc result;
    config.fold_only = fold_only;
    config.blobs = kit_blob_window;
    config.blob_context = kit_blob_bytes();
    require(kit_file_bytes(before, sizeof before, &size_before));
    result = kit_replay(&config, &report);
    require(result >= EVREPLAY_SAME && result <= EVREPLAY_DIFFERENT && report.result == result);
    require(simfs_steps(kit_fs()) == steps);
    require(kit_file_bytes(after, sizeof after, &size_after) && size_after == size_before);
    require(memcmp(before, after, (size_t)size_before) == 0);
    return result;
}

static void replay_raw(const uint8_t *data, size_t size) {
    if (size > KIT_FILE_MAX) return;
    require(kit_file_replace(data, size));
    replay_checked(false);
    replay_checked(true);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {data, size, 0};
    uint32_t index;
    require(kit_start());
    if (size > 0 && (data[0] & RAW_FILE) != 0) {
        replay_raw(data + 1, size - 1u);
        return 0;
    }
    for (index = 0; index < KIT_BLOB_BYTES; index++) kit_blob_bytes()[index] = (unsigned char)(index + 1u);
    require(generate(&input));
    if (mutate(&input) == 0) {
        require(replay_checked(false) == EVREPLAY_SAME);
        require(kit_model_fold(&model) && kit_states_match(&model));
        require(replay_checked(true) == EVREPLAY_SAME);
        require(kit_states_match(&model));
        return 0;
    }
    replay_checked(false);
    replay_checked(true);
    return 0;
}
