#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/simrng/simrng.h"
#include "tools/lake/print/tests/lakekit.h"

enum { LAKEKIT_SIZE_AT = 4, LAKEKIT_OPEN_BODY_BYTES = 8, LAKEKIT_OPEN_FILL = 0x11 };

static rawfile lakekit_file;
static rawfile_guard lakekit_guard;
static simrng_t lakekit_random;
static _Alignas(8) unsigned char lakekit_buffer[LAKEKIT_AREA_BYTES];
static _Alignas(8) unsigned char lakekit_area[LAKEKIT_AREA_BYTES];
static _Alignas(8) unsigned char lakekit_origin[RAWFILE_ORIGIN_WINDOW_BYTES];
static ports_kfs_t lakekit_files;
static core_str_t lakekit_name;
static uint32_t lakekit_used;
static uint32_t lakekit_last_size;
static uint64_t lakekit_group_at;
static uint64_t lakekit_group_count;

static bool note_group(void *context, const rawfile_record *record) {
    (void)context;
    lakekit_group_at = record->group;
    return true;
}

static rawfile_open_args writer_args(void) {
    rawfile_open_args args;
    memset(&args, 0, sizeof args);
    args.files = lakekit_files;
    args.random = simrng_port(&lakekit_random);
    args.name = lakekit_name;
    args.guard = &lakekit_guard;
    args.group_max = LAKEKIT_GROUP_MAX;
    args.buffer = lakekit_buffer;
    args.buffer_bytes = sizeof lakekit_buffer;
    args.visit = note_group;
    return args;
}

bool lakekit_open(ports_kfs_t files, core_str_t name, uint64_t seed) {
    rawfile_open_args args;
    rawfile_opened opened;
    simrng_seed(&lakekit_random, seed);
    lakekit_guard.poisoned = false;
    lakekit_files = files;
    lakekit_name = name;
    lakekit_used = 0;
    lakekit_group_at = RAWFILE_HEADER_BYTES;
    args = writer_args();
    if (rawfile_open(&lakekit_file, &args, &opened) != RAWFILE_OK) return false;
    lakekit_group_count = opened.groups;
    return true;
}

unsigned char lakekit_payload_byte(uint16_t system, uint64_t seq, uint32_t index) {
    return (unsigned char)((seq * 7u + (uint64_t)system * 13u + index) & 0xFFu);
}

static bool staged(uint32_t size) {
    if (size == 0 || !rawfile_seal(lakekit_area + lakekit_used, size)) return false;
    lakekit_used += size;
    lakekit_last_size = size;
    return true;
}

bool lakekit_event(const lakekit_spec *spec) {
    unsigned char *place = lakekit_area + lakekit_used;
    rawfile_event event;
    uint32_t size;
    uint32_t index;
    memset(&event, 0, sizeof event);
    event.system = spec->system;
    event.head.len = spec->len;
    event.head.kind = spec->kind;
    event.head.seq = spec->seq;
    event.head.time_us = spec->time_us;
    size = rawfile_put_event(place, LAKEKIT_GROUP_MAX - lakekit_used, &event);
    for (index = 0; size > 0 && index < spec->len; index++) {
        place[RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + index] = lakekit_payload_byte(spec->system, spec->seq, index);
    }
    return staged(size);
}

static bool read_bytes(uint64_t offset, uint32_t count) {
    size_t got = 0;
    if (lakekit_files.ops->read_at(lakekit_files.ctx, lakekit_name, offset, lakekit_origin, count, &got) != PORTS_KFS_OK) {
        return false;
    }
    return got == count;
}

static bool read_origin(uint64_t offset, rawfile_record *origin) {
    uint32_t size;
    if (!read_bytes(offset, RAWFILE_FRAME_BYTES)) return false;
    memcpy(&size, lakekit_origin + LAKEKIT_SIZE_AT, sizeof size);
    if (size < RAWFILE_FRAME_BYTES || size > sizeof lakekit_origin || !read_bytes(offset, size)) return false;
    return rawfile_parse(lakekit_origin, size, offset, origin) && origin->type == RAWFILE_EVENT;
}

bool lakekit_received(const lakekit_spec *spec, uint64_t origin_offset) {
    unsigned char *place = lakekit_area + lakekit_used;
    rawfile_record origin;
    rawfile_origin named;
    rawfile_event event;
    uint32_t size;
    if (!read_origin(origin_offset, &origin)) return false;
    named = (rawfile_origin){.system = origin.system, .seq = origin.head.seq, .offset = origin_offset, .crc = origin.crc};
    memset(&event, 0, sizeof event);
    event.system = spec->system;
    event.origin = &named;
    event.head = origin.head;
    event.head.kind = spec->kind;
    event.head.seq = spec->seq;
    event.head.cause = 0;
    size = rawfile_put_event(place, LAKEKIT_GROUP_MAX - lakekit_used, &event);
    if (size > 0) memcpy(place + RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES, origin.payload, origin.head.len);
    return staged(size);
}

bool lakekit_open_record(void) {
    unsigned char body[LAKEKIT_OPEN_BODY_BYTES];
    ev_bytes bytes = {body, sizeof body, 0};
    memset(body, LAKEKIT_OPEN_FILL, sizeof body);
    return staged(rawfile_put_body(lakekit_area + lakekit_used, LAKEKIT_GROUP_MAX - lakekit_used, RAWFILE_OPEN, bytes));
}

bool lakekit_alter_last(uint32_t byte_at) {
    unsigned char *last = lakekit_area + lakekit_used - lakekit_last_size;
    if (lakekit_last_size == 0 || byte_at >= lakekit_last_size) return false;
    last[byte_at] ^= 0x01u;
    return rawfile_seal(last, lakekit_last_size);
}

uint64_t lakekit_next_offset(void) {
    return rawfile_synced_end(&lakekit_file) + lakekit_used;
}

uint64_t lakekit_synced_end(void) {
    return rawfile_synced_end(&lakekit_file);
}

uint64_t lakekit_last_group(void) {
    return lakekit_group_at;
}

uint64_t lakekit_groups(void) {
    return lakekit_group_count;
}

bool lakekit_commit(void) {
    uint64_t start = rawfile_synced_end(&lakekit_file);
    if (rawfile_commit(&lakekit_file, lakekit_area, lakekit_used, sizeof lakekit_area) != RAWFILE_OK) return false;
    lakekit_group_at = start;
    lakekit_group_count++;
    lakekit_used = 0;
    lakekit_last_size = 0;
    return true;
}

bool lakekit_tear(void) {
    ports_kfs_err_t appended = lakekit_files.ops->append_sync(lakekit_files.ctx, lakekit_name, lakekit_area, lakekit_used);
    lakekit_used = 0;
    lakekit_last_size = 0;
    rawfile_close(&lakekit_file);
    return appended == PORTS_KFS_OK;
}
