#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evhost/tests/kit.h"

enum { MAX_OPERATIONS = 24, PAYLOAD_MAX = 48, OPERATIONS = 10, WALL_STEP = 40000000 };

typedef struct {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_bytes;

typedef struct {
    bool died;
    bool cheated;
    bool refusing;
} fuzz_faults;

typedef struct {
    bool delivered[KIT_RECORDS];
    uint32_t checked;
} fuzz_ledger;

static evhost_config config;
static fuzz_faults faults;
static fuzz_ledger ledger;
static _Alignas(8) unsigned char payload[PAYLOAD_MAX];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(fuzz_bytes *bytes) {
    if (bytes->position >= bytes->size) return 0;
    return bytes->data[bytes->position++];
}

static bool stepped(const kit_record *record) {
    return record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
}

static bool outlet_record(const kit_record *record) {
    if (!stepped(record)) return false;
    if (record->kind == EV_KIND_STEP_REFUSED) return true;
    if (record->system == FRONT) return record->kind == DESK_REPLY || record->kind == DESK_EFFECT;
    return record->system == BACK && record->kind == WORK_DONE;
}

static uint32_t record_of(uint32_t count, const kit_seen *seen) {
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (stepped(record) && record->system == seen->system && record->seq == seen->seq) return index;
    }
    return UINT32_MAX;
}

static uint64_t commit_end(uint32_t count, uint64_t group) {
    uint64_t end = 0;
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (record->group == group) end = record->offset + record->size;
    }
    return end + RAWFILE_COMMIT_BYTES;
}

static void check_delivery(uint32_t count, const kit_seen *seen, bool stopped) {
    uint32_t found = record_of(count, seen);
    require(found != UINT32_MAX && outlet_record(&kit_records[found]));
    require(commit_end(count, kit_records[found].group) <= seen->file_end);
    if (!seen->again) require(!ledger.delivered[found]);
    if (seen->again && !ledger.delivered[found]) require(stopped && seen->starting);
    ledger.delivered[found] = true;
}

static uint64_t last_step_group(uint32_t count) {
    uint64_t group = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (stepped(&kit_records[index]) && kit_records[index].group > group) group = kit_records[index].group;
    }
    return group;
}

static void check_deliveries(bool stopped) {
    uint32_t count = kit_walk();
    uint64_t last = 0;
    require(kit_outlet.count <= KIT_SEEN);
    if (count == UINT32_MAX) {
        require(faults.died && !evhost_is_open(&kit_host));
        return;
    }
    for (; ledger.checked < kit_outlet.count; ledger.checked++) check_delivery(count, &kit_outlet.seen[ledger.checked], stopped);
    if (!evhost_is_open(&kit_host)) last = last_step_group(count);
    for (uint32_t index = 0; index < count; index++) {
        if (!outlet_record(&kit_records[index]) || ledger.delivered[index]) continue;
        require(!evhost_is_open(&kit_host) && kit_records[index].group == last);
    }
}

static bool pushed_well(evhost_rc result) {
    if (!evhost_is_open(&kit_host)) return result == EVHOST_NOT_OPEN;
    return result == EVHOST_OK || result == EVHOST_FULL || result == EVHOST_ARG || result == EVHOST_NOT_INPUT ||
           result == EVHOST_INVALID;
}

static void push_raw(fuzz_bytes *bytes) {
    uint16_t system = next_byte(bytes) % 3u;
    uint16_t kind = (uint16_t)(next_byte(bytes) % 4u + (next_byte(bytes) % 3u) * EV_SCOPE_KINDS);
    uint32_t len = next_byte(bytes) % PAYLOAD_MAX;
    evhost_input input;
    for (uint32_t index = 0; index < len; index++) payload[index] = next_byte(bytes);
    input = kit_input(system, kind, payload, len);
    require(pushed_well(evhost_push(&kit_host, &input)));
}

static void push_ask(fuzz_bytes *bytes) {
    uint8_t value = next_byte(bytes);
    uint16_t act = next_byte(bytes) % 8u;
    require(pushed_well(kit_ask(value, act)));
}

static void push_job(fuzz_bytes *bytes) {
    uint8_t value = next_byte(bytes);
    require(pushed_well(kit_job(value == 255 ? REFUSED_VALUE : value)));
}

static bool run_well(evhost_rc result, bool was_open) {
    if (!was_open) return result == EVHOST_NOT_OPEN;
    if (result == EVHOST_OK || result == EVHOST_IDLE || result == EVHOST_REFUSALS) return true;
    if (result == EVHOST_OUTLET) return faults.refusing;
    if (result == EVHOST_DAMAGED) return faults.cheated;
    return faults.died && result == EVHOST_IO;
}

static void run_once(void) {
    bool was_open = evhost_is_open(&kit_host);
    evhost_rc result = evhost_run(&kit_host, NULL);
    require(run_well(result, was_open));
    require(evhost_is_open(&kit_host) == (result == EVHOST_OK || result == EVHOST_IDLE));
    check_deliveries(false);
    simclock_advance(&kit_clock, 1);
}

static void reopen(void) {
    bool stopped = !evhost_is_open(&kit_host);
    evhost_close(&kit_host);
    if (faults.died) {
        require(simfs_revive(&kit_fs));
        kit_process_died();
    }
    faults = (fuzz_faults){false, false, false};
    pair_knob.stray_cheat = CHEAT_NONE;
    kit_outlet.refuse_at = 0;
    require(kit_open(&config, NULL) == EVHOST_OK);
    require(kit_states_match());
    check_deliveries(stopped);
}

static void set_wall(fuzz_bytes *bytes) {
    uint8_t choice = next_byte(bytes);
    if (choice < 32) {
        simclock_init(&kit_clock, 1);
        return;
    }
    simclock_wall_set(&kit_clock, ((int64_t)choice - 128) * WALL_STEP * 1000000, (uint16_t)(choice * 7u % 1100u));
}

static void arm_fault(fuzz_bytes *bytes) {
    uint8_t choice = next_byte(bytes);
    if (choice % 3u == 0 && !faults.died) {
        faults.died = simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, choice % 9u + 1u});
    } else if (choice % 3u == 1) {
        faults.cheated = true;
        pair_knob.stray_cheat = (uint16_t)(choice % 2u + CHEAT_WRITE);
    } else {
        faults.refusing = true;
        kit_outlet.refuse_at = kit_outlet.count + choice % 3u + 1u;
    }
}

static void operate(fuzz_bytes *bytes) {
    uint8_t operation = next_byte(bytes) % OPERATIONS;
    if (operation == 0) push_ask(bytes);
    if (operation == 1) push_job(bytes);
    if (operation == 2) push_raw(bytes);
    if (operation == 3 || operation >= 7) run_once();
    if (operation == 4) reopen();
    if (operation == 5) set_wall(bytes);
    if (operation == 6) arm_fault(bytes);
}

static void drain_to_idle(void) {
    for (uint32_t round = 0; round < KIT_RECORDS; round++) {
        evhost_rc result = evhost_run(&kit_host, NULL);
        simclock_advance(&kit_clock, 1);
        check_deliveries(false);
        if (result == EVHOST_IDLE) return;
        if (result != EVHOST_OK) reopen();
    }
    abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {data, size, 0};
    kit_reset();
    memset(&ledger, 0, sizeof ledger);
    faults = (fuzz_faults){false, false, false};
    config = kit_config(&pair_application);
    require(kit_open(&config, NULL) == EVHOST_OK);
    check_deliveries(false);
    for (uint32_t count = 0; count < MAX_OPERATIONS && bytes.position < size; count++) operate(&bytes);
    simclock_wall_set(&kit_clock, KIT_WALL_SECONDS, KIT_WALL_MS);
    reopen();
    drain_to_idle();
    require(kit_states_match());
    evhost_close(&kit_host);
    return 0;
}
