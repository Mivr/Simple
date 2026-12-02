#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit_convert.h"
#include "lib/sim/simrng/simrng.h"

enum { CONV_SYSTEMS = 2, CONV_RNG_SEED = 77, CONV_BUFFER_BYTES = EXIT_GROUP_BYTES + RAWFILE_COMMIT_BYTES,
       CONV_IMPORT_ENDED = 2, CONV_BODY_HEAD = 8 };

static rawfile conv_file;
static rawfile_guard conv_guard;
static simrng_t conv_rng;
static _Alignas(8) unsigned char conv_group[CONV_BUFFER_BYTES];
static uint32_t conv_used;
static uint64_t conv_next_seq[CONV_SYSTEMS];
static uint64_t conv_count;

static bool ignore_record(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

rawfile_rc exit_conv_create(void) {
    rawfile_opened opened;
    rawfile_open_args args = {.files = simfs_port(&exit_fs), .name = exit_file_name(), .guard = &conv_guard,
                              .group_max = EXIT_GROUP_BYTES, .import = true, .buffer = conv_group,
                              .buffer_bytes = sizeof conv_group, .visit = ignore_record};
    conv_guard.poisoned = false;
    simrng_seed(&conv_rng, CONV_RNG_SEED);
    args.random = simrng_port(&conv_rng);
    conv_used = 0;
    conv_count = 0;
    conv_next_seq[0] = 1;
    conv_next_seq[1] = 1;
    memset(conv_group, 0, sizeof conv_group);
    return rawfile_open(&conv_file, &args, &opened);
}

bool exit_conv_put(const exit_conv_record *record, exit_conv_placed *placed) {
    rawfile_event event = {.system = (uint16_t)(record->system + 1u), .origin = record->origin};
    uint32_t head_at = record->origin == NULL ? RAWFILE_EVENT_HEAD_AT : RAWFILE_RECEIVED_HEAD_AT;
    uint32_t size;
    if (record->system >= CONV_SYSTEMS) return false;
    event.head = (ev_head){.len = record->len, .kind = record->kind, .reserved = 0,
                           .seq = conv_next_seq[record->system], .cause = record->cause, .time_us = record->time_us};
    size = rawfile_put_event(conv_group + conv_used, (uint32_t)sizeof conv_group - conv_used, &event);
    if (size == 0) return false;
    memcpy(conv_group + conv_used + head_at + EV_HEAD_BYTES, record->payload, record->len);
    if (!rawfile_seal(conv_group + conv_used, size)) return false;
    placed->system = record->system;
    placed->seq = conv_next_seq[record->system]++;
    placed->offset = rawfile_synced_end(&conv_file) + conv_used;
    conv_used += size;
    conv_count++;
    return true;
}

rawfile_rc exit_conv_commit(void) {
    rawfile_rc result = rawfile_commit(&conv_file, conv_group, conv_used, sizeof conv_group);
    memset(conv_group, 0, sizeof conv_group);
    conv_used = 0;
    return result;
}

rawfile_rc exit_conv_end_import(void) {
    _Alignas(8) unsigned char body[CONV_BODY_HEAD + CONV_SYSTEMS * sizeof(uint64_t)];
    uint16_t head[2] = {CONV_SYSTEMS, CONV_IMPORT_ENDED};
    uint32_t size;
    memset(body, 0, sizeof body);
    memcpy(body, head, sizeof head);
    for (uint32_t system = 0; system < CONV_SYSTEMS; system++) {
        uint64_t last = conv_next_seq[system] - 1u;
        memcpy(body + CONV_BODY_HEAD + system * sizeof last, &last, sizeof last);
    }
    size = rawfile_put_body(conv_group, sizeof conv_group, RAWFILE_IMPORT, (ev_bytes){body, sizeof body, 0});
    if (size == 0) return RAWFILE_ARG;
    conv_used = size;
    return exit_conv_commit();
}

void exit_conv_close(void) {
    rawfile_close(&conv_file);
}

uint64_t exit_conv_end(void) {
    return rawfile_synced_end(&conv_file);
}

uint64_t exit_conv_records(void) {
    return conv_count;
}
