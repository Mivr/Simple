#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evreplay/tests/replay_kit.h"

enum { BASES = 5, BASE_MAX = 16384, MAX_CHANGES = 4, RAW_FILE = 0x80 };

typedef struct fuzz_input {
    const uint8_t *bytes;
    size_t size;
    size_t next;
} fuzz_input;

typedef struct fuzz_base {
    unsigned char bytes[BASE_MAX];
    uint64_t size;
    kit_model model;
} fuzz_base;

static const ev_application *const base_apps[BASES] = {&replay_app, &replay_app_unmarked, &replay_app_unmarked,
                                                       &replay_app_unmarked, &replay_app_unmarked};
static fuzz_base bases[BASES];
static const ev_application *building;
static bool ready;
static unsigned char before[KIT_FILE_MAX];
static unsigned char after[KIT_FILE_MAX];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take(fuzz_input *input) {
    if (input->next >= input->size) return 0;
    return input->bytes[input->next++];
}

static host_setup base_setup(uint32_t group_steps, int64_t clock_step) {
    host_setup setup = kit_setup(building);
    setup.group_steps = group_steps;
    setup.clock_step = clock_step;
    setup.blobs = kit_blob_window;
    setup.blob_context = kit_blob_bytes();
    return setup;
}

static bool session(const host_setup *setup, const kit_ask *asks, uint32_t count) {
    uint32_t index;
    if (!host_open(setup)) return false;
    for (index = 0; index < count; index++) {
        if (!host_push(&asks[index])) return false;
    }
    if (!host_run_idle()) return false;
    host_close();
    return true;
}

static bool refusals(void) {
    host_setup setup = base_setup(4, 1000);
    kit_ask asks[2];
    asks[0] = kit_ask_of(1, 10, ASK_REFUSE_THERE);
    asks[1] = kit_ask_of(2, 20, ASK_REFUSE);
    return session(&setup, asks, 2);
}

static bool single_steps(void) {
    host_setup setup = base_setup(1, 1000);
    kit_ask asks[1];
    asks[0] = kit_blob_ask(4);
    return session(&setup, asks, 1);
}

static bool two_sessions(void) {
    host_setup setup = base_setup(3, -7000);
    kit_ask asks[1];
    asks[0] = kit_ask_of(5, -50, ASK_FORWARD);
    if (!session(&setup, asks, 1)) return false;
    return session(&setup, asks, 0);
}

static bool pending(void) {
    host_setup setup = base_setup(1, 1000);
    kit_ask ask = kit_ask_of(7, 70, ASK_FORWARD);
    if (!host_open(&setup) || !host_push(&ask)) return false;
    if (host_run() != 1 || host_run() != 1) return false;
    host_close();
    return true;
}

static bool imported(void) {
    host_setup setup = base_setup(4, 1000);
    desk_ask ask = {1, 50, ASK_FORWARD, 0};
    desk_reply reply = {1, 999};
    kit_ask asks[1];
    if (!conv_create() || !conv_event(FRONT, DESK_ASK, 0, kit_bytes(&ask, sizeof ask))) return false;
    if (!conv_event(FRONT, DESK_REPLY, 1, kit_bytes(&reply, sizeof reply)) || !conv_commit()) return false;
    if (!conv_end_import(2)) return false;
    conv_close();
    asks[0] = kit_ask_of(8, 80, ASK_FORWARD);
    return session(&setup, asks, 1);
}

static bool build_base(fuzz_base *base, uint32_t index) {
    bool built = false;
    require(replay_kit_start());
    building = base_apps[index];
    if (index == 0) built = refusals();
    if (index == 1) built = single_steps();
    if (index == 2) built = two_sessions();
    if (index == 3) built = pending();
    if (index == 4) built = imported();
    if (!built || !kit_file_bytes(base->bytes, sizeof base->bytes, &base->size)) return false;
    return kit_model_fold(&base->model);
}

static void prepare(void) {
    uint32_t index;
    if (ready) return;
    for (index = 0; index < KIT_BLOB_BYTES; index++) kit_blob_bytes()[index] = (unsigned char)(index + 1u);
    for (index = 0; index < BASES; index++) require(build_base(&bases[index], index));
    require(replay_kit_start());
    ready = true;
}

static uint32_t mutate(fuzz_input *input) {
    uint32_t changes = take(input) % (MAX_CHANGES + 1u);
    uint32_t applied = 0;
    uint64_t size = replay_kit_file_size();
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

static evreplay_rc replay_checked(const ev_application *application, bool fold_only) {
    evreplay_config config = evreplay_kit_config(application);
    evreplay_report report;
    uint64_t steps = simfs_steps(replay_kit_fs());
    uint64_t size_before = 0;
    uint64_t size_after = 0;
    evreplay_rc result;
    config.fold_only = fold_only;
    config.blobs = kit_blob_window;
    config.blob_context = kit_blob_bytes();
    require(kit_file_bytes(before, sizeof before, &size_before));
    result = replay_kit_replay(&config, &report);
    require(result >= EVREPLAY_SAME && result <= EVREPLAY_DIFFERENT && report.result == result);
    require(simfs_steps(replay_kit_fs()) == steps);
    require(kit_file_bytes(after, sizeof after, &size_after) && size_after == size_before);
    require(memcmp(before, after, (size_t)size_before) == 0);
    return result;
}

static void replay_raw(const uint8_t *data, size_t size) {
    if (size > KIT_FILE_MAX) return;
    require(kit_file_replace(data, size));
    replay_checked(&replay_app, false);
    replay_checked(&replay_app, true);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {data, size, 0};
    const fuzz_base *base;
    uint32_t index;
    prepare();
    if (size > 0 && (data[0] & RAW_FILE) != 0) {
        replay_raw(data + 1, size - 1u);
        return 0;
    }
    index = take(&input) % BASES;
    base = &bases[index];
    require(kit_file_replace(base->bytes, base->size));
    if (mutate(&input) > 0) {
        replay_checked(base_apps[index], false);
        replay_checked(base_apps[index], true);
        return 0;
    }
    require(replay_checked(base_apps[index], false) == EVREPLAY_SAME && evreplay_kit_states_match(&base->model));
    require(replay_checked(base_apps[index], true) == EVREPLAY_SAME && evreplay_kit_states_match(&base->model));
    return 0;
}
