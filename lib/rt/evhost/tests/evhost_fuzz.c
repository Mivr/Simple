#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evhost/tests/fuzz_model.h"

enum {
    MAX_OPERATIONS = 24,
    PAYLOAD_MAX = 96,
    OPERATIONS = 10,
    WALL_STEP = 40000000,
    IMAGE_BYTES = 4 * 1024 * 1024,
    CUT_HEAD_BYTES = 48,
    CUTS_MAX = 64,
    CHECK_EVERY = 4,
    UNCHECKED_MOST = 64,
    STATES_CHECKED_ONE_IN = 4,
    REOPENS_MOST = 1,
    GROUP_STEPS_MOST = 16,
    WAIT_CHOICES = 8,
    VALID_CHOICES = 4,
    ASK_ACTS = 8,
    DUE_ROUNDS = 64,
    MICROSECONDS_PER_SECOND = 1000000,
    MICROSECONDS_PER_MILLISECOND = 1000
};

static const int64_t WALL_SECONDS_MOST = 9223372036853;
static const uint64_t WAIT_US = (uint64_t)EVHOST_WAIT_MS * MICROSECONDS_PER_MILLISECOND;

typedef struct fuzz_bytes {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_bytes;

typedef struct fuzz_faults {
    bool died;
    bool cheated;
    bool refusing;
} fuzz_faults;

typedef struct fuzz_ledger {
    bool delivered[KIT_RECORDS];
    uint32_t checked;
    uint32_t cursor;
    uint32_t runs;
    uint32_t reopens;
} fuzz_ledger;

typedef struct fuzz_cut {
    uint64_t start;
    uint64_t offset;
    uint64_t length;
} fuzz_cut;

typedef struct fuzz_image {
    unsigned char bytes[IMAGE_BYTES];
    uint64_t size;
} fuzz_image;

static evhost_config config;
static fuzz_faults faults;
static fuzz_ledger ledger;
static _Alignas(8) unsigned char payload[PAYLOAD_MAX];
static fuzz_image before_open;
static fuzz_image after_open;
static fuzz_image side_file;
static fuzz_cut cuts[CUTS_MAX];
static uint32_t cut_count;
static const evhost_wait_kind wait_choices[] = {{.system = FRONT, .kind = DESK_ASK}, {.system = BACK, .kind = WORK_JOB}};
static const evhost_wait_kind wrong_marks[] = {
    {.system = FRONT, .kind = DESK_REPLY}, {.system = FRONT, .kind = EV_KIND_STARTED}, {.system = AUDIT, .kind = LOG_MARK}};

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
    for (uint32_t step = 0; step < count; step++) {
        uint32_t index = (ledger.cursor + step) % count;
        const kit_record *record = &kit_records[index];
        if (!stepped(record) || record->system != seen->system || record->seq != seen->seq) continue;
        ledger.cursor = index;
        return index;
    }
    return UINT32_MAX;
}

static uint64_t commit_end(uint32_t count, uint32_t found) {
    uint64_t group = kit_records[found].group;
    uint32_t last = found;
    while (last + 1u < count && kit_records[last + 1u].group == group) last++;
    return kit_records[last].offset + kit_records[last].size + RAWFILE_COMMIT_BYTES;
}

static void check_delivery(uint32_t count, const kit_seen *seen, bool stopped) {
    uint32_t found = record_of(count, seen);
    require(found != UINT32_MAX && outlet_record(&kit_records[found]));
    require(commit_end(count, found) <= seen->file_end);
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

static void check_when_due(void) {
    ledger.runs++;
    if (!evhost_is_open(&kit_host) || ledger.runs % CHECK_EVERY == 0 || kit_outlet.count - ledger.checked >= UNCHECKED_MOST) {
        check_deliveries(false);
    }
}

static bool pushed_well(evhost_rc result) {
    if (!evhost_is_open(&kit_host)) return result == EVHOST_NOT_OPEN;
    return result == EVHOST_OK || result == EVHOST_FULL || result == EVHOST_ARG || result == EVHOST_NOT_INPUT ||
           result == EVHOST_INVALID;
}

static bool faulty(void) {
    return faults.died || faults.cheated || faults.refusing;
}

static void push_input(const evhost_input *input) {
    evhost_rc result = evhost_push(&kit_host, input);
    require(pushed_well(result));
    model_push(&fuzz_host_model, input, result);
}

static void push_raw(fuzz_bytes *bytes) {
    uint16_t system = next_byte(bytes) % 3u;
    uint16_t kind = (uint16_t)(next_byte(bytes) % 4u + (next_byte(bytes) % 3u) * EV_SCOPE_KINDS);
    uint32_t len = next_byte(bytes) % PAYLOAD_MAX;
    evhost_input input;
    for (uint32_t index = 0; index < len; index++) payload[index] = next_byte(bytes);
    input = kit_input(system, kind, payload, len);
    push_input(&input);
}

static void push_ask(fuzz_bytes *bytes) {
    desk_ask ask = {.value = 0, .act = 0, .tail_bytes = 0, .reserved = 0};
    evhost_input input;
    ask.value = next_byte(bytes);
    ask.act = next_byte(bytes) % ASK_ACTS;
    ask.tail_bytes = next_byte(bytes) % (ASK_TAIL_MAX + 1u);
    memset(payload, 'a', sizeof payload);
    memcpy(payload, &ask, sizeof ask);
    input = kit_input(FRONT, DESK_ASK, payload, (uint32_t)sizeof ask + ask.tail_bytes);
    push_input(&input);
}

static void push_job(fuzz_bytes *bytes) {
    uint8_t value = next_byte(bytes);
    pair_note note = {.value = value == 255 ? REFUSED_VALUE : value};
    evhost_input input = kit_input(BACK, WORK_JOB, &note, sizeof note);
    push_input(&input);
}

static bool run_well(evhost_rc result, bool was_open) {
    if (!was_open) return result == EVHOST_NOT_OPEN;
    if (result == EVHOST_OK || result == EVHOST_IDLE || result == EVHOST_REFUSALS) return true;
    if (result == EVHOST_OUTLET) return faults.refusing;
    if (result == EVHOST_DAMAGED) return faults.cheated;
    return faults.died && result == EVHOST_IO;
}

static int64_t wall_now_us(void) {
    ports_wall_t wall = simclock_wall_port(&kit_clock);
    ports_wall_time_t now = {.sec = 0, .ms = 0};
    if (wall.ops->now_utc(wall.ctx, &now) != PORTS_WALL_OK) return INT64_MIN;
    if (now.sec > WALL_SECONDS_MOST || now.sec < -WALL_SECONDS_MOST) return INT64_MIN;
    return now.sec * MICROSECONDS_PER_SECOND + (int64_t)now.ms * MICROSECONDS_PER_MILLISECOND;
}

static bool waiting_alone(uint16_t system, int64_t now_us) {
    const evhost_waits *waits = &kit_host.waits[system];
    if (evinbox_count(&kit_host.inboxes[system]) > 0) return false;
    if (!waits->held) return true;
    if (waits->stamp_us == INT64_MIN || now_us == INT64_MIN || now_us < waits->stamp_us) return false;
    return (uint64_t)now_us - (uint64_t)waits->stamp_us < (uint64_t)EVHOST_WAIT_MS * MICROSECONDS_PER_MILLISECOND;
}

static uint64_t wait_left_ms(void) {
    int64_t now_us = wall_now_us();
    uint64_t most = 0;
    for (uint16_t system = 0; system < evplan_system_count(&kit_host.plan); system++) {
        const evhost_waits *waits = &kit_host.waits[system];
        uint64_t age;
        if (!waits->held || !waiting_alone(system, now_us)) continue;
        age = (uint64_t)now_us - (uint64_t)waits->stamp_us;
        if (WAIT_US - age > most) most = WAIT_US - age;
    }
    return most / MICROSECONDS_PER_MILLISECOND;
}

static void require_due_written(void) {
    evhost_rc result = EVHOST_OK;
    simclock_advance(&kit_clock, wait_left_ms());
    for (uint32_t round = 0; round < DUE_ROUNDS && result == EVHOST_OK && evhost_is_open(&kit_host); round++) {
        result = model_run(&fuzz_host_model);
    }
    for (uint16_t system = 0; system < evplan_system_count(&kit_host.plan) && result == EVHOST_IDLE; system++) {
        require(evinbox_count(&kit_host.inboxes[system]) == 0 && !kit_host.waits[system].held);
    }
}

static void require_idle_waits(evhost_rc result) {
    int64_t now_us = wall_now_us();
    if (result != EVHOST_IDLE) return;
    for (uint16_t system = 0; system < evplan_system_count(&kit_host.plan); system++) {
        require(waiting_alone(system, now_us));
    }
}

static void run_once(void) {
    bool was_open = evhost_is_open(&kit_host);
    evhost_rc result = model_run(&fuzz_host_model);
    require(run_well(result, was_open));
    require_idle_waits(result);
    require(evhost_is_open(&kit_host) == (result == EVHOST_OK || result == EVHOST_IDLE));
    check_when_due();
    simclock_advance(&kit_clock, 1);
}

static void read_image(const char *name, fuzz_image *image) {
    ports_kfs_t files = simfs_port(&kit_fs);
    size_t size = 0;
    ports_kfs_err_t result = files.ops->read_all(files.ctx, core_str_from_cstr(name), image->bytes, IMAGE_BYTES, &size);
    require(result == PORTS_KFS_OK || result == PORTS_KFS_E_NOT_FOUND);
    image->size = result == PORTS_KFS_OK ? size : 0;
}

static uint32_t crc32c(const unsigned char *bytes, uint64_t count) {
    uint32_t crc = 0xFFFFFFFFu;
    for (uint64_t index = 0; index < count; index++) {
        crc ^= bytes[index];
        for (uint32_t bit = 0; bit < 8u; bit++) crc = (crc >> 1) ^ (0x82F63B78u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static uint64_t load_le(const unsigned char *bytes, uint32_t count) {
    uint64_t value = 0;
    for (uint32_t index = count; index > 0; index--) value = (value << 8) | bytes[index - 1u];
    return value;
}

static bool whole_cut(uint64_t start, fuzz_cut *cut) {
    const unsigned char *head = side_file.bytes + start;
    unsigned char pair[8];
    uint32_t head_crc;
    uint32_t bytes_crc;
    if (side_file.size - start < CUT_HEAD_BYTES || memcmp(head, "rawcut01", 8) != 0) return false;
    cut->start = start;
    cut->offset = load_le(head + 16, 8);
    cut->length = load_le(head + 24, 8);
    if (load_le(head + 12, 4) != 0 || cut->length > side_file.size - start - CUT_HEAD_BYTES) return false;
    head_crc = crc32c(head + 12, CUT_HEAD_BYTES - 12);
    bytes_crc = crc32c(head + CUT_HEAD_BYTES, cut->length);
    for (uint32_t index = 0; index < 4u; index++) {
        pair[index] = (unsigned char)((head_crc >> (8u * index)) & 0xFFu);
        pair[4u + index] = (unsigned char)((bytes_crc >> (8u * index)) & 0xFFu);
    }
    return load_le(head + 8, 4) == crc32c(pair, sizeof pair);
}

static void collect_cuts(void) {
    uint64_t start = 0;
    cut_count = 0;
    while (start < side_file.size) {
        if (cut_count < CUTS_MAX && whole_cut(start, &cuts[cut_count])) {
            start += CUT_HEAD_BYTES + cuts[cut_count++].length;
            continue;
        }
        start++;
        while (start + 8u <= side_file.size && memcmp(side_file.bytes + start, "rawcut01", 8) != 0) start++;
        if (start + 8u > side_file.size) start = side_file.size;
    }
}

static bool byte_saved(uint64_t position) {
    for (uint32_t index = 0; index < cut_count; index++) {
        const fuzz_cut *cut = &cuts[index];
        if (position < cut->offset || position - cut->offset >= cut->length) continue;
        if (side_file.bytes[cut->start + CUT_HEAD_BYTES + (position - cut->offset)] == before_open.bytes[position]) return true;
    }
    return false;
}

static void require_every_byte_kept(void) {
    read_image("events", &after_open);
    if (after_open.size >= before_open.size && memcmp(after_open.bytes, before_open.bytes, before_open.size) == 0) return;
    read_image("events.cut", &side_file);
    collect_cuts();
    for (uint64_t position = 0; position < before_open.size; position++) {
        if (position < after_open.size && after_open.bytes[position] == before_open.bytes[position]) continue;
        require(byte_saved(position));
    }
}

static bool close_may_write(void) {
    if (!evhost_is_open(&kit_host) || config.wait_kind_count == 0) return false;
    for (uint16_t system = 0; system < evplan_system_count(&kit_host.plan); system++) {
        if (kit_host.waits[system].held) return true;
    }
    return false;
}

static void reopen(void) {
    bool stopped = !evhost_is_open(&kit_host) || close_may_write();
    model_close(&fuzz_host_model, faulty());
    if (faults.died) {
        require(simfs_revive(&kit_fs));
        kit_process_died();
    }
    faults = (fuzz_faults){false, false, false};
    pair_knob.stray_cheat = CHEAT_NONE;
    kit_outlet.refuse_at = 0;
    read_image("events", &before_open);
    require(kit_open(&config, NULL) == EVHOST_OK);
    model_opened(&fuzz_host_model, &config);
    require_every_byte_kept();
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
    } else if (choice % 3u == 1 && config.check_states) {
        faults.cheated = true;
        pair_knob.stray_cheat = (uint16_t)(choice % 2u + CHEAT_WRITE);
    } else {
        faults.refusing = true;
        kit_outlet.refuse_at = kit_outlet.count + choice % 3u + 1u;
    }
}

static void reopen_or_run(void) {
    if (ledger.reopens++ < REOPENS_MOST) {
        reopen();
        return;
    }
    run_once();
}

static void operate(fuzz_bytes *bytes) {
    uint8_t operation = next_byte(bytes) % OPERATIONS;
    if (operation == 0) push_ask(bytes);
    if (operation == 1) push_job(bytes);
    if (operation == 2) push_raw(bytes);
    if (operation == 3 || operation >= 7) run_once();
    if (operation == 4) reopen_or_run();
    if (operation == 5) set_wall(bytes);
    if (operation == 6) arm_fault(bytes);
}

static void drain_to_idle(void) {
    for (uint32_t round = 0; round < KIT_RECORDS; round++) {
        evhost_rc result = model_run(&fuzz_host_model);
        require_idle_waits(result);
        simclock_advance(&kit_clock, 1);
        if (result == EVHOST_IDLE) {
            check_deliveries(false);
            return;
        }
        check_when_due();
        if (result != EVHOST_OK) reopen();
    }
    abort();
}

static void choose_waits(uint8_t choice) {
    config.wait_kinds = choice == 2 ? &wait_choices[1] : wait_choices;
    config.wait_kind_count = choice == 3 ? 2 : (choice == 0 ? 0 : 1);
    if (choice < VALID_CHOICES) return;
    config.wait_kinds = choice == WAIT_CHOICES - 1u ? NULL : &wrong_marks[choice - VALID_CHOICES];
}

static void open_marked(void) {
    require(evhost_drain_bytes(&config) == model_drain_bytes(&config));
    config.reserve_bytes = evhost_drain_bytes(&config);
    if (!model_marks_hold(&config)) {
        require(kit_open(&config, NULL) == EVHOST_ARG);
        require(!evhost_is_open(&kit_host) && !kit_lock_held());
        config.wait_kind_count = 0;
        config.reserve_bytes = evhost_drain_bytes(&config);
    }
    require(kit_open(&config, NULL) == EVHOST_OK);
    model_opened(&fuzz_host_model, &config);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {data, size, 0};
    kit_reset();
    memset(&ledger, 0, sizeof ledger);
    faults = (fuzz_faults){false, false, false};
    config = kit_config(next_byte(&bytes) % 2u == 0 ? &pair_application : &pair_roomy_application);
    config.check_states = next_byte(&bytes) % STATES_CHECKED_ONE_IN == 0;
    config.group_steps = (uint16_t)(1u + next_byte(&bytes) % GROUP_STEPS_MOST);
    choose_waits(next_byte(&bytes) % WAIT_CHOICES);
    open_marked();
    for (uint32_t count = 0; count < MAX_OPERATIONS && bytes.position < size; count++) {
        operate(&bytes);
        model_matches_host(&fuzz_host_model);
    }
    simclock_wall_set(&kit_clock, KIT_WALL_SECONDS, KIT_WALL_MS);
    if (!evhost_is_open(&kit_host)) reopen();
    drain_to_idle();
    require(kit_states_match());
    require_due_written();
    drain_to_idle();
    model_close(&fuzz_host_model, faulty());
    model_matches_host(&fuzz_host_model);
    return 0;
}
