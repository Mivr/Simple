#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/tests/kit.h"
#include "lib/sim/simrng/simrng.h"

enum { WALK_BUFFER_BYTES = 2 * RAWFILE_MAX_RECORD_BYTES + 4 * 65536 };

static _Alignas(8) unsigned char walk_buffer[WALK_BUFFER_BYTES];
static const char FILE_NAME[] = "events";

typedef struct kit_walk_state {
    uint32_t count;
} kit_walk_state;

static core_str_t file_name(void) {
    return (core_str_t){.ptr = FILE_NAME, .len = sizeof FILE_NAME - 1u};
}

static bool keep_record(void *context, const rawfile_record *record) {
    kit_walk_state *state = context;
    kit_record *kept;
    pair_note note = {.value = 0};
    if (state->count >= KIT_RECORDS) return false;
    kept = &kit_records[state->count++];
    memset(kept, 0, sizeof *kept);
    kept->type = record->type;
    kept->system = record->system == 0 ? EVHOST_NONE : (uint16_t)(record->system - 1u);
    kept->kind = record->head.kind;
    kept->size = record->size;
    kept->seq = record->head.seq;
    kept->cause = record->head.cause;
    kept->time_us = record->head.time_us;
    kept->offset = record->offset;
    kept->group = record->group;
    kept->origin = record->origin;
    if (record->payload != NULL && record->head.len >= sizeof note) memcpy(&note, record->payload, sizeof note);
    kept->value = note.value;
    return true;
}

uint32_t kit_walk(void) {
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    rawfile_opened opened;
    kit_walk_state state = {.count = 0};
    rawfile_open_args args = {.files = simfs_port(&kit_fs), .name = file_name(), .guard = &guard,
                              .read_only = true, .buffer = walk_buffer, .buffer_bytes = sizeof walk_buffer,
                              .visit = keep_record, .context = &state};
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK) return UINT32_MAX;
    rawfile_close(&file);
    return state.count;
}

uint64_t kit_file_size(void) {
    ports_kfs_t files = simfs_port(&kit_fs);
    size_t size = 0;
    ports_kfs_err_t result = files.ops->read_all(files.ctx, file_name(), NULL, 0, &size);
    if (result != PORTS_KFS_OK && result != PORTS_KFS_E_TOO_BIG) return 0;
    return size;
}

bool kit_read_file(unsigned char *into, uint64_t cap, uint64_t *size) {
    ports_kfs_t files = simfs_port(&kit_fs);
    size_t got = 0;
    if (files.ops->read_all(files.ctx, file_name(), into, (size_t)cap, &got) != PORTS_KFS_OK) return false;
    *size = got;
    return true;
}

bool kit_write_file(const unsigned char *bytes, uint64_t size) {
    ports_kfs_t files = simfs_port(&kit_fs);
    return files.ops->replace(files.ctx, file_name(), bytes, (size_t)size, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

static void fold_front(kit_model *model, const kit_record *record) {
    if (record->kind == DESK_ASK) model->front.asks++;
    if (record->kind == DESK_ASK) model->front.ask_sum += record->value;
    if (record->kind == FRONT_DONE) model->front.dones++;
    if (record->kind == FRONT_DONE) model->front.done_sum += record->value;
    if (record->kind == EV_KIND_STARTED) model->front.starts++;
    if (record->kind == EV_KIND_STEP_REFUSED) model->front.refusals++;
}

static void fold_back(kit_model *model, const kit_record *record) {
    if (record->kind == BACK_ORDER) model->back.orders++;
    if (record->kind == BACK_ORDER) model->back.order_sum += record->value;
    if (record->kind == WORK_JOB) model->back.jobs++;
    if (record->kind == WORK_JOB) model->back.job_sum += record->value;
    if (record->kind == EV_KIND_STARTED) model->back.starts++;
    if (record->kind == EV_KIND_STEP_REFUSED) model->back.refusals++;
}

static void fold_audit(kit_model *model, const kit_record *record) {
    if (record->kind != AUDIT_ORDER) return;
    model->audit.orders++;
    model->audit.order_sum += record->value;
}

static void fold_one(kit_model *model, const kit_record *record) {
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return;
    if (record->system < EV_MAX_SYSTEMS) model->next_seq[record->system] = record->seq + 1u;
    if (record->system == FRONT) fold_front(model, record);
    if (record->system == BACK) fold_back(model, record);
    if (record->system == AUDIT) fold_audit(model, record);
}

void kit_fold_model(uint32_t count, kit_model *model) {
    memset(model, 0, sizeof *model);
    for (uint32_t index = 0; index < count && index < KIT_RECORDS; index++) fold_one(model, &kit_records[index]);
}

static bool state_equals(uint16_t system, const char *name, const void *expected, uint32_t bytes) {
    uint32_t size = 0;
    uint16_t selector = evhost_selector(&kit_host, system, name);
    const void *state = evhost_state(&kit_host, system, selector, &size);
    return state != NULL && size == bytes && memcmp(state, expected, bytes) == 0;
}

static bool seq_matches(const kit_model *model, uint16_t count) {
    for (uint16_t system = 0; system < count; system++) {
        uint64_t expected = model->next_seq[system] == 0 ? 1 : model->next_seq[system];
        if (evhost_next_seq(&kit_host, system) != expected) return false;
    }
    return true;
}

uint32_t kit_walk_on(rawfile_cursor *cursor, uint32_t count) {
    kit_walk_state state = {.count = count};
    rawfile_record record;
    rawfile_rc result = RAWFILE_OK;
    while (result == RAWFILE_OK) {
        result = rawfile_next(&kit_host.file, cursor, &record);
        if (result == RAWFILE_OK && !keep_record(&state, &record)) return UINT32_MAX;
    }
    return result == RAWFILE_END ? state.count : UINT32_MAX;
}

bool kit_states_match(void) {
    return kit_states_match_count(kit_walk());
}

bool kit_states_match_count(uint32_t count) {
    kit_model model;
    uint16_t systems = evplan_system_count(&kit_host.plan);
    if (count == UINT32_MAX) return false;
    kit_fold_model(count, &model);
    if (!state_equals(FRONT, "desk.tally", &model.front, sizeof model.front)) return false;
    if (!state_equals(BACK, "work.sum", &model.back, sizeof model.back)) return false;
    if (systems > AUDIT && !state_equals(AUDIT, "log.seen", &model.audit, sizeof model.audit)) return false;
    return seq_matches(&model, systems);
}

bool kit_in_file(uint32_t count, uint16_t system, uint64_t seq) {
    for (uint32_t index = 0; index < count && index < KIT_RECORDS; index++) {
        const kit_record *record = &kit_records[index];
        bool stepped = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
        if (stepped && record->system == system && record->seq == seq) return true;
    }
    return false;
}

uint32_t kit_count_kind(uint32_t count, uint16_t system, uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count && index < KIT_RECORDS; index++) {
        const kit_record *record = &kit_records[index];
        bool stepped = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
        if (stepped && record->system == system && record->kind == kind) found++;
    }
    return found;
}

static bool ignore_record(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static rawfile_rc craft_open(rawfile *file, rawfile_guard *guard, bool import) {
    simrng_t rng;
    rawfile_opened opened;
    rawfile_open_args args = {.files = simfs_port(&kit_fs), .name = file_name(), .guard = guard,
                              .group_max = KIT_GROUP_BYTES, .import = import, .buffer = walk_buffer,
                              .buffer_bytes = sizeof walk_buffer, .visit = ignore_record};
    simrng_seed(&rng, 77);
    args.random = simrng_port(&rng);
    return rawfile_open(file, &args, &opened);
}

rawfile_rc kit_craft_import(void) {
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    rawfile_rc result = craft_open(&file, &guard, true);
    rawfile_close(&file);
    return result;
}

rawfile_rc kit_craft_event(uint16_t number, uint16_t kind, uint64_t seq, uint64_t value) {
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    pair_note note = {.value = value};
    rawfile_event event = {.system = number, .origin = NULL,
                           .head = {.len = sizeof note, .kind = kind, .seq = seq, .time_us = 7}};
    uint32_t size;
    rawfile_rc result = craft_open(&file, &guard, false);
    if (result != RAWFILE_OK) return result;
    memset(walk_buffer, 0, sizeof walk_buffer);
    size = rawfile_put_event(walk_buffer, sizeof walk_buffer, &event);
    memcpy(walk_buffer + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, &note, sizeof note);
    if (size == 0 || !rawfile_seal(walk_buffer, size)) return RAWFILE_ARG;
    result = rawfile_commit(&file, walk_buffer, size, sizeof walk_buffer);
    rawfile_close(&file);
    return result;
}
